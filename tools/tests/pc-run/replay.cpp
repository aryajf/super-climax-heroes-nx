// Draws a frame recorded by `shot FILE` (shots.h) with OpenGL on the PC and
// writes the presented screen as a .ppm:
//
//   replay FRAME.shot OUT.ppm [-v]
//
// Mesa's software renderer is enough. The shaders are the port's own GLSL; the
// rest is deko3d's state said in OpenGL's words. It shows what the port asks
// of the GPU, not how fast the console draws it.
// g++ -O2 -std=gnu++20 replay.cpp -lEGL -lGL -o replay
#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/glcorearb.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

enum Kind : uint32_t {
    kImage = 1, kUpload, kShader, kTargets, kViewport, kScissor, kClearColor, kClearDepth, kTexture, kUniform,
    kAttribs, kVertices, kIndices, kDraw, kRaster, kColor, kColorWrite, kBlend, kDepth, kCopy, kBlit, kPresent,
    kPointSize, kLineWidth,
};
struct View { uint32_t image, type, format, swizzle[4], depthSource, layer, layers, mip, mips; };
struct Rect { uint32_t x, y, z, w, h, d; };
struct Sampler {  // (DkSampler)
    uint32_t minFilter, magFilter, mipFilter, wrap[3];
    float lodMin, lodMax, lodBias, lodSnap;
    uint32_t compare, compareOp;
    float border[4];
    float anisotropy;
    uint32_t reduction;
};
struct Format { GLenum internal, format, type; uint32_t block, bytes; };
struct Image { GLuint texture; Format f; uint32_t width, height, depth, mips, type, format; };

static bool g_verbose;
static std::map<std::string, int> g_complaints;
static void Complain(const std::string& what) { ++g_complaints[what]; }

// deko3d's DkImageFormat, the ones the renderer uses
static bool FormatOf(uint32_t f, Format* out) {
    switch (f) {
    case 1: *out = {GL_R8, GL_RED, GL_UNSIGNED_BYTE, 1, 1}; return true;
    case 13: *out = {GL_RG8, GL_RG, GL_UNSIGNED_BYTE, 1, 2}; return true;
    case 10: *out = {GL_R32F, GL_RED, GL_FLOAT, 1, 4}; return true;
    case 28: *out = {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, 1, 4}; return true;
    case 32: *out = {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, 1, 8}; return true;
    case 41: *out = {GL_DEPTH_COMPONENT16, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, 1, 2}; return true;
    case 42: *out = {GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, 1, 4}; return true;
    case 43: *out = {GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT, 1, 4}; return true;
    case 44: *out = {GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, 1, 4}; return true;
    case 45: *out = {GL_DEPTH32F_STENCIL8, GL_DEPTH_STENCIL, GL_FLOAT_32_UNSIGNED_INT_24_8_REV, 1, 8}; return true;
    case 68: *out = {GL_COMPRESSED_RGBA_BPTC_UNORM, 0, 0, 4, 16}; return true;
    case 57: *out = {GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, 0, 0, 4, 8}; return true;
    case 58: *out = {GL_COMPRESSED_RGBA_S3TC_DXT3_EXT, 0, 0, 4, 16}; return true;
    case 59: *out = {GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, 0, 0, 4, 16}; return true;
    case 72: *out = {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, 1, 4}; return true;
    }
    return false;
}
static bool IsDepth(const Image& i) { return i.format >= 41 && i.format <= 45; }

static std::map<uint32_t, Image> g_images;
static std::map<uint32_t, std::pair<uint32_t, std::string>> g_sources;
static std::map<std::pair<uint32_t, uint32_t>, GLuint> g_programs;

