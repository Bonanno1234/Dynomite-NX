#include "assets.h"
#include "audio.h"
#include "game.h"
#include "gfx.h"
#include "input.h"
#include <cstdio>
#include <string>
#include <sys/stat.h>
#include <switch.h>

static bool fileExists(const std::string& p) {
    struct stat st{};
    return stat(p.c_str(), &st) == 0;
}

static std::string resolveDataDir(const char* argv0) {
    // 1. Directory next to NRO
    if (argv0 && argv0[0]) {
        std::string s(argv0);
        size_t sl = s.find_last_of("/\\");
        if (sl != std::string::npos) {
            std::string cand = s.substr(0, sl) + "/data";
            if (fileExists(cand + "/sprites.pak")) return cand;
        }
    }
    // 2. Standard SD card paths
    const char* cands[] = {
        "sdmc:/switch/dynomite/data",
        "sdmc:/switch/Dynomite/data",
        "romfs:/data",
        "data"
    };
    for (const char* c : cands) {
        if (fileExists(std::string(c) + "/sprites.pak")) return std::string(c);
    }
    return "sdmc:/switch/dynomite/data";
}

int main(int argc, char* argv[]) {
    romfsInit();
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/dynomite", 0777);

    Gfx gfx;
    if (!gfx.init()) return 1;

    std::string dataDir = resolveDataDir(argc > 0 ? argv[0] : nullptr);
    std::string saveDir = "sdmc:/switch/dynomite/save";
    mkdir("sdmc:/switch/dynomite", 0777);
    mkdir(saveDir.c_str(), 0777);

    Assets assets;
    if (!assets.loadAll(gfx, dataDir)) {
        gfx.shutdown();
        return 1;
    }

    Audio audio;
    audio.init(dataDir);

    Input input;
    input.init();

    Game game;
    game.init(gfx, assets, audio, input, saveDir);

    u64 prevTick = armGetSystemTick();
    const double tickFreq = (double)armGetSystemTickFreq();

    while (appletMainLoop()) {
        u64 nowTick = armGetSystemTick();
        float dt = (float)((double)(nowTick - prevTick) / tickFreq);
        prevTick = nowTick;
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.05f) dt = 0.05f;

        input.update(gfx, dt);
        if (!game.update(dt)) break;

        gfx.beginFrame(game.isStretch16x9());
        game.render();
        gfx.endFrame();
    }

    input.shutdown();
    audio.shutdown();
    assets.shutdown(gfx);
    gfx.shutdown();
    romfsExit();
    return 0;
}
