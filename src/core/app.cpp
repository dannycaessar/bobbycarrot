#include "app.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace bc {

namespace {

constexpr uint32_t WHITE = 0xFFFFFFFFu;
constexpr uint32_t BG = 0xFF0A1424u;
constexpr uint32_t BAR = 0xFF124A9Cu;
constexpr uint32_t DIM = 0xFFA8C0E0u;
constexpr uint32_t SEL = 0xFF2C62C0u;

std::string fmtTime(int ms) {
    int total = ms / 1000;
    int m = total / 60;
    int s = total % 60;
    if (m > 99) m = 99;
    char b[16];
    snprintf(b, sizeof b, "%02d:%02d", m, s);
    return b;
}

std::string fmtLine(const char* prefix, int level, int ms, int steps) {
    char b[48];
    snprintf(b, sizeof b, "%s%02d  %s  %d", prefix, level, fmtTime(ms).c_str(), steps);
    return b;
}

} // namespace

App::App(const Resources& r, const std::string& savePath) : R_(r), savePath_(savePath), game_(r) {
    loadSave();
    frame_ = Image(128, 128, 0);
    openMenu();
    state_ = ST_TITLE;
}

bool App::took(Button b) {
    if (pressed_[b]) { pressed_[b] = false; return true; }
    return false;
}

void App::setButton(Button b, bool down) {
    if (down && !down_[b]) pressed_[b] = true;
    down_[b] = down;
    if (b == BTN_LEFT) game_.setButton(0, down);
    else if (b == BTN_RIGHT) game_.setButton(1, down);
    else if (b == BTN_UP) game_.setButton(2, down);
    else if (b == BTN_DOWN) game_.setButton(3, down);
}

void App::loadSave() {
    FILE* f = fopen(savePath_.c_str(), "rb");
    if (!f) return;
    SaveFile t;
    if (fread(&t, 1, sizeof t, f) == sizeof t && t.magic == SaveFile().magic && t.version == 1) save_ = t;
    fclose(f);
}

void App::save() {
    FILE* f = fopen(savePath_.c_str(), "wb");
    if (!f) return;
    fwrite(&save_, 1, sizeof save_, f);
    fclose(f);
}

bool App::anySave() const { return save_.normal.level > 0 || save_.egg.level > 0; }

void App::update(uint32_t ms) {
    acc_ += ms;
    if (acc_ > 250) acc_ = 250;  // after a stall, do not race through many game ticks
    int budget = 10;
    while (acc_ >= 25 && budget-- > 0) {
        acc_ -= 25;
        tick();
    }
}

void App::openMenu() {
    items_.clear();
    if (anySave()) items_.push_back("LOAD GAME");
    items_.push_back("NEW GAME");
    items_.push_back("TOP 10 TIMES");
    items_.push_back("TOP LEVEL TIMES");
    items_.push_back("MANUAL");
    items_.push_back("CREDITS");
    items_.push_back("QUIT");
    menuSel_ = 0;
    state_ = ST_MENU;
}

