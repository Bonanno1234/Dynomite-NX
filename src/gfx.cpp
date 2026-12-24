#include "gfx.h"
#include <switch.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <cmath>
#include <cstdio>

static const char* kVertSrc = R"(
attribute vec2 aPos;
attribute vec2 aUV;
attribute vec4 aCol;
uniform mat4 uProj;
varying vec2 vUV;
varying vec4 vCol;
void main() {
    vUV = aUV;
    vCol = aCol;
    gl_Position = uProj * vec4(aPos, 0.0, 1.0);
}
)";

static const char* kFragSrc = R"(
precision mediump float;
uniform sampler2D uTex;
varying vec2 vUV;
varying vec4 vCol;
void main() {
    gl_FragColor = texture2D(uTex, vUV) * vCol;
}
)";

static GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(s);
        return 0;
    }
    return s;
}

bool Gfx::init() {
    NWindow* win = nwindowGetDefault();
    nwindowSetDimensions(win, 1280, 720);
    fbW = 1280; fbH = 720;

    EGLDisplay disp = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!disp) return false;
    eglInitialize(disp, nullptr, nullptr);
    if (eglBindAPI(EGL_OPENGL_ES_API) == EGL_FALSE) return false;

    static const EGLint fbAttribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg;
    EGLint numCfg = 0;
    eglChooseConfig(disp, fbAttribs, &cfg, 1, &numCfg);
    if (numCfg == 0) return false;

    EGLSurface surf = eglCreateWindowSurface(disp, cfg, win, nullptr);
    if (!surf) return false;

    static const EGLint ctxAttribs[] = {
        EGL_CONTEXT_CLIENT_VERSION, 2,
        EGL_NONE
    };
    EGLContext ctx = eglCreateContext(disp, cfg, EGL_NO_CONTEXT, ctxAttribs);
    if (!ctx) return false;

    eglMakeCurrent(disp, surf, surf, ctx);
    eglSwapInterval(disp, 1);

    eglDisplay = disp;
    eglSurface = surf;
    eglContext = ctx;

    GLuint vs = compileShader(GL_VERTEX_SHADER, kVertSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, kFragSrc);
    prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    locPos  = glGetAttribLocation(prog, "aPos");
    locUV   = glGetAttribLocation(prog, "aUV");
    locCol  = glGetAttribLocation(prog, "aCol");
    locProj = glGetUniformLocation(prog, "uProj");
    locTex  = glGetUniformLocation(prog, "uTex");

    // 1x1 white texture for solid rectangles
    uint8_t whitePx[4] = {255, 255, 255, 255};
    glGenTextures(1, &whiteTex);
    glBindTexture(GL_TEXTURE_2D, whiteTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, whitePx);

    // Pre-build quad index buffer
    for (int i = 0; i < MAX_QUADS; ++i) {
        indices[i * 6 + 0] = (uint16_t)(i * 4 + 0);
        indices[i * 6 + 1] = (uint16_t)(i * 4 + 1);
        indices[i * 6 + 2] = (uint16_t)(i * 4 + 2);
        indices[i * 6 + 3] = (uint16_t)(i * 4 + 0);
        indices[i * 6 + 4] = (uint16_t)(i * 4 + 2);
        indices[i * 6 + 5] = (uint16_t)(i * 4 + 3);
    }

    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    return true;
}

