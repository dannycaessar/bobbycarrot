// Lilka (ESP32-S3) front end for Bobby Carrot.
// Looks for BobbyCarrot.jar next to the firmware (KeiraOS passes its path in argv[0]),
// then in /sd/bobbycarrot/ and /sd/. A .zip containing the jar also works.
#include <lilka.h>
#include <dirent.h>
#include <esp_system.h>
#include <sys/stat.h>
#include "../../core/app.h"

namespace {

bc::Resources* res = nullptr;
bc::App* app = nullptr;
lilka::Canvas* canvas = nullptr;
String saveDir = "/sd/bobbycarrot";
uint32_t lastMs = 0;
int lutX[240], lutY[240];

bool tryLoad(const String& path, String& error) {
    std::string err;
    *res = bc::Resources();
    if (res->load(path.c_str(), err)) return true;
    error = path + ": " + err.c_str();
    return false;
}

// Try every .jar / .zip in a folder whose name mentions Bobby (or any, if `anyName`).
bool scanDir(const String& dir, bool anyName, String& error) {
    DIR* d = opendir(dir.c_str());
    if (!d) return false;
    bool ok = false;
    while (!ok) {
        dirent* e = readdir(d);
        if (!e) break;
        String n = e->d_name;
        String l = n;
        l.toLowerCase();
        if (!(l.endsWith(".jar") || l.endsWith(".zip"))) continue;
        if (!anyName && l.indexOf("bobby") < 0) continue;
        ok = tryLoad(dir + "/" + n, error);
        if (ok) saveDir = dir;
    }
    closedir(d);
    return ok;
}

bool findGame(String& error) {
    if (lilka::multiboot.getArgc() > 0 && lilka::multiboot.getArgv()) {
        String fw = lilka::multiboot.getArgv()[0];
        int slash = fw.lastIndexOf('/');
        if (slash > 0) {
            String dir = fw.substring(0, slash);
            if (scanDir(dir, false, error) || scanDir(dir, true, error)) return true;
        }
    }
    if (scanDir("/sd/bobbycarrot", true, error)) return true;
    if (scanDir("/sd", false, error)) return true;
    return false;
}

void showError(const String& title, const String& msg) {
    lilka::Alert alert(title, msg);
    alert.draw(&lilka::display);
    while (!alert.isFinished()) alert.update();
}

void present(const bc::Image& frame) {
    uint16_t* fb = canvas->getFramebuffer();
    for (int y = 0; y < 240; y++) {
        uint16_t* row = fb + y * 280;
        const uint32_t* src = frame.px.data() + (size_t)lutY[y] * frame.w;
        for (int x = 0; x < 20; x++) row[x] = 0;
        for (int x = 0; x < 240; x++) row[20 + x] = bc::to565(src[lutX[x]]);
        for (int x = 260; x < 280; x++) row[x] = 0;
    }
    lilka::display.drawCanvas(canvas);
}

} // namespace

void setup() {
    lilka::begin();
    lilka::display.fillScreen(0);
    canvas = new lilka::Canvas(280, 240);
    res = new bc::Resources();
    for (int i = 0; i < 240; i++) {
        lutX[i] = i * 128 / 240;
        lutY[i] = i * 128 / 240;
    }
    String error;
    if (!findGame(error)) {
        showError("Bobby Carrot",
                  "Не знайдено файл гри.\nПоклади BobbyCarrot.jar\n(або .zip з ним) поруч\nіз прошивкою або в\n/sd/bobbycarrot/\n\n" + error);
        esp_restart();
    }
    mkdir(saveDir.c_str(), 0777);
    String savePath = saveDir + "/bobby.sav";
    app = new bc::App(*res, savePath.c_str());
    lastMs = millis();
}

void loop() {
    lilka::State st = lilka::controller.getState();
    app->setButton(bc::BTN_LEFT, st.left.pressed);
    app->setButton(bc::BTN_RIGHT, st.right.pressed);
    app->setButton(bc::BTN_UP, st.up.pressed);
    app->setButton(bc::BTN_DOWN, st.down.pressed);
    app->setButton(bc::BTN_A, st.a.pressed);
    app->setButton(bc::BTN_B, st.b.pressed);
    app->setButton(bc::BTN_START, st.start.pressed);

    uint32_t now = millis();
    uint32_t dt = now - lastMs;
    lastMs = now;
    app->update(dt);
    app->render();
    present(app->frame());
    if (app->exitRequested()) esp_restart();  // back to KeiraOS
    vTaskDelay(1);
}