void App::tick() {
    switch (state_) {
        case ST_TITLE:
            if (took(BTN_A) || took(BTN_START)) openMenu();
            break;

        case ST_MENU: {
            int n = (int)items_.size();
            if (n > 0) {
                if (took(BTN_UP)) menuSel_ = (menuSel_ + n - 1) % n;
                if (took(BTN_DOWN)) menuSel_ = (menuSel_ + 1) % n;
                if (took(BTN_A) || took(BTN_START)) {
                    const std::string it = items_[menuSel_];
                    if (it == "LOAD GAME") {
                        if (save_.normal.level > 0 && save_.egg.level > 0) {
                            items_ = {"CARROT HARVEST", "EASTER EGGS", "BACK"};
                            loadSel_ = 0;
                            state_ = ST_LOADSELECT;
                        } else {
                            loadMode(save_.normal.level > 0 ? MODE_NORMAL : MODE_EGG);
                        }
                    } else if (it == "NEW GAME") {
                        items_ = {"CARROT HARVEST", "EASTER EGGS", "BACK"};
                        modeSel_ = 0;
                        state_ = ST_MODESELECT;
                    } else if (it == "TOP 10 TIMES") {
                        openTop10();
                    } else if (it == "TOP LEVEL TIMES") {
                        openTopLevels();
                    } else if (it == "MANUAL") {
                        openManual(ST_MENU);
                    } else if (it == "CREDITS") {
                        openCredits(ST_MENU);
                    } else if (it == "QUIT") {
                        exit_ = true;
                    }
                }
            }
            if (took(BTN_B)) state_ = ST_TITLE;
            break;
        }

        case ST_MODESELECT: {
            int n = (int)items_.size();
            if (took(BTN_UP)) modeSel_ = (modeSel_ + n - 1) % n;
            if (took(BTN_DOWN)) modeSel_ = (modeSel_ + 1) % n;
            if (took(BTN_A) || took(BTN_START)) {
                if (modeSel_ == 0) startNew(MODE_NORMAL);
                else if (modeSel_ == 1) startNew(MODE_EGG);
                else openMenu();
            }
            if (took(BTN_B)) openMenu();
            break;
        }

        case ST_LOADSELECT: {
            int n = (int)items_.size();
            if (took(BTN_UP)) loadSel_ = (loadSel_ + n - 1) % n;
            if (took(BTN_DOWN)) loadSel_ = (loadSel_ + 1) % n;
            if (took(BTN_A) || took(BTN_START)) {
                if (loadSel_ == 0) loadMode(MODE_NORMAL);
                else if (loadSel_ == 1) loadMode(MODE_EGG);
                else openMenu();
            }
            if (took(BTN_B)) openMenu();
            break;
        }

        case ST_MANUAL:
        case ST_CREDITS:
        case ST_TOP10:
        case ST_TOPLEVELS: {
            int maxScroll = std::max(0, (int)lines_.size() - 8);
            if (took(BTN_UP) && scroll_ > 0) scroll_--;
            if (took(BTN_DOWN) && scroll_ < maxScroll) scroll_++;
            if (took(BTN_A) || took(BTN_B) || took(BTN_START)) {
                if (state_ == ST_TOP10 || state_ == ST_TOPLEVELS) openMenu();
                else state_ = returnState_;
            }
            break;
        }

        case ST_PLAY: {
            if (took(BTN_START) || took(BTN_B)) {
                pauseSel_ = 0;
                state_ = ST_PAUSE;
                break;
            }
            game_.tick();
            if (game_.completeReady()) finishLevel();
            break;
        }

        case ST_PAUSE: {
            items_ = {"CONTINUE", "RESTART LEVEL", "HELP", "QUIT TO TITLE"};
            int n = (int)items_.size();
            if (took(BTN_UP)) pauseSel_ = (pauseSel_ + n - 1) % n;
            if (took(BTN_DOWN)) pauseSel_ = (pauseSel_ + 1) % n;
            if (took(BTN_B)) state_ = ST_PLAY;
            if (took(BTN_A) || took(BTN_START)) {
                if (pauseSel_ == 0) {
                    state_ = ST_PLAY;
                } else if (pauseSel_ == 1) {
                    Progress& p = game_.mode() == MODE_EGG ? save_.egg : save_.normal;
                    p.level = game_.level();
                    p.totalTimeMs = game_.totalTimeMs();
                    p.totalSteps = game_.totalSteps();
                    save();
                    game_.start(game_.mode(), game_.level(), game_.totalTimeMs(), game_.totalSteps());
                    state_ = ST_PLAY;
                } else if (pauseSel_ == 2) {
                    openManual(ST_PAUSE);
                } else {
                    Progress& p = game_.mode() == MODE_EGG ? save_.egg : save_.normal;
                    p.level = game_.level();
                    p.totalTimeMs = game_.totalTimeMs();
                    p.totalSteps = game_.totalSteps();
                    save();
                    openMenu();
                }
            }
            break;
        }

        case ST_LEVELDONE:
            if (took(BTN_A) || took(BTN_START)) startLevel();
            break;

        case ST_END:
            if (took(BTN_A) || took(BTN_START) || took(BTN_B)) state_ = ST_TITLE;
            break;
    }
    for (bool& p : pressed_) p = false;
}

