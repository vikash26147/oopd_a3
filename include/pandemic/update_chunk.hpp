// The model rules for one chunk of cells. Used by every executor.
// Reads only from "cur", writes only the cells of this chunk in "next".
#pragma once
#include "grid.hpp"
#include "grid_division.hpp"
#include "params.hpp"
#include "rng.hpp"
#include <cmath>
#include <cstdint>

// Prob[k] = 1 - (1 - betaEff)^k : chance to be infected with k infected neighbours.
inline void computeProbTable(double betaEff, double Prob[9]) {
    for (int k = 0; k <= 8; ++k) Prob[k] = 1.0 - std::pow(1.0 - betaEff, k);
}

// 8 neighbours. Cells outside the grid do not exist (no wrap around).
inline int countInfectedNeighbours(const Grid& g, int i, int j) {
    int k = 0;
    for (int di = -1; di <= 1; ++di) {
        for (int dj = -1; dj <= 1; ++dj) {
            if (di == 0 && dj == 0) continue;
            int ni = i + di, nj = j + dj;
            if (ni < 0 || nj < 0 || ni >= g.N || nj >= g.N) continue;
            if (g.at(ni, nj).state == State::I) ++k;
        }
    }
    return k;
}

inline Totals updateChunk(const Chunk& ch, const Grid& cur, Grid& next, int day,
                          const Params& P, const double Prob[9]) {
    Totals t;
    const uint64_t N = static_cast<uint64_t>(P.N);
    for (int i = ch.rowStart; i < ch.rowEnd; i += ch.rowStride) {
        for (int j = ch.colStart; j < ch.colEnd; ++j) {
            const uint64_t id = static_cast<uint64_t>(i) * N + static_cast<uint64_t>(j);
            const Cell& c = cur.at(i, j);
            Cell& n = next.at(i, j);
            n = c;  // R, D, V never change

            if (c.state == State::S) {
                int k = countInfectedNeighbours(cur, i, j);
                if (k > 0 && rand01(P.seed, day, id, 0) < Prob[k]) {
                    n.state = State::I;
                    n.counter = 0;
                }
            } else if (c.state == State::I) {
                if (c.counter + 1 == P.d) {
                    n.state = (rand01(P.seed, day, id, 1) < P.mu) ? State::D : State::R;
                    n.counter = 0;
                } else {
                    n.counter = c.counter + 1;
                }
            }
            t.count(n.state);
        }
    }
    return t;
}
