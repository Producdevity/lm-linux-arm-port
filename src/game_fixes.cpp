// Faults of the game itself, fixed through `hle` lines in config/GLME01.cfg.
#include "gcrt/recomp.h"
#include "gcrt/runtime.hpp"

constexpr int text_printer_offset = 0x510;

extern "C" {

// The game reports its font ready before the font's info block is set. The text printer is stored
// after both; callers only compare the result with zero.
void hle_LmFontReady(gc_ctx* c) { c->r[3] = gcrt::read32(c->r[13] + text_printer_offset); }

} // extern "C"
