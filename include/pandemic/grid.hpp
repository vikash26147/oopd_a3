// Grid, cell states and per-chunk totals.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

enum class State : uint8_t { S = 0, I = 1, R = 2, V = 3, D = 4 };

struct Cell {
    State state = State::S;
    int counter = 0;  // days infected (only used when state == I)
};

struct Grid {
    int N;
    std::vector<Cell> cells;
    explicit Grid(int n) : N(n), cells(static_cast<size_t>(n) * n) {}
    Cell& at(int i, int j) { return cells[static_cast<size_t>(i) * N + j]; }
    const Cell& at(int i, int j) const { return cells[static_cast<size_t>(i) * N + j]; }
};

// Counts of each state. Every thread fills its own Totals; main adds them up.
struct Totals {
    long long S = 0, I = 0, R = 0, V = 0, D = 0;

    void count(State s) {
        switch (s) {
            case State::S: ++S; break;
            case State::I: ++I; break;
            case State::R: ++R; break;
            case State::V: ++V; break;
            case State::D: ++D; break;
        }
    }
    void add(const Totals& o) { S += o.S; I += o.I; R += o.R; V += o.V; D += o.D; }
    long long sum() const { return S + I + R + V + D; }
};

inline Totals countGrid(const Grid& g) {
    Totals t;
    for (const Cell& c : g.cells) t.count(c.state);
    return t;
}
