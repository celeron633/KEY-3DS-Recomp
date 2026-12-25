#include "platform/font.h"
#include "common/log.h"

#include <algorithm>
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H

void platform::rasterize_font(uint16_t first, std::span<Glyph> glyphs) {
    FcPattern *query = FcNameParse(reinterpret_cast<const FcChar8 *>("sans-serif:lang=en:scalable=true"));
    if (!query) fatal("Cannot initialize font query");
    FcConfigSubstitute(nullptr, query, FcMatchPattern);
    FcDefaultSubstitute(query);
    FcResult result;
    FcPattern *match = FcFontMatch(nullptr, query, &result);
    FcPatternDestroy(query);
    FcChar8 *path = nullptr;
    if (!match || FcPatternGetString(match, FC_FILE, 0, &path) != FcResultMatch)
        fatal("Install a sans-serif font for the shared font");
    int index = 0;
    FcPatternGetInteger(match, FC_INDEX, 0, &index);
    FT_Library library;
    FT_Face face;
    if (FT_Init_FreeType(&library) || FT_New_Face(library, reinterpret_cast<const char *>(path), index, &face) ||
        FT_Set_Pixel_Sizes(face, 0, 19))
        fatal("Cannot initialize shared font");
    FcPatternDestroy(match);
    for (size_t i = 0; i < glyphs.size(); ++i) {
        if (FT_Load_Char(face, first + i, FT_LOAD_RENDER | FT_LOAD_NO_BITMAP))
            fatal("Cannot rasterize shared font U+%04x", unsigned(first + i));
        auto slot = face->glyph;
        const auto &bitmap = slot->bitmap;
        auto &glyph = glyphs[i];
        glyph.advance = uint8_t(std::clamp<FT_Pos>((slot->advance.x + 32) >> 6, 1, 24));
        glyph.alpha.fill(0);
        for (int y = 0; y < int(bitmap.rows); ++y) {
            int row = 19 - slot->bitmap_top + y;
            if (row < 0 || row >= 24) continue;
            for (int x = 0; x < int(bitmap.width); ++x) {
                int col = slot->bitmap_left + x;
                if (col >= 0 && col < 24) glyph.alpha[row * 24 + col] = bitmap.buffer[y * bitmap.pitch + x] >> 4;
            }
        }
    }
    FT_Done_Face(face);
    FT_Done_FreeType(library);
}
