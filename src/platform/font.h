#pragma once
#include <array>
#include <cstdint>
#include <span>

namespace platform {
struct Glyph {
    uint8_t advance;
    std::array<uint8_t, 24 * 24> alpha;
};
void rasterize_font(uint16_t first, std::span<Glyph> glyphs);
} // namespace platform
