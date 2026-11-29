#include "timeman.h"

#include <algorithm>
#include <limits>

void TimeManager::start(const SearchLimits& limits, Color us, int move_overhead) {
    start_ = std::chrono::steady_clock::now();
    soft_ = hard_ = std::numeric_limits<std::int64_t>::max();

    if (limits.infinite)
        return;

    if (limits.movetime > 0) {
        soft_ = hard_ = std::max<std::int64_t>(1, limits.movetime - move_overhead);
        return;
    }

    if (!limits.use_clock)
        return;

    const std::int64_t available = std::max<std::int64_t>(1, limits.time[us] - move_overhead);
    const int moves_left = limits.movestogo > 0 ? std::min(limits.movestogo, 25) : 25;

    hard_ = std::max<std::int64_t>(1, available / 4);
    soft_ = std::min(available / moves_left + limits.inc[us] * 3 / 4, hard_);
}

std::int64_t TimeManager::elapsed() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start_).count();
}
