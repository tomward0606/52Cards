// 52 Cards: entry point, window and main loop.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../core/save.hpp"
#include "app.hpp"
#include "art.hpp"
#include "artkit.hpp"
#include "audio.hpp"
#include "font.hpp"
#include "input.hpp"
#include "menus.hpp"
#include "palette.hpp"
#include "raylib.h"
#include "scene.hpp"
#include "script.hpp"
#include "table.hpp"
#include "ui.hpp"
#include "widgets.hpp"

#ifndef FC_VERSION
#define FC_VERSION "dev"
#endif

namespace {

struct Options {
    std::string script;
    std::string dataDir;
    int winW = 0, winH = 0;
    uint64_t seed = 0;
    bool fixedDt = false;
    bool noAudio = false;
    std::string exportAudio;
    std::string artDir;     // "" searches for an art folder, "-" uses none
    std::string exportArt;
};

void usage() {
    std::printf(
        "52 Cards %s\n"
        "  --data DIR       keep the save and settings in DIR\n"
        "  --window WxH     open a window of this size\n"
        "  --seed N         seed the shuffles (repeatable runs)\n"
        "  --script FILE    run a test script (implies --fixed-dt)\n"
        "  --fixed-dt       advance exactly 1/60 s per frame\n"
        "  --no-audio       don't open an audio device\n"
        "  --export-audio D write every sound, the music and the rain as WAV files into D\n"
        "  --art DIR        use the replacement art in DIR (art/README.md)\n"
        "  --no-art         use only the built-in art\n"
        "  --export-art D   write the art kit into D: templates, the built-in art,\n"
        "                   guide sheets and the palette\n"
        "  --version        print the version\n",
        FC_VERSION);
}

bool parseArgs(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--script") {
            o.script = next();
            o.fixedDt = true;
        } else if (a == "--data") {
            o.dataDir = next();
        } else if (a == "--window") {
            const std::string v = next();
            if (std::sscanf(v.c_str(), "%dx%d", &o.winW, &o.winH) != 2) o.winW = o.winH = 0;
        } else if (a == "--seed") {
            o.seed = std::strtoull(next().c_str(), nullptr, 10);
        } else if (a == "--fixed-dt") {
            o.fixedDt = true;
        } else if (a == "--no-audio") {
            o.noAudio = true;
        } else if (a == "--export-audio") {
            o.exportAudio = next();
        } else if (a == "--art") {
            o.artDir = next();
            if (o.artDir.empty()) o.artDir = "-";
        } else if (a == "--no-art") {
            o.artDir = "-";
        } else if (a == "--export-art") {
            o.exportArt = next();
        } else if (a == "--version") {
            std::printf("52 Cards %s\n", FC_VERSION);
            return false;
        } else if (a == "--help" || a == "-h") {
            usage();
            return false;
        } else if (a.rfind("-psn_", 0) == 0) {
            // macOS passes a process serial number when launched from Finder.
        } else {
            std::fprintf(stderr, "Unknown option %s\n", a.c_str());
            usage();
            return false;
        }
    }
    return true;
}

// The window icon: a red heart on a cream card in front of the deck.
Image makeIcon(int scale) {
    static const char* const kRows[16] = {
        ".....########...",
        "....#bBbBbBbB#..",
        "..#########bb#..",
        ".#ccccccccc#B#..",
        ".#ccccccccc#b#..",
        ".#ccRRcRRcc#B#..",
        ".#cRRRRRRRc#b#..",
        ".#cRRRRRRRc#B#..",
        ".#cRRRRRRRc#b#..",
        ".#ccRRRRRcc#B#..",
        ".#cccRRRccc#b#..",
        ".#ccccRcccc##...",
        ".#ccccccccc#....",
        ".#sssssssss#....",
        "..#########.....",
        "................",
    };
    Image img = GenImageColor(16 * scale, 16 * scale, Color{0, 0, 0, 0});
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            Color c{0, 0, 0, 0};
            switch (kRows[y][x]) {
            case '#': c = pal::ink; break;
            case 'b': c = pal::back1; break;
            case 'B': c = pal::back2; break;
            case 'c': c = pal::cardFace; break;
            case 's': c = pal::cardShade; break;
            case 'R': c = pal::hearts; break;
            case 'g': c = pal::gold; break;
            default: continue;
            }
            ImageDrawRectangle(&img, x * scale, y * scale, scale, scale, c);
        }
    }
    return img;
}

