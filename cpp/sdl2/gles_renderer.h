#pragma once

#include <SDL2/SDL.h>
#include <GLES3/gl32.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

enum class FramePixelFormat {
    RGB565 = 0,
    ARGB8888_LE = 1 // Java int[] ARGB8888 in little-endian memory: [B, G, R, A]
};

enum class GlesShaderMode {
    NEAREST = 0,
    PIXELLATE = 1,
    LINEAR = 2,
    XBR = 3
};

class GlesRenderer {
public:
    GlesRenderer() = default;
    ~GlesRenderer() { shutdown(); }

    GlesRenderer(const GlesRenderer&) = delete;
    GlesRenderer& operator=(const GlesRenderer&) = delete;

    bool init(SDL_Window* window, int logical_w, int logical_h) {
        window_ = window;
        logical_w_ = logical_w > 0 ? logical_w : 640;
        logical_h_ = logical_h > 0 ? logical_h : 480;

        // Try OpenGL ES 3.2 first (Mali-G31 native), fallback to ES 3.0
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
        gl_ctx_ = SDL_GL_CreateContext(window_);

        if (!gl_ctx_) {
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
            gl_ctx_ = SDL_GL_CreateContext(window_);
        }

        if (!gl_ctx_) {
            std::fprintf(stderr, "[GLES] SDL_GL_CreateContext failed: %s\n", SDL_GetError());
            return false;
        }

        SDL_GL_MakeCurrent(window_, gl_ctx_);
        const char* env_vsync = std::getenv("FREEJ2ME_VSYNC");
        if (env_vsync && std::strcmp(env_vsync, "1") == 0) {
            SDL_GL_SetSwapInterval(1);
        } else if (env_vsync && std::strcmp(env_vsync, "0") == 0) {
            SDL_GL_SetSwapInterval(0);
        } else {
            // Adaptive VSync (-1) prevents 60->30 FPS cliff on 17ms frames; fallback to 0 if unsupported
            if (SDL_GL_SetSwapInterval(-1) != 0) {
                SDL_GL_SetSwapInterval(0);
            }
        }

        const char* vendor   = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
        const char* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        const char* version  = reinterpret_cast<const char*>(glGetString(GL_VERSION));
        std::printf("[GLES] Initialized: %s | %s | %s\n",
                    vendor ? vendor : "unknown",
                    renderer ? renderer : "unknown",
                    version ? version : "unknown");
        std::fflush(stdout);

        // Optional shader override via environment variable
        const char* env_shader = std::getenv("FREEJ2ME_SHADER");
        if (env_shader && env_shader[0] != '\0') {
            has_shader_override_ = true;
            if (std::strcmp(env_shader, "pixellate") == 0) {
                shader_override_ = GlesShaderMode::PIXELLATE;
            } else if (std::strcmp(env_shader, "linear") == 0) {
                shader_override_ = GlesShaderMode::LINEAR;
            } else if (std::strcmp(env_shader, "xbr") == 0) {
                shader_override_ = GlesShaderMode::XBR;
            } else {
                shader_override_ = GlesShaderMode::NEAREST;
            }
            std::printf("[GLES] Shader override from FREEJ2ME_SHADER=%s\n", env_shader);
            std::fflush(stdout);
        }

        if (!createShaders() || !createGeometry() || !createTextures()) {
            shutdown();
            return false;
        }

        // Create offscreen 32-bit ABGR8888 surface (matches GL_RGBA directly) for SDL_Renderer UI overlays
        ui_surface_ = SDL_CreateRGBSurfaceWithFormat(0, logical_w_, logical_h_, 32, SDL_PIXELFORMAT_ABGR8888);
        if (!ui_surface_) {
            std::fprintf(stderr, "[GLES] Failed to create UI surface: %s\n", SDL_GetError());
            shutdown();
            return false;
        }

        ui_renderer_ = SDL_CreateSoftwareRenderer(ui_surface_);
        if (!ui_renderer_) {
            std::fprintf(stderr, "[GLES] Failed to create UI software renderer: %s\n", SDL_GetError());
            shutdown();
            return false;
        }

        SDL_SetRenderDrawBlendMode(ui_renderer_, SDL_BLENDMODE_BLEND);

        // Pre-allocate UI GL texture
        glBindTexture(GL_TEXTURE_2D, ui_tex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, logical_w_, logical_h_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

        initialized_ = true;
        return true;
    }

    void shutdown() {
        if (ui_renderer_) {
            SDL_DestroyRenderer(ui_renderer_);
            ui_renderer_ = nullptr;
        }
        if (ui_surface_) {
            SDL_FreeSurface(ui_surface_);
            ui_surface_ = nullptr;
        }
        if (gl_ctx_) {
            if (game_tex_) { glDeleteTextures(1, &game_tex_); game_tex_ = 0; }
            if (ui_tex_)   { glDeleteTextures(1, &ui_tex_);   ui_tex_ = 0; }
            if (vao_)      { glDeleteVertexArrays(1, &vao_);  vao_ = 0; }
            if (vbo_)      { glDeleteBuffers(1, &vbo_);       vbo_ = 0; }
            if (game_prog_){ glDeleteProgram(game_prog_);     game_prog_ = 0; }
            if (ui_prog_)  { glDeleteProgram(ui_prog_);       ui_prog_ = 0; }
            SDL_GL_DeleteContext(gl_ctx_);
            gl_ctx_ = nullptr;
        }
        initialized_ = false;
    }

    bool isInitialized() const { return initialized_; }
    SDL_Renderer* uiRenderer() const { return ui_renderer_; }
    SDL_Surface* uiSurface() const { return ui_surface_; }

    void setScaleQuality(int scale_quality) {
        if (has_shader_override_) {
            shader_mode_ = shader_override_;
        } else {
            switch (scale_quality) {
                case 1:  shader_mode_ = GlesShaderMode::PIXELLATE; break;
                case 2:  shader_mode_ = GlesShaderMode::LINEAR; break;
                case 3:  shader_mode_ = GlesShaderMode::XBR; break;
                default: shader_mode_ = GlesShaderMode::NEAREST; break;
            }
        }
        applyGameTexFilter();
    }

    void setExternalGameTexture(GLuint ext_tex, int width, int height) {
        ext_game_tex_ = ext_tex;
        if (ext_tex != 0 && width > 0 && height > 0) {
            game_w_ = width;
            game_h_ = height;
            has_game_frame_ = true;
            GLint filter = (shader_mode_ == GlesShaderMode::PIXELLATE || shader_mode_ == GlesShaderMode::LINEAR)
                               ? GL_LINEAR
                               : GL_NEAREST;
            glBindTexture(GL_TEXTURE_2D, ext_game_tex_);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        }
    }

    void uploadGameFrame(const uint8_t* pixels, int width, int height, FramePixelFormat fmt) {
        if (!initialized_ || !pixels || width <= 0 || height <= 0) return;
        ext_game_tex_ = 0;

        glBindTexture(GL_TEXTURE_2D, game_tex_);

        bool need_realloc = (width != game_w_ || height != game_h_ || fmt != game_fmt_);
        game_w_ = width;
        game_h_ = height;
        game_fmt_ = fmt;

        if (fmt == FramePixelFormat::ARGB8888_LE) {
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            if (need_realloc) {
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            } else {
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            }
        } else {
            glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
            if (need_realloc) {
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB565, width, height, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, pixels);
            } else {
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, pixels);
            }
        }

