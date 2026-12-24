#include "game.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <queue>
#include <sys/stat.h>

static constexpr float kPi = 3.14159265f;

static const char* kFossilKeys[15] = {
    "fossils/trilobyte", "fossils/brachiopod", "fossils/ammonite",
    "fossils/crinoid", "fossils/coelacanth", "fossils/dimetrodon",
    "fossils/plateosaurus", "fossils/archaeopteryx", "fossils/parasaurolophus",
    "fossils/brontosaurus", "fossils/ankylosaurus", "fossils/pteranodon",
    "fossils/stegosaurus", "fossils/triceratops", "fossils/tyrannosaurus"
};

static const char* kFossilDisplayNames[15] = {
    "Trilobyte", "Brachiopod", "Ammonite", "Crinoid", "Coelacanth",
    "Dimetrodon", "Plateosaurus", "Archaeopteryx", "Parasaurolophus",
    "Apatosaurus", "Ankylosaurus", "Pteranodon", "Stegosaurus",
    "Triceratops", "Tyrannosaurus Rex"
};

static const char* kModeNames[4] = {
    "ENDLESS PUZZLE", "STOMPED PUZZLE", "FOSSIL CHALLENGE", "TIME TRIAL"
};

static const char* kDiffNames[3] = { "EASY", "NORMAL", "HARD" };

static const char* kRankNames[20] = {
    "Petrified", "Fossil", "Hatchling", "Scavenger", "Eggsucker",
    "Herbivore", "Omnivore", "Carnivore", "Raptor", "Horned Lizard",
    "Thunder Lizard", "Tyrant Lizard", "Terrible Claw", "Supersaurus",
    "Megasaurus", "Gigasaurus", "Ultrasaurus", "Hypersaurus",
    "Tyrannosaurus Rex", "Lord of the Lizards"
};

uint32_t Game::nextRand() {
    uint32_t x = rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState = x;
    return x;
}

int Game::randRange(int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + (int)(nextRand() % (uint32_t)(hi - lo + 1));
}

bool Game::init(Gfx& g, Assets& a, Audio& au, Input& in, const std::string& saveDir) {
    gfx = &g;
    assets = &a;
    audio = &au;
    input = &in;
    mkdir(saveDir.c_str(), 0777);
    savePath = saveDir + "/save.dat";
    rngState = (uint32_t)armGetSystemTick() ^ 0x9E3779B9u;
    if (rngState == 0) rngState = 0x12345678u;

    loadSave();
    audio->setMusicVolume(save.musicVol);
    audio->setSfxVolume(save.sfxVol);
    input->setRumbleEnabled(save.rumble != 0);

    screen = ScreenState::Title;
    audio->playMusic("omniphilia");
    audio->playSfx("xwelcometodynomite", 0.9f);
    return true;
}

void Game::loadSave() {
    // Initialize default leaderboards
    for (int m = 0; m < 4; ++m) {
        for (int i = 0; i < 5; ++i) {
            if (m == (int)GameMode::TimeTrial) {
                save.boards[m][i].score = (120 + i * 30) * 10; // tenths of sec
                save.boards[m][i].extra = 12;
            } else {
                save.boards[m][i].score = (5 - i) * 5000;
                save.boards[m][i].extra = 5 - i;
            }
            std::snprintf(save.boards[m][i].label, sizeof(save.boards[m][i].label), "DINO %d", i + 1);
        }
    }
    FILE* f = std::fopen(savePath.c_str(), "rb");
    if (!f) return;
    SaveData tmp{};
    if (std::fread(&tmp, sizeof(SaveData), 1, f) == 1 && tmp.magic == 0x44594E53 && tmp.version == 2) {
        save = tmp;
    }
    std::fclose(f);
}

void Game::writeSave() {
    FILE* f = std::fopen(savePath.c_str(), "wb");
    if (!f) return;
    std::fwrite(&save, sizeof(SaveData), 1, f);
    std::fclose(f);
}

void Game::submitHighScore() {
    int m = (int)mode;
    ScoreEntry ne{};
    std::snprintf(ne.label, sizeof(ne.label), "SWITCH");
    if (mode == GameMode::TimeTrial) {
        ne.score = (int32_t)(elapsedTime * 10.0f);
        ne.extra = rowsCleared;
        for (int i = 0; i < 5; ++i) {
            if (ne.score < save.boards[m][i].score || save.boards[m][i].score <= 0) {
                for (int j = 4; j > i; --j) save.boards[m][j] = save.boards[m][j - 1];
                save.boards[m][i] = ne;
                writeSave();
                return;
            }
        }
    } else {
        ne.score = score;
        ne.extra = (mode == GameMode::Stomped) ? (stompedLevelIdx + 1) :
                   (mode == GameMode::Fossil) ? fossilsAssembled : rowsCleared;
        for (int i = 0; i < 5; ++i) {
            if (ne.score > save.boards[m][i].score) {
                for (int j = 4; j > i; --j) save.boards[m][j] = save.boards[m][j - 1];
                save.boards[m][i] = ne;
                writeSave();
                return;
            }
        }
    }
}

int Game::colsForRow(int r) const {
    return ((r + rowParity) & 1) == 0 ? GRID_COLS : (GRID_COLS - 1);
}

bool Game::isValidCell(int r, int c) const {
    return r >= 0 && r < GRID_ROWS && c >= 0 && c < colsForRow(r);
}

void Game::cellCenter(int r, int c, float& ox, float& oy) const {
    bool odd = ((r + rowParity) & 1) != 0;
    ox = PLAY_LEFT + (odd ? EGG_W : (EGG_W * 0.5f)) + (float)c * EGG_W;
    oy = PLAY_TOP + ceilingYOffset + (float)r * ROW_DY + EGG_H * 0.5f;
}

void Game::getNeighbors(int r, int c, std::vector<std::pair<int,int>>& out) const {
    out.clear();
    bool odd = ((r + rowParity) & 1) != 0;
    int dr[6] = { 0,  0, -1, -1,  1,  1};
    int dc[6] = {-1,  1, odd ? 0 : -1, odd ? 1 : 0, odd ? 0 : -1, odd ? 1 : 0};
    for (int i = 0; i < 6; ++i) {
        int nr = r + dr[i], nc = c + dc[i];
        if (isValidCell(nr, nc)) out.push_back({nr, nc});
    }
}

int Game::countGridEggs() const {
    int cnt = 0;
    for (int r = 0; r < GRID_ROWS; ++r)
        for (int c = 0; c < colsForRow(r); ++c)
            if (grid[r][c].color >= 0) ++cnt;
    return cnt;
}

int Game::pickNextEggColor() {
    if (mode == GameMode::Stomped && presetQueueIdx < presetQueue.size()) {
        int v = presetQueue[presetQueueIdx++];
        if (v >= 1 && v <= 20) return (v - 1) % 8;
    }
    // Gather colors currently present on board so player always gets useful eggs
    bool present[8] = {false};
    int found = 0;
    for (int r = 0; r < GRID_ROWS; ++r) {
        for (int c = 0; c < colsForRow(r); ++c) {
            int col = grid[r][c].color;
            if (col >= 0 && col < 8 && !present[col]) {
                present[col] = true;
                ++found;
            }
        }
    }
    // Small chance for special Dynamite or Lightning egg on streaks
    if (comboStreak >= 3 && randRange(0, 9) == 0) return 10; // Dynamite
    if (comboStreak >= 4 && randRange(0, 12) == 0) return 11; // Lightning

    if (found > 0) {
        int pick = randRange(0, found - 1);
        for (int i = 0; i < 8; ++i) {
            if (present[i]) {
                if (pick == 0) return i;
                --pick;
            }
        }
    }
    return randRange(0, numColors - 1);
}

void Game::startNewGame(GameMode m, Difficulty d) {
    mode = m;
    diff = d;
    score = 0;
    comboStreak = 0;
    bestCombo = 0;
    eggsBroken = 0;
    eggsDropped = 0;
    rowsCleared = 0;
    elapsedTime = 0.0f;
    whirleysWhacked = 0;
    fossilsAssembled = 0;
    stompedLevelIdx = 0;
    fossilRound = 0;
    fallingEggs.clear();
    particles.clear();
    floatTexts.clear();
    whirley.active = false;
    shot.active = false;
    aimAngle = -kPi * 0.5f;
    mamaFootAnim = 0.0f;

    switch (mode) {
        case GameMode::Endless:   setupEndless(); break;
        case GameMode::Stomped:   setupStompedLevel(0); break;
        case GameMode::Fossil:    setupFossilRound(0); break;
        case GameMode::TimeTrial: setupTimeTrial(); break;
    }

    screen = ScreenState::Playing;
    audio->playMusic("amazonas");
}

void Game::setupEndless() {
    for (int r = 0; r < GRID_ROWS; ++r)
        for (int c = 0; c < GRID_COLS; ++c)
            grid[r][c] = EggCell{};
    rowParity = 0;
    ceilingDrops = 0;
    ceilingYOffset = 0.0f;
    numColors = (diff == Difficulty::Easy) ? 4 : (diff == Difficulty::Normal ? 5 : 6);
    endlessRowInterval = (diff == Difficulty::Easy) ? 14.0f : (diff == Difficulty::Normal ? 10.5f : 7.5f);
    endlessRowTimer = endlessRowInterval;
    kroneyMax = (diff == Difficulty::Easy) ? 45.0f : (diff == Difficulty::Normal ? 35.0f : 25.0f);
    kroneyTimer = kroneyMax;
    presetQueue.clear();

    int initRows = (diff == Difficulty::Easy) ? 4 : 5;
    for (int r = 0; r < initRows; ++r) {
        for (int c = 0; c < colsForRow(r); ++c) {
            grid[r][c].color = randRange(0, numColors - 1);
        }
    }
    curEggColor = pickNextEggColor();
    nextEggColor = pickNextEggColor();
}