static GLuint Compile(GLenum stage, const std::string& source) {
    const GLuint s = glCreateShader(stage);
    // (Mesa stops at 4.50; the shaders use nothing newer)
    std::string old = source;
    if (const size_t at = old.find("#version 460"); at != std::string::npos) old.replace(at, 12, "#version 450");
    const char* text = old.c_str();
    glShaderSource(s, 1, &text, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2000] = "";
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        Complain(std::string("shader: ") + log);
    }
    return s;
}
static GLuint Program(uint32_t vertex, uint32_t fragment) {
    auto [it, fresh] = g_programs.try_emplace({vertex, fragment}, 0);
    if (!fresh) return it->second;
    const GLuint p = glCreateProgram();
    glAttachShader(p, Compile(GL_VERTEX_SHADER, g_sources[vertex].second));
    glAttachShader(p, Compile(GL_FRAGMENT_SHADER, g_sources[fragment].second));
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2000] = "";
        glGetProgramInfoLog(p, sizeof log, nullptr, log);
        Complain(std::string("program: ") + log);
    }
    return it->second = p;
}
static GLenum Compare(uint32_t op) { return op ? GL_NEVER + op - 1 : GL_ALWAYS; }
static GLenum Factor(uint32_t f) {
    static const GLenum k[] = {GL_ONE, GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
                               GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA_SATURATE};
    if (f < std::size(k)) return k[f];
    Complain("blend factor " + std::to_string(f));
    return GL_ONE;
}
static GLenum BlendOp(uint32_t op) {
    static const GLenum k[] = {GL_FUNC_ADD, GL_FUNC_ADD, GL_FUNC_SUBTRACT, GL_FUNC_REVERSE_SUBTRACT, GL_MIN, GL_MAX};
    return op < std::size(k) ? k[op] : GL_FUNC_ADD;
}
static GLenum Wrap(uint32_t w) {
    static const GLenum k[] = {GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_BORDER, GL_CLAMP_TO_EDGE,
                               GL_MIRROR_CLAMP_TO_EDGE, GL_MIRROR_CLAMP_TO_EDGE, GL_MIRROR_CLAMP_TO_EDGE};
    return w < std::size(k) ? k[w] : GL_REPEAT;
}

static GLuint g_fbo[3];  // the pass's, and a copy's two
static void Attach(GLuint fbo, const View& color, const View& depth) {
    glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT0, 0, 0);
    glNamedFramebufferTexture(fbo, GL_DEPTH_STENCIL_ATTACHMENT, 0, 0);
    if (auto it = g_images.find(color.image); it != g_images.end()) glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT0, it->second.texture, int(color.mip));
    if (auto it = g_images.find(depth.image); it != g_images.end())
        glNamedFramebufferTexture(fbo, it->second.format >= 44 ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, it->second.texture, int(depth.mip));
}