        if (need_realloc) {
            applyGameTexFilter();
        }
        has_game_frame_ = true;
    }

    void clearUiOverlay(Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
        if (!ui_surface_) return;
        if (r == 0 && g == 0 && b == 0 && a == 0) {
            std::memset(ui_surface_->pixels, 0, (size_t)ui_surface_->pitch * (size_t)ui_surface_->h);
        } else {
            SDL_SetRenderDrawBlendMode(ui_renderer_, SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawColor(ui_renderer_, r, g, b, a);
            SDL_RenderClear(ui_renderer_);
            SDL_SetRenderDrawBlendMode(ui_renderer_, SDL_BLENDMODE_BLEND);
        }
    }

    // Present game quad (optional) + UI overlay (optional) in a single GLES 3.2 swap
    void present(bool draw_game, const SDL_Rect* dest_rect, int rotation, bool draw_ui) {
        if (!initialized_) return;

        int fb_w = logical_w_;
        int fb_h = logical_h_;
        SDL_GL_GetDrawableSize(window_, &fb_w, &fb_h);
        if (fb_w <= 0) fb_w = logical_w_;
        if (fb_h <= 0) fb_h = logical_h_;

        glViewport(0, 0, fb_w, fb_h);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glBindVertexArray(vao_);

        if (draw_game && has_game_frame_ && dest_rect && dest_rect->w > 0 && dest_rect->h > 0) {
            glDisable(GL_BLEND);
            glUseProgram(game_prog_);

            // Convert logical SDL_Rect (top-left origin) to NDC [-1, 1]
            float x0 =  (2.0f * (float)dest_rect->x / (float)logical_w_) - 1.0f;
            float x1 =  (2.0f * (float)(dest_rect->x + dest_rect->w) / (float)logical_w_) - 1.0f;
            float y0 =  1.0f - (2.0f * (float)dest_rect->y / (float)logical_h_);
            float y1 =  1.0f - (2.0f * (float)(dest_rect->y + dest_rect->h) / (float)logical_h_);

            glUniform4f(u_game_rect_, x0, y1, x1, y0);
            float out_w = (rotation == 1 || rotation == 3) ? (float)dest_rect->h : (float)dest_rect->w;
            float out_h = (rotation == 1 || rotation == 3) ? (float)dest_rect->w : (float)dest_rect->h;
            glUniform2f(u_game_tex_size_, (float)game_w_, (float)game_h_);
            glUniform2f(u_game_out_size_, out_w, out_h);
            glUniform1i(u_game_rotation_, rotation & 3);
            glUniform1i(u_game_swizzle_, (ext_game_tex_ == 0 && game_fmt_ == FramePixelFormat::ARGB8888_LE) ? 1 : 0);
            glUniform1i(u_game_mode_, (int)shader_mode_);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, ext_game_tex_ != 0 ? ext_game_tex_ : game_tex_);
            glUniform1i(u_game_tex_, 0);

            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }

        if (draw_ui && ui_surface_) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, ui_tex_);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, logical_w_, logical_h_, GL_RGBA, GL_UNSIGNED_BYTE, ui_surface_->pixels);

            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(ui_prog_);
            glUniform1i(u_ui_tex_, 0);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            glDisable(GL_BLEND);
        }

        glBindVertexArray(0);
        SDL_GL_SwapWindow(window_);
    }

    // Capture current GLES framebuffer into an SDL_Surface (top-down ARGB8888)
    SDL_Surface* captureScreenshot() {
        if (!initialized_) return nullptr;

        int fb_w = logical_w_;
        int fb_h = logical_h_;
        SDL_GL_GetDrawableSize(window_, &fb_w, &fb_h);
        if (fb_w <= 0 || fb_h <= 0) return nullptr;

        std::vector<uint8_t> rgba((size_t)fb_w * (size_t)fb_h * 4);
        glPixelStorei(GL_PACK_ALIGNMENT, 4);
        glReadPixels(0, 0, fb_w, fb_h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, fb_w, fb_h, 32, SDL_PIXELFORMAT_ABGR8888);
        if (!surf) return nullptr;

        // Flip vertically (OpenGL origin is bottom-left, SDL_Surface is top-left)
        size_t row_bytes = (size_t)fb_w * 4;
        for (int y = 0; y < fb_h; ++y) {
            const uint8_t* src_row = rgba.data() + (size_t)(fb_h - 1 - y) * row_bytes;
            uint8_t* dst_row = static_cast<uint8_t*>(surf->pixels) + (size_t)y * (size_t)surf->pitch;
            std::memcpy(dst_row, src_row, row_bytes);
        }
        return surf;
    }

