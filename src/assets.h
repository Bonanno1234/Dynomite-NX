#pragma once
#include "gfx.h"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct GlyphInfo {
    int16_t rx = 0, ry = 0, rw = 0, rh = 0, adv = 0;
    bool valid = false;
};

struct PopFont {
    std::string name;
    std::string imageKey;
    uint16_t ascent = 16;
    uint16_t spaceW = 8;
    bool uppercaseOnly = false;
    std::unordered_map<uint32_t, GlyphInfo> glyphs;
};

struct StompedLevel {
    std::string name;
    uint16_t shotsPerStomp = 10;
    std::vector<uint8_t> queue;
    uint8_t grid[15][10];
};

enum class TextAlign { Left, Center, Right };

class Assets {
public:
    bool loadAll(Gfx& gfx, const std::string& dataDir);
    void shutdown(Gfx& gfx);

    const Texture& tex(const std::string& key);
    const std::string& str(const std::string& id, const std::string& fallback = "") const;

    float measureText(const std::string& fontName, const std::string& text, float scale = 1.0f) const;
    void drawText(Gfx& gfx, const std::string& fontName, const std::string& text,
                  float x, float y, TextAlign align = TextAlign::Left,
                  float r = 1.0f, float g = 1.0f, float b = 1.0f, float a = 1.0f,
                  float scale = 1.0f);

    const std::vector<StompedLevel>& levels() const { return stompedLevels; }

private:
    struct PakEntry {
        uint16_t w = 0, h = 0;
        uint32_t offset = 0, compSize = 0, rawSize = 0;
    };

    bool loadSpritesPakIndex(const std::string& path);
    bool loadFontsBin(const std::string& path);
    bool loadViFontsBin(const std::string& path);
    bool loadLevelsBin(const std::string& path);
    bool loadStringsTxt(const std::string& path);

    Gfx* gfxPtr = nullptr;
    std::string pakPath;
    std::unordered_map<std::string, PakEntry> pakIndex;
    std::unordered_map<std::string, Texture> textures;
    std::unordered_map<std::string, PopFont> fonts;
    std::unordered_map<std::string, std::string> strings;
    std::vector<StompedLevel> stompedLevels;
    Texture emptyTex{};
};
