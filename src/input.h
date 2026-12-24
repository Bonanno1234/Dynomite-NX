#pragma once
#include "gfx.h"
#include <cstdint>
#include <switch.h>

struct InputState {
    // Analog sticks (-1..1)
    float lx = 0.0f, ly = 0.0f;
    float rx = 0.0f, ry = 0.0f;

    // Digital buttons (down / pressed this frame)
    bool leftDown = false, rightDown = false, upDown = false, downDown = false;
    bool leftPressed = false, rightPressed = false, upPressed = false, downPressed = false;
    bool aPressed = false, bPressed = false, xPressed = false, yPressed = false;
    bool zrPressed = false, zlPressed = false, lPressed = false, rPressed = false;
    bool plusPressed = false, minusPressed = false;

    // Touchscreen in logical 640x480 space
    bool touchDown = false;
    bool touchPressed = false;
    bool touchReleased = false;
    float touchX = 320.0f, touchY = 240.0f;

    // Virtual cursor (Right Stick)
    float cursorX = 395.0f, cursorY = 240.0f;
    bool cursorActive = false;

    // Gyro Z-axis rotation (rad/s)
    float gyroZ = 0.0f;
};

class Input {
public:
    void init();
    void shutdown();
    void update(const Gfx& gfx, float dt);

    void rumble(float lowAmp, float highAmp, float durationSec);
    void setRumbleEnabled(bool en) { rumbleEnabled = en; }
    bool isRumbleEnabled() const { return rumbleEnabled; }

    const InputState& state() const { return st; }

private:
    PadState pad{};
    HidVibrationDeviceHandle vibHandles[2]{};
    HidSixAxisSensorHandle gyroHandles[4]{};
    bool hasVib = false;
    bool hasGyro = false;
    int gyroCount = 0;
    bool rumbleEnabled = true;
    float rumbleTimer = 0.0f;
    bool prevTouchDown = false;
    InputState st{};
};
