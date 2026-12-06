#pragma once
// Bobby Carrot gameplay: 16x16 tile map, grid movement, carrots/eggs, keys,
// traps, conveyors, rotary stones, switches and the 128x128 screen.
#include "image.h"
#include "resources.h"
#include <cstdint>
#include <vector>

namespace bc {

enum GameMode { MODE_NORMAL = 0, MODE_EGG = 1 };
enum GameState { GS_PLAY, GS_DEAD, GS_LEVELDONE };

class Game {
public:
    explicit Game(const Resources& r) : R_(r) {}

    // level is 1-based. totalTime/totalSteps are the values accumulated on
    // previous levels (the HUD shows only the current attempt).
    void start(GameMode mode, int level, int totalTimeMs = 0, int totalSteps = 0);
    void setButton(int b, bool down);  // 0 left, 1 right, 2 up, 3 down (A/B/Start stay in App)
    void tick();                       // one 25 ms step, like the original TimerTask
    void render(Image& frame);

    GameMode mode() const { return mode_; }
    int level() const { return level_; }
    GameState state() const { return state_; }
    bool completeReady() const { return state_ == GS_LEVELDONE && completeReady_; }
    int remaining() const { return remaining_; }
    int levelTimeMs() const { return attemptMs_; }
    int steps() const { return steps_; }
    int tileX() const { return tx_; }
    int tileY() const { return ty_; }
    int totalTimeMs() const { return totalTimeMs_; }
    int totalSteps() const { return totalSteps_; }
    static int maxLevel(GameMode m) { return m == MODE_EGG ? 20 : 30; }

private:
    const Resources& R_;
    GameMode mode_ = MODE_NORMAL;
    int level_ = 1;
    GameState state_ = GS_PLAY;

    uint8_t map_[256] = {};
    int tx_ = 0, ty_ = 0;   // current tile
    int px_ = 0, py_ = 0;   // pixel centre
    int dir_ = 3;           // 0 left, 1 right, 2 up, 3 down
    int animFrame_ = 0, animCounter_ = 0, idleCounter_ = 0;

    bool held_[4] = {};
    int moveDir_ = -1;
    int moveFromX_ = 0, moveFromY_ = 0, moveToX_ = 0, moveToY_ = 0;
    int moveRemaining_ = 0;
    bool moveMidDone_ = false;

    int remaining_ = 0;
    int keys_[3] = {};
    int steps_ = 0;
    int lastStepDir_ = -1;
    int attemptMs_ = 0;
    int totalTimeMs_ = 0, totalSteps_ = 0;

    int tickCount_ = 0;
    int deathTick_ = 0;
    int fadeTick_ = 0;
    bool completeReady_ = false;
    int levelBannerTicks_ = 0;

    void resetLevel();
    void updateMove();
    bool startMove(int dir);
    bool startConveyorMove();
    bool passable(int fromX, int fromY, int toX, int toY, int dir) const;
    void processLeave(int x, int y);
    void processEnter(int x, int y);
    void toggleRed();
    void toggleYellow();
    uint8_t tile(int x, int y) const { return map_[y * 16 + x]; }
    void setTile(int x, int y, uint8_t v) { map_[y * 16 + x] = v; }

    void drawTile(Image& f, int id, int x, int y);
    void drawNumber(Image& f, int x, int y, int digit);
    void drawTime(Image& f, int x, int y, int ms);
    void drawHud(Image& f, int camX, int camY);
    void drawPlayer(Image& f, int camX, int camY);
};

} // namespace bc