void App::startNew(GameMode m) {
    Progress& p = m == MODE_EGG ? save_.egg : save_.normal;
    p.level = 1;
    p.totalTimeMs = 0;
    p.totalSteps = 0;
    save();
    game_.start(m, 1, 0, 0);
    state_ = ST_PLAY;
}

void App::loadMode(GameMode m) {
    Progress& p = m == MODE_EGG ? save_.egg : save_.normal;
    if (p.level <= 0) { openMenu(); return; }
    game_.start(m, p.level, p.totalTimeMs, p.totalSteps);
    state_ = ST_PLAY;
}

void App::startLevel() {
    Progress& p = game_.mode() == MODE_EGG ? save_.egg : save_.normal;
    if (p.level <= 0 || p.level > Game::maxLevel(game_.mode())) {
        state_ = ST_END;
        return;
    }
    game_.start(game_.mode(), p.level, p.totalTimeMs, p.totalSteps);
    state_ = ST_PLAY;
}

void App::finishLevel() {
    int lvl = game_.level();
    int time = game_.levelTimeMs();
    int steps = game_.steps();
    bool egg = game_.mode() == MODE_EGG;
    Progress& p = egg ? save_.egg : save_.normal;
    int32_t* bt = egg ? save_.bestEggTimeMs : save_.bestTimeMs;
    int32_t* bs = egg ? save_.bestEggSteps : save_.bestSteps;
    int idx = lvl - 1;
    int max = Game::maxLevel(game_.mode());
    if (idx >= 0 && idx < max) {
        if (bt[idx] == 0 || time < bt[idx] || (time == bt[idx] && steps < bs[idx])) {
            bt[idx] = time;
            bs[idx] = steps;
        }
    }
    p.totalTimeMs += time;
    p.totalSteps += steps;
    levelDoneLevel_ = lvl;
    levelDoneTime_ = time;
    levelDoneSteps_ = steps;
    if (lvl >= max) {
        p.level = 0;
        save();
        state_ = ST_END;
    } else {
        p.level = lvl + 1;
        save();
        state_ = ST_LEVELDONE;
    }
}

void App::openTop10() {
    struct Entry { int time, steps, level; bool egg; };
    std::vector<Entry> v;
    for (int i = 0; i < 30; i++)
        if (save_.bestTimeMs[i] > 0) v.push_back({save_.bestTimeMs[i], save_.bestSteps[i], i + 1, false});
    for (int i = 0; i < 20; i++)
        if (save_.bestEggTimeMs[i] > 0) v.push_back({save_.bestEggTimeMs[i], save_.bestEggSteps[i], i + 1, true});
    std::sort(v.begin(), v.end(), [](const Entry& a, const Entry& b) {
        if (a.time != b.time) return a.time < b.time;
        return a.steps < b.steps;
    });
    lines_.clear();
    if (v.empty()) lines_.push_back("NO TIMES YET");
    for (size_t i = 0; i < v.size() && i < 10; i++)
        lines_.push_back(fmtLine(v[i].egg ? "E" : "N", v[i].level, v[i].time, v[i].steps));
    scroll_ = 0;
    state_ = ST_TOP10;
}

void App::openTopLevels() {
    lines_.clear();
    for (int i = 0; i < 30; i++) {
        if (save_.bestTimeMs[i] > 0) lines_.push_back(fmtLine("N", i + 1, save_.bestTimeMs[i], save_.bestSteps[i]));
        else lines_.push_back(fmtLine("N", i + 1, 0, 0));
    }
    for (int i = 0; i < 20; i++) {
        if (save_.bestEggTimeMs[i] > 0) lines_.push_back(fmtLine("E", i + 1, save_.bestEggTimeMs[i], save_.bestEggSteps[i]));
        else lines_.push_back(fmtLine("E", i + 1, 0, 0));
    }
    scroll_ = 0;
    state_ = ST_TOPLEVELS;
}