private:
    void applyGameTexFilter() {
        GLint filter = (shader_mode_ == GlesShaderMode::PIXELLATE || shader_mode_ == GlesShaderMode::LINEAR)
                           ? GL_LINEAR
                           : GL_NEAREST;
        if (game_tex_) {
            glBindTexture(GL_TEXTURE_2D, game_tex_);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        if (ext_game_tex_) {
            glBindTexture(GL_TEXTURE_2D, ext_game_tex_);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        }
    }

    static GLuint compileShader(GLenum type, const char* src) {
        GLuint sh = glCreateShader(type);
        glShaderSource(sh, 1, &src, nullptr);
        glCompileShader(sh);
        GLint ok = 0;
        glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[512];
            glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
            std::fprintf(stderr, "[GLES] Shader compile error: %s\n", log);
            glDeleteShader(sh);
            return 0;
        }
        return sh;
    }

    static GLuint linkProgram(const char* vs_src, const char* fs_src) {
        GLuint vs = compileShader(GL_VERTEX_SHADER, vs_src);
        if (!vs) return 0;
        GLuint fs = compileShader(GL_FRAGMENT_SHADER, fs_src);
        if (!fs) { glDeleteShader(vs); return 0; }

        GLuint prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glLinkProgram(prog);
        glDeleteShader(vs);
        glDeleteShader(fs);

        GLint ok = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[512];
            glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
            std::fprintf(stderr, "[GLES] Program link error: %s\n", log);
            glDeleteProgram(prog);
            return 0;
        }
        return prog;
    }

    bool createShaders() {
        static const char* kGameVS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPos;   // [0..1] quad corner
layout(location = 1) in vec2 aUv;    // [0..1] top-left origin UV
uniform vec4 uRect;                  // (x0, y_bottom, x1, y_top) in NDC
uniform int uRotation;               // 0, 1 (90 CW), 2 (180), 3 (270 CW)
out vec2 vUv;
void main() {
    vec2 pos = vec2(mix(uRect.x, uRect.z, aPos.x), mix(uRect.w, uRect.y, aPos.y));
    gl_Position = vec4(pos, 0.0, 1.0);
    if (uRotation == 1) {
        // 90 deg CW: dest(x, y) comes from src(y, 1 - x)
        vUv = vec2(aUv.y, 1.0 - aUv.x);
    } else if (uRotation == 2) {
        vUv = vec2(1.0 - aUv.x, 1.0 - aUv.y);
    } else if (uRotation == 3) {
        // 270 deg CW: dest(x, y) comes from src(1 - y, x)
        vUv = vec2(1.0 - aUv.y, aUv.x);
    } else {
        vUv = aUv;
    }
}
)";

        static const char* kGameFS = R"(#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uTex;
