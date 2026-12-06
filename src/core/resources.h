#pragma once
// Reads everything the game needs from the player's BobbyCarrot.jar.
#include "image.h"
#include <string>
#include <vector>

namespace bc {

struct Resources {
    Image logo, title, end, cleared, blend, icon;
    Image tileset, hud, numbers;
    Image bobby[7];       // 0 left, 1 right, 2 up, 3 down, 4 idle, 5 death, 6 fade
    Image conveyor[4];    // left, right, up, down
    Image finish;
    Image arrowUp, arrowDown, arrowLeft, arrowRight;

    std::vector<uint8_t> normal[30];  // 256-byte tile maps (4-byte file header skipped)
    std::vector<uint8_t> egg[20];

    bool load(const std::string& path, std::string& err);
};

} // namespace bc