void App::wrapText(const std::string& text, int maxChars) {
    lines_.clear();
    std::string line, word;
    auto flush = [&]() {
        if (word.empty()) return;
        if (!line.empty() && (int)line.size() + 1 + (int)word.size() > maxChars) {
            lines_.push_back(line);
            line.clear();
        }
        if (!line.empty()) line += ' ';
        line += word;
        word.clear();
    };
    for (char c : text) {
        if (c == ' ') flush();
        else if (c == '\n') { flush(); lines_.push_back(line); line.clear(); }
        else word += c;
    }
    flush();
    if (!line.empty()) lines_.push_back(line);
}

void App::openManual(State back) {
    static const char* MANUAL =
        "CARROT HARVEST\n"
        "COLLECT ALL CARROTS TO OPEN THE EXIT.\n\n"
        "EASTER EGGS\n"
        "STEP ON EVERY EMPTY NEST AND WALK OFF TO PLACE AN EGG. YOU CANNOT STEP ON A PLACED EGG.\n\n"
        "EXIT\n"
        "WALK INTO THE EXIT WHEN ALL CARROTS OR EGGS ARE DONE.\n\n"
        "KEY AND LOCK\n"
        "PICK UP A KEY, THEN PASS THE LOCK OF THE SAME COLOUR.\n\n"
        "TRAP\n"
        "STEPPING ON IT ARMS IT. DO NOT STEP ON IT AGAIN.\n\n"
        "CONVEYOR\n"
        "CARRIES BOBBY. PUSH SIDEWAYS TO LEAVE IT.\n\n"
        "CONVEYOR SWITCH\n"
        "CHANGES THE DIRECTION OF EVERY BELT.\n\n"
        "ROTARY STONE\n"
        "ENTER ONLY FROM THE OPEN SIDE. IT TURNS WHEN YOU LEAVE.\n\n"
        "ROTARY SWITCH\n"
        "TURNS ALL ROTARY STONES AND TOGGLES OTHER RED SWITCHES.\n\n"
        "CONTROLS\n"
        "D-PAD MOVE. A OR START MENU. B BACK.";
    wrapText(MANUAL, 19);
    scroll_ = 0;
    returnState_ = back;
    state_ = ST_MANUAL;
}

void App::openCredits(State back) {
    wrapText(
        "BOBBY CARROT\n"
        "(C) FDG, WWW.FDGSOFT.DE\n\n"
        "GRAPHICS: FLORIAN FREISLEDER\n"
        "MUSIC AND SFX: THOMAS POLASCHEK\n"
        "PROGRAMMING: BERNHARD PRISCHL\n\n"
        "UNOFFICIAL PORT FOR LILKA\n"
        "CODE: MIT\n"
        "GAME ASSETS: FROM YOUR OWN JAR",
        19);
    scroll_ = 0;
    returnState_ = back;
    state_ = ST_CREDITS;
}

void App::drawBackground() {
    fillRect(frame_, 0, 0, 128, 128, BG);
    fillRect(frame_, 0, 0, 128, 18, BAR);
    // A subtle tiled pattern from the game's own blend.png, when present.
    if (R_.blend.w > 0)
        for (int y = 18; y < 128; y += 32)
            for (int x = 0; x < 128; x += 32) blit(frame_, R_.blend, x, y);
    fillRect(frame_, 0, 0, 128, 18, BAR);
}

void App::drawMenu(const char* title, const std::string& footer) {
    drawBackground();
    drawTextShadow(frame_, (128 - textWidth(title, 1)) / 2, 5, title, WHITE, 1);
    int y = 28;
    for (size_t i = 0; i < items_.size() && i < 7; i++, y += 12) {
        int w = textWidth(items_[i], 1);
        if ((int)i == menuSel_) fillRect(frame_, 4, y - 1, 120, 10, SEL);
        drawText(frame_, (128 - w) / 2, y, items_[i], (int)i == menuSel_ ? WHITE : DIM, 1);
    }
    drawText(frame_, (128 - textWidth(footer, 1)) / 2, 117, footer, 0xFF8090A8u, 1);
}

