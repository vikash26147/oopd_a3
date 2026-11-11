// Ways of cutting the grid into chunks. Every cell belongs to exactly one chunk.
//   rows        : C strips of consecutive rows
//   blocks      : C blocks arranged as (nearly) square tiles
//   interleaved : chunk i takes rows i, i+C, i+2C, ...
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

struct Chunk {
    int rowStart = 0, rowEnd = 0, rowStride = 1;  // rows rowStart, rowStart+stride, ... < rowEnd
    int colStart = 0, colEnd = 0;                 // columns colStart ... colEnd-1
};

// Splits [0, len) into k nearly equal parts (parts can be empty if k > len).
inline std::vector<std::pair<int, int>> splitRange(int len, int k) {
    std::vector<std::pair<int, int>> parts;
    int base = len / k, rem = len % k, pos = 0;
    for (int i = 0; i < k; ++i) {
        int size = base + (i < rem ? 1 : 0);
        parts.push_back({pos, pos + size});
        pos += size;
    }
    return parts;
}

inline std::vector<Chunk> makeRowStrips(int C, int N) {
    std::vector<Chunk> chunks;
    for (auto& r : splitRange(N, C)) chunks.push_back({r.first, r.second, 1, 0, N});
    return chunks;
}

// C = br * bc blocks where br is the largest divisor of C that is <= sqrt(C).
// So C=4 -> 2x2, C=6 -> 2x3, C=16 -> 4x4. A prime C (7, 13, ...) gives 1 x C.
inline std::vector<Chunk> makeBlocks(int C, int N) {
    int br = 1;
    for (int d = static_cast<int>(std::sqrt(static_cast<double>(C))); d >= 1; --d) {
        if (C % d == 0) { br = d; break; }
    }
    int bc = C / br;
    std::vector<Chunk> chunks;
    for (auto& r : splitRange(N, br))
        for (auto& c : splitRange(N, bc))
            chunks.push_back({r.first, r.second, 1, c.first, c.second});
    return chunks;
}

inline std::vector<Chunk> makeInterleaved(int C, int N) {
    std::vector<Chunk> chunks;
    for (int i = 0; i < C; ++i) chunks.push_back({i, N, C, 0, N});
    return chunks;
}

inline std::vector<Chunk> makeChunks(const std::string& mode, int C, int N) {
    if (mode == "blocks") return makeBlocks(C, N);
    if (mode == "interleaved") return makeInterleaved(C, N);
    return makeRowStrips(C, N);
}