int main(int argc, char** argv) {
    if (argc < 3) return fprintf(stderr, "replay FRAME.shot OUT.ppm [-v]\n"), 2;
    g_verbose = argc > 3;
    FILE* f = fopen(argv[1], "rb");
    char magic[8];
    if (!f || fread(magic, 1, 8, f) != 8 || memcmp(magic, "SCHSHOT1", 8)) return fprintf(stderr, "not a shot: %s\n", argv[1]), 1;

    const auto platform = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
    EGLDisplay display = platform(EGL_PLATFORM_SURFACELESS_MESA, nullptr, nullptr);
    if (!eglInitialize(display, nullptr, nullptr)) return fprintf(stderr, "no EGL\n"), 1;
    eglBindAPI(EGL_OPENGL_API);
    const EGLint want[] = {EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 5, EGL_CONTEXT_OPENGL_PROFILE_MASK,
                           EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE};
    EGLContext context = eglCreateContext(display, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, want);
    if (!context || !eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context)) return fprintf(stderr, "no OpenGL 4.5\n"), 1;
    if (g_verbose) printf("%s\n", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

    // deko3d as the port sets it up: the origin top left, depth 0 to 1
    glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);
    glEnable(GL_SCISSOR_TEST);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glDisable(GL_PROGRAM_POINT_SIZE);
    glDisable(GL_DITHER);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glCreateFramebuffers(3, g_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, g_fbo[0]);
    GLuint vao, vertexBuffer, indexBuffer, uniform[5][8] = {};
    glCreateVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glCreateBuffers(1, &vertexBuffer);
    glCreateBuffers(1, &indexBuffer);
    glVertexArrayElementBuffer(vao, indexBuffer);
    GLuint views[16] = {}, samplers[16] = {};
    uint32_t bound[2] = {}, indexFormat = 2, stride = 0, draws = 0, frames = 0, triangles = 0;

    std::vector<char> d;
    for (uint32_t head[2]; fread(head, 1, 8, f) == 8;) {
        d.resize(head[1]);
        if (fread(d.data(), 1, head[1], f) != head[1]) break;
        uint32_t w[16] = {};
        float v[16] = {};
        memcpy(w, d.data(), std::min(d.size(), sizeof w));
        memcpy(v, d.data(), std::min(d.size(), sizeof v));
        switch (head[0]) {
        case kImage: {
            Image i{};
            if (!FormatOf(w[2], &i.f)) {
                Complain("image format " + std::to_string(w[2]));
                break;
            }
            i.type = w[1], i.format = w[2], i.width = w[3], i.height = w[4], i.depth = w[5], i.mips = std::max(w[6], 1u);
            if (i.type != 2) Complain("image type " + std::to_string(i.type));
            glCreateTextures(GL_TEXTURE_2D, 1, &i.texture);
            glTextureStorage2D(i.texture, int(i.mips), i.f.internal, int(i.width), int(i.height));
            if (IsDepth(i)) {
                const float one = 1;
                Attach(g_fbo[1], {}, {w[0]});
                glClearTexImage(i.texture, 0, i.format >= 44 ? GL_DEPTH_COMPONENT : i.f.format, GL_FLOAT, &one);
            }
            g_images[w[0]] = i;
            break;
        }
        case kUpload: {  // image, mip, layer, x, y, width, height, rowBytes, rows
            auto it = g_images.find(w[0]);
            if (it == g_images.end()) break;
            const Image& i = it->second;
            const char* from = d.data() + 36;
            if (i.f.block == 4) {
                const uint32_t wide = std::max(1u, i.width >> w[1]), tall = std::max(1u, i.height >> w[1]);
                const uint32_t rows = (w[6] + 3) / 4, row = (w[5] + 3) / 4 * i.f.bytes;
                std::vector<char> tight;
                for (uint32_t y = 0; y < rows; ++y) tight.insert(tight.end(), from + y * w[7], from + y * w[7] + row);
                glCompressedTextureSubImage2D(i.texture, int(w[1]), int(w[3]), int(w[4]), int(std::min(w[5], wide - w[3])),
                                              int(std::min(w[6], tall - w[4])), i.f.internal, int(tight.size()), tight.data());
            } else {
                glPixelStorei(GL_UNPACK_ROW_LENGTH, int(w[7] / i.f.bytes));
                glTextureSubImage2D(i.texture, int(w[1]), int(w[3]), int(w[4]), int(w[5]), int(w[6]), i.f.format, i.f.type, from);
                glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            }
            break;
        }
        case kShader:
            if (d.size() == 8) bound[0] = w[0], bound[1] = w[1];
            else g_sources[w[0]] = {w[1], std::string(d.data() + 8, strnlen(d.data() + 8, d.size() - 8))};
            break;
        case kTargets: {
            View t[2];
            memcpy(t, d.data(), sizeof t);
            Attach(g_fbo[0], t[0], t[1]);
            break;
        }
        case kViewport:
            glViewportIndexedf(0, v[0], v[1], v[2], v[3]);
            glDepthRange(double(v[4]), double(v[5]));
            break;
        case kScissor: glScissor(int(w[0]), int(w[1]), int(w[2]), int(w[3])); break;
        case kClearColor: {
            GLboolean had[4];
            glGetBooleanv(GL_COLOR_WRITEMASK, had);
            glColorMask(w[0] & 1, w[0] >> 1 & 1, w[0] >> 2 & 1, w[0] >> 3 & 1);
            glClearBufferfv(GL_COLOR, 0, v + 1);
            glColorMask(had[0], had[1], had[2], had[3]);
            break;
        }
        case kClearDepth: {
            GLboolean had;
            glGetBooleanv(GL_DEPTH_WRITEMASK, &had);
            glDepthMask(1);
            glClearBufferfv(GL_DEPTH, 0, v);
            glDepthMask(had);
            break;
        }
        case kTexture: {
            const uint32_t unit = w[0] & 15;
            View t;
            Sampler s;
            memcpy(&t, d.data() + 4, sizeof t);
            memcpy(&s, d.data() + 4 + sizeof t, sizeof s);
            if (views[unit]) glDeleteTextures(1, &views[unit]);
            if (samplers[unit]) glDeleteSamplers(1, &samplers[unit]);
            views[unit] = samplers[unit] = 0;
            auto it = g_images.find(t.image);
            if (it == g_images.end()) {
                Complain("a texture that is not known");
                glBindTextureUnit(unit, 0);
                break;
            }
            Format as = it->second.f;
            if (t.format != it->second.format) FormatOf(t.format, &as);
            glGenTextures(1, &views[unit]);
            glTextureView(views[unit], GL_TEXTURE_2D, it->second.texture, as.internal, t.mip, std::max(t.mips, 1u), 0, 1);
            GLint swizzle[4];
            for (int c = 0; c < 4; ++c) swizzle[c] = t.swizzle[c] < 2 ? GLint(t.swizzle[c]) : GLint(GL_RED + t.swizzle[c] - 2);
            glTextureParameteriv(views[unit], GL_TEXTURE_SWIZZLE_RGBA, swizzle);
            glBindTextureUnit(unit, views[unit]);
            glCreateSamplers(1, &samplers[unit]);
            const GLuint sampler = samplers[unit];
            const bool linear = s.minFilter == 2;
            glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, s.magFilter == 2 ? GL_LINEAR : GL_NEAREST);
            glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER,
                                s.mipFilter == 1   ? (linear ? GL_LINEAR : GL_NEAREST)
                                : s.mipFilter == 2 ? (linear ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST)
                                                   : (linear ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR));
            glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, int(Wrap(s.wrap[0])));
            glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, int(Wrap(s.wrap[1])));
            glSamplerParameterf(sampler, GL_TEXTURE_MIN_LOD, s.lodMin);
            glSamplerParameterf(sampler, GL_TEXTURE_MAX_LOD, s.lodMax);
            glSamplerParameterf(sampler, GL_TEXTURE_LOD_BIAS, s.lodBias);
            if (s.compare & 1) {
                glSamplerParameteri(sampler, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
                glSamplerParameteri(sampler, GL_TEXTURE_COMPARE_FUNC, int(Compare(s.compareOp)));
            }
            glBindSampler(unit, sampler);
            break;
        }
        case kUniform: {
            GLuint& b = uniform[w[0] % 5][w[1] & 7];
            if (!b) glCreateBuffers(1, &b);
            glNamedBufferData(b, GLsizeiptr(d.size() - 8), d.data() + 8, GL_DYNAMIC_DRAW);
            glBindBufferBase(GL_UNIFORM_BUFFER, w[1], b);
            break;
        }
        case kAttribs: {
            stride = w[0];
            for (GLuint a = 0; a < 16; ++a) glDisableVertexArrayAttrib(vao, a);
            for (GLuint a = 0; a * 12 + 16 <= d.size(); ++a) {
                uint32_t t[3];
                memcpy(t, d.data() + 4 + a * 12, sizeof t);
                const int parts = t[1] == 0x12 ? 1 : t[1] == 0x04 ? 2 : t[1] == 0x02 ? 3 : t[1] == 0x01 ? 4 : 0;
                if (!parts || t[2] != 7) Complain("vertex attribute kind");
                glEnableVertexArrayAttrib(vao, a);
                glVertexArrayAttribFormat(vao, a, std::max(parts, 1), GL_FLOAT, GL_FALSE, t[0]);
                glVertexArrayAttribBinding(vao, a, 0);
            }
            break;
        }
        case kVertices:
            glNamedBufferData(vertexBuffer, GLsizeiptr(d.size()), d.data(), GL_STREAM_DRAW);
            break;
        case kIndices:
            indexFormat = w[0];
            glNamedBufferData(indexBuffer, GLsizeiptr(d.size() - 4), d.data() + 4, GL_STREAM_DRAW);
            break;
        case kDraw: {
            ++draws;
            triangles += w[1] / 3;
            glUseProgram(Program(bound[0], bound[1]));
            glVertexArrayVertexBuffer(vao, 0, vertexBuffer, 0, int(stride));
            static const GLenum kinds[] = {GL_POINTS, GL_LINES, GL_LINE_LOOP, GL_LINE_STRIP, GL_TRIANGLES, GL_TRIANGLE_STRIP, GL_TRIANGLE_FAN};
            if (w[0] >= std::size(kinds)) {
                Complain("primitive " + std::to_string(w[0]));
                break;
            }
            if (w[4]) glDrawElements(kinds[w[0]], int(w[1]), GL_UNSIGNED_BYTE + 2 * indexFormat, reinterpret_cast<void*>(uintptr_t(w[2]) << indexFormat));
            else glDrawArrays(kinds[w[0]], int(w[2]), int(w[1]));
            if (getenv("REPLAY_DRAWS")) {  // what each draw leaves in the middle of its target, and its shaders once
                GLint box[4];
                glGetIntegerv(GL_SCISSOR_BOX, box);
                std::vector<uint8_t> all(size_t(box[2]) * box[3] * 4);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, g_fbo[0]);
                glReadPixels(box[0], box[1], box[2], box[3], GL_RGBA, GL_UNSIGNED_BYTE, all.data());
                uint64_t sum[4] = {};
                for (size_t i = 0; i < all.size(); ++i) sum[i % 4] += all[i];
                const double n = double(std::max<size_t>(all.size() / 4, 1));
                printf("draw %u: box %d,%d %dx%d, programs %u %u, mean %.2f %.2f %.2f %.2f, target %s\n", draws - 1, box[0], box[1], box[2], box[3], bound[0], bound[1], sum[0] / n, sum[1] / n,
                       sum[2] / n, sum[3] / n, glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE ? "ok" : "INCOMPLETE");
                static std::map<uint32_t, int> shown;
                for (uint32_t b : bound)
                    if (!shown[b]++) printf("%s\n", g_sources[b].second.c_str());
            }
            break;
        }
        case kRaster: {  // (bits: enable, clamp, fill, front 2, back 2, cull 2, frontFace)
            const uint32_t cull = w[0] >> 7 & 3;
            glDisable(GL_CULL_FACE);
            if (cull) glEnable(GL_CULL_FACE), glCullFace(cull == 1 ? GL_FRONT : cull == 2 ? GL_BACK : GL_FRONT_AND_BACK);
            // (clockwise as seen on the screen; with the origin at the top left
            // OpenGL turns the sign round too, so the names agree)
            glFrontFace(w[0] >> 9 & 1 ? GL_CCW : GL_CW);
            if (w[0] >> 1 & 1) glEnable(GL_DEPTH_CLAMP);
            else glDisable(GL_DEPTH_CLAMP);
            break;
        }
        case kColor: {
            const uint32_t logic = w[0] >> 8 & 0xFF;
            if (w[0] & 1) glEnable(GL_BLEND);
            else glDisable(GL_BLEND);
            glDisable(GL_COLOR_LOGIC_OP);
            if (logic != 3) glEnable(GL_COLOR_LOGIC_OP), glLogicOp(GL_CLEAR + logic);
            break;
        }
        case kColorWrite: glColorMask(w[0] & 1, w[0] >> 1 & 1, w[0] >> 2 & 1, w[0] >> 3 & 1); break;
        case kBlend:
            glBlendEquationSeparate(BlendOp(w[0] & 7), BlendOp(w[0] >> 15 & 7));
            glBlendFuncSeparate(Factor(w[0] >> 3 & 63), Factor(w[0] >> 9 & 63), Factor(w[0] >> 18 & 63), Factor(w[0] >> 24 & 63));
            break;
        case kDepth:
            if (w[0] & 1) glEnable(GL_DEPTH_TEST);
            else glDisable(GL_DEPTH_TEST);
            glDepthMask(w[0] >> 1 & 1);
            glDepthFunc(Compare(w[0] >> 4 & 15));
            break;
        case kCopy:
        case kBlit: {
            View t[2];
            Rect r[2];
            uint32_t flags;
            memcpy(t, d.data(), sizeof t);
            memcpy(r, d.data() + sizeof t, sizeof r);
            memcpy(&flags, d.data() + sizeof t + sizeof r, 4);
            auto a = g_images.find(t[0].image), b = g_images.find(t[1].image);
            if (a == g_images.end() || b == g_images.end()) {
                Complain("a copy of an image that is not known");
                break;
            }
            if (head[0] == kCopy) {
                glCopyImageSubData(a->second.texture, GL_TEXTURE_2D, int(t[0].mip), int(r[0].x), int(r[0].y), 0, b->second.texture, GL_TEXTURE_2D,
                                   int(t[1].mip), int(r[1].x), int(r[1].y), 0, int(r[0].w), int(r[0].h), 1);
                break;
            }
            if (IsDepth(a->second)) Complain("a blit of a depth image");
            Attach(g_fbo[1], t[0], {});
            Attach(g_fbo[2], t[1], {});
            glDisable(GL_SCISSOR_TEST);
            glBlitNamedFramebuffer(g_fbo[1], g_fbo[2], int(r[0].x), int(r[0].y), int(r[0].x + r[0].w), int(r[0].y + r[0].h), int(r[1].x), int(r[1].y),
                                   int(r[1].x + r[1].w), int(r[1].y + r[1].h), GL_COLOR_BUFFER_BIT, flags & 0x20 ? GL_LINEAR : GL_NEAREST);
            glEnable(GL_SCISSOR_TEST);
            break;
        }
        case kPointSize: glPointSize(v[0]); break;
        case kLineWidth: glLineWidth(std::max(v[0], 1.0f)); break;
        case kPresent: {
            ++frames;
            auto it = g_images.find(w[0]);
            if (it == g_images.end()) {
                Complain("the screen shown is not known");
                break;
            }
            const Image& i = it->second;
            const uint32_t right = w[3] ? w[3] : i.width, bottom = w[4] ? w[4] : i.height;
            std::vector<uint8_t> all(size_t(i.width) * i.height * 4), out;
            glGetTextureImage(i.texture, 0, GL_RGBA, GL_UNSIGNED_BYTE, int(all.size()), all.data());
            for (uint32_t y = w[2]; y < bottom; ++y)
                for (uint32_t x = w[1]; x < right; ++x) out.insert(out.end(), &all[(size_t(y) * i.width + x) * 4], &all[(size_t(y) * i.width + x) * 4 + 3]);
            if (FILE* p = fopen(argv[2], "wb")) {
                fprintf(p, "P6 %u %u 255\n", right - w[1], bottom - w[2]);
                fwrite(out.data(), 1, out.size(), p);
                fclose(p);
            }
            break;
        }
        }
        while (const GLenum e = glGetError()) {
            char text[60];
            snprintf(text, sizeof text, "GL error 0x%x at record %u", e, head[0]);
            Complain(text);
        }
    }
    if (const char* folder = getenv("REPLAY_IMAGES")) {  // every picture that was uploaded, as FOLDER/<n>.pam
        for (auto& [id, i] : g_images) {
            if (IsDepth(i)) continue;
            std::vector<uint8_t> all(size_t(i.width) * i.height * 4);
            glGetTextureImage(i.texture, 0, GL_RGBA, GL_UNSIGNED_BYTE, int(all.size()), all.data());
            if (FILE* p = fopen((std::string(folder) + "/" + std::to_string(id) + ".pam").c_str(), "wb")) {
                fprintf(p, "P7\nWIDTH %u\nHEIGHT %u\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", i.width, i.height);
                fwrite(all.data(), 1, all.size(), p);
                fclose(p);
            }
        }
    }
    for (auto& [what, times] : g_complaints) printf("%dx %s\n", times, what.c_str());
    printf("%u frames, %u draws, %u triangles, %zu images, %zu programs\n", frames, draws, triangles, g_images.size(), g_programs.size());
    return frames == 0;
}
