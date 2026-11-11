// FNV-style hash of the whole grid (state + counter of every cell).
#pragma once
#include "grid.hpp"
#include <cstdint>

inline uint64_t checksumGrid(const Grid& g) {
    uint64_t h = 0xCBF29CE484222325ULL;
    for (const Cell& c : g.cells) {
        h ^= static_cast<uint64_t>(c.state);
        h *= 0x100000001B3ULL;
        h ^= static_cast<uint64_t>(c.counter);
        h *= 0x100000001B3ULL;
    }
    return h;
}
