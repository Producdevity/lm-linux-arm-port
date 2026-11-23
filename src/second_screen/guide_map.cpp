#include "second_screen/guide_map.hpp"

#include <starlet/disc/fst.hpp>
#include <starlet/disc/image.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace lm::second_screen {
namespace {

using Bytes = std::vector<std::uint8_t>;

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error(what); }

std::uint8_t u8(const Bytes& b, std::size_t at) {
    if (at >= b.size()) fail("read past the end of a game file");
    return b[at];
}
std::uint16_t be16(const Bytes& b, std::size_t at) { return std::uint16_t(u8(b, at) << 8 | u8(b, at + 1)); }
std::uint32_t be32(const Bytes& b, std::size_t at) { return std::uint32_t(be16(b, at)) << 16 | be16(b, at + 2); }
float bef32(const Bytes& b, std::size_t at) {
    const std::uint32_t v = be32(b, at);
    float f;
    std::memcpy(&f, &v, sizeof f);
    return f;
}

bool same_name(std::string_view a, std::string_view b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
           });
}

Bytes yay0(const Bytes& s) {
    if (s.size() < 16 || std::memcmp(s.data(), "Yay0", 4) != 0) return s;
    const std::uint32_t size = be32(s, 4);
    std::size_t link = be32(s, 8), chunk = be32(s, 12), mask_at = 16;
    Bytes out;
    out.reserve(size);
    std::uint32_t mask = 0;
    int bits = 0;
    while (out.size() < size) {
        if (bits == 0) {
            mask = be32(s, mask_at);
            mask_at += 4;
            bits = 32;
        }
        if (mask & 0x80000000u) {
            out.push_back(u8(s, chunk++));
        } else {
            const std::uint16_t code = be16(s, link);
            link += 2;
            const std::size_t distance = (code & 0xfffu) + 1;
            std::size_t count = code >> 12;
            count = count ? count + 2 : std::size_t(u8(s, chunk++)) + 0x12;
            if (distance > out.size()) fail("corrupt Yay0 data");
            for (std::size_t i = 0; i < count && out.size() < size; ++i) out.push_back(out[out.size() - distance]);
        }
        mask <<= 1;
        --bits;
    }
    return out;
}

// A RARC archive's files by name, ignoring directories.
Bytes archive_file(const Bytes& a, std::string_view name) {
    if (a.size() < 0x40 || std::memcmp(a.data(), "RARC", 4) != 0) fail("not a RARC archive");
    const std::size_t data = 0x20 + be32(a, 0x0c);
    const std::uint32_t files = be32(a, 0x28);
    const std::size_t table = 0x20 + be32(a, 0x2c), strings = 0x20 + be32(a, 0x34);
    for (std::uint32_t i = 0; i < files; ++i) {
        const std::size_t e = table + i * 20;
        const std::uint32_t type_name = be32(a, e + 4);
        if ((type_name >> 24) & 2) continue;
        const std::size_t at = strings + (type_name & 0xffffff);
        if (at >= a.size()) fail("corrupt RARC names");
        const char* text = reinterpret_cast<const char*>(a.data() + at);
        if (!same_name(std::string_view(text, strnlen(text, a.size() - at)), name)) continue;
        const std::size_t offset = data + be32(a, e + 8), size = be32(a, e + 12);
        if (offset + size > a.size()) fail("corrupt RARC entry");
        return Bytes(a.begin() + std::ptrdiff_t(offset), a.begin() + std::ptrdiff_t(offset + size));
    }
    fail("missing " + std::string(name));
}

using Rgba = std::array<std::uint8_t, 4>;

Rgba rgb565(unsigned v) { return {std::uint8_t(((v >> 11) & 31) * 255 / 31), std::uint8_t(((v >> 5) & 63) * 255 / 63), std::uint8_t((v & 31) * 255 / 31), 255}; }