void Game::setupStompedLevel(int idx) {
    for (int r = 0; r < GRID_ROWS; ++r)
        for (int c = 0; c < GRID_COLS; ++c)
            grid[r][c] = EggCell{};
    rowParity = 0;
    ceilingDrops = 0;
    ceilingYOffset = 0.0f;
    mamaFootAnim = 0.0f;
    shotsSinceStomp = 0;
    shot.active = false;

    const auto& lvs = assets->levels();
    if (!lvs.empty()) {
        stompedLevelIdx = idx % (int)lvs.size();
        const auto& lv = lvs[stompedLevelIdx];
        shotsUntilStomp = std::max(4, (int)lv.shotsPerStomp - (int)diff * 2);
        presetQueue = lv.queue;
        presetQueueIdx = 0;
        // Find top-most non-empty row in DEFAULT.EGG so eggs hang cleanly from ceiling
        int firstRow = 15;
        for (int r = 0; r < 15; ++r)
            for (int c = 0; c < 10; ++c)
                if (lv.grid[r][c] > 0) { firstRow = std::min(firstRow, r); }
        if (firstRow >= 15) firstRow = 0;
        for (int r = firstRow; r < 15; ++r) {
            int dr = r - firstRow;
            if (dr >= GRID_ROWS - 2) break;
            int maxC = colsForRow(dr);
            for (int c = 0; c < maxC; ++c) {
                uint8_t id = lv.grid[r][c];
                if (id > 0) {
                    int f = (int)id - 1;
                    if (f == 8) grid[dr][c].color = 8; // Stone
                    else if (f == 9) grid[dr][c].color = 9; // Gold
                    else grid[dr][c].color = f % 8;
                }
            }
        }
    } else {
        shotsUntilStomp = 10;
        for (int r = 0; r < 5; ++r)
            for (int c = 0; c < colsForRow(r); ++c)
                grid[r][c].color = randRange(0, 4);
    }
    numColors = 6;
    curEggColor = pickNextEggColor();
    nextEggColor = pickNextEggColor();
}

void Game::setupFossilRound(int roundIdx) {
    for (int r = 0; r < GRID_ROWS; ++r)
        for (int c = 0; c < GRID_COLS; ++c)
            grid[r][c] = EggCell{};
    fossilRound = roundIdx % 15;
    fossilFragsFound = 0;
    rowParity = 0;
    ceilingDrops = 0;
    ceilingYOffset = 0.0f;
    shot.active = false;
    presetQueue.clear();

    numColors = std::min(7, 4 + (fossilRound / 4) + (int)diff);
    kroneyMax = std::max(14.0f, 34.0f - (float)fossilRound * 1.1f - (float)diff * 4.0f);
    kroneyTimer = kroneyMax;

    int rows = std::min(7, 4 + (fossilRound / 3));
    std::vector<std::pair<int,int>> candidates;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < colsForRow(r); ++c) {
            // Create interesting gaps/arches
            if (r >= 2 && (c == 0 || c == colsForRow(r) - 1) && randRange(0, 2) == 0) continue;
            grid[r][c].color = randRange(0, numColors - 1);
            if (r <= 2) candidates.push_back({r, c});
        }
    }
    // Place 3 fossil fragments in upper rows
    for (int f = 1; f <= 3 && !candidates.empty(); ++f) {
        int pick = randRange(0, (int)candidates.size() - 1);
        auto [fr, fc] = candidates[pick];
        grid[fr][fc].hasFossil = true;
        grid[fr][fc].fossilFragIdx = f;
        candidates.erase(candidates.begin() + pick);
    }
    curEggColor = pickNextEggColor();
    nextEggColor = pickNextEggColor();
}

void Game::setupTimeTrial() {
    for (int r = 0; r < GRID_ROWS; ++r)
        for (int c = 0; c < GRID_COLS; ++c)
            grid[r][c] = EggCell{};
    rowParity = 0;
    ceilingDrops = 0;
    ceilingYOffset = 0.0f;
    shot.active = false;
    presetQueue.clear();
    numColors = (diff == Difficulty::Easy) ? 4 : (diff == Difficulty::Normal ? 5 : 6);
    targetRows = (diff == Difficulty::Easy) ? 10 : (diff == Difficulty::Normal ? 16 : 22);
    rowsCleared = 0;

    for (int r = 0; r < 6; ++r) {
        for (int c = 0; c < colsForRow(r); ++c) {
            grid[r][c].color = randRange(0, numColors - 1);
        }
    }
    curEggColor = pickNextEggColor();
    nextEggColor = pickNextEggColor();
}

void Game::pushTopRow(bool withStoneChance) {
    // Shift all rows down by 1
    for (int r = GRID_ROWS - 1; r > 0; --r) {
        for (int c = 0; c < GRID_COLS; ++c) {
            grid[r][c] = grid[r - 1][c];
        }
    }
    rowParity ^= 1;
    int maxC = colsForRow(0);
    for (int c = 0; c < GRID_COLS; ++c) grid[0][c] = EggCell{};
    for (int c = 0; c < maxC; ++c) {
        if (withStoneChance && randRange(0, 14) == 0) grid[0][c].color = 8;
        else if (randRange(0, 24) == 0) grid[0][c].color = 9; // Gold
        else grid[0][c].color = randRange(0, numColors - 1);
    }
    audio->playSfx("grind", 0.7f);
}

void Game::dropCeilingOneRow() {
    ceilingDrops++;
    audio->playSfx("footlands", 0.9f);
    shakeTimer = 0.35f;
    shakeMag = 7.0f;
    input->rumble(0.85f, 0.45f, 0.28f);
}

void Game::triggerMamaStomp() {
    mamaFootAnim = 0.85f;
    shotsSinceStomp = 0;
    audio->playSfx("mama1", 0.9f);
    audio->playSfx("footfall", 0.85f);
    dropCeilingOneRow();
}

void Game::triggerWhirley() {
    if (whirley.active) return;
    whirley.active = true;
    whirley.hit = false;
    bool fromLeft = (randRange(0, 1) == 0);
    whirley.x = fromLeft ? (PLAY_LEFT - 30.0f) : (PLAY_RIGHT + 30.0f);
    whirley.y = 74.0f + (float)randRange(0, 36);
    whirley.vx = fromLeft ? 95.0f : -95.0f;
    whirley.carryColor = std::min(7, numColors);
    whirley.animT = 0.0f;
    audio->playSfx("whirleysiren", 0.75f);
    audio->playSfx(randRange(0, 1) ? "xwhirleyscoming1" : "xwhirleyscoming2", 0.9f);
}

void Game::fireEgg() {
    if (shot.active) return;
    shot.active = true;
    shot.x = SLING_X;
    shot.y = SLING_Y - 14.0f;
    float speed = 640.0f;
    shot.vx = cosf(aimAngle) * speed;
    shot.vy = sinf(aimAngle) * speed;
    shot.color = curEggColor;
    shot.angle = 0.0f;

    curEggColor = nextEggColor;
    nextEggColor = pickNextEggColor();

    audio->playSfx("rubbershot", 0.85f);
    input->rumble(0.18f, 0.25f, 0.06f);
}

void Game::spawnPopParticles(float x, float y, int /*color*/) {
    for (int i = 0; i < 5; ++i) {
        Particle p{};
        p.x = x; p.y = y;
        float a = (float)randRange(0, 628) * 0.01f;
        float sp = (float)randRange(45, 165);
        p.vx = cosf(a) * sp;
        p.vy = sinf(a) * sp - 40.0f;
        p.maxLife = 0.45f + (float)randRange(0, 25) * 0.01f;
        p.life = p.maxLife;
        p.kind = (i == 0) ? 1 : (i < 3 ? 0 : 3);
        p.scale = 0.8f + (float)randRange(0, 4) * 0.1f;
        particles.push_back(p);
    }
}

void Game::spawnFloatText(const std::string& txt, float x, float y, float r, float g, float b, float scale) {
    FloatText ft;
    ft.text = txt;
    ft.x = x; ft.y = y; ft.vy = -42.0f;
    ft.maxLife = 1.1f; ft.life = 1.1f;
    ft.r = r; ft.g = g; ft.b = b; ft.scale = scale;
    floatTexts.push_back(std::move(ft));
}

void Game::explodeRadius(int centerR, int centerC, int radius) {
    float cx, cy;
    cellCenter(centerR, centerC, cx, cy);
    Particle boom{};
    boom.x = cx; boom.y = cy;
    boom.vx = boom.vy = 0;
    boom.maxLife = 0.55f; boom.life = 0.55f;
    boom.kind = 2; boom.scale = 1.3f;
    particles.push_back(boom);

    int popped = 0;
    for (int r = 0; r < GRID_ROWS; ++r) {
        for (int c = 0; c < colsForRow(r); ++c) {
            if (grid[r][c].color < 0) continue;
            float ex, ey;
            cellCenter(r, c, ex, ey);
            float dist = hypotf(ex - cx, ey - cy);
            if (dist <= (float)radius * EGG_W + 12.0f) {
                if (grid[r][c].hasFossil) {
                    fossilFragsFound++;
                    audio->playSfx("fossil", 1.0f);
                    spawnFloatText("FOSSIL!", ex, ey - 10, 1.0f, 0.9f, 0.3f, 1.1f);
                }
                spawnPopParticles(ex, ey, grid[r][c].color);
                grid[r][c] = EggCell{};
                popped++;
                eggsBroken++;
            }
        }
    }
    int pts = popped * 250;
    score += pts;
    spawnFloatText("+" + std::to_string(pts), cx, cy, 1.0f, 0.6f, 0.2f, 1.2f);
    audio->playSfx("kaboom", 1.0f);
    shakeTimer = 0.3f;
    shakeMag = 8.0f;
    input->rumble(0.9f, 0.8f, 0.25f);
    dropDisconnectedEggs();
}

void Game::zapRow(int row) {
    float cy = PLAY_TOP + ceilingYOffset + (float)row * ROW_DY + EGG_H * 0.5f;
    int popped = 0;
    for (int c = 0; c < colsForRow(row); ++c) {
        if (grid[row][c].color < 0) continue;
        float ex, ey;
        cellCenter(row, c, ex, ey);
        if (grid[row][c].hasFossil) {
            fossilFragsFound++;
            audio->playSfx("fossil", 1.0f);
        }
        spawnPopParticles(ex, ey, grid[row][c].color);
        grid[row][c] = EggCell{};
        popped++;
        eggsBroken++;
    }
    Particle bolt{};
    bolt.x = (PLAY_LEFT + PLAY_RIGHT) * 0.5f;
    bolt.y = cy;
    bolt.maxLife = 0.4f; bolt.life = 0.4f;
    bolt.kind = 4; bolt.scale = 1.0f;
    particles.push_back(bolt);

    int pts = popped * 300;
    score += pts;
    spawnFloatText("ZAP +" + std::to_string(pts), (PLAY_LEFT + PLAY_RIGHT) * 0.5f, cy, 0.5f, 0.9f, 1.0f, 1.2f);
    audio->playSfx("thunderbolt", 1.0f);
    shakeTimer = 0.25f; shakeMag = 6.0f;
    input->rumble(0.6f, 0.9f, 0.2f);
    dropDisconnectedEggs();
}