// What the art folder gave: how many files are in use and which were
// skipped, shown in the corner for a few seconds.
void artNotice(App& app, bool reloaded) {
    app.notice.clear();
    const std::vector<std::string>& probs = artkit::problems();
    const int n = artkit::loadedCount();
    if (!reloaded && n == 0 && probs.empty()) return;
    std::string where = artkit::folder();
    if (where.size() > 60) where = "..." + where.substr(where.size() - 57);
    if (where.empty()) app.notice.push_back("No art folder found: the built-in art is in use.");
    else if (n == 0) app.notice.push_back("Art: none of your files yet in " + where + ".");
    else app.notice.push_back("Art: using " + std::to_string(n) + (n == 1 ? " file" : " files") + " of yours, from " + where + ".");
    const size_t shown = std::min<size_t>(probs.size(), 4);
    for (size_t i = 0; i < shown; ++i) app.notice.push_back(probs[i]);
    if (probs.size() > shown) app.notice.push_back("...and " + std::to_string(probs.size() - shown) + " more (see the console).");
    app.noticeTime = 5.0f + 1.5f * static_cast<float>(shown);
}

void drawNotice(App& app, float dt) {
    if (app.noticeTime <= 0 || app.notice.empty()) return;
    app.noticeTime -= dt;
    const float a = std::min(1.0f, app.noticeTime / 0.5f);
    int w = 0;
    for (const std::string& line : app.notice) w = std::max(w, font::width(line));
    const int h = static_cast<int>(app.notice.size()) * 10 + 6;
    art::rect(4, 4, w + 10, h, pal::alpha(pal::ink, 0.88f * a));
    int y = 8;
    for (size_t i = 0; i < app.notice.size(); ++i, y += 10)
        font::draw(app.notice[i], 9, y, pal::alpha(i == 0 ? pal::onSky : pal::suitLight(0), a));
}

void defaultWindowSize(int& w, int& h) {
    // The largest whole multiple of 640x360 that fits in 85% of the monitor,
    // so the pixels start out perfectly square and sharp.
    const int mon = GetCurrentMonitor();
    const int mw = std::max(640, GetMonitorWidth(mon)), mh = std::max(360, GetMonitorHeight(mon));
    const int k = std::max(1, std::min(static_cast<int>(mw * 0.85) / Canvas::kBaseW,
                                       static_cast<int>(mh * 0.85) / Canvas::kBaseH));
    w = Canvas::kBaseW * k;
    h = Canvas::kBaseH * k;
}

} // namespace

