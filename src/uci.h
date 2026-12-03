#pragma once

#include <atomic>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>

#include "position.h"
#include "search.h"
#include "tt.h"

void send_line(std::string_view line);

class Uci {
public:
    Uci();
    ~Uci();

    void loop(int argc, char** argv);

private:
    bool execute(const std::string& command);
    void handle_position(std::istringstream& is);
    void handle_go(std::istringstream& is);
    void handle_setoption(std::istringstream& is);
    void stop_search();
    void print_board() const;

    Position pos_;
    TranspositionTable tt_;
    std::atomic<bool> stop_{false};
    std::unique_ptr<Search> search_;
    std::thread worker_;
    int move_overhead_ = 50;
};
