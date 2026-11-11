#pragma once

#include <string>
#include <string_view>

void send_line(std::string_view line);

class Uci {
public:
    void loop(int argc, char** argv);

private:
    bool execute(const std::string& command);
};
