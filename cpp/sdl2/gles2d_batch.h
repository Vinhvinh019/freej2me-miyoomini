#pragma once

#include <GLES3/gl32.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

// Modular OpenGL ES 3.2 2D Batch Renderer (Level 3B)
// Executes binary command streams written by Java Gpu2dCommandBuffer into an
// offscreen native-resolution FBO texture, which GlesRenderer then presents
// through the active scaling/LCD/rotation shader.
class Gles2dBatchRenderer {
public:
    enum CmdOp : uint8_t {
        CMD_CLIP          = 1, // int16 x, y, w, h
        CMD_FILL_RECT     = 2, // int16 x, y, w, h; uint32 argb
        CMD_DRAW_LINE     = 3, // int16 x1, y1, x2, y2; uint32 argb
        CMD_FILL_TRIANGLE = 4, // int16 x1, y1, x2, y2, x3, y3; uint32 argb
        CMD_UPLOAD_TEX    = 5, // uint32 texId; uint16 w, h; uint8 pixels[w*h*4] (ARGB8888_LE)
        CMD_DRAW_REGION   = 6, // uint32 texId; int16 sx, sy, sw, sh, dx, dy; uint16 transform
        CMD_DELETE_TEX    = 7  // uint32 texId
    };

    // MIDP javax.microedition.lcdui.game.Sprite transform constants
    static constexpr uint16_t TRANS_NONE          = 0;
    static constexpr uint16_t TRANS_MIRROR_ROT180 = 1;
    static constexpr uint16_t TRANS_MIRROR        = 2;
    static constexpr uint16_t TRANS_ROT180        = 3;
    static constexpr uint16_t TRANS_MIRROR_ROT270 = 4;
    static constexpr uint16_t TRANS_ROT90         = 5;
    static constexpr uint16_t TRANS_ROT270        = 6;
    static constexpr uint16_t TRANS_MIRROR_ROT90  = 7;

    Gles2dBatchRenderer() = default;
    ~Gles2dBatchRenderer() { shutdown(); }

    Gles2dBatchRenderer(const Gles2dBatchRenderer&) = delete;
    Gles2dBatchRenderer& operator=(const Gles2dBatchRenderer&) = delete;

    bool init() {
        if (initialized_) return true;

        static const char* kVS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aColor;
uniform vec2 uCanvasSize;
out vec2 vUv;
out vec4 vColor;
void main() {
    // Top-left origin canvas -> GLES FBO (origin at bottom-left, flipped vertically so FBO texture is top-down)
    float ndcX = (aPos.x / uCanvasSize.x) * 2.0 - 1.0;
    float ndcY = (aPos.y / uCanvasSize.y) * 2.0 - 1.0;
    gl_Position = vec4(ndcX, ndcY, 0.0, 1.0);
    vUv = aUv;
    vColor = aColor;
}
)";

