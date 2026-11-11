// sweep: runs many independent simulations (every combination of beta, v and seed).
//
//  * Each run is an asynchronous task (std::async) that returns a Summary.
//  * Results are handled in the order they FINISH, not the order they were started.
//  * With --time-limit, runs that have not started are cancelled (never started),
//    runs that are already running are waited for, and missing runs are listed.
//  * No mutex and no atomic is used: only the main thread touches the results.
#include "pandemic/params.hpp"
#include "pandemic/simulation.hpp"
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <future>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

struct RunSpec {
    int id;
    double beta;
    double v;
    uint64_t seed;
};

struct Summary {
    RunSpec spec;
    double peakFrac = 0;
    int peakDay = 0;
    long long totalInfected = 0;  // everyone who left S (excluding vaccinated)
    long long totalDeaths = 0;
    int days = 0;
    double seconds = 0;
};

static Summary runOne(const RunSpec& spec, int N, int maxDays, int threads) {
    Params P;
    P.N = N;
    P.days = maxDays;
    P.seed = spec.seed;
    P.beta = spec.beta;
    P.v = spec.v;
    P.T = threads;
    P.C = threads;
    P.executor = threads > 1 ? "pool" : "seq";

    Summary s;
    s.spec = spec;
    const double pop = static_cast<double>(N) * N;
    Totals last;
    RunTiming rt = runSimulation(P, [&](int day, const Totals& t, double, const Grid&) {
        double frac = static_cast<double>(t.I) / pop;
        if (frac > s.peakFrac) {
            s.peakFrac = frac;
            s.peakDay = day;
        }
        last = t;
    });
    s.days = rt.daysRun;
    s.totalDeaths = last.D;
    s.totalInfected = last.sum() - last.S - last.V;
    s.seconds = rt.totalSeconds;
    return s;
}

static std::vector<double> parseDoubles(const std::string& text) {
    std::vector<double> out;
    std::stringstream ss(text);
    std::string tok;
    while (std::getline(ss, tok, ',')) out.push_back(std::stod(tok));
    return out;
}

static void usage() {
    std::cout << "Usage: sweep [options]\n"
                 "  --N <int>           grid size of every run        (default 100)\n"
                 "  --days <int>        max days of every run         (default 200)\n"
                 "  --betas <list>      e.g. 0.04,0.08,0.12           (default 0.04,0.08,0.12,0.16,0.20)\n"
                 "  --vs <list>         e.g. 0,0.2,0.4                (default 0,0.2,0.4,0.6)\n"
                 "  --seeds <int>       seeds per combination         (default 5)\n"
                 "  --first-seed <int>  first seed                    (default 42)\n"
                 "  --max-runs <int>    use only the first n runs     (default all)\n"
                 "  --parallel <R>      runs at the same time         (default = cores)\n"
                 "  --threads <T>       threads inside each run       (default 1)\n"
                 "  --time-limit <sec>  stop starting new runs after this (default 0 = none)\n"
                 "  --out <file>        results CSV                   (default sweep_results.csv)\n";
}

