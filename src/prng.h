#pragma once

#include <cstdint>

// xorshift64*
class Prng {
public:
    explicit Prng(std::uint64_t seed) : state_(seed) {}

    std::uint64_t next() {
        state_ ^= state_ >> 12;
        state_ ^= state_ << 25;
        state_ ^= state_ >> 27;
        return state_ * 2685821657736338717ULL;
    }

    std::uint64_t sparse() { return next() & next() & next(); }

private:
    std::uint64_t state_;
};
