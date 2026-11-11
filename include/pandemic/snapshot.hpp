// Saves a PPM picture every K days.
//   block : the main loop writes the file itself (simulation waits).
//   async : the grid is COPIED, the write runs in a background task, and the
//           simulation continues at once. At most Q writes may be pending.
//
// Why the copy? The simulation keeps changing the grid (it swaps and overwrites
// it every day). A background task that read the live grid would see a half
// updated picture, and that would be a data race. The copy is private to the task.
#pragma once
#include "grid.hpp"
#include "params.hpp"
#include "ppm_writer.hpp"
#include <algorithm>
#include <deque>
#include <exception>
#include <future>
#include <string>
#include <utility>
#include <vector>

class SnapshotWriter {
public:
    explicit SnapshotWriter(const Params& P)
        : mode_(P.snapshot_mode), K_(P.K), Q_(P.Q), latencyMs_(P.io_latency_ms),
          prefix_(P.snap_prefix) {}

    // Call after every day (and for day 0) with the current grid.
    void onDay(int day, const Grid& g) {
        if (mode_ == "none" || K_ <= 0 || day % K_ != 0) return;
        const std::string file = prefix_ + std::to_string(day) + ".ppm";
        ++submitted_;

        if (mode_ == "block") {
            try {
                writePPM(g, file, latencyMs_);
            } catch (const std::exception& e) {
                failed_.push_back(file + " (" + e.what() + ")");
            }
            return;
        }

        // async: if Q writes are pending, wait for the oldest one first.
        while (static_cast<int>(pending_.size()) >= Q_) waitOldest();
        Grid copy = g;
        const int latency = latencyMs_;
        pending_.push_back(
            {file, std::async(std::launch::async,
                              [grid = std::move(copy), file, latency]() {
                                  writePPM(grid, file, latency);
                              })});
        peakPending_ = std::max(peakPending_, static_cast<int>(pending_.size()));
    }

    // Wait for every pending write. Failed writes are collected, not thrown.
    void finish() {
        while (!pending_.empty()) waitOldest();
    }

    int submitted() const { return submitted_; }
    int peakPending() const { return peakPending_; }
    const std::vector<std::string>& failed() const { return failed_; }

private:
    struct Pending {
        std::string file;
        std::future<void> fut;
    };

    void waitOldest() {
        Pending p = std::move(pending_.front());
        pending_.pop_front();
        try {
            p.fut.get();
        } catch (const std::exception& e) {
            failed_.push_back(p.file + " (" + e.what() + ")");
        }
    }

    std::string mode_;
    int K_, Q_, latencyMs_;
    std::string prefix_;
    std::deque<Pending> pending_;
    std::vector<std::string> failed_;
    int submitted_ = 0;
    int peakPending_ = 0;
};
