// Small unit tests (no framework). Run: build/test_units
#include "pandemic/checksum.hpp"
#include "pandemic/grid_division.hpp"
#include "pandemic/params.hpp"
#include "pandemic/ppm_writer.hpp"
#include "pandemic/rng.hpp"
#include "pandemic/setup.hpp"
#include "pandemic/simulation.hpp"
#include "pandemic/snapshot.hpp"
#include "pandemic/thread_pool.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

static int g_checks = 0, g_failed = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) {                                                           \
            ++g_failed;                                                          \
            std::cout << "  FAILED line " << __LINE__ << ": " #cond << "\n";     \
        }                                                                        \
    } while (0)

static void test_rng() {
    std::cout << "rng\n";
    bool inRange = true;
    for (int day = 0; day < 50; ++day)
        for (uint64_t cell = 0; cell < 200; ++cell)
            for (int s = 0; s < 2; ++s) {
                double r = rand01(42, day, cell, s);
                if (!(r >= 0.0 && r < 1.0)) inRange = false;
            }
    CHECK(inRange);
    CHECK(rand01(42, 3, 17, 0) == rand01(42, 3, 17, 0));  // same inputs, same value
    CHECK(rand01(42, 3, 17, 0) != rand01(42, 3, 17, 1));  // streams differ
    CHECK(rand01(42, 3, 17, 0) != rand01(42, 4, 17, 0));  // days differ
    CHECK(rand01(42, 3, 17, 0) != rand01(42, 3, 18, 0));  // cells differ
    CHECK(rand01(42, 3, 17, 0) != rand01(43, 3, 17, 0));  // seeds differ
    double sum = 0;
    for (uint64_t c = 0; c < 100000; ++c) sum += rand01(1, 0, c, 0);
    CHECK(std::fabs(sum / 100000.0 - 0.5) < 0.01);        // looks uniform
}

static void test_chunks_cover_every_cell_once() {
    std::cout << "grid division covers every cell exactly once\n";
    const std::vector<std::string> modes = {"rows", "blocks", "interleaved"};
    bool allOk = true;
    for (const auto& mode : modes)
        for (int N : {1, 2, 5, 7, 10, 33, 97, 100})
            for (int C : {1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 13, 16, 40, 64}) {
                auto chunks = makeChunks(mode, C, N);
                if (static_cast<int>(chunks.size()) != C) allOk = false;
                std::vector<int> seen(static_cast<size_t>(N) * N, 0);
                for (const Chunk& ch : chunks)
                    for (int i = ch.rowStart; i < ch.rowEnd; i += ch.rowStride)
                        for (int j = ch.colStart; j < ch.colEnd; ++j)
                            ++seen[static_cast<size_t>(i) * N + j];
                for (int s : seen) if (s != 1) allOk = false;
            }
    CHECK(allOk);

    // blocks are real 2D tiles: C=4 on a 10x10 grid -> four 5x5 blocks
    auto b = makeBlocks(4, 10);
    CHECK(b.size() == 4);
    bool square = true;
    for (const Chunk& c : b)
        if (c.rowEnd - c.rowStart != 5 || c.colEnd - c.colStart != 5) square = false;
    CHECK(square);

    // interleaved: chunk i takes rows i, i+C, i+2C ...
    auto il = makeInterleaved(3, 10);
    CHECK(il[1].rowStart == 1 && il[1].rowStride == 3);
}

static void test_vaccination_and_infection_setup() {
    std::cout << "initial setup\n";
    bool ok = true;
    for (int N : {10, 50, 97, 100})
        for (double v : {0.0, 0.05, 0.2, 0.5, 0.9, 1.0}) {
            Params P;
            P.N = N; P.v = v; P.I0 = 10; P.seed = 5;
            Grid g(N);
            setupInitialGrid(g, P);
            Totals t = countGrid(g);
            long long total = static_cast<long long>(N) * N;
            long long wantV = std::llround(v * static_cast<double>(total));
            long long wantI = std::min<long long>(10, total - wantV);
            if (t.V != wantV) ok = false;           // exactly v * N^2 vaccinated
            if (t.I != wantI) ok = false;           // exactly I0 infected
            if (t.sum() != total) ok = false;
            if (t.R != 0 || t.D != 0) ok = false;
            for (const Cell& c : g.cells)
                if (c.state == State::I && c.counter != 0) ok = false;
        }
    CHECK(ok);

    // same seed -> same grid, other seed -> other grid
    Params A; A.N = 60; A.v = 0.3; A.seed = 1;
    Params B = A; B.seed = 2;
    Grid g1(60), g2(60), g3(60);
    setupInitialGrid(g1, A); setupInitialGrid(g2, A); setupInitialGrid(g3, B);
    CHECK(checksumGrid(g1) == checksumGrid(g2));
    CHECK(checksumGrid(g1) != checksumGrid(g3));
}

