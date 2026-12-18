// Debug tool: reproduce SurfaceFlinger's (Skia Ganesh) import of a gralloc
// buffer as a GL external texture, without crashing SurfaceFlinger.
// Usage: s4_egltest [format_hex width height [usage_hex]]
#define EGL_EGLEXT_PROTOTYPES
#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ui/GraphicBuffer.h>

using android::GraphicBuffer;
using android::sp;

static EGLDisplay dpy;

static void tryImport(uint32_t format, uint32_t w, uint32_t h, uint64_t usage) {
    sp<GraphicBuffer> gb = sp<GraphicBuffer>::make(w, h, format, 1, usage, "s4_egltest");
    if (gb->initCheck() != android::OK) {
        printf("fmt=%#x %ux%u usage=%#llx: alloc FAILED (%d)\n", format, w, h,
               (unsigned long long)usage, gb->initCheck());
        return;
    }
    printf("fmt=%#x %ux%u usage=%#llx stride=%u\n", format, w, h, (unsigned long long)usage,
           gb->getStride());
    EGLClientBuffer cb = (EGLClientBuffer)gb->getNativeBuffer();
    const struct {
        const char* name;
        EGLint attrs[3];
    } variants[] = {
            {"PRESERVED", {EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE}},
            {"no-attrs", {EGL_NONE, EGL_NONE, EGL_NONE}},
    };
    for (const auto& v : variants) {
        while (glGetError() != GL_NO_ERROR) {}
        EGLImageKHR img = eglCreateImageKHR(dpy, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID, cb,
                                            v.attrs);
        if (img == EGL_NO_IMAGE_KHR) {
            printf("  %-9s eglCreateImageKHR FAILED err=%#x\n", v.name, eglGetError());
            continue;
        }
        GLuint tex = 0;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_EXTERNAL_OES, tex);
        GLenum e1 = glGetError();
        glEGLImageTargetTexture2DOES(GL_TEXTURE_EXTERNAL_OES, img);
        GLenum e2 = glGetError();
        printf("  %-9s eglCreateImageKHR OK, bind=%#x targetTexture=%#x %s\n", v.name, e1, e2,
               (e1 | e2) ? "FAILED" : "OK");
        glDeleteTextures(1, &tex);
        // Same image on GL_TEXTURE_2D (what Skia uses without external-texture caps).
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, img);
        GLenum e3 = glGetError();
        printf("  %-9s   as GL_TEXTURE_2D: %#x %s\n", v.name, e3, e3 ? "FAILED" : "OK");
        glDeleteTextures(1, &tex);
        eglDestroyImageKHR(dpy, img);
    }
}


static GLuint compile(GLenum type, const char* src, const char* name) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    char log[512] = "";
    glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
    printf("shader %-28s compile %s %s\n", name, ok ? "OK" : "FAILED", ok ? "" : log);
    if (!ok) { glDeleteShader(sh); return 0; }
    return sh;
}

