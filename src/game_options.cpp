#include "game_options.hpp"

#include "game_memory.hpp"

#include "gcrt/input.hpp"
#include "gcrt/runtime.hpp"

#include <spo.hpp>

#include <cstdio>

namespace lm::options {
namespace {

constexpr std::uint32_t view_address = 0x804d80c4, view_room = 0, view_looking_around = 4;
constexpr std::uint32_t event_command_address = 0x803d2d4c;

enum StickUp { aims_down, aims_up };
enum FlashlightButton { hold_for_off, press_to_toggle };
std::atomic<int> stick_up{aims_down};
std::atomic<int> flashlight{hold_for_off};

std::uint8_t mirrored(std::uint8_t axis) { return static_cast<std::uint8_t>(axis ? 256 - axis : 255); }

bool b_held = false, flashlight_off = false;

// The game keeps the flashlight off while B is held.
void toggle_flashlight(gcrt::PadState& pad, bool in_room) {
    const bool b = pad.buttons & gcrt::PAD_B;
    if (in_room) {
        if (b && !b_held) flashlight_off = !flashlight_off;
        pad.buttons =
            static_cast<std::uint16_t>(flashlight_off ? pad.buttons | gcrt::PAD_B : pad.buttons & ~gcrt::PAD_B);
    }
    b_held = b;
}

} // namespace

void register_page() {
    static const char* const directions[] = {"Aims down (GameCube)", "Aims up"};
    static const char* const flashlight_modes[] = {"Hold for off (GameCube)", "Press for on/off"};
    spo::page game("game", "Game");
    game.choice("stick_up", "Right stick up", "Also for both sticks when looking around with the Game Boy Horror",
                directions, stick_up)
        .choice("flashlight", "Flashlight button", "Left face button (GameCube B)", flashlight_modes, flashlight);
    if (game.result() != SPO_OK) std::printf("Overlay: Game tab incomplete (error %d)\n", int(game.result()));
}

void adjust(gcrt::PadState& pad) {
    const bool playing = gcrt::read32(game_memory::scene) == game_memory::scene_playing;
    if (!playing || flashlight != press_to_toggle) flashlight_off = false;
    if (!playing) return;
    const std::uint32_t view = gcrt::read32(view_address);
    if (stick_up == aims_up) {
        pad.cstick_y = mirrored(pad.cstick_y);
        if (view == view_looking_around) pad.stick_y = mirrored(pad.stick_y);
    }
    if (flashlight == press_to_toggle)
        toggle_flashlight(pad, view == view_room && !gcrt::read32(event_command_address));
}

} // namespace lm::options