void Gfx::shutdown() {
    if (vbo) glDeleteBuffers(1, &vbo);
    if (ibo) glDeleteBuffers(1, &ibo);
    if (whiteTex) glDeleteTextures(1, &whiteTex);
    if (prog) glDeleteProgram(prog);
    if (eglDisplay) {
        EGLDisplay disp = (EGLDisplay)eglDisplay;
        eglMakeCurrent(disp, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (eglContext) eglDestroyContext(disp, (EGLContext)eglContext);
        if (eglSurface) eglDestroySurface(disp, (EGLSurface)eglSurface);
        eglTerminate(disp);
    }
    eglDisplay = eglContext = eglSurface = nullptr;
}

Texture Gfx::createTextureRGBA(int w, int h, const uint8_t* rgba) {
    Texture t;
    t.w = w;
    t.h = h;
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    return t;
}

void Gfx::destroyTexture(Texture& tex) {
    if (tex.id) {
        glDeleteTextures(1, &tex.id);
        tex.id = 0;
    }
    tex.w = tex.h = 0;
}

void Gfx::beginFrame(bool stretch16x9) {
    // Dynamically match Docked (1080p) vs Handheld (720p)
    fbW = 1280; fbH = 720;
    curStretch = stretch16x9;

    glViewport(0, 0, fbW, fbH);
    glClearColor(0.04f, 0.07f, 0.04f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    if (stretch16x9) {
        vpX = 0; vpY = 0; vpW = fbW; vpH = fbH;
    } else {
        // 4:3 pillarbox centered on 16:9 screen
        vpH = fbH;
        vpW = (fbH * 4) / 3;
        vpX = (fbW - vpW) / 2;
        vpY = 0;
    }
    glViewport(vpX, vpY, vpW, vpH);

    // Orthographic projection: (0..640, 0..480), top-left origin
    float L = -shakeX, R = LOGICAL_W - shakeX;
    float T = -shakeY, B = LOGICAL_H - shakeY;
    float proj[16] = {
        2.0f / (R - L), 0, 0, 0,
        0, 2.0f / (T - B), 0, 0,
        0, 0, -1.0f, 0,
        -(R + L) / (R - L), -(T + B) / (T - B), 0, 1.0f
    };

    glUseProgram(prog);
    glUniformMatrix4fv(locProj, 1, GL_FALSE, proj);
    glUniform1i(locTex, 0);

    quadCount = 0;
    curTex = 0;
}

void Gfx::endFrame() {
    flush();
    eglSwapBuffers((EGLDisplay)eglDisplay, (EGLSurface)eglSurface);
}

void Gfx::flush() {
    if (quadCount == 0) return;

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, curTex);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, quadCount * 4 * sizeof(Vertex), verts, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);

    glEnableVertexAttribArray(locPos);
    glEnableVertexAttribArray(locUV);
    glEnableVertexAttribArray(locCol);
    glVertexAttribPointer(locPos, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glVertexAttribPointer(locUV,  2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(2 * sizeof(float)));
    glVertexAttribPointer(locCol, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(4 * sizeof(float)));

    glDrawElements(GL_TRIANGLES, quadCount * 6, GL_UNSIGNED_SHORT, nullptr);

    quadCount = 0;
}

void Gfx::pushQuad(GLuint texId,
                   float x0, float y0, float u0, float v0,
                   float x1, float y1, float u1, float v1,
                   float x2, float y2, float u2, float v2,
                   float x3, float y3, float u3, float v3,
                   float r, float g, float b, float a) {
    if (texId != curTex || quadCount >= MAX_QUADS) {
        flush();
        curTex = texId;
    }
    Vertex* v = &verts[quadCount * 4];
    v[0] = {x0, y0, u0, v0, r, g, b, a};
    v[1] = {x1, y1, u1, v1, r, g, b, a};
    v[2] = {x2, y2, u2, v2, r, g, b, a};
    v[3] = {x3, y3, u3, v3, r, g, b, a};
    ++quadCount;
}

void Gfx::drawTex(const Texture& tex, float x, float y, float w, float h,
                  float r, float g, float b, float a) {
    if (!tex.id) return;
    pushQuad(tex.id,
             x,     y,     0, 0,
             x + w, y,     1, 0,
             x + w, y + h, 1, 1,
             x,     y + h, 0, 1,
             r, g, b, a);
}

void Gfx::drawTexSub(const Texture& tex, float sx, float sy, float sw, float sh,
                     float dx, float dy, float dw, float dh,
                     float r, float g, float b, float a) {
    if (!tex.id || tex.w <= 0 || tex.h <= 0) return;
    float insetX = (sw > 2.0f) ? 0.35f : 0.0f;
    float insetY = (sh > 2.0f) ? 0.35f : 0.0f;
    float u0 = (sx + insetX) / (float)tex.w;
    float v0 = (sy + insetY) / (float)tex.h;
    float u1 = (sx + sw - insetX) / (float)tex.w;
    float v1 = (sy + sh - insetY) / (float)tex.h;
    pushQuad(tex.id,
             dx,      dy,      u0, v0,
             dx + dw, dy,      u1, v0,
             dx + dw, dy + dh, u1, v1,
             dx,      dy + dh, u0, v1,
             r, g, b, a);
}

void Gfx::drawTexSubRot(const Texture& tex, float sx, float sy, float sw, float sh,
                        float cx, float cy, float dw, float dh, float angleRad,
                        float r, float g, float b, float a) {
    if (!tex.id || tex.w <= 0 || tex.h <= 0) return;
    float u0 = sx / (float)tex.w;
    float v0 = sy / (float)tex.h;
    float u1 = (sx + sw) / (float)tex.w;
    float v1 = (sy + sh) / (float)tex.h;
    float hw = dw * 0.5f, hh = dh * 0.5f;
    float c = cosf(angleRad), s = sinf(angleRad);
    auto rotX = [&](float lx, float ly) { return cx + lx * c - ly * s; };
    auto rotY = [&](float lx, float ly) { return cy + lx * s + ly * c; };
    pushQuad(tex.id,
             rotX(-hw, -hh), rotY(-hw, -hh), u0, v0,
             rotX( hw, -hh), rotY( hw, -hh), u1, v0,
             rotX( hw,  hh), rotY( hw,  hh), u1, v1,
             rotX(-hw,  hh), rotY(-hw,  hh), u0, v1,
             r, g, b, a);
}

void Gfx::drawRect(float x, float y, float w, float h,
                   float r, float g, float b, float a) {
    pushQuad(whiteTex,
             x,     y,     0, 0,
             x + w, y,     1, 0,
             x + w, y + h, 1, 1,
             x,     y + h, 0, 1,
             r, g, b, a);
}

void Gfx::drawLine(float x0, float y0, float x1, float y1, float thickness,
                   float r, float g, float b, float a) {
    float dx = x1 - x0, dy = y1 - y0;
    float len = hypotf(dx, dy);
    if (len < 0.001f) return;
    float nx = -dy / len * (thickness * 0.5f);
    float ny =  dx / len * (thickness * 0.5f);
    pushQuad(whiteTex,
             x0 + nx, y0 + ny, 0, 0,
             x1 + nx, y1 + ny, 1, 0,
             x1 - nx, y1 - ny, 1, 1,
             x0 - nx, y0 - ny, 0, 1,
             r, g, b, a);
}

void Gfx::drawCircle(float cx, float cy, float radius,
                     float r, float g, float b, float a) {
    constexpr int SEGS = 16;
    for (int i = 0; i < SEGS; ++i) {
        float a0 = (float)i * 6.2831853f / (float)SEGS;
        float a1 = (float)(i + 1) * 6.2831853f / (float)SEGS;
        float x0 = cx + cosf(a0) * radius, y0 = cy + sinf(a0) * radius;
        float x1 = cx + cosf(a1) * radius, y1 = cy + sinf(a1) * radius;
        pushQuad(whiteTex,
                 cx, cy, 0, 0,
                 x0, y0, 1, 0,
                 x1, y1, 1, 1,
                 cx, cy, 0, 1,
                 r, g, b, a);
    }
}

void Gfx::mapTouchToLogical(float touchX, float touchY, float& outX, float& outY) const {
    // Switch touchscreen always reports in 1280x720 coordinates
    float scaleX = (float)fbW / 1280.0f;
    float scaleY = (float)fbH / 720.0f;
    float px = touchX * scaleX;
    float py = touchY * scaleY;
    outX = (px - (float)vpX) / (float)vpW * LOGICAL_W;
    outY = (py - (float)vpY) / (float)vpH * LOGICAL_H;
}