void Game::dropDisconnectedEggs() {
    bool visited[GRID_ROWS][GRID_COLS] = {};
    std::queue<std::pair<int,int>> q;

    // Anchor: row 0
    for (int c = 0; c < colsForRow(0); ++c) {
        if (grid[0][c].color >= 0) {
            visited[0][c] = true;
            q.push({0, c});
        }
    }
    std::vector<std::pair<int,int>> nbrs;
    while (!q.empty()) {
        auto [r, c] = q.front();
        q.pop();
        getNeighbors(r, c, nbrs);
        for (auto [nr, nc] : nbrs) {
            if (!visited[nr][nc] && grid[nr][nc].color >= 0) {
                visited[nr][nc] = true;
                q.push({nr, nc});
            }
        }
    }

    int dropped = 0;
    for (int r = 0; r < GRID_ROWS; ++r) {
        for (int c = 0; c < colsForRow(r); ++c) {
            if (grid[r][c].color >= 0 && !visited[r][c]) {
                float ex, ey;
                cellCenter(r, c, ex, ey);
                FallingEgg fe{};
                fe.x = ex; fe.y = ey;
                fe.vx = (float)randRange(-70, 70);
                fe.vy = (float)randRange(-90, -20);
                fe.angle = 0.0f;
                fe.vAngle = (float)randRange(-8, 8);
                fe.color = grid[r][c].color;
                fe.hasFossil = grid[r][c].hasFossil;
                fe.life = 2.0f;
                fallingEggs.push_back(fe);

                if (grid[r][c].hasFossil) {
                    fossilFragsFound++;
                    audio->playSfx("fossil", 1.0f);
                    spawnFloatText("FOSSIL!", ex, ey - 10, 1.0f, 0.9f, 0.3f, 1.1f);
                }
                if (grid[r][c].color == 9) {
                    score += 1000;
                    spawnFloatText("GOLD +1000", ex, ey, 1.0f, 0.9f, 0.2f, 1.0f);
                }
                grid[r][c] = EggCell{};
                dropped++;
                eggsDropped++;
            }
        }
    }
    if (dropped > 0) {
        int bonus = dropped * 200 * std::max(1, comboStreak);
        score += bonus;
        audio->playSfx("popbonus", 0.9f);
        spawnFloatText("DROP +" + std::to_string(bonus), (PLAY_LEFT + PLAY_RIGHT) * 0.5f, 220.0f, 0.4f, 1.0f, 0.5f, 1.1f);
    }
}

void Game::resolveMatches(int landR, int landC, int color) {
    if (color == 10) {
        comboStreak++;
        bestCombo = std::max(bestCombo, comboStreak);
        explodeRadius(landR, landC, 2);
        return;
    }
    if (color == 11) {
        comboStreak++;
        bestCombo = std::max(bestCombo, comboStreak);
        zapRow(landR);
        return;
    }

    // BFS for same-color cluster
    bool visited[GRID_ROWS][GRID_COLS] = {};
    std::vector<std::pair<int,int>> cluster;
    std::queue<std::pair<int,int>> q;
    visited[landR][landC] = true;
    q.push({landR, landC});
    std::vector<std::pair<int,int>> nbrs;

    while (!q.empty()) {
        auto [r, c] = q.front();
        q.pop();
        cluster.push_back({r, c});
        getNeighbors(r, c, nbrs);
        for (auto [nr, nc] : nbrs) {
            if (!visited[nr][nc] && grid[nr][nc].color == color) {
                visited[nr][nc] = true;
                q.push({nr, nc});
            }
        }
    }

    if (cluster.size() >= 3) {
        comboStreak++;
        bestCombo = std::max(bestCombo, comboStreak);
        float avgX = 0, avgY = 0;
        for (auto [r, c] : cluster) {
            float ex, ey;
            cellCenter(r, c, ex, ey);
            avgX += ex; avgY += ey;
            if (grid[r][c].hasFossil) {
                fossilFragsFound++;
                audio->playSfx("fossil", 1.0f);
                spawnFloatText("FOSSIL!", ex, ey - 10, 1.0f, 0.9f, 0.3f, 1.1f);
            }
            spawnPopParticles(ex, ey, color);
            grid[r][c] = EggCell{};
            eggsBroken++;
        }
        avgX /= (float)cluster.size();
        avgY /= (float)cluster.size();

        int pts = (int)cluster.size() * 100 * comboStreak;
        score += pts;
        spawnFloatText("+" + std::to_string(pts), avgX, avgY, 1.0f, 1.0f, 0.4f, 1.05f);

        audio->playSfx("breakegg", 0.9f);
        input->rumble(0.25f, 0.45f, 0.09f);

        // Voice combo callout
        if (comboStreak >= 2) {
            static const char* kComboSfx[7] = {
                "xcombo", "xsupercombo", "xcambriancombo",
                "xtriassiccombo", "xjurassiccombo", "xcretaceouscombo", "xdynamitecombo"
            };
            static const char* kComboLbl[7] = {
                "COMBO!", "SUPER COMBO!", "CAMBRIAN COMBO!",
                "TRIASSIC COMBO!", "JURASSIC COMBO!", "CRETACEOUS COMBO!", "DYNOMITE COMBO!"
            };
            int ci = std::min(6, comboStreak - 2);
            audio->playSfx(kComboSfx[ci], 0.95f);
            comboBannerText = kComboLbl[ci];
            comboBannerTimer = 1.6f;
        }
        dropDisconnectedEggs();
    } else {
        comboStreak = 0;
        audio->playSfx("egglands", 0.8f);
    }
}

void Game::landFlyingEgg() {
    // Find nearest empty valid cell to (shot.x, shot.y)
    int bestR = 0, bestC = 0;
    float bestDist = 1e9f;
    for (int r = 0; r < GRID_ROWS; ++r) {
        for (int c = 0; c < colsForRow(r); ++c) {
            if (grid[r][c].color >= 0) continue;
            float cx, cy;
            cellCenter(r, c, cx, cy);
            float d = hypotf(cx - shot.x, cy - shot.y);
            if (d < bestDist) {
                bestDist = d;
                bestR = r;
                bestC = c;
            }
        }
    }
    int color = shot.color;
    shot.active = false;

    grid[bestR][bestC].color = color;
    grid[bestR][bestC].hasFossil = false;
    grid[bestR][bestC].wobble = 0.25f;

    resolveMatches(bestR, bestC, color);

    // Stomped mode: Mama mood rises with every shot
    if (mode == GameMode::Stomped) {
        shotsSinceStomp++;
        if (shotsSinceStomp >= shotsUntilStomp && countGridEggs() > 0) {
            triggerMamaStomp();
        }
    }

    // Time Trial: replenish rows from top until targetRows cleared
    if (mode == GameMode::TimeTrial) {
        int topCount = countGridEggs();
        if (topCount < 16 && rowsCleared < targetRows) {
            pushTopRow(false);
            rowsCleared++;
        }
    }

    checkWinOrLose();
}

void Game::checkWinOrLose() {
    // Win conditions
    if (mode == GameMode::Stomped && countGridEggs() == 0) {
        int bonus = 2500 + (stompedLevelIdx + 1) * 500;
        score += bonus;
        audio->playSfx("reward", 1.0f);
        screen = ScreenState::StageClear;
        return;
    }
    if (mode == GameMode::Fossil && fossilFragsFound >= 3) {
        fossilsAssembled++;
        score += 5000 + fossilRound * 1000;
        audio->playSfx("reward", 1.0f);
        audio->playSfx("roar", 0.9f);
        screen = ScreenState::FossilReveal;
        return;
    }
    if (mode == GameMode::TimeTrial && rowsCleared >= targetRows && countGridEggs() == 0) {
        audio->playSfx("reward", 1.0f);
        submitHighScore();
        screen = ScreenState::StageClear;
        return;
    }

    // Lose condition: any egg crosses DANGER_Y
    for (int r = 0; r < GRID_ROWS; ++r) {
        for (int c = 0; c < colsForRow(r); ++c) {
            if (grid[r][c].color < 0) continue;
            float ex, ey;
            cellCenter(r, c, ex, ey);
            if (ey + EGG_H * 0.45f >= DANGER_Y) {
                if (mode == GameMode::TimeTrial) {
                    // Time Trial: can't lose! Clear bottom-most occupied row with +5s penalty
                    for (int cc = 0; cc < colsForRow(r); ++cc) {
                        if (grid[r][cc].color >= 0) {
                            float px, py; cellCenter(r, cc, px, py);
                            spawnPopParticles(px, py, grid[r][cc].color);
                            grid[r][cc] = EggCell{};
                        }
                    }
                    elapsedTime += 5.0f;
                    spawnFloatText("+5.0s", (PLAY_LEFT + PLAY_RIGHT) * 0.5f, DANGER_Y - 20, 1.0f, 0.3f, 0.3f, 1.1f);
                    audio->playSfx("warning", 0.8f);
                    return;
                }
                audio->playSfx("xgameover", 1.0f);
                submitHighScore();
                screen = ScreenState::GameOver;
                return;
            }
        }
    }
}

bool Game::update(float dt) {
    if (dt > 0.05f) dt = 0.05f;
    globalAnim += dt;

    if (shakeTimer > 0.0f) {
        shakeTimer -= dt;
        float mag = shakeMag * (shakeTimer / 0.35f);
        gfx->setShake((float)randRange(-100, 100) * 0.01f * mag,
                      (float)randRange(-100, 100) * 0.01f * mag);
    } else {
        gfx->setShake(0.0f, 0.0f);
    }

    // Global Y toggle aspect ratio on Title/Menu
    const auto& in = input->state();
    if (in.minusPressed) {
        save.stretch16x9 ^= 1;
        writeSave();
        audio->playSfx("click", 0.7f);
    }

    switch (screen) {
        case ScreenState::Title:        updateTitle(dt); break;
        case ScreenState::Menu:         updateMenu(dt); break;
        case ScreenState::Playing:      updatePlaying(dt); break;
        case ScreenState::Paused:       updatePaused(dt); break;
        case ScreenState::Options:      updateOptions(dt); break;
        case ScreenState::HighScores:   updateHighScores(dt); break;
        case ScreenState::Tutorial:     updateTutorial(dt); break;
        case ScreenState::StageClear:
        case ScreenState::FossilReveal:
        case ScreenState::GameOver:     updateOverlayEnd(dt); break;
    }

    return !quitRequested;
}

