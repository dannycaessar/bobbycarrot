// Random play through every level and the whole app under ASan/UBSan.
#include "../src/core/app.h"
#include "../src/core/game.h"
#include "../src/core/resources.h"
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace bc;

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s jar\n", argv[0]); return 1; }
    Resources r;
    std::string err;
    if (!r.load(argv[1], err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }

    srand(1);
    long ticks = 0;
    Image frame(128, 128);
    for (int m = 0; m < 2; m++) {
        GameMode mode = m == 0 ? MODE_NORMAL : MODE_EGG;
        for (int lvl = 1; lvl <= Game::maxLevel(mode); lvl++) {
            Game g(r);
            g.start(mode, lvl);
            int held = 0;
            for (int t = 0; t < 4000; t++) {
                if (rand() % 7 == 0) {
                    int d = rand() % 4;
                    if (held & (1 << d)) { g.setButton(d, false); held &= ~(1 << d); }
                    else { g.setButton(d, true); held |= 1 << d; }
                }
                g.tick();
                if (t % 97 == 0) g.render(frame);
                ticks++;
                if (g.completeReady()) break;
            }
        }
    }

    App app(r, "build/fuzz.sav");
    for (int t = 0; t < 20000; t++) {
        int b = rand() % BTN_COUNT;
        if (rand() % 3 == 0) app.setButton((Button)b, rand() % 2);
        app.update(25);
        if (t % 50 == 0) app.render();
        ticks++;
        if (app.exitRequested()) break;
    }
    printf("ok: %ld ticks\n", ticks);
    return 0;
}
