// Random numbers from a hash of (seed, day, cell, stream).
// The value depends only on these four inputs, never on the thread.
#pragma once
#include <cstdint>

static inline uint64_t splitmix64(uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

// stream 0 = infection decision, stream 1 = death decision.
// Result is in [0, 1).
inline double rand01(uint64_t seed, int day, uint64_t cellId, int stream) {
    uint64_t h = seed;
    h ^= splitmix64(static_cast<uint64_t>(day) + 0x100000001B3ULL);
    h ^= splitmix64(cellId + 0xCBF29CE484222325ULL);
    h ^= splitmix64(static_cast<uint64_t>(stream) + 0x9E3779B97F4A7C15ULL);
    h = splitmix64(h);
    return (h >> 11) * (1.0 / 9007199254740992.0);
}