void Game::updateTitle(float /*dt*/) {
    const auto& in = input->state();
    if (in.aPressed || in.plusPressed || in.touchPressed) {
        audio->playSfx("click", 0.85f);
        screen = ScreenState::Menu;
    }
}

void Game::updateMenu(float /*dt*/) {
    const auto& in = input->state();
    if (in.upPressed)   { menuFocus = (menuFocus + 7) % 8; audio->playSfx("click", 0.5f); }
    if (in.downPressed) { menuFocus = (menuFocus + 1) % 8; audio->playSfx("click", 0.5f); }
    if (in.leftPressed) {
        diff = (Difficulty)(((int)diff + 2) % 3);
        audio->playSfx("click", 0.6f);
    }
    if (in.rightPressed) {
        diff = (Difficulty)(((int)diff + 1) % 3);
        audio->playSfx("click", 0.6f);
    }

    auto activateItem = [&](int idx) {
        audio->playSfx("click", 0.85f);
        if (idx >= 0 && idx <= 3) {
            startNewGame((GameMode)idx, diff);
        } else if (idx == 4) {
            tutorialPage = 0;
            screen = ScreenState::Tutorial;
        } else if (idx == 5) {
            hsTab = (int)mode;
            screen = ScreenState::HighScores;
        } else if (idx == 6) {
            prevScreen = ScreenState::Menu;
            optFocus = 0;
            screen = ScreenState::Options;
        } else if (idx == 7) {
            quitRequested = true;
        }
    };

    if (in.aPressed) activateItem(menuFocus);

    // Touch / virtual cursor hit testing on menu buttons
    if (in.touchPressed) {
        float px = in.touchX, py = in.touchY;
        // 4 mode buttons on right panel: x=330..610, y=90 + i*54
        for (int i = 0; i < 4; ++i) {
            if (hitRect(px, py, 330, 88 + i * 52, 280, 44)) {
                menuFocus = i;
                activateItem(i);
                return;
            }
        }
        // Difficulty selector: x=330..610, y=308..342
        for (int d = 0; d < 3; ++d) {
            if (hitRect(px, py, 330 + d * 95, 306, 90, 34)) {
                diff = (Difficulty)d;
                audio->playSfx("click", 0.7f);
                return;
            }
        }
        // Bottom 4 utility buttons: Tutorial, Scores, Options, Exit
        for (int b = 0; b < 4; ++b) {
            float bx = 330 + (b % 2) * 144;
            float by = 356 + (b / 2) * 44;
            if (hitRect(px, py, bx, by, 136, 36)) {
                activateItem(4 + b);
                return;
            }
        }
    }
}

void Game::updatePlaying(float dt) {
    const auto& in = input->state();
    elapsedTime += dt;

    if (in.plusPressed) {
        pauseFocus = 0;
        screen = ScreenState::Paused;
        audio->playSfx("click", 0.75f);
        return;
    }

    // In-game menu is opened cleanly via '+' (Plus) button only

    // Swap current & next egg with B / X / ZL
    if (in.bPressed || in.xPressed || in.zlPressed) {
        std::swap(curEggColor, nextEggColor);
        audio->playSfx("click", 0.65f);
    }

    // Smooth ceiling animation
    float targetCeilY = (float)ceilingDrops * ROW_DY;
    ceilingYOffset += (targetCeilY - ceilingYOffset) * std::min(1.0f, dt * 10.0f);

    // Aiming: BOTH Left Stick and Right Stick (+ D-Pad) adjust aim smoothly
    float aimSpeed = 2.05f;
    float stickX = (fabsf(in.lx) >= fabsf(in.rx)) ? in.lx : in.rx;
    if (fabsf(stickX) > 0.01f) {
        aimAngle += stickX * aimSpeed * dt;
    } else {
        if (in.leftDown)  aimAngle -= aimSpeed * dt;
        if (in.rightDown) aimAngle += aimSpeed * dt;
    }

    // Optional Gyro aiming (fluid & responsive across full arc)
    if (save.gyroAim && fabsf(in.gyroZ) > 0.008f) {
        aimAngle -= in.gyroZ * 11.5f * dt;
    }

    // Touchscreen aiming (drag in playfield -> aim; release -> fire!)
    if (in.touchDown && in.touchX >= 150.0f && in.touchY < SLING_Y - 10.0f) {
        aimAngle = atan2f(in.touchY - (SLING_Y - 14.0f), in.touchX - SLING_X);
    }
    // Clamp aim angle strictly upward (-168 deg .. -12 deg)
    if (aimAngle > -0.22f) aimAngle = -0.22f;
    if (aimAngle < -kPi + 0.22f) aimAngle = -kPi + 0.22f;

    // Fire trigger: A / ZR / R / Touch release inside playfield
    if (in.aPressed || in.zrPressed || in.rPressed ||
        (in.touchReleased && in.touchX >= 150.0f && in.touchY < SLING_Y - 10.0f)) {
        fireEgg();
    }

    // Update flying egg projectile
    if (shot.active) {
        int subSteps = 4;
        float sdt = dt / (float)subSteps;
        for (int s = 0; s < subSteps && shot.active; ++s) {
            shot.x += shot.vx * sdt;
            shot.y += shot.vy * sdt;
            shot.angle += 8.0f * sdt;

            // Bounce off rock walls
            float minX = PLAY_LEFT + EGG_W * 0.5f;
            float maxX = PLAY_RIGHT - EGG_W * 0.5f;
            if (shot.x < minX) {
                shot.x = minX;
                shot.vx = -shot.vx;
                audio->playSfx("click", 0.55f);
            } else if (shot.x > maxX) {
                shot.x = maxX;
                shot.vx = -shot.vx;
                audio->playSfx("click", 0.55f);
            }

            // Check hit against Whirley!
            if (whirley.active && !whirley.hit) {
                if (hypotf(shot.x - whirley.x, shot.y - whirley.y) < 36.0f) {
                    whirley.hit = true;
                    whirley.active = false;
                    whirleysWhacked++;
                    score += 2500;
                    nextEggColor = 10; // Reward a Dynamite egg!
                    audio->playSfx("whirleyhit", 1.0f);
                    audio->playSfx("reward", 0.9f);
                    spawnFloatText("WHIRLEY +2500!", whirley.x, whirley.y, 1.0f, 0.95f, 0.2f, 1.2f);
                    input->rumble(0.5f, 0.7f, 0.15f);
                }
            }

            // Check ceiling hit
            if (shot.y <= PLAY_TOP + ceilingYOffset + EGG_H * 0.45f) {
                shot.y = PLAY_TOP + ceilingYOffset + EGG_H * 0.45f;
                landFlyingEgg();
                break;
            }

            // Check collision with existing eggs
            bool hitEgg = false;
            for (int r = 0; r < GRID_ROWS && !hitEgg; ++r) {
                for (int c = 0; c < colsForRow(r); ++c) {
                    if (grid[r][c].color < 0) continue;
                    float ex, ey;
                    cellCenter(r, c, ex, ey);
                    if (hypotf(shot.x - ex, shot.y - ey) < 31.5f) {
                        hitEgg = true;
                        break;
                    }
                }
            }
            if (hitEgg) {
                landFlyingEgg();
                break;
            }
        }
    }

    // Mode timers
    if (mode == GameMode::Endless) {
        endlessRowTimer -= dt;
        if (endlessRowTimer <= 0.0f) {
            pushTopRow(score > 15000);
            rowsCleared++;
            endlessRowInterval = std::max(4.5f, endlessRowInterval * 0.97f);
            endlessRowTimer = endlessRowInterval;
            checkWinOrLose();
        }
        kroneyTimer -= dt;
        if (kroneyTimer <= 0.0f) {
            kroneyTimer = kroneyMax;
            triggerWhirley();
        }
    } else if (mode == GameMode::Fossil) {
        kroneyTimer -= dt;
        if (kroneyTimer <= 0.0f) {
            kroneyTimer = kroneyMax;
            dropCeilingOneRow();
            checkWinOrLose();
        }
    }

    // Update Whirley
    if (whirley.active) {
        whirley.x += whirley.vx * dt;
        whirley.animT += dt;
        if (whirley.x < PLAY_LEFT - 60.0f || whirley.x > PLAY_RIGHT + 60.0f) {
            whirley.active = false;
            if (!whirley.hit && numColors < 8) {
                numColors++;
                spawnFloatText("NEW COLOR!", (PLAY_LEFT + PLAY_RIGHT) * 0.5f, 110.0f, 1.0f, 0.5f, 0.3f, 1.1f);
            }
        }
    }

    // Update Mama foot anim & wobbles
    if (mamaFootAnim > 0.0f) mamaFootAnim = std::max(0.0f, mamaFootAnim - dt);
    if (comboBannerTimer > 0.0f) comboBannerTimer = std::max(0.0f, comboBannerTimer - dt);

    for (int r = 0; r < GRID_ROWS; ++r)
        for (int c = 0; c < GRID_COLS; ++c)
            if (grid[r][c].wobble > 0.0f)
                grid[r][c].wobble = std::max(0.0f, grid[r][c].wobble - dt);

    // Update falling eggs
    for (auto it = fallingEggs.begin(); it != fallingEggs.end(); ) {
        it->vy += 680.0f * dt;
        it->x += it->vx * dt;
        it->y += it->vy * dt;
        it->angle += it->vAngle * dt;
        it->life -= dt;
        if (it->life <= 0.0f || it->y > 520.0f) it = fallingEggs.erase(it);
        else ++it;
    }

    // Update particles
    for (auto it = particles.begin(); it != particles.end(); ) {
        it->vy += 260.0f * dt;
        it->x += it->vx * dt;
        it->y += it->vy * dt;
        it->life -= dt;
        if (it->life <= 0.0f) it = particles.erase(it);
        else ++it;
    }

    // Update floating texts
    for (auto it = floatTexts.begin(); it != floatTexts.end(); ) {
        it->y += it->vy * dt;
        it->life -= dt;
        if (it->life <= 0.0f) it = floatTexts.erase(it);
        else ++it;
    }
}