int main(int argc, char** argv) {
    int N = 100, maxDays = 200, seedsPerCombo = 5, maxRuns = 0, threads = 1;
    int parallel = static_cast<int>(std::thread::hardware_concurrency());
    if (parallel < 1) parallel = 1;
    uint64_t firstSeed = 42;
    double timeLimit = 0;
    std::string outPath = "sweep_results.csv";
    std::vector<double> betas = {0.04, 0.08, 0.12, 0.16, 0.20};
    std::vector<double> vs = {0.0, 0.2, 0.4, 0.6};

    try {
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            auto next = [&]() -> std::string {
                if (i + 1 >= argc) throw std::runtime_error("missing value for " + a);
                return argv[++i];
            };
            if (a == "--help" || a == "-h") { usage(); return 0; }
            else if (a == "--N") N = std::stoi(next());
            else if (a == "--days") maxDays = std::stoi(next());
            else if (a == "--betas") betas = parseDoubles(next());
            else if (a == "--vs") vs = parseDoubles(next());
            else if (a == "--seeds") seedsPerCombo = std::stoi(next());
            else if (a == "--first-seed") firstSeed = std::stoull(next());
            else if (a == "--max-runs") maxRuns = std::stoi(next());
            else if (a == "--parallel") parallel = std::stoi(next());
            else if (a == "--threads") threads = std::stoi(next());
            else if (a == "--time-limit") timeLimit = std::stod(next());
            else if (a == "--out") outPath = next();
            else throw std::runtime_error("unknown option " + a);
        }
        if (N < 1 || maxDays < 0 || seedsPerCombo < 1 || parallel < 1 || threads < 1 ||
            betas.empty() || vs.empty())
            throw std::runtime_error("bad value (N, days, seeds, parallel, threads must be >= 1)");
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n\n";
        usage();
        return 1;
    }

    std::deque<RunSpec> queue;
    int id = 0;
    for (double b : betas)
        for (double v : vs)
            for (int s = 0; s < seedsPerCombo; ++s)
                queue.push_back({id++, b, v, firstSeed + static_cast<uint64_t>(s)});
    if (maxRuns > 0 && maxRuns < static_cast<int>(queue.size())) queue.resize(maxRuns);

    const int total = static_cast<int>(queue.size());
    std::ofstream out(outPath);
    if (!out) {
        std::cerr << "Error: cannot write " << outPath << "\n";
        return 1;
    }
    out << "run_id,beta,v,seed,peak_frac,peak_day,total_infected,total_deaths,days,seconds\n";

    std::cout << "sweep: " << total << " runs, N=" << N << ", days<=" << maxDays
              << ", " << parallel << " run(s) at a time, " << threads
              << " thread(s) per run";
    if (timeLimit > 0) std::cout << ", time limit " << timeLimit << "s";
    std::cout << "\n";

    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    auto elapsed = [&] { return std::chrono::duration<double>(clock::now() - start).count(); };

    struct InFlight {
        RunSpec spec;
        std::future<Summary> fut;
    };
    std::vector<InFlight> running;
    std::vector<RunSpec> missing;  // never started (time limit) or failed
    int done = 0, failed = 0;
    bool limitHit = false;

    while (!queue.empty() || !running.empty()) {
        // 1. Time limit: cancel every run that has not started yet.
        if (!limitHit && timeLimit > 0 && elapsed() >= timeLimit) {
            limitHit = true;
            std::cout << "Time limit reached: cancelling " << queue.size()
                      << " run(s) that have not started, waiting for " << running.size()
                      << " running.\n";
            for (const RunSpec& r : queue) missing.push_back(r);
            queue.clear();
        }

        // 2. Start new runs while there is room.
        while (!queue.empty() && static_cast<int>(running.size()) < parallel) {
            RunSpec spec = queue.front();
            queue.pop_front();
            running.push_back({spec, std::async(std::launch::async, [spec, N, maxDays, threads] {
                                   return runOne(spec, N, maxDays, threads);
                               })});
        }

        // 3. Take every finished run, in the order we notice they finished.
        bool anyFinished = false;
        for (size_t i = 0; i < running.size();) {
            if (running[i].fut.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
                ++i;
                continue;
            }
            anyFinished = true;
            RunSpec spec = running[i].spec;
            try {
                Summary s = running[i].fut.get();
                out << s.spec.id << ',' << s.spec.beta << ',' << s.spec.v << ',' << s.spec.seed
                    << ',' << s.peakFrac << ',' << s.peakDay << ',' << s.totalInfected << ','
                    << s.totalDeaths << ',' << s.days << ',' << s.seconds << '\n';
                out.flush();
                ++done;
                std::cout << done << "/" << total << " runs done (run " << spec.id
                          << ": beta=" << spec.beta << " v=" << spec.v << " seed=" << spec.seed
                          << ")\n";
            } catch (const std::exception& e) {
                ++failed;
                missing.push_back(spec);
                std::cerr << "run " << spec.id << " FAILED: " << e.what() << "\n";
            }
            running.erase(running.begin() + static_cast<std::ptrdiff_t>(i));
        }
        if (!anyFinished && !running.empty())
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    const double secs = elapsed();
    std::cout << "--- summary ---\n"
              << "completed=" << done << " of " << total << "\n"
              << "failed=" << failed << "\n"
              << "total_time_sec=" << secs << "\n"
              << "runs_per_sec=" << (secs > 0 ? done / secs : 0.0) << "\n"
              << "results=" << outPath << "\n";
    if (!missing.empty()) {
        std::cout << "Missing runs: " << missing.size() << "\n";
        for (const RunSpec& r : missing)
            std::cout << "  run " << r.id << ": beta=" << r.beta << " v=" << r.v
                      << " seed=" << r.seed << "\n";
        return 2;
    }
    return 0;
}
