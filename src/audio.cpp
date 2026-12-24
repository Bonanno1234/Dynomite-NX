#include "audio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dirent.h>

static const int kImaStepTable[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
    34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
    157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
    3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};
static const int kImaIndexTable[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
};

static inline int16_t decodeImaNibble(uint8_t code, int& pred, int& idx) {
    int step = kImaStepTable[idx];
    int delta = step >> 3;
    if (code & 4) delta += step;
    if (code & 2) delta += (step >> 1);
    if (code & 1) delta += (step >> 2);
    pred = (code & 8) ? (pred - delta) : (pred + delta);
    if (pred > 32767) pred = 32767;
    else if (pred < -32768) pred = -32768;
    idx += kImaIndexTable[code & 0x0F];
    if (idx < 0) idx = 0;
    else if (idx > 88) idx = 88;
    return (int16_t)pred;
}

bool Audio::loadWav(const std::string& path, WavData& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char hdr[12];
    if (std::fread(hdr, 1, 12, f) != 12 || std::memcmp(hdr, "RIFF", 4) != 0 || std::memcmp(hdr + 8, "WAVE", 4) != 0) {
        std::fclose(f);
        return false;
    }
    while (!std::feof(f)) {
        char cid[4];
        uint32_t csz = 0;
        if (std::fread(cid, 1, 4, f) != 4 || std::fread(&csz, 4, 1, f) != 1) break;
        if (std::memcmp(cid, "data", 4) == 0) {
            out.samples.resize(csz / 2);
            std::fread(out.samples.data(), 1, csz, f);
            std::fclose(f);
            return !out.samples.empty();
        }
        std::fseek(f, (long)((csz + 1) & ~1u), SEEK_CUR);
    }
    std::fclose(f);
    return false;
}

bool Audio::loadAdp(const std::string& path, std::vector<uint8_t>& outNibbles, uint32_t& outFrames) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[4];
    uint32_t rate = 0, ch = 0, frames = 0;
    if (std::fread(magic, 1, 4, f) != 4 || std::memcmp(magic, "DADP", 4) != 0) {
        std::fclose(f);
        return false;
    }
    std::fread(&rate, 4, 1, f);
    std::fread(&ch, 4, 1, f);
    std::fread(&frames, 4, 1, f);
    outNibbles.resize(frames);
    size_t got = std::fread(outNibbles.data(), 1, frames, f);
    std::fclose(f);
    outFrames = (uint32_t)got;
    return got > 0;
}

void Audio::preloadAllSfx(const std::string& sfxDir) {
    DIR* d = opendir(sfxDir.c_str());
    if (!d) return;
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        std::string name = ent->d_name;
        if (name.size() > 4 && name.substr(name.size() - 4) == ".wav") {
            std::string key = name.substr(0, name.size() - 4);
            WavData wd;
            if (loadWav(sfxDir + "/" + name, wd)) {
                sfxMap.emplace(key, std::move(wd));
            }
        }
    }
    closedir(d);
}

bool Audio::init(const std::string& dataDir) {
    baseDir = dataDir;
    mutexInit(&mixLock);
    preloadAllSfx(dataDir + "/sfx");

    // Preload music tracks into RAM (~19MB total, plenty of RAM on Switch 4GB)
    for (const char* m : {"amazonas", "omniphilia"}) {
        std::vector<uint8_t> nib;
        uint32_t frames = 0;
        if (loadAdp(dataDir + "/music/" + std::string(m) + ".adp", nib, frames)) {
            musicMap.emplace(m, std::make_pair(std::move(nib), frames));
        }
    }

    if (R_FAILED(audoutInitialize())) return false;
    if (R_FAILED(audoutStartAudioOut())) {
        audoutExit();
        return false;
    }
    audoutInited = true;
    running.store(true);
    threadCreate(&thread, audioThreadEntry, this, nullptr, 0x10000, 0x2C, -2);
    threadStart(&thread);
    return true;
}

void Audio::shutdown() {
    if (running.exchange(false)) {
        threadWaitForExit(&thread);
        threadClose(&thread);
    }
    if (audoutInited) {
        audoutStopAudioOut();
        audoutExit();
        audoutInited = false;
    }
    sfxMap.clear();
    musicMap.clear();
}

void Audio::playMusic(const std::string& trackName) {
    if (curTrack == trackName && bgm.playing) return;
    auto it = musicMap.find(trackName);
    if (it == musicMap.end()) return;
    mutexLock(&mixLock);
    curTrack = trackName;
    bgm.data = it->second.first;
    bgm.totalFrames = it->second.second;
    bgm.curFrame = 0;
    bgm.predL = bgm.idxL = bgm.predR = bgm.idxR = 0;
    bgm.playing = true;
    mutexUnlock(&mixLock);
}

