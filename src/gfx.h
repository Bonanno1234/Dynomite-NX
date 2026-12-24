#pragma once
#include <cstdint>
#include <GLES2/gl2.h>

struct Texture {
    GLuint id = 0;
    int w = 0;
    int h = 0;
};

class Gfx {
public:
    static constexpr float LOGICAL_W = 640.0f;
    static constexpr float LOGICAL_H = 480.0f;

    bool init();
    void shutdown();

    void beginFrame(bool stretch16x9);
    void endFrame();

    Texture createTextureRGBA(int w, int h, const uint8_t* rgba);
    void destroyTexture(Texture& tex);

    // Draw full texture at (x, y) with size (w, h) in 640x480 logical space
    void drawTex(const Texture& tex, float x, float y, float w, float h,
                 float r = 1.0f, float g = 1.0f, float b = 1.0f, float a = 1.0f);

    // Draw sub-rectangle (sx, sy, sw, sh) in pixels of texture
    void drawTexSub(const Texture& tex, float sx, float sy, float sw, float sh,
                    float dx, float dy, float dw, float dh,
                    float r = 1.0f, float g = 1.0f, float b = 1.0f, float a = 1.0f);

    // Draw rotated sub-rectangle centered at (cx, cy)
    void drawTexSubRot(const Texture& tex, float sx, float sy, float sw, float sh,
                       float cx, float cy, float dw, float dh, float angleRad,
                       float r = 1.0f, float g = 1.0f, float b = 1.0f, float a = 1.0f);

    // Draw solid colored rectangle
    void drawRect(float x, float y, float w, float h,
                  float r, float g, float b, float a);

    // Draw solid colored circle (for aim dots / glow)
    void drawLine(float x0, float y0, float x1, float y1, float thickness, float r, float g, float b, float a);
    void drawCircle(float cx, float cy, float radius,
                    float r, float g, float b, float a);

    // Map Switch screen touch coordinates (0..1280, 0..720) to 640x480 logical coords
    void mapTouchToLogical(float touchX, float touchY, float& outX, float& outY) const;

    void setShake(float dx, float dy) { shakeX = dx; shakeY = dy; }

private:
    void flush();
    void pushQuad(GLuint texId,
                  float x0, float y0, float u0, float v0,
                  float x1, float y1, float u1, float v1,
                  float x2, float y2, float u2, float v2,
                  float x3, float y3, float u3, float v3,
                  float r, float g, float b, float a);

    struct Vertex {
        float x, y;
        float u, v;
        float r, g, b, a;
    };

    static constexpr int MAX_QUADS = 2048;
    Vertex verts[MAX_QUADS * 4];
    uint16_t indices[MAX_QUADS * 6];
    int quadCount = 0;
    GLuint curTex = 0;

    GLuint prog = 0;
    GLuint whiteTex = 0;
    GLuint vbo = 0;
    GLuint ibo = 0;
    GLint locPos = -1, locUV = -1, locCol = -1, locProj = -1, locTex = -1;

    int fbW = 0;
    int fbH = 0;
    int vpX = 0, vpY = 0, vpW = 1280, vpH = 720;
    bool curStretch = false;
    float shakeX = 0.0f, shakeY = 0.0f;

    void* eglDisplay = nullptr;
    void* eglContext = nullptr;
    void* eglSurface = nullptr;
};
