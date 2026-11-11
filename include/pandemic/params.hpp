// All parameters, command line parsing and checking.
#pragma once
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>

struct Params {
    // model
    int N = 1000;
    int days = 200;
    uint64_t seed = 42;
    double beta = 0.08;
    int d = 7;
    double mu = 0.01;
    int I0 = 10;
    double v = 0.0;
    double m = 1.0;
    double lambda = 0.3;
    double theta_on = 0.02;
    double theta_off = 0.005;
    // parallel
    std::string executor = "seq";    // seq | thread | pool
    std::string grid_mode = "rows";  // rows | blocks | interleaved
    int T = 1;                       // threads (pool size)
    int C = 0;                       // chunks per day, 0 means "same as T"
    // snapshots
    std::string snapshot_mode = "none";  // none | block | async
    int K = 0;                           // snapshot every K days
    int Q = 4;                           // max pending async writes
    int io_latency_ms = 0;
    std::string snap_prefix = "snap_";   // file name = prefix + day + ".ppm"
    // output
    std::string out_csv = "out.csv";

    int effectiveC() const { return C > 0 ? C : T; }
};

inline void printUsage(std::ostream& os) {
    os << "Usage: pandemic [options]\n"
          "Model:\n"
          "  --N <int>            grid size, N x N            (default 1000)\n"
          "  --days <int>         maximum number of days      (default 200)\n"
          "  --seed <int>         random seed                 (default 42)\n"
          "  --beta <real>        transmission probability    (default 0.08)\n"
          "  --d <int>            days infectious             (default 7)\n"
          "  --mu <real>          mortality                   (default 0.01)\n"
          "  --I0 <int>           initially infected          (default 10)\n"
          "  --v <real>           vaccinated fraction         (default 0)\n"
          "  --m <real>           mask factor, 0 < m <= 1     (default 1)\n"
          "  --lambda <real>      lockdown factor             (default 0.3)\n"
          "  --theta-on <real>    lockdown starts above this  (default 0.02)\n"
          "  --theta-off <real>   lockdown ends below this    (default 0.005)\n"
          "Parallel:\n"
          "  --executor <name>    seq | thread | pool         (default seq)\n"
          "  --grid-mode <name>   rows | blocks | interleaved (default rows)\n"
          "  --T <int>            threads / pool size         (default 1)\n"
          "  --C <int>            chunks per day, 0 = same as T (default 0)\n"
          "Snapshots:\n"
          "  --snapshot-mode <m>  none | block | async        (default none)\n"
          "  --K <int>            snapshot every K days\n"
          "  --Q <int>            max pending async writes    (default 4)\n"
          "  --io-latency <ms>    extra delay per write       (default 0)\n"
          "  --snap-prefix <str>  file name prefix            (default snap_)\n"
          "Output:\n"
          "  --out <file>         CSV file                    (default out.csv)\n"
          "  --help               show this text\n";
}

// Returns an empty string when all values are fine, otherwise a message.
inline std::string validateParams(const Params& p) {
    auto isOneOf = [](const std::string& s, std::initializer_list<const char*> opts) {
        for (const char* o : opts) if (s == o) return true;
        return false;
    };
    if (p.N < 1) return "--N must be at least 1";
    if (p.days < 0) return "--days must not be negative";
    if (p.beta < 0.0 || p.beta > 1.0) return "--beta must be in [0, 1]";
    if (p.d < 1) return "--d must be at least 1";
    if (p.mu < 0.0 || p.mu > 1.0) return "--mu must be in [0, 1]";
    if (p.I0 < 0) return "--I0 must not be negative";
    if (p.v < 0.0 || p.v > 1.0) return "--v must be in [0, 1]";
    if (!(p.m > 0.0 && p.m <= 1.0)) return "--m must be in (0, 1]";
    if (p.lambda < 0.0 || p.lambda > 1.0) return "--lambda must be in [0, 1]";
    if (p.T < 1) return "--T must be at least 1";
    if (p.C < 0) return "--C must not be negative";
    if (p.Q < 1) return "--Q must be at least 1";
    if (p.K < 0) return "--K must not be negative";
    if (p.io_latency_ms < 0) return "--io-latency must not be negative";
    if (!isOneOf(p.executor, {"seq", "thread", "pool"}))
        return "--executor must be seq, thread or pool";
    if (!isOneOf(p.grid_mode, {"rows", "blocks", "interleaved"}))
        return "--grid-mode must be rows, blocks or interleaved";
    if (!isOneOf(p.snapshot_mode, {"none", "block", "async"}))
        return "--snapshot-mode must be none, block or async";
    if (p.snapshot_mode != "none" && p.K < 1)
        return "snapshots need --K (write every K days)";
    return "";
}

// Returns true when the program should run.
// Returns false on --help (err stays empty) or on a bad option (err is set).
inline bool parseArgs(int argc, char** argv, Params& p, std::string& err) {
    try {
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            auto next = [&]() -> std::string {
                if (i + 1 >= argc) throw std::runtime_error("missing value for " + a);
                return argv[++i];
            };
            if      (a == "--help" || a == "-h") return false;
            else if (a == "--N")             p.N = std::stoi(next());
            else if (a == "--days")          p.days = std::stoi(next());
            else if (a == "--seed")          p.seed = std::stoull(next());
            else if (a == "--beta")          p.beta = std::stod(next());
            else if (a == "--d")             p.d = std::stoi(next());
            else if (a == "--mu")            p.mu = std::stod(next());
            else if (a == "--I0")            p.I0 = std::stoi(next());
            else if (a == "--v")             p.v = std::stod(next());
            else if (a == "--m")             p.m = std::stod(next());
            else if (a == "--lambda")        p.lambda = std::stod(next());
            else if (a == "--theta-on")      p.theta_on = std::stod(next());
            else if (a == "--theta-off")     p.theta_off = std::stod(next());
            else if (a == "--T")             p.T = std::stoi(next());
            else if (a == "--C")             p.C = std::stoi(next());
            else if (a == "--K")             p.K = std::stoi(next());
            else if (a == "--Q")             p.Q = std::stoi(next());
            else if (a == "--io-latency")    p.io_latency_ms = std::stoi(next());
            else if (a == "--out")           p.out_csv = next();
            else if (a == "--grid-mode")     p.grid_mode = next();
            else if (a == "--executor")      p.executor = next();
            else if (a == "--snapshot-mode") p.snapshot_mode = next();
            else if (a == "--snap-prefix")   p.snap_prefix = next();
            else throw std::runtime_error("unknown option " + a);
        }
        std::string bad = validateParams(p);
        if (!bad.empty()) throw std::runtime_error(bad);
    } catch (const std::exception& e) {
        err = e.what();
        return false;
    }
    return true;
}