void Game::updatePaused(float /*dt*/) {
    const auto& in = input->state();
    if (in.bPressed || in.plusPressed) { screen = ScreenState::Playing; audio->playSfx("click", 0.7f); return; }
    if (in.upPressed)   { pauseFocus = (pauseFocus + 3) % 4; audio->playSfx("click", 0.5f); }
    if (in.downPressed) { pauseFocus = (pauseFocus + 1) % 4; audio->playSfx("click", 0.5f); }

    auto act = [&](int idx) {
        audio->playSfx("click", 0.8f);
        if (idx == 0) screen = ScreenState::Playing;
        else if (idx == 1) startNewGame(mode, diff);
        else if (idx == 2) { prevScreen = ScreenState::Paused; optFocus = 0; screen = ScreenState::Options; }
        else if (idx == 3) { screen = ScreenState::Menu; audio->playMusic("omniphilia"); }
    };
    if (in.aPressed) act(pauseFocus);
    if (in.touchPressed) {
        for (int i = 0; i < 4; ++i) {
            if (hitRect(in.touchX, in.touchY, 210, 170 + i * 48, 220, 38)) { act(i); return; }
        }
    }
}

void Game::updateOptions(float /*dt*/) {
    const auto& in = input->state();
    if (in.bPressed) { writeSave(); screen = prevScreen; audio->playSfx("click", 0.75f); return; }
    if (in.upPressed)   { optFocus = (optFocus + 6) % 7; audio->playSfx("click", 0.5f); }
    if (in.downPressed) { optFocus = (optFocus + 1) % 7; audio->playSfx("click", 0.5f); }

    int dir = in.rightPressed ? 1 : (in.leftPressed ? -1 : 0);
    if (dir != 0 || in.aPressed) {
        if (optFocus == 0 && dir != 0) {
            save.musicVol = std::clamp(save.musicVol + dir * 0.1f, 0.0f, 1.0f);
            audio->setMusicVolume(save.musicVol);
        } else if (optFocus == 1 && dir != 0) {
            save.sfxVol = std::clamp(save.sfxVol + dir * 0.1f, 0.0f, 1.0f);
            audio->setSfxVolume(save.sfxVol);
            audio->playSfx("click", 0.8f);
        } else if (optFocus == 2) {
            save.stretch16x9 ^= 1; audio->playSfx("click", 0.7f);
        } else if (optFocus == 3) {
            save.aimGuide ^= 1; audio->playSfx("click", 0.7f);
        } else if (optFocus == 4) {
            save.rumble ^= 1; input->setRumbleEnabled(save.rumble != 0); audio->playSfx("click", 0.7f);
            if (save.rumble) input->rumble(0.4f, 0.4f, 0.1f);
        } else if (optFocus == 5) {
            save.gyroAim ^= 1; audio->playSfx("click", 0.7f);
        } else if (optFocus == 6 && in.aPressed) {
            writeSave(); screen = prevScreen; audio->playSfx("click", 0.8f);
        }
    }
    if (in.touchPressed && hitRect(in.touchX, in.touchY, 240, 388, 160, 38)) {
        writeSave(); screen = prevScreen; audio->playSfx("click", 0.8f);
    }
}

void Game::updateHighScores(float /*dt*/) {
    const auto& in = input->state();
    if (in.leftPressed || in.lPressed)  { hsTab = (hsTab + 3) % 4; audio->playSfx("click", 0.6f); }
    if (in.rightPressed || in.rPressed) { hsTab = (hsTab + 1) % 4; audio->playSfx("click", 0.6f); }
    if (in.bPressed || in.aPressed || (in.touchPressed && hitRect(in.touchX, in.touchY, 240, 400, 160, 38))) {
        screen = ScreenState::Menu;
        audio->playSfx("click", 0.75f);
    }
}

void Game::updateTutorial(float /*dt*/) {
    const auto& in = input->state();
    if (in.leftPressed && tutorialPage > 0) { tutorialPage--; audio->playSfx("click", 0.6f); }
    if (in.rightPressed || in.aPressed || in.touchPressed) {
        if (tutorialPage < 2) { tutorialPage++; audio->playSfx("click", 0.6f); }
        else { screen = ScreenState::Menu; audio->playSfx("click", 0.75f); }
    }
    if (in.bPressed) { screen = ScreenState::Menu; audio->playSfx("click", 0.75f); }
}

void Game::updateOverlayEnd(float /*dt*/) {
    const auto& in = input->state();
    if (in.aPressed || in.touchPressed) {
        audio->playSfx("click", 0.85f);
        if (screen == ScreenState::StageClear) {
            if (mode == GameMode::Stomped) {
                setupStompedLevel(stompedLevelIdx + 1);
                screen = ScreenState::Playing;
            } else {
                screen = ScreenState::Menu;
                audio->playMusic("omniphilia");
            }
        } else if (screen == ScreenState::FossilReveal) {
            setupFossilRound(fossilRound + 1);
            screen = ScreenState::Playing;
        } else {
            startNewGame(mode, diff);
        }
    } else if (in.bPressed) {
        audio->playSfx("click", 0.8f);
        screen = ScreenState::Menu;
        audio->playMusic("omniphilia");
    }
}

// ============================================================================
// RENDERING
// ============================================================================

void Game::render() {
    switch (screen) {
        case ScreenState::Title:        renderTitle(); break;
        case ScreenState::Menu:         renderMenu(); break;
        case ScreenState::Playing:      renderPlaying(); break;
        case ScreenState::Paused:       renderPlaying(); renderPaused(); break;
        case ScreenState::Options:
            if (prevScreen == ScreenState::Playing || prevScreen == ScreenState::Paused) renderPlaying();
            else renderMenu();
            renderOptions();
            break;
        case ScreenState::HighScores:   renderMenu(); renderHighScores(); break;
        case ScreenState::Tutorial:     renderMenu(); renderTutorial(); break;
        case ScreenState::StageClear:   renderPlaying(); renderStageClear(); break;
        case ScreenState::FossilReveal: renderPlaying(); renderFossilReveal(); break;
        case ScreenState::GameOver:     renderPlaying(); renderGameOver(); break;
    }

    // Virtual cursor hidden on Switch
}

void Game::renderTitle() {
    const Texture& t = assets->tex("title");
    gfx->drawTex(t, 0, 0, 640, 480);

    float pulse = 0.65f + 0.35f * sinf(globalAnim * 4.2f);
    gfx->drawRect(140, 405, 360, 42, 0.0f, 0.0f, 0.0f, 0.55f);
    assets->drawText(*gfx, "whitefont", "PRESS A OR TOUCH TO PLAY", 320, 414,
                     TextAlign::Center, 1.0f, 0.95f, 0.35f, pulse, 0.95f);
    assets->drawText(*gfx, "tinyfont", "PORT BY BONANO  -  DYNOMITE-NX", 320, 460,
                     TextAlign::Center, 0.9f, 0.95f, 0.85f, 0.85f, 1.0f);
}

void Game::renderMenu() {
    // Authentic PC background: untouched stone sidebar + jungle intro screen
    gfx->drawTex(assets->tex("sidebar"), 0, 0, 150, 480);
    gfx->drawTex(assets->tex("introscreen"), 150, 0, 490, 480);

    // Fill the circular emblem on sidebar cleanly with a dark stone disc + decorative egg
    gfx->drawCircle(75, 346, 33, 0.07f, 0.13f, 0.08f, 1.0f);
    const Texture& eggSheet = assets->tex("eggsheet");
    if (eggSheet.id) {
        int ef = ((int)(globalAnim * 1.5f)) % 6;
        gfx->drawTexSub(eggSheet, (float)(ef * 35), 0, 35, 39, 57.5f, 326.5f, 35, 39);
    }

    // Authentic Inchy portrait (clean single-frame TutorInchy without red cutout artifact)
    const Texture& ti = assets->tex("tutorinchy");
    if (ti.id) {
        gfx->drawTex(ti, 186, 118, 88, 90);
    }

    // Mode description stone dialog panel using PopCap dialog.gif
    const Texture& dlg = assets->tex("dialog");
    if (dlg.id) {
        gfx->drawTex(dlg, 158, 224, 162, 184);
    } else {
        gfx->drawRect(158, 224, 162, 184, 0.08f, 0.14f, 0.08f, 0.88f);
    }
    assets->drawText(*gfx, "whitefont2", "MODE INFO", 239, 240, TextAlign::Center, 1.0f, 0.92f, 0.35f, 1.0f, 0.95f);
    const char* desc1 = "Endless wall of eggs!";
    const char* desc2 = "Watch out for Whirley!";
    int selMode = (menuFocus <= 3) ? menuFocus : (int)mode;
    if (selMode == 1) { desc1 = "30 Official Puzzles!"; desc2 = "Don't anger Mama!"; }
    else if (selMode == 2) { desc1 = "15 Dinosaur Fossils!"; desc2 = "Free 3 fragments!"; }
    else if (selMode == 3) { desc1 = "Clear fast! No losing!"; desc2 = "Beat your best time!"; }
    assets->drawText(*gfx, "tinyfont", desc1, 239, 276, TextAlign::Center, 1.0f, 1.0f, 0.95f, 1.0f, 1.0f);
    assets->drawText(*gfx, "tinyfont", desc2, 239, 294, TextAlign::Center, 0.88f, 0.98f, 0.82f, 1.0f, 1.0f);
    assets->drawText(*gfx, "tinyfont", "L/R: DIFFICULTY", 239, 340, TextAlign::Center, 0.85f, 0.95f, 1.0f, 0.95f, 1.0f);
    assets->drawText(*gfx, "tinyfont", "MINUS: 4:3 / 16:9", 239, 358, TextAlign::Center, 0.85f, 0.95f, 1.0f, 0.95f, 1.0f);

    // PopCap golden header
    assets->drawText(*gfx, "announcefont", "DYNOMITE! DELUXE", 464, 32, TextAlign::Center, 1.0f, 0.94f, 0.30f, 1.0f, 0.72f);

    // 4 Game Mode buttons using authentic PopCap LargeDButton.gif
    const Texture& lbtn = assets->tex("largedbutton");
    for (int i = 0; i < 4; ++i) {
        bool sel = (menuFocus == i);
        float bx = 330, by = 88.0f + i * 52.0f;
        if (lbtn.id) {
            float tint = sel ? 1.15f : 0.82f;
            gfx->drawTex(lbtn, bx, by, 280, 44, tint, sel ? 1.15f : 0.85f, sel ? 0.85f : 0.78f, 1.0f);
        } else {
            gfx->drawRect(bx, by, 280, 44, sel ? 0.28f : 0.12f, sel ? 0.50f : 0.22f, 0.12f, 0.92f);
        }
        assets->drawText(*gfx, "whitefont", kModeNames[i], bx + 140, by + 11,
                         TextAlign::Center, 1.0f, sel ? 1.0f : 0.90f, sel ? 0.45f : 0.82f, 1.0f, 0.90f);
    }

    // Difficulty selector using authentic PopCap dbutton.gif
    const Texture& sbtn = assets->tex("dbutton");
    for (int d = 0; d < 3; ++d) {
        bool active = ((int)diff == d);
        float dx = 330.0f + d * 95.0f;
        if (sbtn.id) {
            gfx->drawTex(sbtn, dx, 306, 90, 34, active ? 1.15f : 0.65f, active ? 0.95f : 0.65f, active ? 0.55f : 0.65f, 1.0f);
        } else {
            gfx->drawRect(dx, 306, 90, 34, active ? 0.72f : 0.16f, active ? 0.45f : 0.20f, 0.14f, 0.92f);
        }
        assets->drawText(*gfx, "whitefont2", kDiffNames[d], dx + 45, 315,
                         TextAlign::Center, 1.0f, active ? 1.0f : 0.78f, active ? 0.65f : 0.75f, 1.0f, 0.92f);
    }

    // 4 utility buttons using PopCap dbutton.gif
    const char* utilLbl[4] = {"TUTORIAL", "HIGH SCORES", "OPTIONS", "EXIT"};
    for (int b = 0; b < 4; ++b) {
        bool sel = (menuFocus == 4 + b);
        float bx = 330.0f + (b % 2) * 144.0f;
        float by = 356.0f + (b / 2) * 44.0f;
        if (sbtn.id) {
            gfx->drawTex(sbtn, bx, by, 136, 36, sel ? 1.15f : 0.78f, sel ? 1.15f : 0.82f, sel ? 0.85f : 0.82f, 1.0f);
        } else {
            gfx->drawRect(bx, by, 136, 36, sel ? 0.28f : 0.12f, sel ? 0.42f : 0.18f, 0.22f, 0.92f);
        }
        assets->drawText(*gfx, "whitefont2", utilLbl[b], bx + 68, by + 10,
                         TextAlign::Center, 1.0f, sel ? 1.0f : 0.88f, sel ? 0.45f : 0.85f, 1.0f, 0.85f);
    }
    assets->drawText(*gfx, "tinyfont", "Port by Bonano", 470, 448, TextAlign::Center, 1.0f, 0.95f, 0.65f, 0.92f, 1.0f);
}