// GX texture data to RGBA8: I4, I8, IA4, IA8, RGB565, RGB5A3, RGBA8 and CMPR.
Image decode_texture(unsigned format, int width, int height, const Bytes& b, std::size_t at) {
    Image out{width, height, Bytes(std::size_t(width) * height * 4)};
    const auto put = [&](int x, int y, Rgba c) {
        if (x < width && y < height) std::memcpy(&out.rgba[(std::size_t(y) * width + x) * 4], c.data(), 4);
    };
    if (format == 14) {
        for (int ty = 0; ty < height; ty += 8)
            for (int tx = 0; tx < width; tx += 8)
                for (int sub = 0; sub < 4; ++sub, at += 8) {
                    const unsigned c0 = be16(b, at), c1 = be16(b, at + 2);
                    const Rgba a = rgb565(c0), z = rgb565(c1);
                    std::array<Rgba, 4> p{a, z, Rgba{}, Rgba{}};
                    for (int k = 0; k < 3; ++k) {
                        p[2][k] = std::uint8_t(c0 > c1 ? (2 * a[k] + z[k]) / 3 : (a[k] + z[k]) / 2);
                        p[3][k] = std::uint8_t(c0 > c1 ? (a[k] + 2 * z[k]) / 3 : 0);
                    }
                    p[2][3] = 255;
                    p[3][3] = c0 > c1 ? 255 : 0;
                    const std::uint32_t bits = be32(b, at + 4);
                    for (int y = 0; y < 4; ++y)
                        for (int x = 0; x < 4; ++x)
                            put(tx + (sub & 1) * 4 + x, ty + (sub >> 1) * 4 + y, p[(bits >> (30 - 2 * (y * 4 + x))) & 3]);
                }
        return out;
    }
    if (format == 6) {
        for (int ty = 0; ty < height; ty += 4)
            for (int tx = 0; tx < width; tx += 4, at += 64)
                for (int i = 0; i < 16; ++i)
                    put(tx + i % 4, ty + i / 4,
                        {u8(b, at + 2 * i + 1), u8(b, at + 32 + 2 * i), u8(b, at + 33 + 2 * i), u8(b, at + 2 * i)});
        return out;
    }
    int tile_w, tile_h, bits;
    switch (format) {
    case 0: tile_w = 8, tile_h = 8, bits = 4; break;
    case 1: case 2: tile_w = 8, tile_h = 4, bits = 8; break;
    case 3: case 4: case 5: tile_w = 4, tile_h = 4, bits = 16; break;
    default: fail("unsupported texture format " + std::to_string(format));
    }
    std::size_t texel = 0;
    for (int ty = 0; ty < height; ty += tile_h)
        for (int tx = 0; tx < width; tx += tile_w)
            for (int y = 0; y < tile_h; ++y)
                for (int x = 0; x < tile_w; ++x, ++texel) {
                    Rgba c;
                    if (bits == 4) {
                        const unsigned v = (texel & 1 ? u8(b, at + texel / 2) & 15 : u8(b, at + texel / 2) >> 4) * 17;
                        c = {std::uint8_t(v), std::uint8_t(v), std::uint8_t(v), std::uint8_t(v)};
                    } else if (bits == 8) {
                        const unsigned v = u8(b, at + texel);
                        if (format == 1) c = {std::uint8_t(v), std::uint8_t(v), std::uint8_t(v), std::uint8_t(v)};
                        else c = {std::uint8_t((v & 15) * 17), std::uint8_t((v & 15) * 17), std::uint8_t((v & 15) * 17), std::uint8_t((v >> 4) * 17)};
                    } else {
                        const unsigned v = be16(b, at + texel * 2);
                        if (format == 3) c = {std::uint8_t(v), std::uint8_t(v), std::uint8_t(v), std::uint8_t(v >> 8)};
                        else if (format == 4) c = rgb565(v);
                        else if (v & 0x8000) c = {std::uint8_t(((v >> 10) & 31) * 255 / 31), std::uint8_t(((v >> 5) & 31) * 255 / 31), std::uint8_t((v & 31) * 255 / 31), 255};
                        else c = {std::uint8_t(((v >> 8) & 15) * 17), std::uint8_t(((v >> 4) & 15) * 17), std::uint8_t((v & 15) * 17), std::uint8_t(((v >> 12) & 7) * 255 / 7)};
                    }
                    put(tx + x, ty + y, c);
                }
    return out;
}

Image bti(const Bytes& b) { return decode_texture(u8(b, 0), be16(b, 2), be16(b, 4), b, be32(b, 0x1c)); }

