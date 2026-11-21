#pragma once

#include <cstdint>
#include <string>

#include "position.h"

std::uint64_t perft(Position& pos, int depth);
void perft_divide(Position& pos, int depth);
bool perft_suite(const std::string& path);