void App::drawTitle() {
    fillRect(frame_, 0, 0, 128, 128, 0xFF000000u);
    if (R_.title.w > 0) blit(frame_, R_.title, 0, 0);
    drawTextShadow(frame_, (128 - textWidth("PRESS A", 1)) / 2, 114, "PRESS A", WHITE, 1);
}

void App::drawEnd() {
    fillRect(frame_, 0, 0, 128, 128, 0xFF000000u);
    if (R_.end.w > 0) blit(frame_, R_.end, 0, 0);
    drawTextShadow(frame_, (128 - textWidth("PRESS A", 1)) / 2, 114, "PRESS A", WHITE, 1);
}

void App::drawPause() {
    fillRect(frame_, 12, 24, 104, 80, 0xFF081020u);
    fillRect(frame_, 12, 24, 104, 2, BAR);
    drawTextShadow(frame_, (128 - textWidth("PAUSED", 1)) / 2, 30, "PAUSED", WHITE, 1);
    int y = 44;
    for (size_t i = 0; i < items_.size(); i++, y += 12) {
        int w = textWidth(items_[i], 1);
        if ((int)i == pauseSel_) fillRect(frame_, 16, y - 1, 96, 10, SEL);
        drawText(frame_, (128 - w) / 2, y, items_[i], (int)i == pauseSel_ ? WHITE : DIM, 1);
    }
    drawText(frame_, (128 - textWidth("A SELECT   B BACK", 1)) / 2, 110, "A SELECT   B BACK", 0xFF8090A8u, 1);
}

void App::drawLevelDone() {
    fillRect(frame_, 8, 36, 112, 56, 0xFF081020u);
    fillRect(frame_, 8, 36, 112, 2, BAR);
    if (R_.cleared.w > 0) blit(frame_, R_.cleared, (128 - R_.cleared.w) / 2, 40);
    else drawTextShadow(frame_, (128 - textWidth("LEVEL CLEARED!", 1)) / 2, 40, "LEVEL CLEARED!", WHITE, 1);
    std::string t = "TIME " + fmtTime(levelDoneTime_);
    std::string s = "STEPS " + std::to_string(levelDoneSteps_);
    drawText(frame_, (128 - textWidth(t, 1)) / 2, 62, t, WHITE, 1);
    drawText(frame_, (128 - textWidth(s, 1)) / 2, 74, s, WHITE, 1);
    drawText(frame_, (128 - textWidth("A CONTINUE", 1)) / 2, 104, "A CONTINUE", DIM, 1);
}

void App::drawTextPage(const char* title) {
    drawBackground();
    drawTextShadow(frame_, (128 - textWidth(title, 1)) / 2, 5, title, WHITE, 1);
    int y = 24;
    for (int i = scroll_; i < (int)lines_.size() && i < scroll_ + 8; i++, y += 10)
        drawText(frame_, 6, y, lines_[i], DIM, 1);
    const char* hint = "A/B BACK";
    drawText(frame_, (128 - textWidth(hint, 1)) / 2, 117, hint, 0xFF8090A8u, 1);
}

void App::drawTop() { drawTextPage(state_ == ST_TOP10 ? "TOP 10 TIMES" : "LEVEL TIMES"); }

void App::render() {
    switch (state_) {
        case ST_TITLE: drawTitle(); break;
        case ST_MENU: drawMenu("BOBBY CARROT", "A SELECT   B BACK"); break;
        case ST_MODESELECT: drawMenu("NEW GAME", "A SELECT   B BACK"); break;
        case ST_LOADSELECT: drawMenu("LOAD GAME", "A SELECT   B BACK"); break;
        case ST_PLAY: game_.render(frame_); break;
        case ST_PAUSE: game_.render(frame_); drawPause(); break;
        case ST_LEVELDONE: game_.render(frame_); drawLevelDone(); break;
        case ST_END: drawEnd(); break;
        case ST_MANUAL: drawTextPage("MANUAL"); break;
        case ST_CREDITS: drawTextPage("CREDITS"); break;
        case ST_TOP10:
        case ST_TOPLEVELS: drawTop(); break;
    }
}

} // namespace bc