// Disc files through the game's file table.
class Disc {
public:
    explicit Disc(const std::string& path) : image_(starlet::disc::open_disc_image(path)), volume_(*image_) {
        table_.emplace(volume_.fst(), volume_.shift());
    }
    Bytes file(const std::string& path) {
        const auto index = table_->resolve(path);
        if (!index || table_->entry(*index).directory) fail("missing " + path);
        const auto& e = table_->entry(*index);
        Bytes out(e.length);
        volume_.read(e.offset, out.data(), out.size());
        return out;
    }
    Bytes dol() { return volume_.main_dol(); }

private:
    std::unique_ptr<starlet::disc::DiscImage> image_;
    starlet::disc::GameVolume volume_;
    std::optional<starlet::disc::FileTable> table_;
};

// Guest addresses in the USA executable.
constexpr std::uint32_t room_table = 0x803021a0, room_table_count = 74, room_names = 0x80305f20;

struct Dol {
    Bytes bytes;
    std::size_t offset_of(std::uint32_t address, std::size_t size) const {
        for (int i = 0; i < 18; ++i) {
            const std::uint32_t file = be32(bytes, 4 * i), start = be32(bytes, 0x48 + 4 * i), length = be32(bytes, 0x90 + 4 * i);
            if (length && address >= start && address + size <= start + length) return file + (address - start);
        }
        fail("address outside the executable");
    }
    std::uint32_t word(std::uint32_t address) const { return be32(bytes, offset_of(address, 4)); }
    std::string text(std::uint32_t address) const {
        std::string s;
        for (std::size_t at = offset_of(address, 1); at < bytes.size() && bytes[at] && s.size() < 128; ++at) s += char(bytes[at]);
        return s;
    }
};

struct RoomRecord {
    int rid = -1, floor = -1;
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
};

// The guide map model (/Iwamoto/map2/gidemap.bin): s16 positions, display lists and a
// scene graph whose groups are floors, then areas, then rooms.
struct Model {
    struct Node {
        int parent = -1, child = -1, next = -1;
        float min[3]{}, max[3]{};
        std::vector<std::pair<int, int>> parts;  // (shader, batch)
    };
    Bytes b;
    std::vector<std::array<float, 3>> positions;
    std::vector<Node> nodes;
    std::vector<Rgba> shader_tints;

    explicit Model(Bytes bytes) : b(std::move(bytes)) {
        std::array<std::uint32_t, 21> off{};
        for (int i = 0; i < 21; ++i) off[i] = be32(b, 0x0c + 4 * i);
        const auto section_end = [&](std::uint32_t start) {
            std::uint32_t end = std::uint32_t(b.size());
            for (const auto o : off)
                if (o > start) end = std::min(end, o);
            return end;
        };
        for (std::uint32_t at = off[2]; at + 6 <= section_end(off[2]); at += 6)
            positions.push_back({float(std::int16_t(be16(b, at))), float(std::int16_t(be16(b, at + 2))), float(std::int16_t(be16(b, at + 4)))});
        for (std::uint32_t at = off[10]; at + 0x28 <= section_end(off[10]); at += 0x28)
            shader_tints.push_back({u8(b, at + 3), u8(b, at + 4), u8(b, at + 5), u8(b, at + 6)});
        batches = off[11];
        textures = off[0];
        const std::uint32_t graph = off[12];
        // Nodes run up to the first part table.
        std::uint32_t end = std::uint32_t(b.size());
        for (std::uint32_t at = graph; at + 0x8c <= end; at += 0x8c) {
            Node n;
            n.parent = std::int16_t(be16(b, at));
            n.child = std::int16_t(be16(b, at + 2));
            n.next = std::int16_t(be16(b, at + 4));
            for (int k = 0; k < 3; ++k) {
                n.min[k] = bef32(b, at + 0x30 + 4 * k);
                n.max[k] = bef32(b, at + 0x3c + 4 * k);
            }
            const std::uint16_t count = be16(b, at + 0x4c);
            const std::uint32_t parts = graph + be32(b, at + 0x50);
            for (std::uint16_t i = 0; i < count; ++i)
                n.parts.emplace_back(std::int16_t(be16(b, parts + 4 * i)), std::int16_t(be16(b, parts + 4 * i + 2)));
            if (count) end = std::min(end, parts);
            nodes.push_back(std::move(n));
        }
    }

    std::vector<int> children(int i) const {
        std::vector<int> out;
        for (int c = nodes.at(i).child; c >= 0 && c < int(nodes.size()); c = nodes[c].next) out.push_back(c);
        return out;
    }
    void leaves(int i, std::vector<int>& out) const {
        if (!nodes.at(i).parts.empty()) out.push_back(i);
        for (const int c : children(i)) leaves(c, out);
    }

