#include "perft.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <format>
#include <fstream>
#include <sstream>

#include "movegen.h"
#include "uci.h"

namespace {

using Clock = std::chrono::steady_clock;

std::int64_t elapsed_ms(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
}

}  // namespace

std::uint64_t perft(Position& pos, int depth) {
    MoveList list;
    generate<GEN_ALL>(pos, list);

    if (depth <= 1)
        return depth == 1 ? list.size : 1;

    std::uint64_t nodes = 0;
    for (Move m : list) {
        pos.make_move(m);
        nodes += perft(pos, depth - 1);
        pos.unmake_move(m);
    }
    return nodes;
}

void perft_divide(Position& pos, int depth) {
    const auto start = Clock::now();
    MoveList list;
    generate<GEN_ALL>(pos, list);

    std::uint64_t total = 0;
    for (Move m : list) {
        pos.make_move(m);
        std::uint64_t nodes = depth > 1 ? perft(pos, depth - 1) : 1;
        pos.unmake_move(m);
        total += nodes;
        send_line(std::format("{}: {}", move_to_uci(m), nodes));
    }

    const auto ms = elapsed_ms(start);
    send_line(std::format("\nNodes: {}\nTime: {} ms\nNPS: {}", total, ms, total * 1000 / std::max<std::int64_t>(ms, 1)));
}

// EPD lines of the form "<fen> ;D1 20 ;D2 400 ..."
bool perft_suite(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        send_line("cannot open " + path);
        return false;
    }

    const auto start = Clock::now();
    Position pos;
    bool all_ok = true;
    std::string line;

    while (std::getline(file, line)) {
        const auto sep = line.find(';');
        if (sep == std::string::npos)
            continue;

        const std::string fen = line.substr(0, sep);
        pos.set(fen);

        std::istringstream fields(line.substr(sep));
        std::string field;
        while (std::getline(fields, field, ';')) {
            int depth = 0;
            unsigned long long expected = 0;
            if (std::sscanf(field.c_str(), " D%d %llu", &depth, &expected) != 2)
                continue;

            const std::uint64_t nodes = perft(pos, depth);
            const bool ok = nodes == expected;
            all_ok &= ok;
            send_line(std::format("{:<75} D{} {:>11} {}", fen, depth, nodes, ok ? "ok" : std::format("FAIL (expected {})", expected)));
        }
    }

    send_line(std::format("{} in {} ms", all_ok ? "All passed" : "FAILED", elapsed_ms(start)));
    return all_ok;
}
