#include "assets.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

static uint32_t nextUtf8(const std::string& s, size_t& i) {
    uint8_t b0 = (uint8_t)s[i++];
    if (b0 < 0x80) return b0;
    if ((b0 & 0xE0) == 0xC0 && i < s.size()) {
        uint8_t b1 = (uint8_t)s[i++];
        return ((uint32_t)(b0 & 0x1F) << 6) | (b1 & 0x3F);
    }
    if ((b0 & 0xF0) == 0xE0 && i + 1 < s.size()) {
        uint8_t b1 = (uint8_t)s[i++];
        uint8_t b2 = (uint8_t)s[i++];
        return ((uint32_t)(b0 & 0x0F) << 12) | ((uint32_t)(b1 & 0x3F) << 6) | (b2 & 0x3F);
    }
    if ((b0 & 0xF8) == 0xF0 && i + 2 < s.size()) {
        uint8_t b1 = (uint8_t)s[i++];
        uint8_t b2 = (uint8_t)s[i++];
        uint8_t b3 = (uint8_t)s[i++];
        return ((uint32_t)(b0 & 0x07) << 18) | ((uint32_t)(b1 & 0x3F) << 12) |
               ((uint32_t)(b2 & 0x3F) << 6) | (b3 & 0x3F);
    }
    return '?';
}

static void rle4Decode(const uint8_t* src, size_t srcLen, uint8_t* dst, size_t dstLen) {
    size_t si = 0, di = 0;
    while (si < srcLen && di < dstLen) {
        uint8_t ctrl = src[si++];
        if (ctrl & 0x80) {
            int run = (ctrl & 0x7F) + 1;
            if (si + 4 > srcLen) break;
            uint8_t p0 = src[si], p1 = src[si + 1], p2 = src[si + 2], p3 = src[si + 3];
            si += 4;
            for (int k = 0; k < run && di + 4 <= dstLen; ++k) {
                dst[di++] = p0; dst[di++] = p1; dst[di++] = p2; dst[di++] = p3;
            }
        } else {
            int lit = ctrl + 1;
            size_t bytes = (size_t)lit * 4;
            if (si + bytes > srcLen) bytes = srcLen - si;
            if (di + bytes > dstLen) bytes = dstLen - di;
            std::memcpy(dst + di, src + si, bytes);
            si += bytes;
            di += bytes;
        }
    }
}

bool Assets::loadAll(Gfx& gfx, const std::string& dataDir) {
    gfxPtr = &gfx;
    pakPath = dataDir + "/sprites.pak";
    if (!loadSpritesPakIndex(pakPath)) return false;
    loadFontsBin(dataDir + "/fonts.bin");
    // Override with full UTF-8 Vietnamese bitmap fonts if present
    loadViFontsBin(dataDir + "/vi_fonts.bin");
    loadLevelsBin(dataDir + "/levels.bin");
    loadStringsTxt(dataDir + "/strings.txt");
    return true;
}

void Assets::shutdown(Gfx& gfx) {
    for (auto& kv : textures) gfx.destroyTexture(kv.second);
    textures.clear();
}

bool Assets::loadSpritesPakIndex(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[4];
    uint32_t count = 0;
    if (std::fread(magic, 1, 4, f) != 4 || std::memcmp(magic, "DPK1", 4) != 0) {
        std::fclose(f); return false;
    }
    if (std::fread(&count, 4, 1, f) != 1) { std::fclose(f); return false; }
    for (uint32_t i = 0; i < count; ++i) {
        char nameBuf[48];
        PakEntry e;
        if (std::fread(nameBuf, 1, 48, f) != 48) break;
        nameBuf[47] = '\0';
        std::fread(&e.w, 2, 1, f);
        std::fread(&e.h, 2, 1, f);
        std::fread(&e.offset, 4, 1, f);
        std::fread(&e.compSize, 4, 1, f);
        std::fread(&e.rawSize, 4, 1, f);
        pakIndex[std::string(nameBuf)] = e;
    }
    std::fclose(f);
    return !pakIndex.empty();
}

