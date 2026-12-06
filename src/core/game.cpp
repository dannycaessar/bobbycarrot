#include "game.h"
#include <algorithm>
#include <cstdio>

namespace bc {

namespace {
constexpr int SCR = 128;
constexpr uint32_t WHITE = 0xFFFFFFFFu;
constexpr uint32_t BLACK = 0xFF000000u;

int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
} // namespace

void Game::start(GameMode mode, int level, int totalTimeMs, int totalSteps) {
    mode_ = mode;
    level_ = level < 1 ? 1 : level > maxLevel(mode) ? maxLevel(mode) : level;
    totalTimeMs_ = totalTimeMs;
    totalSteps_ = totalSteps;
    resetLevel();
}

void Game::resetLevel() {
    const std::vector<uint8_t>& d = mode_ == MODE_EGG ? R_.egg[level_ - 1] : R_.normal[level_ - 1];
    if (d.size() == 256) std::copy(d.begin(), d.end(), map_);
    else std::fill(map_, map_ + 256, (uint8_t)0);

    remaining_ = 0;
    keys_[0] = keys_[1] = keys_[2] = 0;
    tx_ = ty_ = 8;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            uint8_t t = tile(x, y);
            if (t == 21) { tx_ = x; ty_ = y; }
            else if (mode_ == MODE_EGG ? t == 45 : t == 19) remaining_++;
        }
    px_ = tx_ * 16 + 8;
    py_ = ty_ * 16 + 8;
    dir_ = 3;
    animFrame_ = animCounter_ = idleCounter_ = 0;
    for (bool& b : held_) b = false;
    moveDir_ = -1;
    moveRemaining_ = 0;
    moveMidDone_ = false;
    steps_ = 0;
    lastStepDir_ = -1;
    attemptMs_ = 0;
    state_ = GS_PLAY;
    tickCount_ = 0;
    deathTick_ = 0;
    fadeTick_ = 0;
    completeReady_ = false;
    levelBannerTicks_ = 100;
}

void Game::setButton(int b, bool down) {
    if (b >= 0 && b < 4) held_[b] = down;
}

void Game::tick() {
    if (state_ == GS_DEAD) {
        deathTick_++;
        if (deathTick_ >= 40) {
            int tt = totalTimeMs_, ts = totalSteps_;
            resetLevel();
            totalTimeMs_ = tt;
            totalSteps_ = ts;
        }
        return;
    }
    if (state_ == GS_LEVELDONE) {
        if (!completeReady_) {
            fadeTick_++;
            if (fadeTick_ >= 36) completeReady_ = true;
        }
        return;
    }
    if (state_ != GS_PLAY) return;

    tickCount_++;
    attemptMs_ += 25;
    if (levelBannerTicks_ > 0) levelBannerTicks_--;

    if (moveDir_ >= 0) {
        updateMove();
        return;
    }
    idleCounter_++;

    if (startConveyorMove()) { updateMove(); return; }
    for (int d = 0; d < 4; d++)
        if (held_[d] && startMove(d)) { updateMove(); return; }
}

bool Game::startMove(int d) {
    if (moveDir_ >= 0 || d < 0 || d > 3) return false;
    int dx = d == 0 ? -1 : d == 1 ? 1 : 0;
    int dy = d == 2 ? -1 : d == 3 ? 1 : 0;
    int nx = tx_ + dx, ny = ty_ + dy;
    if (!passable(tx_, ty_, nx, ny, d)) return false;

    moveFromX_ = tx_;
    moveFromY_ = ty_;
    moveToX_ = nx;
    moveToY_ = ny;
    moveDir_ = d;
    dir_ = d;
    moveRemaining_ = 16;
    moveMidDone_ = false;
    animFrame_ = 0;
    animCounter_ = 0;
    if (d != lastStepDir_) {
        steps_++;
        lastStepDir_ = d;
    }
    return true;
}

bool Game::startConveyorMove() {
    uint8_t t = tile(tx_, ty_);
    if (t < 40 || t > 43) return false;
    int cd = t - 40;  // 40 left, 41 right, 42 up, 43 down
    for (int d = 0; d < 4; d++)
        if (d != cd && held_[d] && startMove(d)) return true;
    if (startMove(cd)) return true;
    for (int d = 0; d < 4; d++)
        if (held_[d] && startMove(d)) return true;
    return false;
}