static void test_rules() {
    std::cout << "model rules\n";
    // Infection spreads only to the 8 neighbours and does not wrap around.
    {
        Params P; P.N = 10; P.beta = 1.0;
        Grid cur(10), next(10);
        cur.at(0, 0).state = State::I;
        double Prob[9];
        computeProbTable(1.0, Prob);
        updateChunk(Chunk{0, 10, 1, 0, 10}, cur, next, 0, P, Prob);
        Totals t = countGrid(next);
        CHECK(t.I == 4);                                   // itself + (0,1) (1,0) (1,1)
        CHECK(next.at(0, 1).state == State::I);
        CHECK(next.at(1, 1).state == State::I);
        CHECK(next.at(9, 9).state == State::S);            // no wrap
        CHECK(next.at(0, 9).state == State::S);
        CHECK(next.at(9, 0).state == State::S);
        CHECK(next.at(0, 2).state == State::S);            // two cells away
        CHECK(next.at(0, 0).counter == 1);                 // counter went up
        CHECK(next.at(1, 1).counter == 0);                 // newly infected starts at 0
    }
    // With beta = 0 nobody gets infected.
    {
        Params P; P.N = 6; P.beta = 0.0;
        Grid cur(6), next(6);
        cur.at(2, 2).state = State::I;
        double Prob[9];
        computeProbTable(0.0, Prob);
        updateChunk(Chunk{0, 6, 1, 0, 6}, cur, next, 0, P, Prob);
        CHECK(countGrid(next).I == 1);
    }
    // After d days an infected person recovers (mu = 0) or dies (mu = 1).
    for (double mu : {0.0, 1.0}) {
        Params P; P.N = 3; P.d = 4; P.mu = mu; P.beta = 0.0;
        Grid cur(3), next(3);
        cur.at(1, 1).state = State::I;
        cur.at(1, 1).counter = 3;                          // c + 1 == d
        double Prob[9];
        computeProbTable(0.0, Prob);
        updateChunk(Chunk{0, 3, 1, 0, 3}, cur, next, 0, P, Prob);
        CHECK(next.at(1, 1).state == (mu == 0.0 ? State::R : State::D));
    }
    // R, D and V never change.
    {
        Params P; P.N = 3; P.beta = 1.0;
        Grid cur(3), next(3);
        cur.at(0, 0).state = State::R;
        cur.at(0, 1).state = State::D;
        cur.at(0, 2).state = State::V;
        cur.at(1, 1).state = State::I;
        double Prob[9];
        computeProbTable(1.0, Prob);
        updateChunk(Chunk{0, 3, 1, 0, 3}, cur, next, 0, P, Prob);
        CHECK(next.at(0, 0).state == State::R);
        CHECK(next.at(0, 1).state == State::D);
        CHECK(next.at(0, 2).state == State::V);
    }
}

static void test_all_executors_give_same_result() {
    std::cout << "seq == thread == pool for every T and division\n";
    Params base;
    base.N = 53; base.days = 60; base.seed = 9; base.v = 0.1; base.m = 0.9;

    std::vector<uint64_t> reference;
    runSimulation(base, [&](int, const Totals&, double, const Grid& g) {
        reference.push_back(checksumGrid(g));
    });
    CHECK(reference.size() > 10);

    bool allOk = true;
    for (const char* exec : {"thread", "pool"})
        for (const char* mode : {"rows", "blocks", "interleaved"})
            for (int T : {1, 2, 3, 4, 7, 8, 16})
                for (int C : {0, 5, 20}) {
                    Params P = base;
                    P.executor = exec; P.grid_mode = mode; P.T = T; P.C = C;
                    std::vector<uint64_t> got;
                    runSimulation(P, [&](int, const Totals&, double, const Grid& g) {
                        got.push_back(checksumGrid(g));
                    });
                    if (got != reference) {
                        allOk = false;
                        std::cout << "  differs: " << exec << " " << mode << " T=" << T
                                  << " C=" << C << "\n";
                    }
                }
    CHECK(allOk);
}

static void test_invariants() {
    std::cout << "invariants during a run\n";
    Params P;
    P.N = 80; P.days = 150; P.seed = 3; P.v = 0.2; P.beta = 0.15;
    long long total = 80LL * 80, prevR = 0, prevD = 0, vacc = -1;
    bool ok = true, lockdownSeen = false;
    runSimulation(P, [&](int, const Totals& t, double betaEff, const Grid&) {
        if (t.sum() != total) ok = false;
        if (vacc < 0) vacc = t.V;
        if (t.V != vacc) ok = false;       // V never changes
        if (t.R < prevR || t.D < prevD) ok = false;  // R and D never go down
        prevR = t.R; prevD = t.D;
        if (betaEff < P.beta - 1e-12) lockdownSeen = true;
    });
    CHECK(ok);
    CHECK(lockdownSeen);                    // beta 0.15 on 80x80 triggers a lockdown
}

