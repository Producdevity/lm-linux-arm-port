#include "second_screen/screen.hpp"

#include "gcrt/runtime.hpp"
#include "second_screen/guide_map.hpp"

#include <GLES3/gl3.h>
#include <spo.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
#include <mutex>
#include <string>

namespace lm::second_screen {
namespace {

// Guest RAM (USA): see the port's navigation notes for how each was found.
constexpr std::uint32_t scene_address = 0x804d80a0;   // 2 in play
constexpr std::uint32_t map_address = 0x804d80a4;     // 2 the mansion
constexpr std::uint32_t rid_address = 0x804d91d0;     // Luigi's room
constexpr std::uint32_t luigi_x = 0x803d8b6c, luigi_z = 0x803d8b74;
constexpr std::uint32_t room_states = 0x803cdeb0 + 0xa0;  // u16 per RID, 0x2 once cleared
// Luigi moves this far (world units, about a pixel of the 1F map) before the map is redrawn.
constexpr float move_threshold = 24.f;
constexpr std::int64_t browse_timeout_ns = 5'000'000'000;

std::string disc;
std::atomic<bool> opened{false};

std::mutex status_mutex;
Status shared;
std::uint64_t serial = 0;

// The floor picked on the touch screen, until browse_timeout_ns after the last tap.
std::atomic<int> browse_floor{-1};
std::atomic<std::int64_t> browse_until{0};
std::atomic<int> shown_floor{1};
std::atomic<std::uint32_t> screen_w{0}, screen_h{0};

std::int64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

float read_f32(std::uint32_t address) {
    const std::uint32_t v = gcrt::read32(address);
    float f;
    std::memcpy(&f, &v, sizeof f);
    return f;
}

bool differs(const Status& a, const Status& b) {
    return a.in_mansion != b.in_mansion || a.rid != b.rid || a.cleared != b.cleared ||
           std::fabs(a.x - b.x) > move_threshold || std::fabs(a.z - b.z) > move_threshold;
}

// Screen thread state.
struct View {
    std::unique_ptr<GuideMap> map;
    bool failed = false;
    GLuint program = 0, texture = 0;
    GLint rect = -1;
    std::uint64_t drawn_serial = ~0ull;
    int drawn_floor = -1;
    Image image;
};
View view;

GLuint compile(GLenum type, const char* source) {
    const GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &source, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512] = {};
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        std::printf("Second screen: shader error: %s\n", log);
    }
    return s;
}