uniform vec2 uTexSize;
uniform vec2 uOutSize;
uniform int uSwizzleBGRA;
uniform int uMode; // 0=nearest, 1=pixellate, 2=linear, 3=xbr
out vec4 fragColor;

vec3 swizzleRgb(vec4 c) {
    return (uSwizzleBGRA == 1) ? c.bgr : c.rgb;
}

vec3 sampleRgb(vec2 uv) {
    return swizzleRgb(texture(uTex, uv));
}

vec3 fetchRgb(ivec2 p, ivec2 maxCoord) {
    return swizzleRgb(texelFetch(uTex, clamp(p, ivec2(0), maxCoord), 0));
}

float yuvDist(vec3 a, vec3 b) {
    vec3 d = a - b;
    float y = abs(dot(d, vec3( 0.299,  0.587,  0.114)));
    float u = abs(dot(d, vec3(-0.169, -0.331,  0.500)));
    float v = abs(dot(d, vec3( 0.500, -0.419, -0.081)));
    return 48.0 * y + 7.0 * u + 6.0 * v;
}

vec3 filterXbr(vec2 uv) {
    vec2 pos = uv * uTexSize;
    ivec2 c = ivec2(floor(pos));
    ivec2 maxCoord = ivec2(uTexSize) - ivec2(1);
    vec2 fp = fract(pos);

    int sx = (fp.x >= 0.5) ? 1 : -1;
    int sy = (fp.y >= 0.5) ? 1 : -1;
    float px = (sx > 0) ? fp.x : (1.0 - fp.x);
    float py = (sy > 0) ? fp.y : (1.0 - fp.y);

    vec3 E  = fetchRgb(c, maxCoord);
    vec3 F  = fetchRgb(c + ivec2(sx, 0), maxCoord);
    vec3 H  = fetchRgb(c + ivec2(0, sy), maxCoord);

    float dEF = yuvDist(E, F);
    float dEH = yuvDist(E, H);
    if (dEF < 0.01 || dEH < 0.01) {
        return E;
    }

    vec3 I  = fetchRgb(c + ivec2(sx, sy), maxCoord);
    vec3 D  = fetchRgb(c + ivec2(-sx, 0), maxCoord);
    vec3 B  = fetchRgb(c + ivec2(0, -sy), maxCoord);
    vec3 C  = fetchRgb(c + ivec2(sx, -sy), maxCoord);
    vec3 G  = fetchRgb(c + ivec2(-sx, sy), maxCoord);
    vec3 F4 = fetchRgb(c + ivec2(2 * sx, 0), maxCoord);
    vec3 I4 = fetchRgb(c + ivec2(2 * sx, sy), maxCoord);
    vec3 H5 = fetchRgb(c + ivec2(0, 2 * sy), maxCoord);
    vec3 I5 = fetchRgb(c + ivec2(sx, 2 * sy), maxCoord);

    float e = yuvDist(E, C) + yuvDist(E, G) + yuvDist(I, H5) + yuvDist(I, F4) + 4.0 * yuvDist(H, F);
    float i = yuvDist(H, D) + yuvDist(H, I5) + yuvDist(F, I4) + yuvDist(F, B) + 4.0 * yuvDist(E, I);

    if (e >= i) {
        return E;
    }

    float dFG = yuvDist(F, G);
    float dHC = yuvDist(H, C);
    bool edrLeft = (2.0 * dFG <= dHC) && (yuvDist(E, G) > 0.01) && (yuvDist(D, G) > 0.01);
    bool edrUp   = (dFG >= 2.0 * dHC) && (yuvDist(E, C) > 0.01) && (yuvDist(B, C) > 0.01);

    float aa = max(0.08, 0.70 * max(uTexSize.x / max(uOutSize.x, 1.0), uTexSize.y / max(uOutSize.y, 1.0)));
    float dist;
    if (edrLeft) {
        dist = (px + 2.0 * py - 2.5) * 0.4472136; // / sqrt(5)
    } else if (edrUp) {
        dist = (2.0 * px + py - 2.5) * 0.4472136; // / sqrt(5)
    } else {
        dist = (px + py - 1.5) * 0.7071068; // / sqrt(2)
    }

    float blend = smoothstep(-aa, aa, dist);
    vec3 nc = (dEF <= dEH) ? F : H;
    return mix(E, nc, blend);
}

