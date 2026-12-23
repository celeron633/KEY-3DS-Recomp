// Compare whole-texture uploads with the software sampler, without an SDL device.
#include "video/internal.h"
#include "video/pica.h"

#include <cstdio>
#include <random>
#include <vector>

namespace pica {
uint32_t regs[REG_COUNT];
uint8_t *phys(uint32_t, uint32_t) { return nullptr; }
} // namespace pica

int main() {
    std::mt19937 rng(123);
    for (uint32_t format : {12u, 13u}) { // ETC1 and ETC1A4
        for (uint32_t width : {8u, 24u, 128u}) {
            pica::Texture t;
            t.format = format;
            t.width = width;
            t.height = 40;
            t.bytes = t.width * t.height / (format == 12 ? 2 : 1);
            std::vector<uint8_t> data(t.bytes), rgba(t.width * t.height * 4);
            for (auto &v : data) v = uint8_t(rng());
            t.data = data.data();
            pica::decode_texture(t, rgba.data());
            for (uint32_t y = 0; y < t.height; y++) {
                for (uint32_t x = 0; x < t.width; x++) {
                    float u = (x + 0.5f) / t.width, v = 1.0f - (y + 0.5f) / t.height;
                    auto expected = pica::sample_texture(t, u, v);
                    if (std::memcmp(&expected, &rgba[(y * t.width + x) * 4], 4)) {
                        std::fprintf(stderr, "texture format %u width %u mismatch at %u,%u\n", format, width, x, y);
                        return 1;
                    }
                }
            }
        }
    }
}
