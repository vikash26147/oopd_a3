// Initial conditions: vaccinate a fraction v, then infect I0 susceptible people.
// Done once, sequentially, from the seed only (so it is the same for any T).
#pragma once
#include "grid.hpp"
#include "params.hpp"
#include "rng.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <vector>

// Number of vaccinated people: v * N * N, rounded to the nearest whole person.
inline long long vaccinatedCount(const Params& P) {
    const long long total = static_cast<long long>(P.N) * P.N;
    long long vacc = std::llround(P.v * static_cast<double>(total));
    return std::min(std::max(vacc, 0LL), total);
}

inline void setupInitialGrid(Grid& g, const Params& P) {
    const long long total = static_cast<long long>(P.N) * P.N;
    const long long vacc = vaccinatedCount(P);

    // Vaccination: pick exactly "vacc" DIFFERENT cells (partial Fisher-Yates).
    if (vacc > 0) {
        std::vector<uint32_t> idx(static_cast<size_t>(total));
        std::iota(idx.begin(), idx.end(), 0u);
        for (long long n = 0; n < vacc; ++n) {
            uint64_t r = splitmix64(P.seed ^ 0xABCDULL ^ static_cast<uint64_t>(n));
            long long j = n + static_cast<long long>(r % static_cast<uint64_t>(total - n));
            std::swap(idx[static_cast<size_t>(n)], idx[static_cast<size_t>(j)]);
            g.cells[idx[static_cast<size_t>(n)]].state = State::V;
        }
    }

    // Infection: I0 susceptible cells (never more than there are susceptible people).
    const long long toInfect = std::min<long long>(P.I0, total - vacc);
    long long infected = 0;
    uint64_t counter = 0;
    while (infected < toInfect) {
        uint64_t id = splitmix64(P.seed ^ 0x1234ULL ^ (counter++)) % static_cast<uint64_t>(total);
        Cell& c = g.cells[static_cast<size_t>(id)];
        if (c.state == State::S) {
            c.state = State::I;
            c.counter = 0;
            ++infected;
        }
    }
}