    // Triangles of a batch as position indices.
    std::vector<std::array<int, 3>> triangles(int batch) const {
        const std::uint32_t at = batches + 0x18u * std::uint32_t(batch);
        const std::uint32_t size = std::uint32_t(be16(b, at + 2)) * 32, mask = be32(b, at + 4);
        std::uint32_t p = batches + be32(b, at + 12);
        const std::uint32_t end = p + size;
        std::vector<std::array<int, 3>> out;
        while (p + 3 <= end) {
            const std::uint8_t prim = u8(b, p);
            if (prim != 0x90 && prim != 0x98 && prim != 0xa0) break;
            const std::uint16_t count = be16(b, p + 1);
            p += 3;
            std::vector<int> v;
            for (std::uint16_t i = 0; i < count; ++i)
                for (int a = 0; a < 21; ++a) {
                    if (!(mask & (1u << a))) continue;
                    const int index = a == 0 ? u8(b, p) : be16(b, p);
                    p += a == 0 ? 1 : 2;
                    if (a == 9) v.push_back(index);
                }
            if (v.size() != count) fail("guide map batch without positions");
            if (prim == 0x90)
                for (std::size_t i = 0; i + 2 < v.size(); i += 3) out.push_back({v[i], v[i + 1], v[i + 2]});
            else if (prim == 0x98)
                for (std::size_t i = 0; i + 2 < v.size(); ++i) out.push_back({v[i], v[i + 1], v[i + 2]});
            else
                for (std::size_t i = 1; i + 1 < v.size(); ++i) out.push_back({v[0], v[i], v[i + 1]});
        }
        return out;
    }

    // Texture 0 of the model, which shades the map.
    Image texture() const {
        return decode_texture(u8(b, textures + 4), be16(b, textures), be16(b, textures + 2), b, textures + be32(b, textures + 8));
    }

    std::uint32_t batches = 0, textures = 0;
};

struct Rect {
    int x, y, w, h;
    bool contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

// Layout, in the 640x480 space of the Game Boy Horror layouts.
constexpr Rect map_area{168, 120, 352, 270};
constexpr Rect name_area{112, 84, 416, 34};
constexpr Rect selector_area{112, 150, 56, 200};
constexpr Rect up_hit{112, 120, 64, 110}, down_hit{112, 260, 64, 136};

constexpr std::uint8_t no_room = 0, other_part = 255;

struct Floor {
    std::vector<std::uint8_t> room;  // RID + 1 per map_area pixel; 0 empty, 255 not a room
    std::vector<std::uint8_t> raised;  // parts drawn with the model's tinted shaders
    float scale = 0, origin_x = 0, origin_z = 0;
    bool present = false;
};

void blend(Image& dst, int x, int y, Rgba c, unsigned alpha) {
    if (x < 0 || y < 0 || x >= dst.width || y >= dst.height || !alpha) return;
    std::uint8_t* p = &dst.rgba[(std::size_t(y) * dst.width + x) * 4];
    const unsigned a = alpha * c[3] / 255;
    for (int k = 0; k < 3; ++k) p[k] = std::uint8_t((c[k] * a + p[k] * (255 - a)) / 255);
    p[3] = 255;
}

Rgba sample(const Image& img, float u, float v) {
    const float fx = std::clamp(u * img.width - 0.5f, 0.f, float(img.width - 1));
    const float fy = std::clamp(v * img.height - 0.5f, 0.f, float(img.height - 1));
    const int x0 = int(fx), y0 = int(fy), x1 = std::min(x0 + 1, img.width - 1), y1 = std::min(y0 + 1, img.height - 1);
    const float ax = fx - x0, ay = fy - y0;
    Rgba out{};
    for (int k = 0; k < 4; ++k) {
        const auto at = [&](int x, int y) { return float(img.rgba[(std::size_t(y) * img.width + x) * 4 + k]); };
        const float top = at(x0, y0) * (1 - ax) + at(x1, y0) * ax, bottom = at(x0, y1) * (1 - ax) + at(x1, y1) * ax;
        out[k] = std::uint8_t(std::lround(top * (1 - ay) + bottom * ay));
    }
    return out;
}

enum Flip { no_flip = 0, flip_y = 1 };

// Draws a texture into a w x h box, multiplied by a colour.
void draw(Image& dst, const Image& src, float x, float y, float w, float h, Rgba tint = {255, 255, 255, 255}, int flip = no_flip) {
    if (src.width == 0) return;
    for (int py = int(std::floor(y)); py < int(std::ceil(y + h)); ++py)
        for (int px = int(std::floor(x)); px < int(std::ceil(x + w)); ++px) {
            float u = (px + 0.5f - x) / w, v = (py + 0.5f - y) / h;
            if (u < 0 || v < 0 || u >= 1 || v >= 1) continue;
            if (flip & flip_y) v = 1 - v;
            Rgba c = sample(src, u, v);
            for (int k = 0; k < 3; ++k) c[k] = std::uint8_t(c[k] * tint[k] / 255);
            blend(dst, px, py, {c[0], c[1], c[2], 255}, unsigned(c[3]) * tint[3] / 255);
        }
}

void fill(Image& dst, Rect r, Rgba c) {
    for (int y = r.y; y < r.y + r.h; ++y)
        for (int x = r.x; x < r.x + r.w; ++x) blend(dst, x, y, c, 255);
}

// The visible part of a label texture: its non-transparent columns and rows.
Rect ink(const Image& img) {
    int x0 = img.width, y0 = img.height, x1 = -1, y1 = -1;
    for (int y = 0; y < img.height; ++y)
        for (int x = 0; x < img.width; ++x)
            if (img.rgba[(std::size_t(y) * img.width + x) * 4 + 3] > 24) {
                x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
            }
    return x1 < 0 ? Rect{0, 0, img.width, img.height} : Rect{x0, y0, x1 - x0 + 1, y1 - y0 + 1};
}

} // namespace

