#include "input.h"
#include <cmath>
#include <cstring>

static float applyDeadzone(s32 raw) {
    float v = (float)raw / 32767.0f;
    if (fabsf(v) < 0.16f) return 0.0f;
    return v;
}

void Input::init() {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    hidInitializeTouchScreen();

    // HD Rumble handles (Handheld + Player 1)
    Result rc = hidInitializeVibrationDevices(vibHandles, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    if (R_SUCCEEDED(rc)) hasVib = true;

    // SixAxis Gyro across Handheld, Pro Controller, and Dual Joy-Con
    gyroCount = 0;
    if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&gyroHandles[gyroCount], 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld))) {
        hidStartSixAxisSensor(gyroHandles[gyroCount++]);
    }
    if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&gyroHandles[gyroCount], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey))) {
        hidStartSixAxisSensor(gyroHandles[gyroCount++]);
    }
    if (R_SUCCEEDED(hidGetSixAxisSensorHandles(&gyroHandles[gyroCount], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual))) {
        hidStartSixAxisSensor(gyroHandles[gyroCount++]);
        hidStartSixAxisSensor(gyroHandles[gyroCount++]);
    }
    hasGyro = (gyroCount > 0);
}

void Input::shutdown() {
    if (hasVib) {
        HidVibrationValue zero = {0};
        HidVibrationValue vals[2] = {zero, zero};
        hidSendVibrationValues(vibHandles, vals, 2);
    }
    for (int i = 0; i < gyroCount; ++i) hidStopSixAxisSensor(gyroHandles[i]);
}

void Input::rumble(float lowAmp, float highAmp, float durationSec) {
    if (!hasVib || !rumbleEnabled) return;
    HidVibrationValue v{};
    v.amp_low = lowAmp;
    v.freq_low = 160.0f;
    v.amp_high = highAmp;
    v.freq_high = 320.0f;
    HidVibrationValue vals[2] = {v, v};
    hidSendVibrationValues(vibHandles, vals, 2);
    rumbleTimer = durationSec;
}

void Input::update(const Gfx& gfx, float dt) {
    padUpdate(&pad);
    u64 kDown = padGetButtonsDown(&pad);
    u64 kHeld = padGetButtons(&pad);

    HidAnalogStickState stickL = padGetStickPos(&pad, 0);
    HidAnalogStickState stickR = padGetStickPos(&pad, 1);

    st.lx = applyDeadzone(stickL.x);
    st.ly = -applyDeadzone(stickL.y); // screen Y down
    st.rx = applyDeadzone(stickR.x);
    st.ry = -applyDeadzone(stickR.y);

    st.leftDown  = (kHeld & HidNpadButton_Left)  != 0;
    st.rightDown = (kHeld & HidNpadButton_Right) != 0;
    st.upDown    = (kHeld & HidNpadButton_Up)    != 0;
    st.downDown  = (kHeld & HidNpadButton_Down)  != 0;

    st.leftPressed  = (kDown & (HidNpadButton_Left  | HidNpadButton_StickLLeft  | HidNpadButton_StickRLeft))  != 0;
    st.rightPressed = (kDown & (HidNpadButton_Right | HidNpadButton_StickLRight | HidNpadButton_StickRRight)) != 0;
    st.upPressed    = (kDown & (HidNpadButton_Up    | HidNpadButton_StickLUp    | HidNpadButton_StickRUp))    != 0;
    st.downPressed  = (kDown & (HidNpadButton_Down  | HidNpadButton_StickLDown  | HidNpadButton_StickRDown))  != 0;

    st.aPressed     = (kDown & HidNpadButton_A)     != 0;
    st.bPressed     = (kDown & HidNpadButton_B)     != 0;
    st.xPressed     = (kDown & HidNpadButton_X)     != 0;
    st.yPressed     = (kDown & HidNpadButton_Y)     != 0;
    st.lPressed     = (kDown & HidNpadButton_L)     != 0;
    st.rPressed     = (kDown & HidNpadButton_R)     != 0;
    st.zlPressed    = (kDown & HidNpadButton_ZL)    != 0;
    st.zrPressed    = (kDown & HidNpadButton_ZR)    != 0;
    st.plusPressed  = (kDown & HidNpadButton_Plus)  != 0;
    st.minusPressed = (kDown & HidNpadButton_Minus) != 0;

    // Virtual cursor disabled: both Left & Right sticks directly control aim/navigation
    st.cursorActive = false;

    // Touchscreen
    HidTouchScreenState touch{};
    bool nowDown = false;
    if (hidGetTouchScreenStates(&touch, 1) && touch.count > 0) {
        nowDown = true;
        gfx.mapTouchToLogical((float)touch.touches[0].x, (float)touch.touches[0].y, st.touchX, st.touchY);
        st.cursorX = st.touchX;
        st.cursorY = st.touchY;
        st.cursorActive = false;
    }
    st.touchPressed  = (nowDown && !prevTouchDown);
    st.touchReleased = (!nowDown && prevTouchDown);
    st.touchDown     = nowDown;
    prevTouchDown    = nowDown;

    // Gyro: combine roll (Z) and yaw (Y) across all active controllers for fluid aiming
    st.gyroZ = 0.0f;
    for (int i = 0; i < gyroCount; ++i) {
        HidSixAxisSensorState gs{};
        if (hidGetSixAxisSensorStates(gyroHandles[i], &gs, 1) > 0) {
            float combined = gs.angular_velocity.z + gs.angular_velocity.y * 1.0f;
            if (fabsf(combined) > fabsf(st.gyroZ)) {
                st.gyroZ = combined;
            }
        }
    }

    // Rumble decay
    if (rumbleTimer > 0.0f) {
        rumbleTimer -= dt;
        if (rumbleTimer <= 0.0f && hasVib) {
            HidVibrationValue zero = {0};
            HidVibrationValue vals[2] = {zero, zero};
            hidSendVibrationValues(vibHandles, vals, 2);
        }
    }
}
