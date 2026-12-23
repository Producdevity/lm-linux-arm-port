#pragma once

#include <bitset>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace lm::second_screen {

// The Game Boy Horror layouts are authored for 640x480.
constexpr int canvas_width = 640, canvas_height = 480;
// Bottom to top: B1, 1F, 2F, 3F, roof.
constexpr int floor_count = 5;
constexpr int room_count = 72;

struct LuigiState {
    bool in_mansion = false;
    int rid = -1;
    float x = 0, z = 0;
    std::bitset<room_count> cleared;
};

struct Image {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
};

int floor_step_at(float x, float y);

class GuideMap {
public:
    // Throws std::runtime_error.
    explicit GuideMap(const std::string& disc_path);
    ~GuideMap();

    // -1 when the room is not on the guide map.
    int floor_of(int rid) const;
    void compose(const LuigiState& luigi, int shown_floor, Image& out) const;

private:
    struct Data;
    std::unique_ptr<Data> data_;
};

} // namespace lm::second_screen