const Texture& Assets::tex(const std::string& key) {
    auto it = textures.find(key);
    if (it != textures.end()) return it->second;
    auto pit = pakIndex.find(key);
    if (pit == pakIndex.end() || !gfxPtr) return emptyTex;
    const PakEntry& e = pit->second;
    FILE* f = std::fopen(pakPath.c_str(), "rb");
    if (!f) return emptyTex;
    std::fseek(f, (long)e.offset, SEEK_SET);
    std::vector<uint8_t> comp(e.compSize);
    if (std::fread(comp.data(), 1, e.compSize, f) != e.compSize) {
        std::fclose(f); return emptyTex;
    }
    std::fclose(f);
    std::vector<uint8_t> rgba(e.rawSize, 0);
    rle4Decode(comp.data(), comp.size(), rgba.data(), rgba.size());
    Texture t = gfxPtr->createTextureRGBA(e.w, e.h, rgba.data());
    auto res = textures.emplace(key, t);
    return res.first->second;
}

bool Assets::loadFontsBin(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[4];
    uint32_t count = 0;
    if (std::fread(magic, 1, 4, f) != 4 || std::memcmp(magic, "DFN1", 4) != 0) {
        std::fclose(f); return false;
    }
    std::fread(&count, 4, 1, f);
    for (uint32_t i = 0; i < count; ++i) {
        char nameBuf[32], imgBuf[32];
        uint16_t asc, spw, upOnly, gcnt;
        std::fread(nameBuf, 1, 32, f); nameBuf[31] = '\0';
        std::fread(imgBuf, 1, 32, f); imgBuf[31] = '\0';
        std::fread(&asc, 2, 1, f);
        std::fread(&spw, 2, 1, f);
        std::fread(&upOnly, 2, 1, f);
        std::fread(&gcnt, 2, 1, f);
        PopFont pf;
        pf.name = nameBuf; pf.imageKey = imgBuf;
        pf.ascent = asc; pf.spaceW = spw; pf.uppercaseOnly = (upOnly != 0);
        for (uint16_t g = 0; g < gcnt; ++g) {
            uint8_t ch = 0; int16_t rx, ry, rw, rh, adv;
            std::fread(&ch, 1, 1, f);
            std::fread(&rx, 2, 1, f); std::fread(&ry, 2, 1, f);
            std::fread(&rw, 2, 1, f); std::fread(&rh, 2, 1, f);
            std::fread(&adv, 2, 1, f);
            pf.glyphs[(uint32_t)ch] = {rx, ry, rw, rh, adv, true};
        }
        fonts[pf.name] = std::move(pf);
    }
    std::fclose(f);
    return true;
}

bool Assets::loadViFontsBin(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[4];
    uint32_t count = 0;
    if (std::fread(magic, 1, 4, f) != 4 || std::memcmp(magic, "VFN1", 4) != 0) {
        std::fclose(f); return false;
    }
    std::fread(&count, 4, 1, f);
    for (uint32_t i = 0; i < count; ++i) {
        char nameBuf[32], imgBuf[32];
        uint16_t asc, spw, upOnly, gcnt;
        std::fread(nameBuf, 1, 32, f); nameBuf[31] = '\0';
        std::fread(imgBuf, 1, 32, f); imgBuf[31] = '\0';
        std::fread(&asc, 2, 1, f);
        std::fread(&spw, 2, 1, f);
        std::fread(&upOnly, 2, 1, f);
        std::fread(&gcnt, 2, 1, f);
        PopFont pf;
        pf.name = nameBuf; pf.imageKey = imgBuf;
        pf.ascent = asc; pf.spaceW = spw; pf.uppercaseOnly = (upOnly != 0);
        for (uint16_t g = 0; g < gcnt; ++g) {
            uint32_t cp = 0; int16_t rx, ry, rw, rh, adv;
            std::fread(&cp, 4, 1, f);
            std::fread(&rx, 2, 1, f); std::fread(&ry, 2, 1, f);
            std::fread(&rw, 2, 1, f); std::fread(&rh, 2, 1, f);
            std::fread(&adv, 2, 1, f);
            pf.glyphs[cp] = {rx, ry, rw, rh, adv, true};
        }
        fonts[pf.name] = std::move(pf);
    }
    std::fclose(f);
    return true;
}

