// The second screen's Game Boy Horror map, drawn on the CPU from the player's disc.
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
// The rooms on the guide map: RIDs 0 to 71.
constexpr int room_count = 72;

struct Status {
    bool in_mansion = false;  // playing in the mansion (scene 2, map 2)
    int rid = -1;             // Luigi's room
    float x = 0, z = 0;       // Luigi's position
    std::bitset<room_count> cleared;
};

struct Image {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
};

// The floor selector's arrows at a canvas point: +1 up, -1 down, 0 neither.
int floor_step_at(float x, float y);

class GuideMap {
public:
    // Reads the guide map model, the room table and the Game Boy Horror art from the disc.
    // Throws std::runtime_error.
    explicit GuideMap(const std::string& disc_path);
    ~GuideMap();

    // Floor index (0 = B1) of a room, or -1 when the room is not on the guide map.
    int floor_of(int rid) const;
    // Draws the screen for Luigi's status with `floor` on view, at canvas size.
    void compose(const Status& status, int floor, Image& out) const;

private:
    struct Data;
    std::unique_ptr<Data> data_;
};

} // namespace lm::second_screen
