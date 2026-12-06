#pragma once
// Small software image used by the game and both front ends.
#include <cstdint>
#include <string>
#include <vector>

namespace bc {

struct Image {
    int w = 0, h = 0;
    std::vector<uint32_t> px;  // ARGB8888

    Image() {}
    Image(int w_, int h_, uint32_t fill = 0) : w(w_), h(h_), px((size_t)(w_ > 0 ? w_ : 0) * (h_ > 0 ? h_ : 0), fill) {}
    inline uint32_t& at(int x, int y) { return px[(size_t)y * w + x]; }
    inline uint32_t at(int x, int y) const { return px[(size_t)y * w + x]; }
};

inline uint32_t argb(uint8_t a, uint8_t r, uint8_t g, uint8_t b) {
    return ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

inline uint16_t to565(uint32_t c) {
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

void fillRect(Image& dst, int x, int y, int w, int h, uint32_t color);
// Copy source pixels with alpha > 127 (the original sprites are mostly 1-bit alpha).
void blit(Image& dst, const Image& src, int x, int y);
void blitSub(Image& dst, const Image& src, int sx, int sy, int sw, int sh, int x, int y);
// Nearest-neighbour; used by the Lilka front end.
void blitScaled(Image& dst, const Image& src, int x, int y, int dw, int dh);

int textWidth(const std::string& s, int scale = 1);
void drawText(Image& dst, int x, int y, const std::string& s, uint32_t color, int scale = 1);
// Text with a 1px (or `scale`px) black shadow, easier to read on busy backgrounds.
void drawTextShadow(Image& dst, int x, int y, const std::string& s, uint32_t color, int scale = 1);

} // namespace bc
