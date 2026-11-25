#include "uci.h"

#include <format>
#include <iostream>
#include <mutex>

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
        send_line("uciok");
    } else if (token == "isready") {
        send_line("readyok");
    } else if (token == "position") {
        handle_position(is);
    } else if (token == "perft" || (token == "go" && is >> token && token == "perft")) {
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

void Uci::print_board() const {
    std::string out;
    for (int rank = 7; rank >= 0; --rank) {
        out += std::format(" +---+---+---+---+---+---+---+---+\n");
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
