// Saves the grid as a PPM picture (one colour per state).
#pragma once
#include "grid.hpp"
#include <chrono>
#include <fstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

// S = blue, I = red, R = green, V = yellow, D = black.
// Throws std::runtime_error if the file cannot be written.
inline void writePPM(const Grid& g, const std::string& path, int latencyMs) {
    if (latencyMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(latencyMs));

    std::vector<char> pixels;
    pixels.reserve(g.cells.size() * 3);
    for (const Cell& c : g.cells) {
        unsigned char r = 0, gr = 0, b = 0;
        switch (c.state) {
            case State::S: b = 255; break;
            case State::I: r = 255; break;
            case State::R: gr = 255; break;
            case State::V: r = 255; gr = 255; break;
            case State::D: break;
        }
        pixels.push_back(static_cast<char>(r));
        pixels.push_back(static_cast<char>(gr));
        pixels.push_back(static_cast<char>(b));
    }

    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("cannot open " + path);
    out << "P6\n" << g.N << " " << g.N << "\n255\n";
    out.write(pixels.data(), static_cast<std::streamsize>(pixels.size()));
    out.flush();
    if (!out) throw std::runtime_error("write failed for " + path);
}
