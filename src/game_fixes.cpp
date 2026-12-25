// Faults and needless work of the game itself, changed through `hle` and `wrap` lines in config/GLME01.cfg.
#include "gcrt/recomp.h"
#include "gcrt/runtime.hpp"

constexpr int text_printer_offset = 0x510;

constexpr std::uint32_t object_kinds = 0x8034A6C4;
constexpr std::uint32_t collides_with_objects = 0x400;

static bool takes_part_in_collisions(std::uint32_t object) {
    const std::uint32_t kind = gcrt::read32(object + 0x3C), state = gcrt::read32(object + 0xC4);
    const std::uint32_t states = gcrt::read32(object_kinds + 8 * kind + 4);
    return gcrt::read32(states + 32 * state + 0x14) & collides_with_objects;
}

extern "C" {

// The game reports its font ready before the font's info block is set. The text printer is stored
// after both; callers only compare the result with zero.
void hle_LmFontReady(gc_ctx* c) { c->r[3] = gcrt::read32(c->r[13] + text_printer_offset); }

// The game looks up every other object before it tests whether this one can touch any of them.
void wrap_LmCollideWithObjects(gc_ctx* c, gc_func original) {
    if (takes_part_in_collisions(c->r[3])) original(c);
}

} // extern "C"