static void test_masks_change_beta() {
    std::cout << "masks\n";
    Params P; P.N = 20; P.days = 2; P.m = 0.5; P.beta = 0.08;
    double first = -1;
    runSimulation(P, [&](int day, const Totals&, double betaEff, const Grid&) {
        if (day == 0) first = betaEff;
    });
    CHECK(std::fabs(first - 0.04) < 1e-12);
}

static void test_thread_pool() {
    std::cout << "thread pool\n";
    ThreadPool pool(4);
    std::vector<std::future<int>> fs;
    for (int i = 0; i < 1000; ++i) fs.push_back(pool.submit([i] { return i; }));
    long long sum = 0;
    for (auto& f : fs) sum += f.get();
    CHECK(sum == 999LL * 1000 / 2);
}

static long fileSize(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    return in ? static_cast<long>(in.tellg()) : -1;
}

static void test_ppm_and_snapshots() {
    std::cout << "ppm writer and snapshot writer\n";
    Grid g(8);
    g.at(0, 0).state = State::I;
    writePPM(g, "unit_tmp.ppm", 0);
    CHECK(fileSize("unit_tmp.ppm") == static_cast<long>(std::string("P6\n8 8\n255\n").size()) + 8 * 8 * 3);
    std::remove("unit_tmp.ppm");

    bool threw = false;
    try { writePPM(g, "no_such_dir_xyz/a.ppm", 0); } catch (const std::exception&) { threw = true; }
    CHECK(threw);

    // async: never more than Q pending, every file written
    Params P;
    P.snapshot_mode = "async"; P.K = 1; P.Q = 2; P.io_latency_ms = 15; P.snap_prefix = "unit_snap_";
    SnapshotWriter w(P);
    for (int day = 0; day < 8; ++day) w.onDay(day, g);
    w.finish();
    CHECK(w.submitted() == 8);
    CHECK(w.peakPending() <= 2);
    CHECK(w.failed().empty());
    bool allThere = true;
    for (int day = 0; day < 8; ++day) {
        std::string f = "unit_snap_" + std::to_string(day) + ".ppm";
        if (fileSize(f) <= 0) allThere = false;
        std::remove(f.c_str());
    }
    CHECK(allThere);

    // failed writes are reported (async and blocking)
    for (const char* mode : {"async", "block"}) {
        Params Q = P;
        Q.snapshot_mode = mode; Q.io_latency_ms = 0; Q.snap_prefix = "no_such_dir_xyz/s_";
        SnapshotWriter bad(Q);
        for (int day = 0; day < 3; ++day) bad.onDay(day, g);
        bad.finish();
        CHECK(bad.failed().size() == 3);
    }

    // the copy protects the picture: change the grid right after submitting
    Params R = P;
    R.K = 1; R.Q = 1; R.io_latency_ms = 50; R.snap_prefix = "unit_copy_";
    SnapshotWriter cw(R);
    Grid live(4);
    cw.onDay(0, live);                      // grid is all S (blue) when submitted
    for (Cell& c : live.cells) c.state = State::D;   // simulation moves on
    cw.finish();
    std::ifstream in("unit_copy_0.ppm", std::ios::binary);
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    std::remove("unit_copy_0.ppm");
    CHECK(content.size() > 3 && static_cast<unsigned char>(content[content.size() - 1]) == 255);  // last byte = blue of an S cell
}

static void test_params() {
    std::cout << "parameter checking\n";
    auto parse = [](std::vector<std::string> args, Params& p, std::string& err) {
        std::vector<char*> argv;
        static std::string prog = "pandemic";
        argv.push_back(&prog[0]);
        for (auto& a : args) argv.push_back(&a[0]);
        return parseArgs(static_cast<int>(argv.size()), argv.data(), p, err);
    };
    Params p; std::string err;
    CHECK(parse({"--N", "20", "--T", "4"}, p, err));
    CHECK(p.effectiveC() == 4);
    Params q; err.clear();
    CHECK(!parse({"--v", "1.5"}, q, err) && !err.empty());
    Params r; err.clear();
    CHECK(!parse({"--m", "0"}, r, err));
    Params s; err.clear();
    CHECK(!parse({"--executor", "magic"}, s, err));
    Params u; err.clear();
    CHECK(!parse({"--snapshot-mode", "async"}, u, err));   // needs --K
    Params w; err.clear();
    CHECK(!parse({"--N"}, w, err));
}

int main() {
    test_rng();
    test_chunks_cover_every_cell_once();
    test_vaccination_and_infection_setup();
    test_rules();
    test_all_executors_give_same_result();
    test_invariants();
    test_masks_change_beta();
    test_thread_pool();
    test_ppm_and_snapshots();
    test_params();
    std::cout << "\n" << (g_checks - g_failed) << "/" << g_checks << " checks passed\n";
    return g_failed == 0 ? 0 : 1;
}