bool Game::passable(int fromX, int fromY, int toX, int toY, int d) const {
    if (toX < 0 || toY < 0 || toX >= 16 || toY >= 16) return false;
    uint8_t t = tile(toX, toY);
    if (t < 18) return false;
    if (t == 46) return false;
    if (t == 33 && keys_[0] <= 0) return false;
    if (t == 35 && keys_[1] <= 0) return false;
    if (t == 37 && keys_[2] <= 0) return false;

    // Rotary stones: the border of the field shows from which side you may enter.
    switch (t) {
        case 24: if (!(d == 0 || d == 2)) return false; break;
        case 25: if (!(d == 1 || d == 2)) return false; break;
        case 26: if (!(d == 1 || d == 3)) return false; break;
        case 27: if (!(d == 0 || d == 3)) return false; break;
        case 28: if (!(d == 0 || d == 1)) return false; break;
        case 29: if (!(d == 2 || d == 3)) return false; break;
        default: break;
    }
    // ... and from which side you may leave the stone you are standing on.
    uint8_t f = tile(fromX, fromY);
    switch (f) {
        case 24: if (!(d == 1 || d == 3)) return false; break;
        case 25: if (!(d == 0 || d == 3)) return false; break;
        case 26: if (!(d == 0 || d == 2)) return false; break;
        case 27: if (!(d == 1 || d == 2)) return false; break;
        case 28: if (!(d == 0 || d == 1)) return false; break;
        case 29: if (!(d == 2 || d == 3)) return false; break;
        default: break;
    }
    // Do not enter a conveyor from its outgoing side.
    if (t == 40 && d == 1) return false;
    if (t == 41 && d == 0) return false;
    if (t == 42 && d == 3) return false;
    if (t == 43 && d == 2) return false;
    return true;
}

void Game::processLeave(int x, int y) {
    uint8_t t = tile(x, y);
    if (t == 45) {
        setTile(x, y, 46);
        if (remaining_ > 0) remaining_--;
    } else if (t == 30) {
        setTile(x, y, 31);
    } else if (t >= 24 && t <= 27) {
        setTile(x, y, (uint8_t)(t == 27 ? 24 : t + 1));
    } else if (t == 28) {
        setTile(x, y, 29);
    } else if (t == 29) {
        setTile(x, y, 28);
    }
}

void Game::processEnter(int x, int y) {
    uint8_t t = tile(x, y);
    if (t == 19) {
        setTile(x, y, 20);
        if (remaining_ > 0) remaining_--;
    } else if (t == 22) {
        toggleRed();
    } else if (t == 38) {
        toggleYellow();
    } else if (t == 32 || t == 34 || t == 36) {
        keys_[(t - 32) / 2]++;
        setTile(x, y, 18);
    } else if (t == 33 || t == 35 || t == 37) {
        int k = (t - 33) / 2;
        if (keys_[k] > 0) keys_[k]--;
        setTile(x, y, 18);
    } else if (t == 31) {
        state_ = GS_DEAD;
        deathTick_ = 0;
    } else if (t == 44 && remaining_ == 0) {
        state_ = GS_LEVELDONE;
        fadeTick_ = 0;
        completeReady_ = false;
    }
}

void Game::toggleRed() {
    for (int i = 0; i < 256; i++) {
        uint8_t t = map_[i];
        if (t == 22) map_[i] = 23;
        else if (t == 23) map_[i] = 22;
        else if (t >= 24 && t <= 27) map_[i] = (uint8_t)(t == 27 ? 24 : t + 1);
        else if (t == 28) map_[i] = 29;
        else if (t == 29) map_[i] = 28;
    }
}

void Game::toggleYellow() {
    for (int i = 0; i < 256; i++) {
        uint8_t t = map_[i];
        if (t == 38) map_[i] = 39;
        else if (t == 39) map_[i] = 38;
        else if (t == 40) map_[i] = 41;
        else if (t == 41) map_[i] = 40;
        else if (t == 42) map_[i] = 43;
        else if (t == 43) map_[i] = 42;
    }
}

void Game::updateMove() {
    if (moveDir_ == 0) px_--;
    else if (moveDir_ == 1) px_++;
    else if (moveDir_ == 2) py_--;
    else py_++;

    moveRemaining_--;
    animCounter_++;
    if ((animCounter_ & 1) == 0) animFrame_ = (animFrame_ + 1) & 7;

    if (moveRemaining_ == 8 && !moveMidDone_) {
        moveMidDone_ = true;
        processLeave(moveFromX_, moveFromY_);
        if (state_ != GS_PLAY) return;
        processEnter(moveToX_, moveToY_);
        if (state_ != GS_PLAY) return;
    }
    if (moveRemaining_ <= 0) {
        tx_ = moveToX_;
        ty_ = moveToY_;
        moveDir_ = -1;
        moveRemaining_ = 0;
        animFrame_ = 0;
    }
}