struct GuideMap::Data {
    std::array<Floor, floor_count> floors;
    std::array<int, room_count> room_floor{};
    std::array<Image, room_count> room_name;
    std::array<Image, floor_count> floor_label;
    Image frame, luigi, arrow, stick;
    Rgba lit_fill{}, lit_edge{}, dark_fill{}, dark_edge{}, raised{};
};

namespace {

// A floor group's floor from the height of its rooms' tops; floors are 550 units apart.
int floor_from_height(float top) { return std::clamp(int(std::lround(top / 550.f)), -1, 3) + 1; }

int floor_from_record(int value) { return value == 0xff ? 0 : value >= 0 && value <= 3 ? value + 1 : -1; }

// The Game Boy Horror frame (gbf_0.blo): the device's casing around a dark screen, its title,
// and the screen's shadows and white edge lines, at the panes' authored rectangles.
Image draw_frame(const Bytes& ui) {
    Image out{canvas_width, canvas_height, Bytes(std::size_t(canvas_width) * canvas_height * 4, 0)};
    for (std::size_t i = 3; i < out.rgba.size(); i += 4) out.rgba[i] = 255;
    // bak1-4 (list_line.bti between the colours 211c21 transparent and 211c21 opaque).
    fill(out, {64, 72, 512, 408}, {0x21, 0x1c, 0x21, 255});
    const Image shadow = bti(archive_file(ui, "gbf_shadow.bti"));
    draw(out, shadow, 112, 84, 416, 12, {0, 0, 0, 255});
    draw(out, shadow, 112, 84, 12, 312, {0, 0, 0, 255});
    draw(out, bti(archive_file(ui, "gbf_1.bti")), 8, 8, 624, 64);
    draw(out, bti(archive_file(ui, "gbf_2.bti")), 8, 72, 56, 408);
    draw(out, bti(archive_file(ui, "gbf_3.bti")), 576, 72, 56, 408);
    draw(out, bti(archive_file(ui, "gbf_title.bti")), 169, 410, 304, 40);
    // fra1-4: two-pixel white lines around the map view.
    fill(out, {111, 82, 418, 2}, {255, 255, 255, 255});
    fill(out, {111, 396, 418, 2}, {255, 255, 255, 255});
    fill(out, {110, 83, 2, 314}, {255, 255, 255, 255});
    fill(out, {528, 83, 2, 314}, {255, 255, 255, 255});
    return out;
}

} // namespace