        static const char* kFS = R"(#version 300 es
precision highp float;
in vec2 vUv;
in vec4 vColor;
uniform sampler2D uTex;
uniform int uUseTex;
out vec4 fragColor;
void main() {
    if (uUseTex == 1) {
        vec4 c = texture(uTex, vUv);
        // Java BufferedImage TYPE_INT_ARGB in little-endian memory is [B, G, R, A]
        fragColor = vec4(c.b, c.g, c.r, c.a);
    } else {
        fragColor = vColor;
    }
}
)";

        prog_ = linkProgram(kVS, kFS);
        if (!prog_) return false;

        u_canvas_size_ = glGetUniformLocation(prog_, "uCanvasSize");
        u_tex_         = glGetUniformLocation(prog_, "uTex");
        u_use_tex_     = glGetUniformLocation(prog_, "uUseTex");

        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, MAX_VERTS * sizeof(Vertex), nullptr, GL_STREAM_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(2 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)(4 * sizeof(float)));
        glBindVertexArray(0);

        verts_.reserve(MAX_VERTS);
        initialized_ = true;
        return true;
    }

    void shutdown() {
        clearTextures();
        if (fbo_tex_) { glDeleteTextures(1, &fbo_tex_); fbo_tex_ = 0; }
        if (fbo_)     { glDeleteFramebuffers(1, &fbo_); fbo_ = 0; }
        if (vbo_)     { glDeleteBuffers(1, &vbo_);      vbo_ = 0; }
        if (vao_)     { glDeleteVertexArrays(1, &vao_); vao_ = 0; }
        if (prog_)    { glDeleteProgram(prog_);         prog_ = 0; }
        fbo_w_ = fbo_h_ = 0;
        initialized_ = false;
    }

    void clearTextures() {
        for (auto& kv : textures_) {
            if (kv.second.gl_id) glDeleteTextures(1, &kv.second.gl_id);
        }
        textures_.clear();
    }

    GLuint fboTexture() const { return fbo_tex_; }
    int fboWidth() const { return fbo_w_; }
    int fboHeight() const { return fbo_h_; }

    // Execute a binary command stream into the offscreen FBO texture (native W x H).
    bool executeCommandBuffer(const uint8_t* buf, size_t byte_len, int width, int height) {
        if (!initialized_ && !init()) return false;
        if (!buf || byte_len == 0 || width <= 0 || height <= 0) return false;

        if (!ensureFbo(width, height)) return false;

        glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_SCISSOR_TEST);

        glUseProgram(prog_);
        glUniform2f(u_canvas_size_, (float)width, (float)height);
        glUniform1i(u_tex_, 0);
        glBindVertexArray(vao_);

        verts_.clear();
        cur_tex_ = 0;
        cur_mode_ = GL_TRIANGLES;

        size_t pos = 0;
        while (pos < byte_len) {
            uint8_t op = buf[pos++];
            switch (op) {
                case CMD_CLIP: {
                    if (pos + 8 > byte_len) { pos = byte_len; break; }
                    int16_t cx = readI16(buf, pos);
                    int16_t cy = readI16(buf, pos);
                    int16_t cw = readI16(buf, pos);
                    int16_t ch = readI16(buf, pos);
                    flushBatch();
                    if (cx <= 0 && cy <= 0 && cw >= width && ch >= height) {
                        glDisable(GL_SCISSOR_TEST);
                    } else {
                        glEnable(GL_SCISSOR_TEST);
                        int sx = std::max(0, (int)cx);
                        int sy = std::max(0, (int)cy);
                        int sw = std::max(0, std::min(width - sx, (int)cw - (sx - cx)));
                        int sh = std::max(0, std::min(height - sy, (int)ch - (sy - cy)));
                        glScissor(sx, sy, sw, sh);
                    }
                    break;
                }
                case CMD_FILL_RECT: {
                    if (pos + 12 > byte_len) { pos = byte_len; break; }
                    int16_t rx = readI16(buf, pos);
                    int16_t ry = readI16(buf, pos);
                    int16_t rw = readI16(buf, pos);
                    int16_t rh = readI16(buf, pos);
                    uint32_t argb = readU32(buf, pos);
                    if (rw > 0 && rh > 0) {
                        prepareBatch(0, GL_TRIANGLES, 6);
                        uint32_t rgba = argbToRgbaU32(argb);
                        float x0 = (float)rx, y0 = (float)ry;
                        float x1 = (float)(rx + rw), y1 = (float)(ry + rh);
                        pushTri(x0, y0, 0, 0, rgba, x1, y0, 0, 0, rgba, x1, y1, 0, 0, rgba);
                        pushTri(x0, y0, 0, 0, rgba, x1, y1, 0, 0, rgba, x0, y1, 0, 0, rgba);
                    }
                    break;
                }
                case CMD_DRAW_LINE: {
                    if (pos + 12 > byte_len) { pos = byte_len; break; }
                    int16_t x1 = readI16(buf, pos);
                    int16_t y1 = readI16(buf, pos);
                    int16_t x2 = readI16(buf, pos);
                    int16_t y2 = readI16(buf, pos);
                    uint32_t argb = readU32(buf, pos);
                    prepareBatch(0, GL_LINES, 2);
                    uint32_t rgba = argbToRgbaU32(argb);
                    verts_.push_back({ (float)x1 + 0.5f, (float)y1 + 0.5f, 0, 0, rgba });
                    verts_.push_back({ (float)x2 + 0.5f, (float)y2 + 0.5f, 0, 0, rgba });
                    break;
                }
                case CMD_FILL_TRIANGLE: {
                    if (pos + 16 > byte_len) { pos = byte_len; break; }
                    int16_t x1 = readI16(buf, pos);
                    int16_t y1 = readI16(buf, pos);
                    int16_t x2 = readI16(buf, pos);
                    int16_t y2 = readI16(buf, pos);
                    int16_t x3 = readI16(buf, pos);
                    int16_t y3 = readI16(buf, pos);
                    uint32_t argb = readU32(buf, pos);
                    prepareBatch(0, GL_TRIANGLES, 3);
                    uint32_t rgba = argbToRgbaU32(argb);
                    pushTri((float)x1, (float)y1, 0, 0, rgba,
                            (float)x2, (float)y2, 0, 0, rgba,
                            (float)x3, (float)y3, 0, 0, rgba);
                    break;
                }
                case CMD_UPLOAD_TEX: {
                    if (pos + 8 > byte_len) { pos = byte_len; break; }
                    uint32_t texId = readU32(buf, pos);
                    uint16_t tw = readU16(buf, pos);
                    uint16_t th = readU16(buf, pos);
                    size_t pbytes = (size_t)tw * (size_t)th * 4;
                    if (pos + pbytes > byte_len) { pos = byte_len; break; }
                    flushBatch();
                    uploadTexture(texId, tw, th, buf + pos);
                    pos += pbytes;
                    break;
                }
                case CMD_DRAW_REGION: {
                    if (pos + 18 > byte_len) { pos = byte_len; break; }
                    uint32_t texId = readU32(buf, pos);
                    int16_t sx = readI16(buf, pos);
                    int16_t sy = readI16(buf, pos);
                    int16_t sw = readI16(buf, pos);
                    int16_t sh = readI16(buf, pos);
                    int16_t dx = readI16(buf, pos);
                    int16_t dy = readI16(buf, pos);
                    uint16_t tr = readU16(buf, pos);

                    auto it = textures_.find(texId);
                    if (it == textures_.end() || it->second.gl_id == 0 || sw <= 0 || sh <= 0) break;

                    const GpuTex& gt = it->second;
                    bool swap_wh = (tr == TRANS_ROT90 || tr == TRANS_ROT270 || tr == TRANS_MIRROR_ROT90 || tr == TRANS_MIRROR_ROT270);
                    float dw = (float)(swap_wh ? sh : sw);
                    float dh = (float)(swap_wh ? sw : sh);

                    float u0 = (float)sx / (float)gt.w;
                    float v0 = (float)sy / (float)gt.h;
                    float u1 = (float)(sx + sw) / (float)gt.w;
                    float v1 = (float)(sy + sh) / (float)gt.h;

                    // Compute 4 corner UVs (TL, TR, BR, BL) for all 8 MIDP Sprite transforms
                    float uv[4][2];
                    switch (tr) {
                        case TRANS_MIRROR:
                            uv[0][0]=u1; uv[0][1]=v0; uv[1][0]=u0; uv[1][1]=v0;
                            uv[2][0]=u0; uv[2][1]=v1; uv[3][0]=u1; uv[3][1]=v1;
                            break;
                        case TRANS_ROT180:
                            uv[0][0]=u1; uv[0][1]=v1; uv[1][0]=u0; uv[1][1]=v1;
                            uv[2][0]=u0; uv[2][1]=v0; uv[3][0]=u1; uv[3][1]=v0;
                            break;
                        case TRANS_MIRROR_ROT180:
                            uv[0][0]=u0; uv[0][1]=v1; uv[1][0]=u1; uv[1][1]=v1;
                            uv[2][0]=u1; uv[2][1]=v0; uv[3][0]=u0; uv[3][1]=v0;
                            break;
                        case TRANS_ROT90:
                            uv[0][0]=u0; uv[0][1]=v1; uv[1][0]=u0; uv[1][1]=v0;
                            uv[2][0]=u1; uv[2][1]=v0; uv[3][0]=u1; uv[3][1]=v1;
                            break;
                        case TRANS_ROT270:
                            uv[0][0]=u1; uv[0][1]=v0; uv[1][0]=u1; uv[1][1]=v1;
                            uv[2][0]=u0; uv[2][1]=v1; uv[3][0]=u0; uv[3][1]=v0;
                            break;
                        case TRANS_MIRROR_ROT90:
                            uv[0][0]=u1; uv[0][1]=v1; uv[1][0]=u1; uv[1][1]=v0;
                            uv[2][0]=u0; uv[2][1]=v0; uv[3][0]=u0; uv[3][1]=v1;
                            break;
                        case TRANS_MIRROR_ROT270:
                            uv[0][0]=u0; uv[0][1]=v0; uv[1][0]=u0; uv[1][1]=v1;
                            uv[2][0]=u1; uv[2][1]=v1; uv[3][0]=u1; uv[3][1]=v0;
                            break;
                        default: // TRANS_NONE
                            uv[0][0]=u0; uv[0][1]=v0; uv[1][0]=u1; uv[1][1]=v0;
                            uv[2][0]=u1; uv[2][1]=v1; uv[3][0]=u0; uv[3][1]=v1;
                            break;
                    }

                    prepareBatch(gt.gl_id, GL_TRIANGLES, 6);
                    float x0 = (float)dx, y0 = (float)dy;
                    float x1 = x0 + dw,   y1 = y0 + dh;
                    uint32_t white = 0xFFFFFFFFu;
                    pushTri(x0, y0, uv[0][0], uv[0][1], white,
                            x1, y0, uv[1][0], uv[1][1], white,
                            x1, y1, uv[2][0], uv[2][1], white);
                    pushTri(x0, y0, uv[0][0], uv[0][1], white,
                            x1, y1, uv[2][0], uv[2][1], white,
                            x0, y1, uv[3][0], uv[3][1], white);
                    break;
                }
                case CMD_DELETE_TEX: {
                    if (pos + 4 > byte_len) { pos = byte_len; break; }
                    uint32_t texId = readU32(buf, pos);
                    auto it = textures_.find(texId);
                    if (it != textures_.end()) {
                        if (it->second.gl_id == cur_tex_) flushBatch();
                        if (it->second.gl_id) glDeleteTextures(1, &it->second.gl_id);
                        textures_.erase(it);
                    }
                    break;
                }
                default:
                    // Unknown op -> stop parsing safely
                    pos = byte_len;
                    break;
            }
        }

        flushBatch();
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        glBindVertexArray(0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return true;
    }

