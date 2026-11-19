#include "attacks.h"
#include "uci.h"
#include "zobrist.h"

int main(int argc, char** argv) {
    Attacks::init();
    Zobrist::init();

    Uci uci;
    uci.loop(argc, argv);
    return 0;
}
