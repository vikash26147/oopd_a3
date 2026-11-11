// The simulation loop. Shared by the main program and the parameter sweep.
//
// Race-free design (for the report):
//  * Every day threads READ only "cur" and each thread WRITES only the cells of
//    its own chunk in "next". Chunks never overlap, so no two threads touch the
//    same memory for writing, and nobody writes what another thread reads.
//  * "cur" and "next" are swapped by the main thread after all threads finished
//    (join / future.get()), so the swap never overlaps with the work.
//  * Each thread returns its own Totals; the main thread adds them up.
#pragma once
#include "grid.hpp"
#include "grid_division.hpp"
#include "params.hpp"
#include "setup.hpp"
#include "thread_pool.hpp"
#include "update_chunk.hpp"
#include <chrono>
#include <future>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

struct RunTiming {
    double simSeconds = 0;    // only the day computations (no CSV, no snapshots)
    double totalSeconds = 0;  // the whole loop including CSV, snapshots, final waits
    int daysRun = 0;
};

// One day with a new thread for every chunk (thread-per-day).
inline Totals stepWithThreads(const std::vector<Chunk>& chunks, const Grid& cur,
                              Grid& next, int day, const Params& P, const double* Prob) {
    std::vector<Totals> results(chunks.size());
    std::vector<std::thread> threads;
    threads.reserve(chunks.size());
    for (size_t c = 0; c < chunks.size(); ++c) {
        threads.emplace_back([&, c]() {
            results[c] = updateChunk(chunks[c], cur, next, day, P, Prob);
        });
    }
    for (auto& th : threads) th.join();
    Totals t;
    for (const Totals& r : results) t.add(r);
    return t;
}

// One day with tasks sent to a pool that already exists.
inline Totals stepWithPool(ThreadPool& pool, const std::vector<Chunk>& chunks,
                           const Grid& cur, Grid& next, int day, const Params& P,
                           const double* Prob) {
    std::vector<std::future<Totals>> futures;
    futures.reserve(chunks.size());
    for (size_t c = 0; c < chunks.size(); ++c) {
        futures.push_back(pool.submit([&, c]() {
            return updateChunk(chunks[c], cur, next, day, P, Prob);
        }));
    }
    Totals t;
    for (auto& f : futures) t.add(f.get());
    return t;
}

// Runs the whole simulation.
//   onDay(day, totals, betaEff, grid)  is called for day 0 and after every day.
//   onFinish()                         is called once after the last day (still
//                                      counted in totalSeconds).
template <class OnDay, class OnFinish>
RunTiming runSimulation(const Params& P, OnDay&& onDay, OnFinish&& onFinish) {
    using clock = std::chrono::steady_clock;
    auto seconds = [](clock::time_point a, clock::time_point b) {
        return std::chrono::duration<double>(b - a).count();
    };

    Grid cur(P.N), next(P.N);
    setupInitialGrid(cur, P);
    Totals t = countGrid(cur);

    std::vector<Chunk> chunks;
    if (P.executor == "seq") chunks.push_back({0, P.N, 1, 0, P.N});
    else chunks = makeChunks(P.grid_mode, P.effectiveC(), P.N);

    std::unique_ptr<ThreadPool> pool;
    if (P.executor == "pool") pool.reset(new ThreadPool(P.T));

    RunTiming rt;
    double betaEff = P.beta * P.m;  // masks: whole run
    bool lockdown = false;

    const auto loopStart = clock::now();
    onDay(0, t, betaEff, cur);

    int day = 0;
    for (; day < P.days && t.I > 0; ++day) {
        double Prob[9];
        computeProbTable(betaEff, Prob);

        const auto s0 = clock::now();
        if (P.executor == "seq")         t = updateChunk(chunks[0], cur, next, day, P, Prob);
        else if (P.executor == "thread") t = stepWithThreads(chunks, cur, next, day, P, Prob);
        else                             t = stepWithPool(*pool, chunks, cur, next, day, P, Prob);
        std::swap(cur, next);
        rt.simSeconds += seconds(s0, clock::now());

        // Lockdown: decided from today's totals, used from tomorrow.
        const double infectedFrac = static_cast<double>(t.I) / (static_cast<double>(P.N) * P.N);
        if (!lockdown && infectedFrac > P.theta_on) lockdown = true;
        else if (lockdown && infectedFrac < P.theta_off) lockdown = false;
        betaEff = P.beta * P.m * (lockdown ? P.lambda : 1.0);

        onDay(day + 1, t, betaEff, cur);
    }
    rt.daysRun = day;

    onFinish();
    rt.totalSeconds = seconds(loopStart, clock::now());
    return rt;
}

template <class OnDay>
RunTiming runSimulation(const Params& P, OnDay&& onDay) {
    return runSimulation(P, std::forward<OnDay>(onDay), [] {});
}
