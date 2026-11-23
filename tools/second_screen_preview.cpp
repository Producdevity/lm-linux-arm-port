// Renders the second screen for sample states into PNG files, without a device or a GPU.
//   second-screen-preview DISC OUT_DIR
// The luigi build has the target; on a desktop host, from the repository root:
//   S=third_party/gc-recomp/third_party/starlet
//   cc -O2 -c -DZSTD_DISABLE_ASM=1 -I$S/third_party/zstd/lib $S/third_party/zstd/lib/{common,decompress}/*.c
//   c++ -std=c++17 -O2 -Isrc -I$S/include tools/second_screen_preview.cpp src/second_screen/guide_map.cpp \
//     $S/src/disc/{image,fst,sha1}.cpp -I$S/third_party/zstd/lib *.o -o second-screen-preview
#include "second_screen/guide_map.hpp"

#include <cstdio>
#include <exception>
#include <fstream>
#include <string>
#include <vector>

namespace {

std::uint32_t crc(const std::uint8_t* p, std::size_t n, std::uint32_t c = 0xffffffffu) {
    for (std::size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
    }
    return c;
}

void put32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) out.push_back(std::uint8_t(v >> s));
}

void chunk(std::vector<std::uint8_t>& out, const char* type, const std::vector<std::uint8_t>& body) {
    put32(out, std::uint32_t(body.size()));
    const std::size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), body.begin(), body.end());
    put32(out, crc(out.data() + start, out.size() - start) ^ 0xffffffffu);
}

// RGBA8 PNG with stored (uncompressed) deflate blocks.
void write_png(const std::string& path, const lm::second_screen::Image& img) {
    std::vector<std::uint8_t> raw;
    for (int y = 0; y < img.height; ++y) {
        raw.push_back(0);
        raw.insert(raw.end(), img.rgba.begin() + std::ptrdiff_t(y) * img.width * 4, img.rgba.begin() + std::ptrdiff_t(y + 1) * img.width * 4);
    }
    std::vector<std::uint8_t> z{0x78, 0x01};
    std::uint32_t a = 1, b = 0;
    for (const auto v : raw) a = (a + v) % 65521, b = (b + a) % 65521;
    for (std::size_t at = 0; at < raw.size() || at == 0;) {
        const std::size_t n = std::min<std::size_t>(65535, raw.size() - at);
        z.push_back(at + n == raw.size() ? 1 : 0);
        z.push_back(std::uint8_t(n)), z.push_back(std::uint8_t(n >> 8));
        z.push_back(std::uint8_t(~n)), z.push_back(std::uint8_t(~n >> 8));
        z.insert(z.end(), raw.begin() + std::ptrdiff_t(at), raw.begin() + std::ptrdiff_t(at + n));
        at += n;
        if (n == 0) break;
    }
    put32(z, b << 16 | a);
    std::vector<std::uint8_t> out{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    std::vector<std::uint8_t> header;
    put32(header, std::uint32_t(img.width));
    put32(header, std::uint32_t(img.height));
    header.insert(header.end(), {8, 6, 0, 0, 0});
    chunk(out, "IHDR", header);
    chunk(out, "IDAT", z);
    chunk(out, "IEND", {});
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s DISC OUT_DIR\n", argv[0]);
        return 2;
    }
    try {
        using namespace lm::second_screen;
        const GuideMap map(argv[1]);
        struct Sample {
            const char* name;
            int rid;
            float x, z;
            std::vector<int> cleared;
            int floor;  // -1: Luigi's
        };
        // Positions are inside each room's record box; cleared sets follow the game's order.
        const std::vector<Sample> samples{
            {"foyer-start", 2, 0, -185, {}, -1},
            {"parlor-area1", 35, 0, -2035, {2, 35, 33, 34, 24, 25}, -1},
            {"kitchen-area2", 8, -2963, -1785, {2, 35, 33, 34, 24, 25, 0, 1, 3, 4, 9, 10, 11, 12, 13, 14, 16}, -1},
            {"balcony-3f", 59, 775, -4140, {2, 35, 33, 34}, -1},
            {"view-b1", 2, 0, -150, {2}, 0},
            {"view-roof", 2, 0, -150, {2}, 4},
        };
        for (const auto& s : samples) {
            Status status;
            status.in_mansion = true;
            status.rid = s.rid;
            status.x = s.x;
            status.z = s.z;
            for (const int r : s.cleared) status.cleared.set(std::size_t(r));
            Image img;
            map.compose(status, s.floor < 0 ? map.floor_of(s.rid) : s.floor, img);
            const std::string path = std::string(argv[2]) + "/second-screen-" + s.name + ".png";
            write_png(path, img);
            std::printf("%s\n", path.c_str());
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "second-screen-preview: %s\n", e.what());
        return 1;
    }
    return 0;
}
