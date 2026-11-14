#include "attacks.h"
#include "uci.h"

int main(int argc, char** argv) {
    Attacks::init();

    Uci uci;
    uci.loop(argc, argv);
    return 0;
}
