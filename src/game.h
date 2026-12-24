#pragma once
#include "assets.h"
#include "audio.h"
#include "gfx.h"
#include "input.h"
#include <cstdint>
#include <string>
#include <vector>

enum class ScreenState {
    Title,
    Menu,
    Playing,
    Paused,
    Options,
    HighScores,
    Tutorial,
    StageClear,
    FossilReveal,
    GameOver
};

enum class GameMode : int {
    Endless = 0,
    Stomped = 1,
    Fossil  = 2,
    TimeTrial = 3
};

enum class Difficulty : int {
    Easy = 0,
    Normal = 1,
    Hard = 2
};

struct EggCell {
    int color = -1;       // -1 = empty, 0..7 = normal colors, 8 = stone, 9 = gold, 10 = dynamite, 11 = lightning
    bool hasFossil = false;
    int fossilFragIdx = 0; // 1..3
    float wobble = 0.0f;
};

struct FlyingEgg {
    bool active = false;
    float x = 0, y = 0;
    float vx = 0, vy = 0;
    int color = 0;
    float angle = 0.0f;
};

struct FallingEgg {
    float x, y, vx, vy;
    float angle, vAngle;
    int color;
    bool hasFossil;
    float life;
};

struct Particle {
    float x, y, vx, vy;
    float life, maxLife;
    int kind; // 0=eggwhite, 1=yolk, 2=boom, 3=star, 4=bolt
    float scale;
};

struct FloatText {
    std::string text;
    float x, y, vy;
    float life, maxLife;
    float r, g, b;
    float scale;
};

struct Whirley {
    bool active = false;
    float x = 0, y = 78.0f;
    float vx = 0;
    int carryColor = 0;
    float animT = 0;
    bool hit = false;
};

struct ScoreEntry {
    int32_t score = 0;      // For TimeTrial: best time in tenths of a second (lower is better)
    int32_t extra = 0;      // Level / Fossils / Rows
    char label[24] = "PLAYER";
};

struct SaveData {
    uint32_t magic = 0x44594E53; // DYNS
    uint32_t version = 2;
    ScoreEntry boards[4][5];
    float musicVol = 0.65f;
    float sfxVol = 0.85f;
    uint8_t stretch16x9 = 1;
    uint8_t aimGuide = 1;
    uint8_t rumble = 1;
    uint8_t gyroAim = 0;
};

class Game {
public:
    bool init(Gfx& gfx, Assets& assets, Audio& audio, Input& input, const std::string& saveDir);
    bool update(float dt); // returns false if user chose Exit
    void render();

    bool isStretch16x9() const { return save.stretch16x9 != 0; }

private:
    static constexpr int GRID_ROWS = 14;
    static constexpr int GRID_COLS = 10;
    static constexpr float PLAY_LEFT  = 220.0f;
    static constexpr float PLAY_RIGHT = 570.0f;
    static constexpr float PLAY_TOP   = 24.0f;
    static constexpr float EGG_W      = 35.0f;
    static constexpr float EGG_H      = 39.0f;
    static constexpr float ROW_DY     = 30.5f;
    static constexpr float SLING_X    = 395.0f;
    static constexpr float SLING_Y    = 432.0f;
    static constexpr float DANGER_Y   = 388.0f;

    // Lifecycle & save
    void loadSave();
    void writeSave();
    void submitHighScore();

    // Mode setup
    void startNewGame(GameMode m, Difficulty d);
    void setupEndless();
    void setupStompedLevel(int idx);
    void setupFossilRound(int roundIdx);
    void setupTimeTrial();

    // Grid helpers
    int colsForRow(int r) const;
    void cellCenter(int r, int c, float& ox, float& oy) const;
    bool isValidCell(int r, int c) const;
    void getNeighbors(int r, int c, std::vector<std::pair<int,int>>& out) const;
    int countGridEggs() const;
    int pickNextEggColor();
    void pushTopRow(bool withStoneChance);
    void dropCeilingOneRow();

