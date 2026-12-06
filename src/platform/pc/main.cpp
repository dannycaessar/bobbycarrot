// PC harness: loads the player's jar, optionally plays a button script and writes
// PPM frames, or renders every level. Build with `make`.
#include "../../core/app.h"
#include "../../core/game.h"
#include "../../core/resources.h"
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace bc;

static void writePpm(const Image& img, const std::string& path) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", img.w, img.h);
    for (uint32_t c : img.px) {
        uint8_t rgb[3] = {(uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static int buttonFromChar(char c) {
    switch (c) {
        case 'L': case 'l': return BTN_LEFT;
        case 'R': case 'r': return BTN_RIGHT;
        case 'U': case 'u': return BTN_UP;
        case 'D': case 'd': return BTN_DOWN;
        case 'A': case 'a': return BTN_A;
        case 'B': case 'b': return BTN_B;
        case 'T': case 't': case 'S': case 's': return BTN_START;
        default: return -1;
    }
}

static int preview(const std::string& jar, const std::string& outdir) {
    Resources r;
    std::string err;
    if (!r.load(jar, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    Image f(128, 128);
    for (int m = 0; m < 2; m++) {
        GameMode mode = m == 0 ? MODE_NORMAL : MODE_EGG;
        int count = Game::maxLevel(mode);
        for (int lvl = 1; lvl <= count; lvl++) {
            Game g(r);
            g.start(mode, lvl);
            for (int i = 0; i < 110; i++) g.tick();
            g.render(f);
            char name[64];
            snprintf(name, sizeof name, "%s/%s%02d.ppm", outdir.c_str(), mode == MODE_EGG ? "egg" : "normal", lvl);
            writePpm(f, name);
            printf("%s%02d remaining=%d\n", mode == MODE_EGG ? "egg" : "normal", lvl, g.remaining());
        }
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <BobbyCarrot.jar> [outdir] [script] [save]\n", argv[0]);
        fprintf(stderr, "       %s --preview <BobbyCarrot.jar> <outdir>\n", argv[0]);
        fprintf(stderr, "script: tokens like A1 U40 B1; U/D/L/R direction, A, B, T=start\n");
        return 1;
    }
    if (strcmp(argv[1], "--preview") == 0 && argc >= 4) return preview(argv[2], argv[3]);

    Resources r;
    std::string err;
    if (!r.load(argv[1], err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }

    std::string outdir = argc > 2 ? argv[2] : "";
    std::string script = argc > 3 ? argv[3] : "";
    std::string savePath = argc > 4 ? argv[4] : "bobby.sav";

    App app(r, savePath);
    int frame = 0;
    auto shot = [&]() {
        app.render();
        if (!outdir.empty()) {
            char path[512];
            snprintf(path, sizeof path, "%s/f%04d.ppm", outdir.c_str(), frame);
            writePpm(app.frame(), path);
        }
        frame++;
    };

    if (script.empty()) {
        shot();
        return 0;
    }

    for (size_t p = 0; p < script.size();) {
        while (p < script.size() && script[p] == ' ') p++;
        if (p >= script.size()) break;
        char c = script[p++];
        int n = 0;
        while (p < script.size() && isdigit((unsigned char)script[p])) n = n * 10 + (script[p++] - '0');
        if (n <= 0) n = 1;
        int b = buttonFromChar(c);
        for (int i = 0; i < n; i++) {
            if (b >= 0 && i == 0) app.setButton((Button)b, true);
            app.update(25);
            shot();
            if (b >= 0 && i == n - 1) app.setButton((Button)b, false);
        }
    }
    printf("%d frames, level %d tile (%d,%d) remaining %d state %d ready %d time %d ms\n", frame,
           app.game().level(), app.game().tileX(), app.game().tileY(), app.game().remaining(),
           (int)app.game().state(), (int)app.game().completeReady(), app.game().levelTimeMs());
    return 0;
}