bool Assets::loadLevelsBin(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[4]; uint32_t count = 0;
    if (std::fread(magic, 1, 4, f) != 4 || std::memcmp(magic, "DLV1", 4) != 0) {
        std::fclose(f); return false;
    }
    std::fread(&count, 4, 1, f);
    stompedLevels.clear(); stompedLevels.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        StompedLevel lv; char nameBuf[48]; uint16_t qlen = 0; uint8_t qpad[64];
        std::fread(nameBuf, 1, 48, f); nameBuf[47] = '\0';
        lv.name = nameBuf;
        std::fread(&lv.shotsPerStomp, 2, 1, f);
        std::fread(&qlen, 2, 1, f);
        std::fread(qpad, 1, 64, f);
        for (int k = 0; k < qlen && k < 64; ++k) if (qpad[k] != 0x14) lv.queue.push_back(qpad[k]);
        std::fread(lv.grid, 1, 150, f);
        stompedLevels.push_back(std::move(lv));
    }
    std::fclose(f);
    return true;
}

bool Assets::loadStringsTxt(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char line[1024];
    while (std::fgets(line, sizeof(line), f)) {
        size_t len = std::strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        char* eq = std::strchr(line, '=');
        if (!eq) continue;
        strings[std::string(line, eq - line)] = std::string(eq + 1);
    }
    std::fclose(f);
    return true;
}

const std::string& Assets::str(const std::string& id, const std::string& fallback) const {
    auto it = strings.find(id);
    return (it != strings.end()) ? it->second : fallback;
}

float Assets::measureText(const std::string& fontName, const std::string& text, float scale) const {
    auto it = fonts.find(fontName);
    if (it == fonts.end()) return (float)text.size() * 8.0f * scale;
    const PopFont& pf = it->second;
    float w = 0.0f;
    size_t i = 0;
    while (i < text.size()) {
        uint32_t cp = nextUtf8(text, i);
        if (cp == ' ') { w += (float)pf.spaceW * scale; continue; }
        auto git = pf.glyphs.find(cp);
        if (git == pf.glyphs.end() && cp < 128) {
            git = pf.glyphs.find((uint32_t)std::toupper((int)cp));
        }
        w += (git != pf.glyphs.end()) ? ((float)git->second.adv * scale) : ((float)pf.spaceW * scale);
    }
    return w;
}

void Assets::drawText(Gfx& gfx, const std::string& fontName, const std::string& text,
                      float x, float y, TextAlign align,
                      float r, float g, float b, float a, float scale) {
    auto it = fonts.find(fontName);
    if (it == fonts.end()) return;
    const PopFont& pf = it->second;
    const Texture& t = tex(pf.imageKey);
    if (!t.id) return;

    float totalW = measureText(fontName, text, scale);
    float cx = x;
    if (align == TextAlign::Center) cx -= totalW * 0.5f;
    else if (align == TextAlign::Right) cx -= totalW;

    size_t i = 0;
    while (i < text.size()) {
        uint32_t cp = nextUtf8(text, i);
        if (cp == ' ') { cx += (float)pf.spaceW * scale; continue; }
        auto git = pf.glyphs.find(cp);
        if (git == pf.glyphs.end() && cp < 128) {
            git = pf.glyphs.find((uint32_t)std::toupper((int)cp));
        }
        if (git == pf.glyphs.end()) { cx += (float)pf.spaceW * scale; continue; }
        const GlyphInfo& gi = git->second;
        gfx.drawTexSub(t, (float)gi.rx, (float)gi.ry, (float)gi.rw, (float)gi.rh,
                       cx, y, (float)gi.rw * scale, (float)gi.rh * scale,
                       r, g, b, a);
        cx += (float)gi.adv * scale;
    }
}