// Compile the external-sampler shader variants Skia may emit, then sample a
// YV12 1080p buffer (Y=200, U=V=128 -> grey ~0.78) through the ones that compile.
static void shaderTest() {
    const char* vs300 = "#version 300 es\nin vec2 p; out vec2 t; void main(){t=p*0.5+0.5; gl_Position=vec4(p,0.,1.);}";
    const char* vs100 = "#version 100\nattribute vec2 p; varying vec2 t; void main(){t=p*0.5+0.5; gl_Position=vec4(p,0.,1.);}";
    struct { const char* name; const char* vs; const char* fs; } v[] = {
        {"300es + ext + essl3", vs300,
         "#version 300 es\n#extension GL_OES_EGL_image_external : require\n#extension GL_OES_EGL_image_external_essl3 : require\nprecision mediump float; uniform samplerExternalOES s; in vec2 t; out vec4 c; void main(){c=texture(s,t);}"},
        {"300es + ext only", vs300,
         "#version 300 es\n#extension GL_OES_EGL_image_external : require\nprecision mediump float; uniform samplerExternalOES s; in vec2 t; out vec4 c; void main(){c=texture(s,t);}"},
        {"300es + essl3 only", vs300,
         "#version 300 es\n#extension GL_OES_EGL_image_external_essl3 : require\nprecision mediump float; uniform samplerExternalOES s; in vec2 t; out vec4 c; void main(){c=texture(s,t);}"},
        {"100 + ext", vs100,
         "#version 100\n#extension GL_OES_EGL_image_external : require\nprecision mediump float; uniform samplerExternalOES s; varying vec2 t; void main(){gl_FragColor=texture2D(s,t);}"},
    };
    sp<GraphicBuffer> gb = sp<GraphicBuffer>::make(1920, 1080, HAL_PIXEL_FORMAT_YV12, 1,
            GRALLOC_USAGE_HW_TEXTURE | GRALLOC_USAGE_SW_WRITE_OFTEN, "s4_egltest_yuv");
    void* ptr = nullptr;
    if (gb->lock(GRALLOC_USAGE_SW_WRITE_OFTEN, &ptr) == android::OK && ptr) {
        uint32_t ys = gb->getStride(), cs = ((ys / 2) + 15) & ~15;
        memset(ptr, 200, ys * 1080);
        memset((uint8_t*)ptr + ys * 1080, 128, cs * 540 * 2);
        gb->unlock();
    }
    const EGLint attrs[] = {EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
    EGLImageKHR img = eglCreateImageKHR(dpy, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID,
                                        (EGLClientBuffer)gb->getNativeBuffer(), attrs);
    GLuint tex; glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_EXTERNAL_OES, tex);
    glEGLImageTargetTexture2DOES(GL_TEXTURE_EXTERNAL_OES, img);
    GLuint rt; glGenTextures(1, &rt); glBindTexture(GL_TEXTURE_2D, rt);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    GLuint fbo; glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt, 0);
    glViewport(0, 0, 4, 4);
    for (auto& x : v) {
        GLuint a = compile(GL_VERTEX_SHADER, x.vs, "vs"), b = compile(GL_FRAGMENT_SHADER, x.fs, x.name);
        if (!a || !b) continue;
        GLuint pr = glCreateProgram();
        glAttachShader(pr, a); glAttachShader(pr, b);
        glBindAttribLocation(pr, 0, "p");
        glLinkProgram(pr);
        GLint ok = 0; glGetProgramiv(pr, GL_LINK_STATUS, &ok);
        if (!ok) { printf("  link FAILED\n"); continue; }
        glUseProgram(pr);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_EXTERNAL_OES, tex);
        glUniform1i(glGetUniformLocation(pr, "s"), 0);
        const float q[] = {-1, -1, 1, -1, -1, 1, 1, 1};
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, q);
        glEnableVertexAttribArray(0);
        glClearColor(1, 0, 1, 1); glClear(GL_COLOR_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        uint8_t px[4] = {};
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        printf("  draw err=%#x pixel=%u,%u,%u,%u\n", glGetError(), px[0], px[1], px[2], px[3]);
    }
}

int main(int argc, char** argv) {
    dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(dpy, nullptr, nullptr);
    const EGLint cfgAttrs[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE,
                               EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_NONE};
    EGLConfig cfg;
    EGLint n = 0;
    eglChooseConfig(dpy, cfgAttrs, &cfg, 1, &n);
    const EGLint ctxAttrs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctxAttrs);
    const EGLint pbAttrs[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
    EGLSurface surf = eglCreatePbufferSurface(dpy, cfg, pbAttrs);
    if (!eglMakeCurrent(dpy, surf, surf, ctx)) {
        printf("eglMakeCurrent failed %#x\n", eglGetError());
        return 1;
    }
    printf("GL_RENDERER=%s\nGL_VERSION=%s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));

    if (argc >= 2 && !strcmp(argv[1], "shaders")) {
        shaderTest();
        return 0;
    }
    const uint64_t texUsage = GRALLOC_USAGE_HW_TEXTURE;
    if (argc >= 4) {
        tryImport(strtoul(argv[1], nullptr, 16), atoi(argv[2]), atoi(argv[3]),
                  argc >= 5 ? strtoull(argv[4], nullptr, 16) : texUsage);
        return 0;
    }
    const uint32_t sizes[][2] = {{1920, 1080}, {1920, 1088}, {1280, 720}, {640, 360}};
    const uint32_t formats[] = {HAL_PIXEL_FORMAT_RGBA_8888, HAL_PIXEL_FORMAT_YV12,
                                HAL_PIXEL_FORMAT_YCrCb_420_SP, 0x109 /*YCbCr_420_SP*/,
                                0x7FA30C03 /*QCOM NV12 tiled*/, 0x7FA30C04 /*NV12 venus*/,
                                HAL_PIXEL_FORMAT_YCbCr_420_888};
    for (auto f : formats)
        for (auto& s : sizes) tryImport(f, s[0], s[1], texUsage);
    return 0;
}