void Audio::stopMusic() {
    mutexLock(&mixLock);
    bgm.playing = false;
    curTrack.clear();
    mutexUnlock(&mixLock);
}

void Audio::playSfx(const std::string& name, float gain) {
    auto it = sfxMap.find(name);
    if (it == sfxMap.end()) return;
    mutexLock(&mixLock);
    int slot = -1;
    for (int i = 0; i < MAX_VOICES; ++i) {
        if (!voices[i].active) { slot = i; break; }
    }
    if (slot < 0) slot = 0;
    voices[slot].wav = &it->second;
    voices[slot].pos = 0;
    voices[slot].gain = gain;
    voices[slot].active = true;
    mutexUnlock(&mixLock);
}

void Audio::audioThreadEntry(void* arg) {
    static_cast<Audio*>(arg)->audioLoop();
}

void Audio::mixBuffer(int16_t* outStereo, size_t numFrames) {
    std::vector<int32_t> acc(numFrames * 2, 0);
    float mv = musicVol.load();
    float sv = sfxVol.load();

    mutexLock(&mixLock);
    if (bgm.playing && bgm.totalFrames > 0 && mv > 0.001f) {
        int32_t mScale = (int32_t)(mv * 256.0f);
        for (size_t i = 0; i < numFrames; ++i) {
            if (bgm.curFrame >= bgm.totalFrames) {
                bgm.curFrame = 0;
                bgm.predL = bgm.idxL = bgm.predR = bgm.idxR = 0;
            }
            uint8_t b = bgm.data[bgm.curFrame++];
            int16_t sL = decodeImaNibble(b & 0x0F, bgm.predL, bgm.idxL);
            int16_t sR = decodeImaNibble((b >> 4) & 0x0F, bgm.predR, bgm.idxR);
            acc[i * 2 + 0] += ((int32_t)sL * mScale) >> 8;
            acc[i * 2 + 1] += ((int32_t)sR * mScale) >> 8;
        }
    }

    if (sv > 0.001f) {
        for (int v = 0; v < MAX_VOICES; ++v) {
            if (!voices[v].active || !voices[v].wav) continue;
            const auto& smp = voices[v].wav->samples;
            size_t totalF = smp.size() / 2;
            int32_t vScale = (int32_t)(sv * voices[v].gain * 256.0f);
            for (size_t i = 0; i < numFrames; ++i) {
                if (voices[v].pos >= totalF) {
                    voices[v].active = false;
                    break;
                }
                size_t p = voices[v].pos++ * 2;
                acc[i * 2 + 0] += ((int32_t)smp[p + 0] * vScale) >> 8;
                acc[i * 2 + 1] += ((int32_t)smp[p + 1] * vScale) >> 8;
            }
        }
    }
    mutexUnlock(&mixLock);

    for (size_t i = 0; i < numFrames * 2; ++i) {
        int32_t s = acc[i];
        if (s > 32767) s = 32767;
        else if (s < -32768) s = -32768;
        outStereo[i] = (int16_t)s;
    }
}

void Audio::audioLoop() {
    static constexpr size_t NUM_BUFS = 2;
    static constexpr size_t FRAMES_PER_BUF = 2048;
    static constexpr size_t BYTES_PER_BUF = FRAMES_PER_BUF * 2 * sizeof(int16_t);
    static constexpr size_t ALIGNED_BUF_SIZE = (BYTES_PER_BUF + 0xFFF) & ~0xFFF;

    AudioOutBuffer bufs[NUM_BUFS];
    void* rawMem[NUM_BUFS];
    for (size_t i = 0; i < NUM_BUFS; ++i) {
        rawMem[i] = aligned_alloc(0x1000, ALIGNED_BUF_SIZE);
        std::memset(rawMem[i], 0, ALIGNED_BUF_SIZE);
        bufs[i].next = nullptr;
        bufs[i].buffer = rawMem[i];
        bufs[i].buffer_size = ALIGNED_BUF_SIZE;
        bufs[i].data_size = BYTES_PER_BUF;
        bufs[i].data_offset = 0;
        mixBuffer((int16_t*)rawMem[i], FRAMES_PER_BUF);
        audoutAppendAudioOutBuffer(&bufs[i]);
    }

    AudioOutBuffer* released = nullptr;
    u32 releasedCount = 0;
    while (running.load()) {
        if (R_SUCCEEDED(audoutWaitPlayFinish(&released, &releasedCount, 100000000ULL))) {
            if (released) {
                mixBuffer((int16_t*)released->buffer, FRAMES_PER_BUF);
                audoutAppendAudioOutBuffer(released);
            }
        }
    }

    for (size_t i = 0; i < NUM_BUFS; ++i) {
        free(rawMem[i]);
    }
}
