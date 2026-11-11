// pandemic: grid simulation of an infectious disease (sequential, threads, pool).
#include "pandemic/checksum.hpp"
#include "pandemic/csv_writer.hpp"
#include "pandemic/params.hpp"
#include "pandemic/simulation.hpp"
#include "pandemic/snapshot.hpp"
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    Params P;
    std::string err;
    if (!parseArgs(argc, argv, P, err)) {
        if (!err.empty()) {
            std::cerr << "Error: " << err << "\n\n";
            printUsage(std::cerr);
            return 1;
        }
        printUsage(std::cout);
        return 0;
    }

    CsvWriter csv(P.out_csv);
    if (!csv.ok()) {
        std::cerr << "Error: cannot write " << P.out_csv << "\n";
        return 1;
    }
    SnapshotWriter snaps(P);

    std::cout << "pandemic: N=" << P.N << " days=" << P.days << " seed=" << P.seed
              << " beta=" << P.beta << " v=" << P.v << " m=" << P.m << "\n"
              << "  executor=" << P.executor << " T=" << P.T << " C=" << P.effectiveC()
              << " grid-mode=" << P.grid_mode << "\n"
              << "  snapshots=" << P.snapshot_mode << " K=" << P.K << " Q=" << P.Q
              << " io-latency=" << P.io_latency_ms << "ms\n";

    Totals last;
    RunTiming rt;
    try {
        rt = runSimulation(
            P,
            [&](int day, const Totals& t, double betaEff, const Grid& g) {
                csv.write(day, t.S, t.I, t.R, t.V, t.D, betaEff, checksumGrid(g));
                snaps.onDay(day, g);
                last = t;
            },
            [&] { snaps.finish(); });
    } catch (const std::exception& e) {
        std::cerr << "Error during simulation: " << e.what() << "\n";
        return 1;
    }

    std::cout << "--- summary ---\n"
              << "days_run=" << rt.daysRun << "\n"
              << "final_S=" << last.S << " final_I=" << last.I << " final_R=" << last.R
              << " final_V=" << last.V << " final_D=" << last.D << "\n"
              << "sim_time_sec=" << rt.simSeconds << "\n"
              << "total_time_sec=" << rt.totalSeconds << "\n"
              << "snapshots_submitted=" << snaps.submitted() << "\n"
              << "snapshots_failed=" << snaps.failed().size() << "\n"
              << "peak_pending=" << snaps.peakPending() << "\n"
              << "csv=" << P.out_csv << "\n";

    if (!snaps.failed().empty()) {
        std::cerr << "These snapshots FAILED:\n";
        for (const auto& f : snaps.failed()) std::cerr << "  " << f << "\n";
        return 2;
    }
    return 0;
}