void Game::drawTile(Image& f, int id, int x, int y) {
    if (id == 44 && remaining_ == 0) {
        int frame = (tickCount_ / 6) & 3;
        blitSub(f, R_.finish, frame * 16, 0, 16, 16, x, y);
        return;
    }
    if (id >= 40 && id <= 43) {
        int frame = (tickCount_ / 6) & 3;
        blitSub(f, R_.conveyor[id - 40], frame * 16, 0, 16, 16, x, y);
        return;
    }
    if (id < 0 || id >= 48) {
        fillRect(f, x, y, 16, 16, BLACK);
        return;
    }
    blitSub(f, R_.tileset, (id % 8) * 16, (id / 8) * 16, 16, 16, x, y);
}

void Game::drawNumber(Image& f, int x, int y, int digit) {
    if (digit < 0 || digit > 9 || R_.numbers.w < 55) return;
    blitSub(f, R_.numbers, digit * 5, 0, 5, 8, x, y);
}

void Game::drawTime(Image& f, int x, int y, int ms) {
    int total = ms / 1000;
    int m = total / 60;
    int s = total % 60;
    if (m > 99) m = 99;
    drawNumber(f, x, y, m / 10);
    drawNumber(f, x + 6, y, m % 10);
    blitSub(f, R_.numbers, 50, 0, 5, 8, x + 12, y);
    drawNumber(f, x + 18, y, s / 10);
    drawNumber(f, x + 24, y, s % 10);
}

void Game::drawPlayer(Image& f, int camX, int camY) {
    const Image* sheet = nullptr;
    int frame = 0, fw = 18, offX = 9, offY = 17;

    if (state_ == GS_DEAD) {
        sheet = &R_.bobby[5];
        fw = 22;
        offX = 11;
        offY = 19;
        frame = std::min(7, deathTick_ / 5);
    } else if (state_ == GS_LEVELDONE) {
        sheet = &R_.bobby[6];
        frame = std::min(8, fadeTick_ / 4);
    } else if (moveDir_ >= 0) {
        sheet = &R_.bobby[dir_];
        frame = animFrame_ & 7;
    } else {
        sheet = &R_.bobby[4];
        fw = 18;
        frame = (idleCounter_ / 8) % 3;
    }
    if (!sheet || sheet->w < fw) return;
    int count = sheet->w / fw;
    if (count <= 0) return;
    frame %= count;
    blitSub(f, *sheet, frame * fw, 0, fw, sheet->h, px_ - offX - camX, py_ - offY - camY);
}

void Game::drawHud(Image& f, int camX, int camY) {
    (void)camX;
    (void)camY;
    drawTime(f, 2, 2, attemptMs_);

    if (mode_ == MODE_EGG) {
        blitSub(f, R_.hud, 14, 0, 9, 13, 117, 2);
        drawNumber(f, 103, 2, (remaining_ / 10) % 10);
        drawNumber(f, 109, 2, remaining_ % 10);
    } else {
        blitSub(f, R_.hud, 0, 0, 14, 13, 112, 2);
        drawNumber(f, 98, 2, (remaining_ / 10) % 10);
        drawNumber(f, 104, 2, remaining_ % 10);
    }

    if (mode_ == MODE_NORMAL) {
        static const uint32_t keyColor[3] = {0xFFC8C8C8u, 0xFFFFD000u, 0xFFE03030u};
        int y = 18;
        for (int k = 0; k < 3; k++) {
            if (keys_[k] <= 0) continue;
            fillRect(f, 114, y, 5, 7, keyColor[k]);
            drawNumber(f, 108, y - 1, keys_[k] % 10);
            y += 9;
        }
    }

    if (levelBannerTicks_ > 0) {
        char buf[24];
        snprintf(buf, sizeof buf, "LEVEL %d", level_);
        int w = textWidth(buf, 1);
        drawTextShadow(f, (SCR - w) / 2, 54, buf, WHITE, 1);
    }
}

void Game::render(Image& frame) {
    fillRect(frame, 0, 0, SCR, SCR, BLACK);
    int camX = clamp(px_ - 64, 0, 128);
    int camY = clamp(py_ - 64, 0, 128);
    int x0 = camX / 16, x1 = (camX + 127) / 16;
    int y0 = camY / 16, y1 = (camY + 127) / 16;
    for (int ty = y0; ty <= y1; ty++)
        for (int tx = x0; tx <= x1; tx++)
            drawTile(frame, tile(tx, ty), tx * 16 - camX, ty * 16 - camY);

    drawPlayer(frame, camX, camY);
    drawHud(frame, camX, camY);
}

} // namespace bc