GuideMap::GuideMap(const std::string& disc_path) : data_(std::make_unique<Data>()) {
    Data& d = *data_;
    Disc disc(disc_path);
    const Bytes ui = yay0(disc.file("/Game/game_usa.szp"));
    const Bytes guide = yay0(disc.file("/Iwamoto/map2/gidemap.szp"));
    const Dol dol{disc.dol()};
    Model model(archive_file(guide, "gidemap.bin"));

    // The map's shades are rows of its own gradient texture; raised parts use their shader's tint.
    const Image gradient = model.texture();
    const auto row = [&](int y) {
        const std::uint8_t* p = &gradient.rgba[std::size_t(std::clamp(y, 0, gradient.height - 1)) * gradient.width * 4];
        return Rgba{p[0], p[1], p[2], 255};
    };
    d.lit_edge = row(0);
    d.lit_fill = row(gradient.height / 4);
    d.dark_edge = row(gradient.height / 2);
    d.dark_fill = {std::uint8_t(d.dark_edge[0] / 2), std::uint8_t(d.dark_edge[1] / 2), std::uint8_t(d.dark_edge[2] / 2), 255};
    d.raised = model.shader_tints.size() > 1 ? model.shader_tints[1] : d.lit_edge;

    std::vector<RoomRecord> records;
    for (std::uint32_t i = 0; i < room_table_count; ++i) {
        const std::uint32_t at = room_table + i * 0x30, head = dol.word(at);
        RoomRecord r;
        r.rid = int(head & 0xff);
        r.floor = floor_from_record(int((head >> 16) & 0xff));
        r.x0 = float(std::int32_t(dol.word(at + 8)));
        r.z0 = float(std::int32_t(dol.word(at + 16)));
        r.x1 = float(std::int32_t(dol.word(at + 20)));
        r.z1 = float(std::int32_t(dol.word(at + 28)));
        records.push_back(r);
    }
    d.room_floor.fill(-1);

    // Floor groups are the children of node 1; their grandchildren are rooms, which match the
    // game's room records on the same floor by overlap.
    if (model.nodes.size() < 2) fail("guide map without floors");
    struct Part {
        int floor, rid;
        std::vector<int> leaves;
    };
    std::vector<Part> parts;
    for (const int group : model.children(1)) {
        std::vector<int> leaves;
        model.leaves(group, leaves);
        float top = -1e9f;
        for (const int l : leaves)
            if (model.nodes[l].parts.front().first == 0) top = std::max(top, model.nodes[l].max[1]);
        const int floor = floor_from_height(top);
        for (const int area : model.children(group))
            for (const int room : model.children(area)) {
                Part part{floor, -1, {}};
                model.leaves(room, part.leaves);
                if (part.leaves.empty()) continue;
                float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
                for (const int l : part.leaves) {
                    x0 = std::min(x0, model.nodes[l].min[0]), z0 = std::min(z0, model.nodes[l].min[2]);
                    x1 = std::max(x1, model.nodes[l].max[0]), z1 = std::max(z1, model.nodes[l].max[2]);
                }
                float best = 0.2f;
                for (const auto& r : records) {
                    if (r.floor != floor || r.rid >= room_count) continue;
                    const float ix = std::max(0.f, std::min(x1, r.x1) - std::max(x0, r.x0));
                    const float iz = std::max(0.f, std::min(z1, r.z1) - std::max(z0, r.z0));
                    const float both = ix * iz, either = (x1 - x0) * (z1 - z0) + (r.x1 - r.x0) * (r.z1 - r.z0) - both;
                    if (either > 0 && both / either > best) best = both / either, part.rid = r.rid;
                }
                if (part.rid >= 0) d.room_floor[part.rid] = floor;
                parts.push_back(std::move(part));
            }
        // Parts of the floor outside any room group.
        Part rest{floor, -2, {}};
        for (const int l : leaves) {
            bool in_room = false;
            for (const auto& p : parts)
                if (p.floor == floor && std::find(p.leaves.begin(), p.leaves.end(), l) != p.leaves.end()) in_room = true;
            if (!in_room) rest.leaves.push_back(l);
        }
        if (!rest.leaves.empty()) parts.push_back(std::move(rest));
    }

    // Each floor fills the map area at its own scale, north up.
    for (int f = 0; f < floor_count; ++f) {
        Floor& floor = d.floors[f];
        float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
        for (const auto& p : parts)
            if (p.floor == f)
                for (const int l : p.leaves) {
                    x0 = std::min(x0, model.nodes[l].min[0]), z0 = std::min(z0, model.nodes[l].min[2]);
                    x1 = std::max(x1, model.nodes[l].max[0]), z1 = std::max(z1, model.nodes[l].max[2]);
                }
        if (x1 <= x0 || z1 <= z0) continue;
        floor.present = true;
        floor.scale = std::min((map_area.w - 8) / (x1 - x0), (map_area.h - 8) / (z1 - z0));
        floor.origin_x = (x0 + x1) / 2 - (map_area.w / 2.f) / floor.scale;
        floor.origin_z = (z0 + z1) / 2 - (map_area.h / 2.f) / floor.scale;
        floor.room.assign(std::size_t(map_area.w) * map_area.h, no_room);
        floor.raised.assign(floor.room.size(), 0);
        std::vector<float> depth(floor.room.size(), -1e9f);
        for (const auto& p : parts) {
            if (p.floor != f) continue;
            const std::uint8_t id = p.rid >= 0 ? std::uint8_t(p.rid + 1) : other_part;
            for (const int l : p.leaves)
                for (const auto& [shader, batch] : model.nodes[l].parts)
                    for (const auto& t : model.triangles(batch)) {
                        std::array<float, 3> sx{}, sy{}, h{};
                        for (int k = 0; k < 3; ++k) {
                            const auto& v = model.positions.at(std::size_t(t[k]));
                            sx[k] = (v[0] - floor.origin_x) * floor.scale;
                            sy[k] = (v[2] - floor.origin_z) * floor.scale;
                            h[k] = v[1];
                        }
                        const float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
                        if (std::fabs(area) < 1e-6f) continue;
                        const int bx0 = std::max(0, int(std::floor(*std::min_element(sx.begin(), sx.end()))));
                        const int bx1 = std::min(map_area.w - 1, int(std::ceil(*std::max_element(sx.begin(), sx.end()))));
                        const int by0 = std::max(0, int(std::floor(*std::min_element(sy.begin(), sy.end()))));
                        const int by1 = std::min(map_area.h - 1, int(std::ceil(*std::max_element(sy.begin(), sy.end()))));
                        for (int y = by0; y <= by1; ++y)
                            for (int x = bx0; x <= bx1; ++x) {
                                const float qx = x + 0.5f, qy = y + 0.5f;
                                const float w0 = ((sx[1] - qx) * (sy[2] - qy) - (sx[2] - qx) * (sy[1] - qy)) / area;
                                const float w1 = ((sx[2] - qx) * (sy[0] - qy) - (sx[0] - qx) * (sy[2] - qy)) / area;
                                const float w2 = 1 - w0 - w1;
                                if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                                const float height = w0 * h[0] + w1 * h[1] + w2 * h[2];
                                const std::size_t i = std::size_t(y) * map_area.w + x;
                                if (height < depth[i]) continue;
                                depth[i] = height;
                                floor.room[i] = id;
                                floor.raised[i] = shader != 0;
                            }
                    }
        }
    }

    // Labels: floor names, and each room's name texture as the game's room-name table lists it.
    const char* floor_names[floor_count]{"e_b1.bti", "e_1f.bti", "e_2f.bti", "e_3f.bti", "e_roof.bti"};
    for (int f = 0; f < floor_count; ++f) d.floor_label[f] = bti(archive_file(ui, floor_names[f]));
    for (int rid = 0; rid < room_count; ++rid) {
        const std::uint32_t name = dol.word(room_names + 4 * std::uint32_t(rid));
        if (!name) continue;
        const std::string path = dol.text(name);
        const auto slash = path.rfind('/');
        if (path.empty() || slash == std::string::npos) continue;
        d.room_name[rid] = bti(archive_file(ui, path.substr(slash + 1)));
    }
    d.luigi = bti(archive_file(ui, "luigi_icon.bti"));
    d.arrow = bti(archive_file(ui, "map_arrow.bti"));
    d.stick = bti(archive_file(ui, "map_stick_1.bti"));
    d.frame = draw_frame(ui);
}