vec3 filterPixellate(vec2 uv) {
    vec2 pos = uv * uTexSize;
    vec2 f = fract(pos);
    vec2 w = clamp(fwidth(pos), vec2(1e-4), vec2(1.0));
    vec2 rightOverlap = max(vec2(0.0), (f - 1.0 + 0.5 * w) / w);
    vec2 leftOverlap  = max(vec2(0.0), (0.5 * w - f) / w);
    vec2 sampleUv = (floor(pos) + 0.5 + rightOverlap - leftOverlap) / uTexSize;
    return sampleRgb(sampleUv);
}

void main() {
    vec3 rgb;
    if (uMode == 1) {
        rgb = filterPixellate(vUv);
    } else if (uMode == 3) {
        rgb = filterXbr(vUv);
    } else {
        rgb = sampleRgb(vUv);
    }
    fragColor = vec4(rgb, 1.0);
}
)";

        static const char* kUiVS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
out vec2 vUv;
void main() {
    vec2 pos = vec2(aPos.x * 2.0 - 1.0, 1.0 - aPos.y * 2.0);
    gl_Position = vec4(pos, 0.0, 1.0);
    vUv = aUv;
}
)";

        static const char* kUiFS = R"(#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uTex;
out vec4 fragColor;
void main() {
    fragColor = texture(uTex, vUv);
}
)";

        game_prog_ = linkProgram(kGameVS, kGameFS);
        ui_prog_   = linkProgram(kUiVS, kUiFS);
        if (!game_prog_ || !ui_prog_) return false;

        u_game_rect_     = glGetUniformLocation(game_prog_, "uRect");
        u_game_rotation_ = glGetUniformLocation(game_prog_, "uRotation");
        u_game_tex_      = glGetUniformLocation(game_prog_, "uTex");
        u_game_tex_size_ = glGetUniformLocation(game_prog_, "uTexSize");
        u_game_out_size_ = glGetUniformLocation(game_prog_, "uOutSize");
        u_game_swizzle_  = glGetUniformLocation(game_prog_, "uSwizzleBGRA");
        u_game_mode_     = glGetUniformLocation(game_prog_, "uMode");
        u_ui_tex_        = glGetUniformLocation(ui_prog_, "uTex");
        return true;
    }

    bool createGeometry() {
        static const float kQuad[16] = {
            // aPos (x, y), aUv (u, v)
            0.0f, 0.0f, 0.0f, 0.0f,
            1.0f, 0.0f, 1.0f, 0.0f,
            0.0f, 1.0f, 0.0f, 1.0f,
            1.0f, 1.0f, 1.0f, 1.0f
        };
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(kQuad), kQuad, GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

        glBindVertexArray(0);
        return true;
    }

    bool createTextures() {
        glGenTextures(1, &game_tex_);
        applyGameTexFilter();

        glGenTextures(1, &ui_tex_);
        glBindTexture(GL_TEXTURE_2D, ui_tex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return true;
    }

    SDL_Window* window_ = nullptr;
    SDL_GLContext gl_ctx_ = nullptr;
    SDL_Surface* ui_surface_ = nullptr;
    SDL_Renderer* ui_renderer_ = nullptr;

    int logical_w_ = 640;
    int logical_h_ = 480;
    int game_w_ = 0;
    int game_h_ = 0;
    FramePixelFormat game_fmt_ = FramePixelFormat::RGB565;
    GlesShaderMode shader_mode_ = GlesShaderMode::PIXELLATE;
    bool has_shader_override_ = false;
    GlesShaderMode shader_override_ = GlesShaderMode::NEAREST;

    GLuint game_prog_ = 0;
    GLuint ui_prog_ = 0;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint game_tex_ = 0;
    GLuint ext_game_tex_ = 0;
    GLuint ui_tex_ = 0;

    GLint u_game_rect_ = -1;
    GLint u_game_rotation_ = -1;
    GLint u_game_tex_ = -1;
    GLint u_game_tex_size_ = -1;
    GLint u_game_out_size_ = -1;
    GLint u_game_swizzle_ = -1;
    GLint u_game_mode_ = -1;
    GLint u_ui_tex_ = -1;

    bool has_game_frame_ = false;
    bool initialized_ = false;
};
