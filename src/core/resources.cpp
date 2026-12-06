#include "resources.h"
#include "png.h"
#include "zip.h"
#include <cstdio>
#include <cstring>

namespace bc {

namespace {

bool readFile(const std::string& path, std::vector<uint8_t>& out) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > 16 * 1024 * 1024) { fclose(f); return false; }
    out.resize((size_t)n);
    bool ok = fread(out.data(), 1, out.size(), f) == out.size();
    fclose(f);
    return ok;
}

bool loadPng(const bn::Zip& z, const char* name, Image& out) {
    std::vector<uint8_t> d;
    if (!z.extract(name, d)) return false;
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    if (!bn::decodePng(d.data(), d.size(), w, h, px)) return false;
    out.w = w;
    out.h = h;
    out.px = std::move(px);
    return true;
}

bool loadLevels(const bn::Zip& z, const char* prefix, int count, std::vector<uint8_t>* dst) {
    int found = 0;
    for (int i = 1; i <= count; i++) {
        char name[32];
        snprintf(name, sizeof name, "%s%02d.blm", prefix, i);
        std::vector<uint8_t> d;
        if (!z.extract(name, d) || d.size() < 260) continue;
        dst[i - 1].assign(d.begin() + 4, d.begin() + 4 + 256);
        found++;
    }
    return found == count;
}

bool loadFromMemory(const uint8_t* data, size_t len, Resources& r, std::string& err) {
    bn::Zip z;
    if (!z.open(data, len)) { err = "not a zip/jar"; return false; }

    // A .zip that contains the .jar: unpack and retry.
    std::string inner = z.findSuffix(".jar");
    if (!inner.empty()) {
        static std::vector<uint8_t> jar;
        if (!z.extract(inner.c_str(), jar)) { err = "cannot unpack " + inner; return false; }
        return loadFromMemory(jar.data(), jar.size(), r, err);
    }

    if (!loadPng(z, "tileset.png", r.tileset) || r.tileset.w < 128 || r.tileset.h < 96) {
        err = "tileset.png missing (not Bobby Carrot?)";
        return false;
    }
    const char* bobbyNames[7] = {"bobby_left.png", "bobby_right.png", "bobby_up.png", "bobby_down.png",
                                 "bobby_idle.png", "bobby_death.png", "bobby_fade.png"};
    for (int i = 0; i < 7; i++)
        if (!loadPng(z, bobbyNames[i], r.bobby[i])) {
            err = std::string("missing ") + bobbyNames[i];
            return false;
        }
    const char* convNames[4] = {"tile_conveyor_left.png", "tile_conveyor_right.png",
                                "tile_conveyor_up.png", "tile_conveyor_down.png"};
    for (int i = 0; i < 4; i++)
        if (!loadPng(z, convNames[i], r.conveyor[i])) {
            err = std::string("missing ") + convNames[i];
            return false;
        }
    if (!loadPng(z, "tile_finish.png", r.finish)) { err = "missing tile_finish.png"; return false; }
    if (!loadPng(z, "numbers.png", r.numbers)) { err = "missing numbers.png"; return false; }
    if (!loadPng(z, "hud.png", r.hud)) { err = "missing hud.png"; return false; }
    if (!loadPng(z, "title.png", r.title)) { err = "missing title.png"; return false; }
    if (!loadPng(z, "end.png", r.end)) { err = "missing end.png"; return false; }
    if (!loadPng(z, "logo.png", r.logo)) { err = "missing logo.png"; return false; }
    if (!loadPng(z, "blend.png", r.blend)) { err = "missing blend.png"; return false; }
    loadPng(z, "cleared.png", r.cleared);
    loadPng(z, "icon.png", r.icon);
    loadPng(z, "arrow_u.png", r.arrowUp);
    loadPng(z, "arrow_d.png", r.arrowDown);
    loadPng(z, "arrow_l.png", r.arrowLeft);
    loadPng(z, "arrow_r.png", r.arrowRight);

    if (!loadLevels(z, "normal", 30, r.normal)) { err = "normal levels missing"; return false; }
    if (!loadLevels(z, "egg", 20, r.egg)) { err = "easter-egg levels missing"; return false; }
    return true;
}

} // namespace

bool Resources::load(const std::string& path, std::string& err) {
    std::vector<uint8_t> data;
    if (!readFile(path, data)) { err = "cannot read " + path; return false; }
    return loadFromMemory(data.data(), data.size(), *this, err);
}

} // namespace bc