int main(int argc, char** argv) {
    Options opt;
    if (!parseArgs(argc, argv, opt)) return 0;
    if (!opt.exportAudio.empty()) {
        SetTraceLogLevel(LOG_WARNING);
        const bool ok = audio::exportAll(opt.exportAudio.c_str());
        std::printf("%s\n", ok ? "Sounds written." : "Could not write the sounds.");
        return ok ? 0 : 1;
    }
    if (!opt.exportArt.empty()) {
        // The art kit is drawn by the game itself, so it needs a (hidden) window.
        SetTraceLogLevel(LOG_WARNING);
        SetConfigFlags(FLAG_WINDOW_HIDDEN);
        InitWindow(Canvas::kBaseW, Canvas::kBaseH, "52 Cards");
        if (!IsWindowReady()) {
            std::fprintf(stderr, "52 Cards: could not open a window (is OpenGL 3.3 available?)\n");
            return 1;
        }
        font::load();
        art::load();
        artkit::load("-");
        scene::load();
        const bool ok = artkit::exportKit(opt.exportArt);
        std::printf("%s\n", ok ? "Art kit written." : "Could not write the art kit.");
        scene::unload();
        art::unload();
        font::unload();
        CloseWindow();
        return ok ? 0 : 1;
    }
    if (!opt.dataDir.empty()) fc::setDataDir(opt.dataDir);

    App app;
    app.scripted = !opt.script.empty();
    app.seed = opt.seed ? opt.seed
                        : static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count()) ^
                              static_cast<uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
    app.settings.load();

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "52 Cards");
    if (!IsWindowReady()) {
        std::fprintf(stderr, "52 Cards: could not open a window (is OpenGL 3.3 available?)\n");
        return 1;
    }
    SetWindowMinSize(Canvas::kBaseW, Canvas::kBaseH);
    SetExitKey(KEY_NULL);  // Esc opens the menu instead of quitting
    {
        int w = opt.winW, h = opt.winH;
        if (w <= 0 || h <= 0) defaultWindowSize(w, h);
        SetWindowSize(w, h);
        const int mon = GetCurrentMonitor();
        SetWindowPosition(std::max(0, (GetMonitorWidth(mon) - w) / 2), std::max(0, (GetMonitorHeight(mon) - h) / 2));
    }
    {
        Image icon = makeIcon(4);
        SetWindowIcon(icon);
        UnloadImage(icon);
    }
    if (app.settings.fullscreen && !app.scripted) app.setFullscreen(true);
    if (!app.scripted) SetTargetFPS(std::max(60, GetMonitorRefreshRate(GetCurrentMonitor())));

    font::load();
    art::load();
    artkit::load(opt.artDir);
    scene::load();
    if (!app.scripted) artNotice(app, false);
    if (!opt.noAudio) audio::init();
    app.applyAudio();
    app.loadGame();

    TitleScreen title(app);
    TableScreen table(app);
    title.enter();

    Script script;
    if (app.scripted && !script.load(opt.script)) {
        std::fprintf(stderr, "52 Cards: cannot read script %s\n", opt.script.c_str());
        app.quit = true;
    }

    int lastFocus = 0;
    while (!app.quit) {
        if (WindowShouldClose()) app.request = Request::Quit;
        // While minimised there is nothing to draw: keep the game ticking
        // (auto-deal carries on) without spinning a CPU core.
        if (IsWindowMinimized() && !app.scripted) WaitTime(1.0 / 30.0);
        const float dt = opt.fixedDt ? 1.0f / 60.0f : std::min(GetFrameTime(), 0.1f);
        app.clock += dt;
        widget::setClock(app.clock);

        app.canvas.update();
        script.step(app, table);
        g_in.update(app.canvas, dt);
        if (g_in.fullscreen) {
            app.setFullscreen(!app.settings.fullscreen);
            app.settings.save();
        }
        if (g_in.reloadArt) {
            artkit::load(opt.artDir);
            scene::reloadArt();
            artNotice(app, true);
        }
        ui::beginFrame(dt);
        audio::update(dt);

        app.canvas.begin();
        ClearBackground(pal::sky);  // the desk in shadow
        art::setCardBack(app.game.meta.back);
        if (app.inGame) table.frame(dt);
        else title.frame(dt);
        menus::frame(app);
        drawNotice(app, dt);
        ui::drawTooltip(app.canvas.w, app.canvas.h);
        app.canvas.end();

        std::string shotFile;
        int shotScale = 1;
        if (script.takeShot(shotFile, shotScale)) {
            Image img = app.canvas.capture();
            if (shotScale > 1) ImageResizeNN(&img, img.width * shotScale, img.height * shotScale);
            ExportImage(img, shotFile.c_str());
            UnloadImage(img);
        }

        BeginDrawing();
        app.canvas.present(pal::ink);
        EndDrawing();
        ui::endFrame();

        // A soft tick when keyboard/gamepad focus moves.
        const int f = ui::focused();
        if (f != 0 && f != lastFocus) audio::play(audio::Hover, 0.6f);
        lastFocus = f;

        // Autosave: soon after anything important, and every 30 seconds.
        if (app.inGame) {
            app.saveTimer += dt;
            if (app.saveTimer >= 30.0f || (app.saveSoon && app.saveTimer >= 2.0f)) app.saveGame();
        }

        switch (app.request) {
        case Request::Play:
            if (!app.hasSave) app.resetGame();
            app.inGame = true;
            app.overlay = Overlay::None;
            table.enter();
            break;
        case Request::NewGame:
            app.resetGame();
            app.inGame = true;
            app.overlay = Overlay::None;
            table.enter();
            app.saveGame();
            break;
        case Request::Title:
            table.settle();
            app.saveGame();
            app.inGame = false;
            app.overlay = Overlay::None;
            title.enter();
            break;
        case Request::Sealed:
            table.celebrateSeal(app.lastSeals);
            app.returnTo = Overlay::None;
            app.overlay = Overlay::Workshop;
            app.nextRule = fc::kNoRule;
            app.saveGame();
            break;
        case Request::Quit: app.quit = true; break;
        case Request::None: break;
        }
        app.request = Request::None;
    }

    if (app.inGame) {
        table.settle();
        app.saveGame();
    }
    app.settings.save();
    audio::shutdown();
    scene::unload();
    artkit::unload();
    art::unload();
    font::unload();
    app.canvas.unload();
    CloseWindow();
    if (script.active()) {
        std::printf("script finished: %d checks, %s\n", script.checks(), script.failed() ? "FAILED" : "all passed");
        return script.failed() ? 2 : 0;
    }
    return 0;
}