void Game::renderSidebar() {
    gfx->drawTex(assets->tex("sidebar"), 0, 0, 150, 480);

    // Clean stone panel below DYNOMITE! logo for Score & Mode HUD
    gfx->drawRect(14, 122, 122, 184, 0.06f, 0.11f, 0.06f, 0.88f);

    assets->drawText(*gfx, "whitefontsmall", "SCORE", 75, 128, TextAlign::Center, 1.0f, 0.92f, 0.4f, 1.0f, 0.88f);
    assets->drawText(*gfx, "whitefont", std::to_string(score), 75, 146, TextAlign::Center, 1.0f, 1.0f, 1.0f, 1.0f, 0.85f);
    int rankIdx = std::min(19, score / 4000);
    assets->drawText(*gfx, "tinyfont", kRankNames[rankIdx], 75, 170, TextAlign::Center, 0.85f, 1.0f, 0.75f, 1.0f, 1.0f);

    if (mode == GameMode::Stomped) {
        const Texture& mp = assets->tex("mamaportrait");
        if (mp.id) gfx->drawTex(mp, 39, 186, 72, 88);
        float ratio = (float)shotsSinceStomp / (float)std::max(1, shotsUntilStomp);
        gfx->drawRect(22, 278, 106, 12, 0.1f, 0.1f, 0.1f, 0.9f);
        gfx->drawRect(24, 280, 102.0f * std::min(1.0f, ratio), 8,
                      0.4f + 0.6f * ratio, 0.9f * (1.0f - ratio), 0.15f, 1.0f);
        assets->drawText(*gfx, "tinyfont", "LVL " + std::to_string(stompedLevelIdx + 1) + "/30", 75, 294, TextAlign::Center, 1.0f, 0.95f, 0.6f, 1.0f, 1.0f);
    } else if (mode == GameMode::Endless || mode == GameMode::Fossil) {
        const Texture& kh = assets->tex("kroneyhourglasssheet");
        if (kh.id) {
            int fw = kh.w / 6;
            gfx->drawTexSub(kh, 0, 0, (float)fw, (float)kh.h, 47, 186, (float)fw, (float)kh.h);
        }
        float ratio = std::clamp(kroneyTimer / std::max(1.0f, kroneyMax), 0.0f, 1.0f);
        gfx->drawRect(22, 256, 106, 12, 0.1f, 0.1f, 0.1f, 0.9f);
        gfx->drawRect(24, 258, 102.0f * ratio, 8, 0.95f, 0.78f * ratio + 0.15f, 0.2f, 1.0f);
        if (mode == GameMode::Fossil) {
            assets->drawText(*gfx, "tinyfont", kFossilDisplayNames[fossilRound], 75, 274, TextAlign::Center, 1.0f, 0.95f, 0.7f, 1.0f, 0.95f);
            assets->drawText(*gfx, "whitefontsmall", "PARTS " + std::to_string(fossilFragsFound) + "/3", 75, 288, TextAlign::Center, 0.6f, 1.0f, 0.6f, 1.0f, 0.85f);
        } else {
            assets->drawText(*gfx, "tinyfont", "COLORS: " + std::to_string(numColors), 75, 274, TextAlign::Center, 0.85f, 0.95f, 1.0f, 1.0f, 1.0f);
            assets->drawText(*gfx, "tinyfont", "COMBO: " + std::to_string(bestCombo), 75, 290, TextAlign::Center, 0.95f, 1.0f, 0.75f, 1.0f, 1.0f);
        }
    } else if (mode == GameMode::TimeTrial) {
        int mins = (int)elapsedTime / 60;
        int secs = (int)elapsedTime % 60;
        int tenths = (int)(elapsedTime * 10.0f) % 10;
        char tbuf[32];
        std::snprintf(tbuf, sizeof(tbuf), "%02d:%02d.%d", mins, secs, tenths);
        assets->drawText(*gfx, "whitefont", tbuf, 75, 200, TextAlign::Center, 0.6f, 1.0f, 0.9f, 1.0f, 0.9f);
        int left = std::max(0, targetRows - rowsCleared);
        assets->drawText(*gfx, "tinyfont", "ROWS LEFT", 75, 240, TextAlign::Center, 1.0f, 0.9f, 0.5f, 1.0f, 1.0f);
        assets->drawText(*gfx, "whitefont", std::to_string(left), 75, 256, TextAlign::Center, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f);
    }

    // Next Egg centered cleanly inside the circular stone socket on sidebar.jpg
    gfx->drawCircle(75, 346, 33, 0.06f, 0.12f, 0.07f, 1.0f);
    const Texture& eggSheet = assets->tex("eggsheet");
    if (eggSheet.id) {
        int nf = (nextEggColor == 10) ? 16 : (nextEggColor == 11 ? 10 : (nextEggColor % 20));
        gfx->drawTexSub(eggSheet, (float)(nf * 35), 0, 35, 39, 57.5f, 326.5f, 35, 39);
    }
    assets->drawText(*gfx, "tinyfont", "NEXT (B:SWAP)", 75, 386, TextAlign::Center, 0.95f, 0.95f, 0.85f, 1.0f, 0.95f);

    // Subtle console hint at bottom (no overlapping buttons; '+' opens Pause Menu)
    gfx->drawRect(14, 434, 122, 28, 0.06f, 0.12f, 0.07f, 0.88f);
    assets->drawText(*gfx, "tinyfont", "PRESS + FOR MENU", 75, 444, TextAlign::Center, 1.0f, 0.95f, 0.65f, 1.0f, 0.95f);
}