GuideMap::~GuideMap() = default;

int GuideMap::floor_of(int rid) const { return rid >= 0 && rid < room_count ? data_->room_floor[rid] : -1; }

int floor_step_at(float x, float y) {
    if (up_hit.contains(x, y)) return 1;
    if (down_hit.contains(x, y)) return -1;
    return 0;
}

void GuideMap::compose(const Status& status, int view, Image& out) const {
    const Data& d = *data_;
    out = d.frame;
    view = std::clamp(view, 0, floor_count - 1);
    const Floor& floor = d.floors[view];
    const int luigi_floor = floor_of(status.rid);

    if (floor.present) {
        const auto at = [&](int x, int y) {
            return x < 0 || y < 0 || x >= map_area.w || y >= map_area.h ? no_room : floor.room[std::size_t(y) * map_area.w + x];
        };
        for (int y = 0; y < map_area.h; ++y)
            for (int x = 0; x < map_area.w; ++x) {
                const std::uint8_t id = at(x, y);
                if (id == no_room) continue;
                const bool edge = at(x - 1, y) != id || at(x + 1, y) != id || at(x, y - 1) != id || at(x, y + 1) != id;
                const int rid = id == other_part ? -1 : id - 1;
                const bool lit = rid >= 0 && status.cleared[std::size_t(rid)];
                Rgba c = edge ? (lit ? d.lit_edge : d.dark_edge) : (lit ? d.lit_fill : d.dark_fill);
                if (floor.raised[std::size_t(y) * map_area.w + x]) c = d.raised;
                if (rid >= 0 && rid == status.rid && !edge)
                    for (int k = 0; k < 3; ++k) c[k] = std::uint8_t((c[k] + 2 * d.raised[k]) / 3);
                blend(out, map_area.x + x, map_area.y + y, c, 255);
            }
        if (view == luigi_floor) {
            const float lx = map_area.x + (status.x - floor.origin_x) * floor.scale;
            const float ly = map_area.y + (status.z - floor.origin_z) * floor.scale;
            draw(out, d.luigi, lx - 14, ly - 14, 28, 28);
        }
    }

    // Floor selector: the map screen's stick between its up and down arrows, and the floor's name.
    const int cx = selector_area.x + selector_area.w / 2;
    const Rect label = ink(d.floor_label[view]);
    float label_h = 26.f, label_w = label.w * label_h / label.h;
    if (label_w > selector_area.w - 4) label_h *= (selector_area.w - 4) / label_w, label_w = float(selector_area.w - 4);
    if (view + 1 < floor_count && d.floors[view + 1].present) draw(out, d.arrow, cx - 15, 170, 30, 15);
    draw(out, d.stick, cx - 14, 196, 28, 32);
    if (view > 0 && d.floors[view - 1].present) draw(out, d.arrow, cx - 15, 238, 30, 15, {255, 255, 255, 255}, flip_y);
    Image cropped{label.w, label.h, Bytes(std::size_t(label.w) * label.h * 4)};
    for (int y = 0; y < label.h; ++y)
        std::memcpy(&cropped.rgba[std::size_t(y) * label.w * 4], &d.floor_label[view].rgba[(std::size_t(label.y + y) * d.floor_label[view].width + label.x) * 4], std::size_t(label.w) * 4);
    const Rgba label_tint = view == luigi_floor ? Rgba{255, 255, 255, 255} : Rgba{d.lit_fill[0], d.lit_fill[1], d.lit_fill[2], 255};
    draw(out, cropped, cx - label_w / 2, 268 + (26 - label_h) / 2, label_w, label_h, label_tint);

    // Luigi's room: his icon and the room's name, as the room-name banner shows it.
    if (status.rid >= 0 && status.rid < room_count && d.room_name[status.rid].width) {
        const Image& name = d.room_name[status.rid];
        const Rect r = ink(name);
        const float w = 28 + 8 + r.w;
        const float x = name_area.x + (name_area.w - w) / 2, y = name_area.y + (name_area.h - 28) / 2.f;
        draw(out, d.luigi, x, y, 28, 28);
        Image crop{r.w, r.h, Bytes(std::size_t(r.w) * r.h * 4)};
        for (int row = 0; row < r.h; ++row)
            std::memcpy(&crop.rgba[std::size_t(row) * r.w * 4], &name.rgba[(std::size_t(r.y + row) * name.width + r.x) * 4], std::size_t(r.w) * 4);
        draw(out, crop, x + 36, y + (28 - r.h) / 2.f, float(r.w), float(r.h));
    }
}

} // namespace lm::second_screen
