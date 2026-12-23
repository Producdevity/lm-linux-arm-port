#pragma once

#include <cstdint>

namespace lm::second_screen {

void set_disc(const char* path);
void overlay_ready();
// On the game thread.
void retrace(std::uint64_t field);

} // namespace lm::second_screen
