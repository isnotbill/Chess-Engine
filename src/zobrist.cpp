#include "zobrist.h"

#include "prng.h"

namespace Zobrist {

Key Psq[12][64];
Key Castling[16];
Key EnPassant[8];
Key Side;

void init() {
    Prng rng(1070372);

    for (auto& piece : Psq)
        for (Key& k : piece)
            k = rng.next();
    for (Key& k : Castling)
        k = rng.next();
    for (Key& k : EnPassant)
        k = rng.next();
    Side = rng.next();
}

}  // namespace Zobrist