void Game::renderPlaying() {
    renderSidebar();

    // Jungle playfield background
    gfx->drawTex(assets->tex("jungleback"), 150, 0, 490, 480);

    // Danger line indicator
    gfx->drawRect(PLAY_LEFT, DANGER_Y, PLAY_RIGHT - PLAY_LEFT, 2, 1.0f, 0.25f, 0.2f, 0.45f);

    // Ceiling stone bar (descends in Stomped / Fossil)
    const Texture& ceilTex = assets->tex("ceiling");
    if (ceilingYOffset > 1.0f) {
        gfx->drawRect(PLAY_LEFT, PLAY_TOP, PLAY_RIGHT - PLAY_LEFT, ceilingYOffset, 0.28f, 0.24f, 0.20f, 0.92f);
    }
    if (ceilTex.id) {
        for (float x = PLAY_LEFT; x < PLAY_RIGHT; x += (float)ceilTex.w) {
            gfx->drawTex(ceilTex, x, PLAY_TOP + ceilingYOffset - 16.0f, (float)ceilTex.w, (float)ceilTex.h);
        }
    }

    // Aim trajectory guide (raycast with 1 wall bounce)
    if (save.aimGuide && !shot.active) {
        float ax = SLING_X, ay = SLING_Y - 14.0f;
        float vx = cosf(aimAngle), vy = sinf(aimAngle);
        float minX = PLAY_LEFT + EGG_W * 0.5f;
        float maxX = PLAY_RIGHT - EGG_W * 0.5f;
        for (int step = 1; step <= 26; ++step) {
            ax += vx * 16.0f;
            ay += vy * 16.0f;
            if (ax < minX) { ax = minX + (minX - ax); vx = -vx; }
            if (ax > maxX) { ax = maxX - (ax - maxX); vx = -vx; }
            if (ay < PLAY_TOP + ceilingYOffset + 12.0f) break;
            float alpha = 0.85f - (float)step * 0.025f;
            gfx->drawCircle(ax, ay, 3.2f, 1.0f, 0.95f, 0.4f, alpha);
        }
        const Texture& aimx = assets->tex("aimx");
        if (aimx.id) gfx->drawTex(aimx, ax - 14, ay - 14, 28, 28, 1.0f, 1.0f, 1.0f, 0.75f);
    }

    // Draw Grid Eggs
    const Texture& eggSheet = assets->tex("eggsheet");
    const Texture& dynSheet = assets->tex("dynamitesheet");
    for (int r = 0; r < GRID_ROWS; ++r) {
        for (int c = 0; c < colsForRow(r); ++c) {
            const EggCell& cell = grid[r][c];
            if (cell.color < 0) continue;
            float cx, cy;
            cellCenter(r, c, cx, cy);
            float wob = sinf(cell.wobble * 38.0f) * cell.wobble * 6.0f;

            if (cell.color == 10 && dynSheet.id) {
                int fw = dynSheet.w / 3;
                int f = ((int)(globalAnim * 8.0f)) % 3;
                gfx->drawTexSub(dynSheet, (float)(f * fw), 0, (float)fw, (float)dynSheet.h,
                                cx - fw * 0.5f + wob, cy - dynSheet.h * 0.5f, (float)fw, (float)dynSheet.h);
            } else if (eggSheet.id) {
                int frame = (cell.color == 11) ? 10 : (cell.color % 20);
                gfx->drawTexSub(eggSheet, (float)(frame * 35), 0, 35, 39,
                                cx - 17.5f + wob, cy - 19.5f, 35, 39);
            }

            // Highlight Fossil fragment eggs with golden pulsing glow
            if (cell.hasFossil) {
                float p = 0.55f + 0.45f * sinf(globalAnim * 6.0f);
                const Texture& star = assets->tex("wowstarsheet");
                if (star.id) {
                    gfx->drawTexSub(star, 0, 0, (float)star.h, (float)star.h,
                                    cx - 12, cy - 12, 24, 24, 1.0f, 0.9f, 0.3f, p);
                }
            }
        }
    }

    // Draw Whirley flying across
    if (whirley.active) {
        const Texture& wt = assets->tex("whirleysheet");
        if (wt.id) {
            int fw = wt.w / 4, fh = wt.h / 2;
            int f = ((int)(whirley.animT * 10.0f)) % 4;
            int row = (whirley.vx < 0) ? 1 : 0;
            gfx->drawTexSub(wt, (float)(f * fw), (float)(row * fh), (float)fw, (float)fh,
                            whirley.x - fw * 0.5f, whirley.y - fh * 0.5f, (float)fw, (float)fh);
        }
    }

    // Draw Rock Walls (foreground borders)
    gfx->drawTex(assets->tex("leftwall"), 150, 0, 90, 480);
    gfx->drawTex(assets->tex("rightwall"), 560, 0, 80, 480);

    // Draw Slingshot + Dino Helpers (Steggy & Tank)
    const Texture& steg = assets->tex("steggy");
    if (steg.id) gfx->drawTex(steg, 250, 372, 99, 114);
    const Texture& tank = assets->tex("tanksheet");
    if (tank.id) {
        int fw = tank.w / 3;
        int f = ((int)(globalAnim * 2.5f)) % 3;
        gfx->drawTexSub(tank, (float)(f * fw), 0, (float)fw, (float)tank.h, 462, 366, (float)fw, (float)tank.h);
    }
    const Texture& pile = assets->tex("eggpilesheet");
    if (pile.id) {
        int pw = pile.w / 4;
        gfx->drawTexSub(pile, 0, 0, (float)pw, (float)pile.h, 214, 404, (float)pw * 0.78f, (float)pile.h * 0.78f);
    }
    const Texture& sling = assets->tex("slingshot");
    if (sling.id) gfx->drawTex(sling, SLING_X - 60.5f, 355, 121, 130);
    // Elastic rubber bands connecting slingshot forks to egg pouch
    if (!shot.active) {
        float px = SLING_X - cosf(aimAngle) * 10.0f;
        float py = (SLING_Y - 14.0f) - sinf(aimAngle) * 10.0f;
        gfx->drawLine(SLING_X - 38.0f, 384.0f, px, py, 5.0f, 0.86f, 0.68f, 0.32f, 1.0f);
        gfx->drawLine(SLING_X + 38.0f, 384.0f, px, py, 5.0f, 0.86f, 0.68f, 0.32f, 1.0f);
    }

    // Current loaded egg in slingshot
    if (!shot.active && eggSheet.id) {
        int cf = (curEggColor == 10) ? 16 : (curEggColor == 11 ? 10 : (curEggColor % 20));
        gfx->drawTexSubRot(eggSheet, (float)(cf * 35), 0, 35, 39,
                           SLING_X, SLING_Y - 14.0f, 35, 39, aimAngle + kPi * 0.5f);
    }

    // Flying egg
    if (shot.active && eggSheet.id) {
        int sf = (shot.color == 10) ? 16 : (shot.color == 11 ? 10 : (shot.color % 20));
        gfx->drawTexSubRot(eggSheet, (float)(sf * 35), 0, 35, 39,
                           shot.x, shot.y, 35, 39, shot.angle);
    }

    // Falling eggs
    for (const auto& fe : fallingEggs) {
        if (eggSheet.id) {
            int ff = fe.color % 20;
            gfx->drawTexSubRot(eggSheet, (float)(ff * 35), 0, 35, 39,
                               fe.x, fe.y, 35, 39, fe.angle);
        }
    }

    // Particles
    const Texture& ew = assets->tex("eggwhite");
    const Texture& yk = assets->tex("yolksheet");
    const Texture& bm = assets->tex("boomsheet");
    const Texture& st = assets->tex("wowstarsheet");
    const Texture& bt = assets->tex("bolt");
    for (const auto& p : particles) {
        float t = 1.0f - (p.life / p.maxLife);
        float a = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
        if (p.kind == 0 && ew.id) gfx->drawTex(ew, p.x - 5, p.y - 5, 10 * p.scale, 10 * p.scale, 1, 1, 1, a);
        else if (p.kind == 1 && yk.id) gfx->drawTexSub(yk, 0, 0, 37, 30, p.x - 14, p.y - 12, 28 * p.scale, 24 * p.scale, 1, 1, 1, a);
        else if (p.kind == 2 && bm.id) {
            int fw = bm.w / 8;
            int f = std::min(7, (int)(t * 8.0f));
            gfx->drawTexSub(bm, (float)(f * fw), 0, (float)fw, (float)bm.h / 2.0f,
                            p.x - fw * 0.65f, p.y - bm.h * 0.35f, (float)fw * 1.3f, (float)bm.h * 0.65f, 1, 1, 1, a);
        } else if (p.kind == 3 && st.id) {
            gfx->drawTexSub(st, 0, 0, (float)st.h, (float)st.h, p.x - 8, p.y - 8, 16 * p.scale, 16 * p.scale, 1, 1, 0.5f, a);
        } else if (p.kind == 4 && bt.id) {
            gfx->drawRect(PLAY_LEFT, p.y - 8, PLAY_RIGHT - PLAY_LEFT, 16, 0.6f, 0.9f, 1.0f, a * 0.85f);
        }
    }

    // Mama Brontosaurus Stomp Foot!
    if (mamaFootAnim > 0.0f) {
        const Texture& ft = assets->tex("foot");
        if (ft.id) {
            float progress = 1.0f - (mamaFootAnim / 0.85f);
            float fy = (progress < 0.35f) ? (-480.0f + (progress / 0.35f) * 320.0f)
                                          : (-160.0f - ((progress - 0.35f) / 0.65f) * 320.0f);
            gfx->drawTex(ft, 250, fy, 291, 480);
        }
    }

    // Combo Banner
    if (comboBannerTimer > 0.0f) {
        float a = std::min(1.0f, comboBannerTimer * 1.5f);
        assets->drawText(*gfx, "announcefont", comboBannerText, 395, 160,
                         TextAlign::Center, 1.0f, 0.92f, 0.2f, a, 1.1f);
    }

    // Floating score texts
    for (const auto& ft : floatTexts) {
        float a = std::clamp(ft.life / ft.maxLife, 0.0f, 1.0f);
        assets->drawText(*gfx, "whitefont2", ft.text, ft.x, ft.y, TextAlign::Center, ft.r, ft.g, ft.b, a, ft.scale);
    }
}

void Game::renderPaused() {
    gfx->drawRect(0, 0, 640, 480, 0.0f, 0.0f, 0.0f, 0.65f);
    const Texture& dlg = assets->tex("dialog");
    if (dlg.id) gfx->drawTex(dlg, 168, 92, 304, 296);
    else gfx->drawRect(168, 92, 304, 296, 0.08f, 0.16f, 0.09f, 0.95f);

    assets->drawText(*gfx, "announcefont", "PAUSED", 320, 114, TextAlign::Center, 1.0f, 0.92f, 0.25f, 1.0f, 0.95f);

    const Texture& lbtn = assets->tex("largedbutton");
    const char* items[4] = {"RESUME", "RESTART", "OPTIONS", "MAIN MENU"};
    for (int i = 0; i < 4; ++i) {
        bool sel = (pauseFocus == i);
        float by = 166.0f + i * 48.0f;
        if (lbtn.id) {
            gfx->drawTex(lbtn, 200, by, 240, 40, sel ? 1.15f : 0.78f, sel ? 1.15f : 0.82f, sel ? 0.82f : 0.80f, 1.0f);
        } else {
            gfx->drawRect(200, by, 240, 40, sel ? 0.28f : 0.12f, sel ? 0.52f : 0.22f, 0.15f, 0.95f);
        }
        assets->drawText(*gfx, "whitefont", items[i], 320, by + 10, TextAlign::Center,
                         1.0f, sel ? 1.0f : 0.88f, sel ? 0.40f : 0.85f, 1.0f, 0.88f);
    }
}

void Game::renderOptions() {
    gfx->drawRect(0, 0, 640, 480, 0.0f, 0.0f, 0.0f, 0.72f);
    const Texture& dlg = assets->tex("dialog");
    if (dlg.id) gfx->drawTex(dlg, 108, 48, 424, 396);
    else gfx->drawRect(108, 48, 424, 396, 0.08f, 0.15f, 0.10f, 0.96f);

    assets->drawText(*gfx, "announcefont", "OPTIONS", 320, 68, TextAlign::Center, 1.0f, 0.92f, 0.25f, 1.0f, 0.95f);

    char b0[32], b1[32];
    std::snprintf(b0, sizeof(b0), "MUSIC VOL: %d%%", (int)(save.musicVol * 100.0f + 0.5f));
    std::snprintf(b1, sizeof(b1), "SFX VOL: %d%%", (int)(save.sfxVol * 100.0f + 0.5f));
    const char* rows[7] = {
        b0, b1,
        save.stretch16x9 ? "SCREEN: 16:9 FULL" : "SCREEN: 4:3 CLASSIC",
        save.aimGuide ? "AIM GUIDE: ON" : "AIM GUIDE: OFF",
        save.rumble ? "HD RUMBLE: ON" : "HD RUMBLE: OFF",
        save.gyroAim ? "GYRO AIM: ON" : "GYRO AIM: OFF",
        "SAVE & BACK (B)"
    };
    const Texture& lbtn = assets->tex("largedbutton");
    for (int i = 0; i < 7; ++i) {
        bool sel = (optFocus == i);
        float by = 122.0f + i * 42.0f;
        if (lbtn.id) {
            gfx->drawTex(lbtn, 146, by, 348, 36, sel ? 1.15f : 0.78f, sel ? 1.15f : 0.82f, sel ? 0.82f : 0.80f, 1.0f);
        } else {
            gfx->drawRect(146, by, 348, 36, sel ? 0.26f : 0.12f, sel ? 0.48f : 0.20f, 0.16f, 0.95f);
        }
        assets->drawText(*gfx, "whitefontsmall", rows[i], 320, by + 10, TextAlign::Center,
                         1.0f, sel ? 1.0f : 0.90f, sel ? 0.40f : 0.88f, 1.0f, 0.95f);
    }
}

