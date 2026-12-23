// Fixes for faults of the game itself, named by `hle` lines in config/GLME01.cfg.
#include "gcrt/recomp.h"
#include "gcrt/runtime.hpp"

extern "C" {

// fn_8003F5E0: is the text font ready? While a thread sets the font up at start-up
// (fn_8003EB44), the main thread measures the disc message's text every frame. The game answers
// with the font's resource pointer (+0x48), which is written before the information block's
// (+0x4C) that the measuring reads through. The text printer at r13 + 0x510 is stored once the
// font is complete; both callers only compare the result with zero.
void hle_LmFontReady(gc_ctx* c) { c->r[3] = gcrt::read32(c->r[13] + 0x510); }

} // extern "C"