private:
    struct Vertex {
        float x, y;
        float u, v;
        uint32_t color;
    };

    struct GpuTex {
        GLuint gl_id = 0;
        int w = 0;
        int h = 0;
    };

    static constexpr size_t MAX_VERTS = 16384;

    static inline int16_t readI16(const uint8_t* b, size_t& p) {
        int16_t v;
        std::memcpy(&v, b + p, 2);
        p += 2;
        return v;
    }
    static inline uint16_t readU16(const uint8_t* b, size_t& p) {
        uint16_t v;
        std::memcpy(&v, b + p, 2);
        p += 2;
        return v;
    }
    static inline uint32_t readU32(const uint8_t* b, size_t& p) {
        uint32_t v;
        std::memcpy(&v, b + p, 4);
        p += 4;
        return v;
    }
    static inline uint32_t argbToRgbaU32(uint32_t argb) {
        uint32_t a = (argb >> 24) & 0xFF;
        uint32_t r = (argb >> 16) & 0xFF;
        uint32_t g = (argb >> 8)  & 0xFF;
        uint32_t b = argb & 0xFF;
        return (a << 24) | (b << 16) | (g << 8) | r; // Little-endian [R, G, B, A]
    }

    inline void pushTri(float x0, float y0, float u0, float v0, uint32_t c0,
                        float x1, float y1, float u1, float v1, uint32_t c1,
                        float x2, float y2, float u2, float v2, uint32_t c2) {
        verts_.push_back({ x0, y0, u0, v0, c0 });
        verts_.push_back({ x1, y1, u1, v1, c1 });
        verts_.push_back({ x2, y2, u2, v2, c2 });
    }

    inline void prepareBatch(GLuint tex, GLenum mode, size_t count) {
        if (cur_tex_ != tex || cur_mode_ != mode || verts_.size() + count > MAX_VERTS) {
            flushBatch();
            cur_tex_ = tex;
            cur_mode_ = mode;
        }
    }

    void flushBatch() {
        if (verts_.empty()) return;
        glUniform1i(u_use_tex_, cur_tex_ != 0 ? 1 : 0);
        if (cur_tex_ != 0) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, cur_tex_);
        }
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, verts_.size() * sizeof(Vertex), verts_.data());
        glDrawArrays(cur_mode_, 0, (GLsizei)verts_.size());
        verts_.clear();
    }

    void uploadTexture(uint32_t texId, int w, int h, const uint8_t* pixels) {
        if (w <= 0 || h <= 0 || !pixels) return;
        // Guard texture cache size (evict oldest if > 768 textures)
        if (textures_.size() > 768 && textures_.find(texId) == textures_.end()) {
            auto it = textures_.begin();
            if (it->second.gl_id) glDeleteTextures(1, &it->second.gl_id);
            textures_.erase(it);
        }
        GpuTex& gt = textures_[texId];
        bool need_alloc = (gt.gl_id == 0 || gt.w != w || gt.h != h);
        if (gt.gl_id == 0) {
            glGenTextures(1, &gt.gl_id);
        }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gt.gl_id);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        if (need_alloc) {
            gt.w = w;
            gt.h = h;
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        }
    }

    bool ensureFbo(int w, int h) {
        if (fbo_ && fbo_tex_ && fbo_w_ == w && fbo_h_ == h) return true;
        if (!fbo_) glGenFramebuffers(1, &fbo_);
        if (!fbo_tex_) glGenTextures(1, &fbo_tex_);

        glBindTexture(GL_TEXTURE_2D, fbo_tex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

        glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fbo_tex_, 0);
        GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (status != GL_FRAMEBUFFER_COMPLETE) {
            std::fprintf(stderr, "[GLES2D] FBO incomplete: 0x%x\n", status);
            return false;
        }
        fbo_w_ = w;
        fbo_h_ = h;
        return true;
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
            std::fprintf(stderr, "[GLES2D] Shader compile error: %s\n", log);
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
            std::fprintf(stderr, "[GLES2D] Program link error: %s\n", log);
            glDeleteProgram(prog);
            return 0;
        }
        return prog;
    }

    GLuint prog_ = 0;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint fbo_ = 0;
    GLuint fbo_tex_ = 0;
    int fbo_w_ = 0;
    int fbo_h_ = 0;

    GLint u_canvas_size_ = -1;
    GLint u_tex_ = -1;
    GLint u_use_tex_ = -1;

    GLuint cur_tex_ = 0;
    GLenum cur_mode_ = GL_TRIANGLES;
    std::vector<Vertex> verts_;
    std::unordered_map<uint32_t, GpuTex> textures_;
    bool initialized_ = false;
};
