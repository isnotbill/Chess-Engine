#include "uci.h"

#include <iostream>
#include <mutex>
#include <sstream>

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
        send_line("id name " + std::string(EngineName));
        send_line("id author " + std::string(EngineAuthor));
        send_line("uciok");
    } else if (token == "isready") {
        send_line("readyok");
    } else if (token == "quit") {
        return false;
    }
    return true;
}
