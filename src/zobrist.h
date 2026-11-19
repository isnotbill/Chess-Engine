#pragma once

#include "types.h"

namespace Zobrist {

extern Key Psq[12][64];
extern Key Castling[16];
extern Key EnPassant[8];
extern Key Side;

void init();

}  // namespace Zobrist
