// The Game Boy Horror map on a second screen (sbc-port-overlay). Single-screen devices
// never open it, and the hooks below then return at once.
#pragma once

#include <cstdint>

namespace lm::second_screen {

// The disc the map's art and model are read from.
void set_disc(const char* path);
// gcrt::GameInfo::overlay_ready: opens the screen.
void overlay_ready();
// gcrt::GameInfo::retrace: samples Luigi's state from guest RAM on the game thread.
void retrace(std::uint64_t field);

} // namespace lm::second_screen