void Game::renderHighScores() {
    gfx->drawRect(0, 0, 640, 480, 0.0f, 0.0f, 0.0f, 0.72f);
    const Texture& dlg = assets->tex("dialog");
    if (dlg.id) gfx->drawTex(dlg, 92, 48, 456, 396);
    else gfx->drawRect(92, 48, 456, 396, 0.08f, 0.14f, 0.10f, 0.96f);

    assets->drawText(*gfx, "announcefont", "HIGH SCORES", 320, 68, TextAlign::Center, 1.0f, 0.92f, 0.25f, 1.0f, 0.90f);
    assets->drawText(*gfx, "whitefontsmall", std::string("< ") + kModeNames[hsTab] + " >",
                     320, 112, TextAlign::Center, 0.65f, 1.0f, 0.82f, 1.0f, 0.95f);

    for (int i = 0; i < 5; ++i) {
        const auto& e = save.boards[hsTab][i];
        float y = 154.0f + i * 42.0f;
        gfx->drawRect(132, y, 376, 34, 0.06f, 0.11f, 0.07f, 0.78f);
        assets->drawText(*gfx, "whitefontsmall", std::to_string(i + 1) + ". " + e.label, 148, y + 9,
                         TextAlign::Left, 1.0f, 0.95f, 0.85f, 1.0f, 0.92f);
        char sbuf[32];
        if (hsTab == (int)GameMode::TimeTrial) {
            int t = e.score;
            std::snprintf(sbuf, sizeof(sbuf), "%02d:%02d.%d", (t / 10) / 60, (t / 10) % 60, t % 10);
        } else {
            std::snprintf(sbuf, sizeof(sbuf), "%d", e.score);
        }
        assets->drawText(*gfx, "whitefontsmall", sbuf, 494, y + 9, TextAlign::Right, 1.0f, 0.92f, 0.35f, 1.0f, 0.92f);
    }

    const Texture& sbtn = assets->tex("dbutton");
    if (sbtn.id) gfx->drawTex(sbtn, 240, 394, 160, 36, 1.1f, 1.1f, 0.85f, 1.0f);
    else gfx->drawRect(240, 394, 160, 36, 0.24f, 0.45f, 0.20f, 0.95f);
    assets->drawText(*gfx, "whitefontsmall", "DONE (B)", 320, 404, TextAlign::Center, 1.0f, 1.0f, 1.0f, 1.0f, 0.95f);
}

void Game::renderTutorial() {
    gfx->drawRect(0, 0, 640, 480, 0.0f, 0.0f, 0.0f, 0.75f);
    const Texture& dlg = assets->tex("dialog");
    if (dlg.id) gfx->drawTex(dlg, 86, 56, 468, 368);
    else gfx->drawRect(86, 56, 468, 368, 0.08f, 0.15f, 0.10f, 0.96f);
    const Texture& ti = assets->tex("tutorinchy");
    if (ti.id) gfx->drawTex(ti, 108, 86, 88, 90);

    assets->drawText(*gfx, "announcefont", "HOW TO PLAY", 355, 86, TextAlign::Center, 1.0f, 0.92f, 0.25f, 1.0f, 0.95f);

    if (tutorialPage == 0) {
        assets->drawText(*gfx, "whitefont2", "SWITCH CONTROLS (1/3)", 320, 146, TextAlign::Center, 0.6f, 1.0f, 0.7f, 1.0f, 1.0f);
        assets->drawText(*gfx, "whitefontsmall", "TOUCHSCREEN: DRAG TO AIM, RELEASE TO SHOOT", 320, 190, TextAlign::Center, 1, 1, 1, 1, 0.85f);
        assets->drawText(*gfx, "whitefontsmall", "LEFT / RIGHT STICK / DPAD: AIM SLINGSHOT", 320, 222, TextAlign::Center, 1, 1, 1, 1, 0.85f);
        assets->drawText(*gfx, "whitefontsmall", "A / ZR: FIRE EGG   |   B / ZL: SWAP EGG", 320, 254, TextAlign::Center, 1, 1, 1, 1, 0.85f);
        assets->drawText(*gfx, "whitefontsmall", "PLUS (+): PAUSE MENU  |  MINUS (-): 4:3 / 16:9", 320, 286, TextAlign::Center, 1, 1, 1, 1, 0.85f);
    } else if (tutorialPage == 1) {
        assets->drawText(*gfx, "whitefont2", "MATCHING & COMBOS (2/3)", 320, 146, TextAlign::Center, 0.6f, 1.0f, 0.7f, 1.0f, 1.0f);
        assets->drawText(*gfx, "whitefontsmall", "MATCH 3 OR MORE SAME-COLOR EGGS TO POP!", 320, 190, TextAlign::Center, 1, 1, 1, 1, 0.85f);
        assets->drawText(*gfx, "whitefontsmall", "DROP HANGING CLUSTERS FOR HUGE BONUS!", 320, 222, TextAlign::Center, 1, 1, 1, 1, 0.85f);
        assets->drawText(*gfx, "whitefontsmall", "CHAIN MATCHES FOR DYNAMITE & ZAP EGGS!", 320, 254, TextAlign::Center, 1, 1, 1, 1, 0.85f);
        assets->drawText(*gfx, "whitefontsmall", "HIT FLYING WHIRLEY FOR +2500 & BOMB!", 320, 286, TextAlign::Center, 1, 1, 1, 1, 0.85f);
    } else {
        assets->drawText(*gfx, "whitefont2", "4 GAME MODES (3/3)", 320, 146, TextAlign::Center, 0.6f, 1.0f, 0.7f, 1.0f, 1.0f);
        assets->drawText(*gfx, "whitefontsmall", "ENDLESS: SURVIVE RISING WALLS & WHIRLEY", 320, 190, TextAlign::Center, 1, 1, 1, 1, 0.85f);
        assets->drawText(*gfx, "whitefontsmall", "STOMPED: 30 OFFICIAL LEVELS + MAMA STOMP", 320, 222, TextAlign::Center, 1, 1, 1, 1, 0.85f);
        assets->drawText(*gfx, "whitefontsmall", "FOSSIL: FREE 3 BONES ACROSS 15 DINOSAURS", 320, 254, TextAlign::Center, 1, 1, 1, 1, 0.85f);
        assets->drawText(*gfx, "whitefontsmall", "TIME TRIAL: CLEAR ALL ROWS AS FAST AS YOU CAN", 320, 286, TextAlign::Center, 1, 1, 1, 1, 0.85f);
    }

    assets->drawText(*gfx, "whitefont2", tutorialPage < 2 ? "PRESS A FOR NEXT" : "PRESS A TO FINISH",
                     320, 366, TextAlign::Center, 1.0f, 0.92f, 0.3f, 1.0f, 0.95f);
}

void Game::renderStageClear() {
    gfx->drawRect(0, 0, 640, 480, 0.0f, 0.0f, 0.0f, 0.68f);
    const Texture& cl = assets->tex("cleared");
    if (cl.id) gfx->drawTex(cl, 135, 110, 369, 78);

    assets->drawText(*gfx, "whitefont", "SCORE: " + std::to_string(score), 320, 220, TextAlign::Center, 1.0f, 0.95f, 0.4f, 1.0f, 1.0f);
    assets->drawText(*gfx, "whitefont2", "EGGS BROKEN: " + std::to_string(eggsBroken), 320, 260, TextAlign::Center, 1, 1, 1, 1, 0.95f);
    assets->drawText(*gfx, "whitefont2", "EGGS DROPPED: " + std::to_string(eggsDropped), 320, 286, TextAlign::Center, 1, 1, 1, 1, 0.95f);
    assets->drawText(*gfx, "whitefont", "PRESS A TO CONTINUE", 320, 344, TextAlign::Center, 0.6f, 1.0f, 0.6f, 1.0f, 0.95f);
}

void Game::renderFossilReveal() {
    gfx->drawRect(0, 0, 640, 480, 0.0f, 0.0f, 0.0f, 0.78f);
    gfx->drawRect(100, 44, 440, 392, 0.10f, 0.14f, 0.08f, 0.96f);
    assets->drawText(*gfx, "announcefont", "FOSSIL ASSEMBLED!", 320, 58, TextAlign::Center, 1.0f, 0.92f, 0.25f, 1.0f, 0.95f);
    assets->drawText(*gfx, "whitefont", kFossilDisplayNames[fossilRound], 320, 98, TextAlign::Center, 0.7f, 1.0f, 0.7f, 1.0f, 1.0f);

    const Texture& ft = assets->tex(kFossilKeys[fossilRound]);
    if (ft.id) {
        float scale = std::min(340.0f / (float)ft.w, 220.0f / (float)ft.h);
        float dw = ft.w * scale, dh = ft.h * scale;
        gfx->drawTex(ft, 320.0f - dw * 0.5f, 240.0f - dh * 0.5f, dw, dh);
    }

    assets->drawText(*gfx, "whitefont2", "PRESS A FOR NEXT FOSSIL", 320, 386, TextAlign::Center, 1.0f, 0.95f, 0.4f, 1.0f, 1.0f);
}

void Game::renderGameOver() {
    gfx->drawRect(0, 0, 640, 480, 0.0f, 0.0f, 0.0f, 0.72f);
    const Texture& go = assets->tex("gameover");
    if (go.id) gfx->drawTex(go, 200, 86, 239, 129);

    assets->drawText(*gfx, "whitefont", "FINAL SCORE: " + std::to_string(score), 320, 242, TextAlign::Center, 1.0f, 0.95f, 0.35f, 1.0f, 1.0f);
    assets->drawText(*gfx, "whitefont2", "BEST COMBO: " + std::to_string(bestCombo), 320, 278, TextAlign::Center, 1, 1, 1, 1, 0.95f);
    assets->drawText(*gfx, "whitefont2", "PRESS A TO RETRY  |  B FOR MENU", 320, 336, TextAlign::Center, 0.7f, 1.0f, 0.7f, 1.0f, 0.95f);
}
