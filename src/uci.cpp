#include "uci.h"

#include <algorithm>
#include <format>
#include <iostream>
#include <mutex>

#include "bench.h"
#include "eval.h"
#include "movegen.h"
#include "perft.h"

namespace {

constexpr std::string_view EngineName = "Chess-Engine 0.1";
constexpr std::string_view EngineAuthor = "isnotbill";

std::mutex output_mutex;

}  // namespace

void send_line(std::string_view line) {
    std::lock_guard lock(output_mutex);
    std::cout << line << '\n' << std::flush;
}

Uci::Uci() : search_(std::make_unique<Search>(tt_, stop_)) {}

Uci::~Uci() { stop_search(); }

void Uci::loop(int argc, char** argv) {
    if (argc > 1) {
        std::string command;
        for (int i = 1; i < argc; ++i)
            command += std::string(argv[i]) + ' ';
        execute(command);
        return;
    }

    std::string line;
    while (std::getline(std::cin, line))
        if (!execute(line))
            break;
}

bool Uci::execute(const std::string& command) {
    std::istringstream is(command);
    std::string token;
    is >> token;

    if (token == "uci") {
        send_line(std::format("id name {}", EngineName));
        send_line(std::format("id author {}", EngineAuthor));
        send_line("option name Hash type spin default 16 min 1 max 65536");
        send_line("option name Move Overhead type spin default 50 min 0 max 5000");
        send_line("uciok");
    } else if (token == "isready") {
        send_line("readyok");
    } else if (token == "ucinewgame") {
        stop_search();
        tt_.clear();
    } else if (token == "position") {
        stop_search();
        handle_position(is);
    } else if (token == "go") {
        stop_search();
        handle_go(is);
    } else if (token == "stop") {
        stop_search();
    } else if (token == "setoption") {
        stop_search();
        handle_setoption(is);
    } else if (token == "bench") {
        int depth = DefaultBenchDepth;
        is >> depth;
        bench(depth);
    } else if (token == "perft") {
        int depth = 1;
        is >> depth;
        perft_divide(pos_, depth);
    } else if (token == "perftsuite") {
        std::string path = "tests/perft.epd";
        is >> path;
        perft_suite(path);
    } else if (token == "eval") {
        send_line(std::format("{} cp (side to move)", evaluate(pos_)));
    } else if (token == "d") {
        print_board();
    } else if (token == "quit") {
        stop_search();
        return false;
    }
    return true;
}

void Uci::handle_position(std::istringstream& is) {
    std::string token, fen;
    is >> token;

    if (token == "startpos") {
        fen = Position::StartFen;
        is >> token;
    } else if (token == "fen") {
        while (is >> token && token != "moves")
            fen += token + ' ';
    } else {
        return;
    }

    pos_.set(fen);

    while (is >> token) {
        Move m = parse_move(pos_, token);
        if (!m)
            break;
        pos_.make_move(m);
    }
}

void Uci::handle_go(std::istringstream& is) {
    SearchLimits limits;
    std::string token;

    while (is >> token) {
        if (token == "wtime" || token == "btime") {
            is >> limits.time[token == "wtime" ? WHITE : BLACK];
            limits.use_clock = true;
        }
        else if (token == "winc") is >> limits.inc[WHITE];
        else if (token == "binc") is >> limits.inc[BLACK];
        else if (token == "movestogo") is >> limits.movestogo;
        else if (token == "movetime") is >> limits.movetime;
        else if (token == "depth") is >> limits.depth;
        else if (token == "nodes") is >> limits.nodes;
        else if (token == "infinite") limits.infinite = true;
        else if (token == "perft") {
            int depth = 1;
            is >> depth;
            perft_divide(pos_, depth);
            return;
        }
    }

    worker_ = std::thread([this, limits, root = pos_] {
        const SearchResult result = search_->run(root, limits, move_overhead_, true);
        send_line("bestmove " + move_to_uci(result.best_move));
    });
}

void Uci::handle_setoption(std::istringstream& is) {
    std::string token, name, value;
    is >> token;
    while (is >> token && token != "value")
        name += (name.empty() ? "" : " ") + token;
    is >> value;

    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return std::tolower(c); });

    try {
        if (name == "hash")
            tt_.resize(std::clamp(std::stoi(value), 1, 65536));
        else if (name == "move overhead")
            move_overhead_ = std::clamp(std::stoi(value), 0, 5000);
    } catch (const std::exception&) {
        send_line(std::format("info string invalid value '{}' for {}", value, name));
    }
}

void Uci::stop_search() {
    if (worker_.joinable()) {
        stop_ = true;
        worker_.join();
    }
    stop_ = false;
}

void Uci::print_board() const {
    std::string out;
    for (int rank = 7; rank >= 0; --rank) {
        out += " +---+---+---+---+---+---+---+---+\n";
        for (int file = 0; file < 8; ++file) {
            Piece p = pos_.piece_on(make_square(file, rank));
            out += std::format(" | {}", p == NO_PIECE ? ' ' : "PNBRQKpnbrqk"[p]);
        }
        out += std::format(" | {}\n", rank + 1);
    }
    out += " +---+---+---+---+---+---+---+---+\n";
    out += "   a   b   c   d   e   f   g   h\n\n";
    out += std::format("Fen: {}\nKey: {:016X}", pos_.fen(), pos_.key());
    send_line(out);
}
