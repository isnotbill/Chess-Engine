#pragma once

#include <chrono>
#include <cstdint>

#include "types.h"

struct SearchLimits {
    std::int64_t time[2] = {0, 0};
    std::int64_t inc[2] = {0, 0};
    std::int64_t movetime = 0;
    std::uint64_t nodes = 0;
    int movestogo = 0;
    int depth = 0;
    bool infinite = false;
    bool use_clock = false;
};

class TimeManager {
public:
    void start(const SearchLimits& limits, Color us, int move_overhead);

    std::int64_t elapsed() const;
    bool soft_limit_reached() const { return elapsed() >= soft_; }
    bool hard_limit_reached() const { return elapsed() >= hard_; }

private:
    std::chrono::steady_clock::time_point start_;
    std::int64_t soft_ = 0;
    std::int64_t hard_ = 0;
};