    // Gameplay actions
    void fireEgg();
    void landFlyingEgg();
    void resolveMatches(int landR, int landC, int color);
    void explodeRadius(int centerR, int centerC, int radius);
    void zapRow(int row);
    void dropDisconnectedEggs();
    void spawnPopParticles(float x, float y, int color);
    void spawnFloatText(const std::string& txt, float x, float y, float r, float g, float b, float scale = 1.0f);
    void triggerMamaStomp();
    void triggerWhirley();
    void checkWinOrLose();

    // Update / render per screen
    void updateTitle(float dt);
    void updateMenu(float dt);
    void updatePlaying(float dt);
    void updatePaused(float dt);
    void updateOptions(float dt);
    void updateHighScores(float dt);
    void updateTutorial(float dt);
    void updateOverlayEnd(float dt);

    void renderTitle();
    void renderMenu();
    void renderPlaying();
    void renderSidebar();
    void renderPaused();
    void renderOptions();
    void renderHighScores();
    void renderTutorial();
    void renderStageClear();
    void renderFossilReveal();
    void renderGameOver();

    bool hitRect(float px, float py, float x, float y, float w, float h) const {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }

    Gfx* gfx = nullptr;
    Assets* assets = nullptr;
    Audio* audio = nullptr;
    Input* input = nullptr;
    std::string savePath;
    SaveData save{};

    ScreenState screen = ScreenState::Title;
    ScreenState prevScreen = ScreenState::Menu;
    GameMode mode = GameMode::Endless;
    Difficulty diff = Difficulty::Easy;
    bool quitRequested = false;

    // Menu UI state
    int menuFocus = 0;       // 0..3 modes, 4=Tutorial, 5=HighScores, 6=Options, 7=Exit
    int pauseFocus = 0;
    int optFocus = 0;
    int hsTab = 0;
    int tutorialPage = 0;

    // Core game state
    EggCell grid[GRID_ROWS][GRID_COLS];
    int rowParity = 0;         // flips when rows are inserted/dropped
    int ceilingDrops = 0;      // shifts visual ceiling down in Stomped/Fossil
    float ceilingYOffset = 0;  // smooth animated offset

    float aimAngle = -1.5707963f; // straight up (-PI/2)
    int curEggColor = 0;
    int nextEggColor = 1;
    std::vector<uint8_t> presetQueue;
    size_t presetQueueIdx = 0;
    FlyingEgg shot{};

    // Stats & progression
    int score = 0;
    int comboStreak = 0;
    int bestCombo = 0;
    int eggsBroken = 0;
    int eggsDropped = 0;
    int rowsCleared = 0;
    int targetRows = 12;
    int numColors = 4;
    float elapsedTime = 0.0f;

    // Mode-specific timers & bosses
    int stompedLevelIdx = 0;
    int shotsUntilStomp = 10;
    int shotsSinceStomp = 0;
    float mamaFootAnim = 0.0f; // >0 while foot is stomping

    int fossilRound = 0;       // 0..14 (15 dinosaurs)
    int fossilFragsFound = 0;
    int fossilsAssembled = 0;

    float kroneyTimer = 30.0f;
    float kroneyMax = 30.0f;
    float endlessRowTimer = 14.0f;
    float endlessRowInterval = 14.0f;

    Whirley whirley{};
    int whirleysWhacked = 0;

    // FX & animation
    float globalAnim = 0.0f;
    float shakeTimer = 0.0f;
    float shakeMag = 0.0f;
    float comboBannerTimer = 0.0f;
    std::string comboBannerText;
    std::vector<FallingEgg> fallingEggs;
    std::vector<Particle> particles;
    std::vector<FloatText> floatTexts;

    uint32_t rngState = 0x12345678;
    uint32_t nextRand();
    int randRange(int lo, int hi);
};
