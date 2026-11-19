#pragma once

#include <sstream>
#include <string>
#include <string_view>

#include "position.h"

void send_line(std::string_view line);

class Uci {
public:
    void loop(int argc, char** argv);

private:
    bool execute(const std::string& command);
    void handle_position(std::istringstream& is);
    void print_board() const;

    Position pos_;
};
