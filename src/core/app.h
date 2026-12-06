#pragma once
// Menus, save file and the 128x128 screen. The platform only feeds buttons/time
// and scales the resulting image.
#include "game.h"
#include "resources.h"
#include <cstdint>
#include <string>
#include <vector>

namespace bc {

enum Button { BTN_LEFT, BTN_RIGHT, BTN_UP, BTN_DOWN, BTN_A, BTN_B, BTN_START, BTN_COUNT };

struct Progress {
    int32_t level = 0;
    int32_t totalTimeMs = 0;
    int32_t totalSteps = 0;
};

struct SaveFile {
    uint32_t magic = 0x42434152;  // "BCAR"
    int32_t version = 1;
    Progress normal, egg;
    int32_t bestTimeMs[30] = {};
    int32_t bestSteps[30] = {};
    int32_t bestEggTimeMs[20] = {};
    int32_t bestEggSteps[20] = {};
    char name[7] = "PLAYER";
};

class App {
public:
    App(const Resources& r, const std::string& savePath);
    void setButton(Button b, bool down);
    void update(uint32_t ms);
    void render();
    const Image& frame() const { return frame_; }
    bool exitRequested() const { return exit_; }
    Game& game() { return game_; }

private:
    enum State {
        ST_TITLE, ST_MENU, ST_MODESELECT, ST_LOADSELECT, ST_MANUAL, ST_CREDITS,
        ST_PLAY, ST_PAUSE, ST_LEVELDONE, ST_END, ST_TOP10, ST_TOPLEVELS
    };

    const Resources& R_;
    std::string savePath_;
    SaveFile save_;
    Game game_;
    Image frame_;
    State state_ = ST_TITLE;
    State returnState_ = ST_MENU;
    bool exit_ = false;

    uint32_t acc_ = 0;
    bool down_[BTN_COUNT] = {};
    bool pressed_[BTN_COUNT] = {};

    int menuSel_ = 0, pauseSel_ = 0, modeSel_ = 0, loadSel_ = 0, scroll_ = 0;
    std::vector<std::string> items_, lines_;
    int levelDoneLevel_ = 1, levelDoneTime_ = 0, levelDoneSteps_ = 0;

    bool took(Button b);
    bool anySave() const;
    void loadSave();
    void save();
    void tick();
    void openMenu();
    void openTop10();
    void openTopLevels();
    void openManual(State back);
    void openCredits(State back);
    void startNew(GameMode m);
    void loadMode(GameMode m);
    void startLevel();
    void finishLevel();
    void setItems(const std::vector<std::string>& v);
    void wrapText(const std::string& text, int maxChars);

    void drawBackground();
    void drawMenu(const char* title, const std::string& footer);
    void drawTitle();
    void drawEnd();
    void drawPause();
    void drawLevelDone();
    void drawTextPage(const char* title);
    void drawTop();
};

} // namespace bc
