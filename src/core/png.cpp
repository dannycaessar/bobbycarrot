#include "png.h"
#include "zip.h"
#include <cstdlib>

namespace bn {

namespace {
uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

int paeth(int a, int b, int c) {
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    if (pa <= pb && pa <= pc) return a;
    return pb <= pc ? b : c;
}
} // namespace

bool decodePng(const uint8_t* d, size_t len, int& w, int& h, std::vector<uint32_t>& out) {
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (len < 8) return false;
    for (int i = 0; i < 8; i++)
        if (d[i] != sig[i]) return false;
    size_t pos = 8;
    int depth = 0, ctype = -1;
    std::vector<uint8_t> idat;
    uint32_t pal[256];
    for (int i = 0; i < 256; i++) pal[i] = 0xFF000000;
    int trnsGray = -1, trnsR = -1, trnsG = -1, trnsB = -1;
    w = h = 0;
    while (pos + 12 <= len) {
        uint32_t n = be32(d + pos);
        const uint8_t* type = d + pos + 4;
        const uint8_t* c = d + pos + 8;
        if (n > len - pos - 12) return false;
        auto is = [&](const char* t) { return type[0] == t[0] && type[1] == t[1] && type[2] == t[2] && type[3] == t[3]; };
        if (is("IHDR") && n >= 13) {
            w = (int)be32(c);
            h = (int)be32(c + 4);
            depth = c[8];
            ctype = c[9];
            if (c[12] != 0) return false;  // interlaced
        } else if (is("PLTE")) {
            for (uint32_t i = 0; i < n / 3 && i < 256; i++)
                pal[i] = 0xFF000000 | (uint32_t)c[i * 3] << 16 | (uint32_t)c[i * 3 + 1] << 8 | c[i * 3 + 2];
        } else if (is("tRNS")) {
            if (ctype == 3) {
                for (uint32_t i = 0; i < n && i < 256; i++) pal[i] = (pal[i] & 0xFFFFFF) | (uint32_t)c[i] << 24;
            } else if (ctype == 0 && n >= 2) {
                trnsGray = c[0] << 8 | c[1];
            } else if (ctype == 2 && n >= 6) {
                trnsR = c[0] << 8 | c[1];
                trnsG = c[2] << 8 | c[3];
                trnsB = c[4] << 8 | c[5];
            }
        } else if (is("IDAT")) {
            idat.insert(idat.end(), c, c + n);
        } else if (is("IEND")) {
            break;
        }
        pos += 12 + n;
    }
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || idat.size() < 2) return false;
    if (depth != 1 && depth != 2 && depth != 4 && depth != 8) return false;
    int ch;
    switch (ctype) {
        case 0: ch = 1; break;
        case 2: ch = 3; break;
        case 3: ch = 1; break;
        case 4: ch = 2; break;
        case 6: ch = 4; break;
        default: return false;
    }
    if (depth < 8 && ch != 1) return false;
    int bitsPP = ch * depth;
    size_t stride = ((size_t)w * bitsPP + 7) / 8;
    int bpp = (bitsPP + 7) / 8;
    std::vector<uint8_t> raw;
    // skip the 2-byte zlib header; the Adler checksum is ignored
    if (!inflate(idat.data() + 2, idat.size() - 2, raw, (stride + 1) * h)) return false;
    if (raw.size() < (stride + 1) * h) return false;
    std::vector<uint8_t> prev(stride, 0), cur(stride);
    out.assign((size_t)w * h, 0);
    for (int y = 0; y < h; y++) {
        const uint8_t* r = raw.data() + y * (stride + 1);
        int f = r[0];
        for (size_t i = 0; i < stride; i++) {
            int x = r[1 + i];
            int a = i >= (size_t)bpp ? cur[i - bpp] : 0;
            int b = prev[i];
            int c = i >= (size_t)bpp ? prev[i - bpp] : 0;
            switch (f) {
                case 1: x += a; break;
                case 2: x += b; break;
                case 3: x += (a + b) >> 1; break;
                case 4: x += paeth(a, b, c); break;
                default: break;
            }
            cur[i] = (uint8_t)x;
        }
        uint32_t* o = out.data() + (size_t)y * w;
        for (int x = 0; x < w; x++) {
            if (depth < 8) {
                int bit = x * depth;
                int v = (cur[bit >> 3] >> (8 - depth - (bit & 7))) & ((1 << depth) - 1);
                if (ctype == 3) {
                    o[x] = pal[v];
                } else {
                    int g = v * 255 / ((1 << depth) - 1);
                    o[x] = (v == trnsGray ? 0u : 0xFF000000u) | (uint32_t)g * 0x010101u;
                }
                continue;
            }
            const uint8_t* p = cur.data() + x * ch;
            switch (ctype) {
                case 0: o[x] = (p[0] == trnsGray ? 0u : 0xFF000000u) | (uint32_t)p[0] * 0x010101u; break;
                case 2:
                    o[x] = ((p[0] == trnsR && p[1] == trnsG && p[2] == trnsB) ? 0u : 0xFF000000u) |
                           (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
                    break;
                case 3: o[x] = pal[p[0]]; break;
                case 4: o[x] = (uint32_t)p[1] << 24 | (uint32_t)p[0] * 0x010101u; break;
                case 6: o[x] = (uint32_t)p[3] << 24 | (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]; break;
            }
        }
        prev.swap(cur);
    }
    return true;
}

} // namespace bn
