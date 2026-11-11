// Writes one line per day: day,S,I,R,V,D,beta_eff,checksum
#pragma once
#include <cstdint>
#include <fstream>
#include <string>

class CsvWriter {
    std::ofstream out_;

public:
    explicit CsvWriter(const std::string& path) : out_(path) {
        out_ << "day,S,I,R,V,D,beta_eff,checksum\n";
    }
    bool ok() const { return out_.good(); }

    void write(int day, long long S, long long I, long long R, long long V,
               long long D, double betaEff, uint64_t checksum) {
        out_ << day << ',' << S << ',' << I << ',' << R << ',' << V << ',' << D
             << ',' << betaEff << ',' << checksum << '\n';
    }
};
