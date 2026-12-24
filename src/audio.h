#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <switch.h>

class Audio {
public:
    bool init(const std::string& dataDir);
    void shutdown();

    void playMusic(const std::string& trackName); // "amazonas" or "omniphilia"
    void stopMusic();
    void playSfx(const std::string& name, float gain = 1.0f);

    void setMusicVolume(float v) { musicVol.store(v < 0 ? 0 : (v > 1 ? 1 : v)); }
    void setSfxVolume(float v)   { sfxVol.store(v < 0 ? 0 : (v > 1 ? 1 : v)); }
    float getMusicVolume() const { return musicVol.load(); }
    float getSfxVolume() const   { return sfxVol.load(); }

private:
    struct WavData {
        std::vector<int16_t> samples; // interleaved stereo 48kHz
    };

    struct ActiveVoice {
        const WavData* wav = nullptr;
        size_t pos = 0; // in stereo frames
        float gain = 1.0f;
        bool active = false;
    };

    struct AdpcmStream {
        std::vector<uint8_t> data;
        uint32_t totalFrames = 0;
        uint32_t curFrame = 0;
        int predL = 0, idxL = 0;
        int predR = 0, idxR = 0;
        bool playing = false;
    };

    static void audioThreadEntry(void* arg);
    void audioLoop();
    void mixBuffer(int16_t* outStereo, size_t numFrames);
    void preloadAllSfx(const std::string& sfxDir);
    bool loadWav(const std::string& path, WavData& out);
    bool loadAdp(const std::string& path, std::vector<uint8_t>& outNibbles, uint32_t& outFrames);

    std::string baseDir;
    std::unordered_map<std::string, WavData> sfxMap;
    std::unordered_map<std::string, std::pair<std::vector<uint8_t>, uint32_t>> musicMap;

    static constexpr int MAX_VOICES = 16;
    ActiveVoice voices[MAX_VOICES];
    AdpcmStream bgm;
    std::string curTrack;

    Mutex mixLock{};
    Thread thread{};
    std::atomic<bool> running{false};
    std::atomic<float> musicVol{0.65f};
    std::atomic<float> sfxVol{0.85f};
    bool audoutInited = false;
};