bool load() {
    if (view.map) return true;
    if (view.failed) return false;
    try {
        view.map = std::make_unique<GuideMap>(disc);
    } catch (const std::exception& e) {
        view.failed = true;
        std::printf("Second screen: no map (%s)\n", e.what());
        std::fflush(stdout);
        return false;
    }
    static const char* vs = "#version 300 es\n"
                            "uniform vec4 rect;\n"
                            "out vec2 uv;\n"
                            "void main() {\n"
                            "  vec2 p = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));\n"
                            "  uv = p;\n"
                            "  gl_Position = vec4(mix(rect.x, rect.z, p.x), mix(rect.y, rect.w, p.y), 0.0, 1.0);\n"
                            "}\n";
    static const char* fs = "#version 300 es\n"
                            "precision mediump float;\n"
                            "uniform sampler2D image;\n"
                            "in vec2 uv;\n"
                            "out vec4 colour;\n"
                            "void main() { colour = vec4(texture(image, uv).rgb, 1.0); }\n";
    view.program = glCreateProgram();
    glAttachShader(view.program, compile(GL_VERTEX_SHADER, vs));
    glAttachShader(view.program, compile(GL_FRAGMENT_SHADER, fs));
    glLinkProgram(view.program);
    view.rect = glGetUniformLocation(view.program, "rect");
    glGenTextures(1, &view.texture);
    glBindTexture(GL_TEXTURE_2D, view.texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, canvas_width, canvas_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    std::printf("Second screen: Game Boy Horror map loaded\n");
    std::fflush(stdout);
    return true;
}

// The canvas scaled to fit the screen, centred: x, y, scale in screen pixels.
void fit(std::uint32_t w, std::uint32_t h, float& x, float& y, float& scale) {
    scale = std::min(float(w) / canvas_width, float(h) / canvas_height);
    x = (float(w) - canvas_width * scale) / 2;
    y = (float(h) - canvas_height * scale) / 2;
}

void draw(const spo_screen_info* info, void*) {
    screen_w = info->width;
    screen_h = info->height;
    Status status;
    std::uint64_t at;
    {
        std::lock_guard<std::mutex> lock(status_mutex);
        status = shared;
        at = serial;
    }
    // Title, file select, other maps and loading leave the screen dark.
    if (!status.in_mansion || !load()) return;
    int floor = view.map->floor_of(status.rid);
    if (floor < 0) floor = view.drawn_floor >= 0 ? view.drawn_floor : 1;
    if (browse_floor >= 0 && now_ns() < browse_until) floor = browse_floor;
    shown_floor = floor;
    if (at != view.drawn_serial || floor != view.drawn_floor) {
        view.map->compose(status, floor, view.image);
        glBindTexture(GL_TEXTURE_2D, view.texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, canvas_width, canvas_height, GL_RGBA, GL_UNSIGNED_BYTE, view.image.rgba.data());
        view.drawn_serial = at;
        view.drawn_floor = floor;
    }
    float x, y, scale;
    fit(info->width, info->height, x, y, scale);
    const float w = float(info->width), h = float(info->height);
    glViewport(0, 0, GLsizei(info->width), GLsizei(info->height));
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glUseProgram(view.program);
    glUniform4f(view.rect, x / w * 2 - 1, 1 - y / h * 2, (x + canvas_width * scale) / w * 2 - 1, 1 - (y + canvas_height * scale) / h * 2);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, view.texture);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

// The event thread, under the overlay's lock. Taps on the arrows browse the floors.
void touch(std::uint32_t, std::uint32_t phase, float tx, float ty, void*) {
    if (phase != SPO_TOUCH_DOWN || !screen_w || !screen_h) return;
    float x, y, scale;
    fit(screen_w, screen_h, x, y, scale);
    const float cx = (tx * float(screen_w) - x) / scale, cy = (ty * float(screen_h) - y) / scale;
    const int step = floor_step_at(cx, cy);
    if (!step) return;
    browse_floor = std::clamp(shown_floor + step, 0, floor_count - 1);
    browse_until = now_ns() + browse_timeout_ns;
    spo_screen_invalidate();
}

} // namespace

void set_disc(const char* path) { disc = path ? path : ""; }

void overlay_ready() {
    if (disc.empty()) return;
    spo_screen_desc desc = {};
    desc.struct_size = sizeof desc;
    desc.draw = draw;
    desc.touch = touch;
    desc.max_hz = 10;
    const spo_result result = spo_screen_open(&desc);
    if (result == SPO_OK) {
        opened = true;
        std::printf("Second screen: open\n");
    } else if (result != SPO_UNSUPPORTED) {
        std::printf("Second screen: not opened (error %d)\n", int(result));
    }
}

void retrace(std::uint64_t field) {
    if (!opened || field % 4) return;
    Status s;
    s.in_mansion = gcrt::read32(scene_address) == 2 && gcrt::read32(map_address) == 2;
    if (s.in_mansion) {
        const std::uint32_t rid = gcrt::read32(rid_address);
        s.rid = rid < room_count ? int(rid) : -1;
        s.x = read_f32(luigi_x);
        s.z = read_f32(luigi_z);
        for (int r = 0; r < room_count; ++r)
            if (gcrt::read16(room_states + 2 * std::uint32_t(r)) & 2) s.cleared.set(std::size_t(r));
    }
    bool changed;
    {
        std::lock_guard<std::mutex> lock(status_mutex);
        changed = differs(s, shared);
        if (changed) {
            shared = s;
            ++serial;
        }
    }
    // Browsing ended: back to Luigi's floor.
    if (browse_floor >= 0 && now_ns() >= browse_until) {
        browse_floor = -1;
        changed = true;
    }
    if (changed) spo_screen_invalidate();
}

} // namespace lm::second_screen
