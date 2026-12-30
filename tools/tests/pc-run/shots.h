// Pictures of the game on the PC (PCRUN_SHOTS=1): the deko3d functions the
// renderer records with are taken over here, and what a frame draws - images,
// the shaders' GLSL, uniforms, vertices, state - goes into one file (`shot
// FILE`). replay.cpp draws that file with OpenGL (Mesa's software renderer).
//
// The shaders are not compiled by UAM in this mode: the "binary" given back is
// the GLSL itself, so a run's cache/shaders.pack is of no use outside it. The
// checks of the real command lists (GpuBad) see nothing here either: test
// crashes and memory without PCRUN_SHOTS.
//
// File: "SCHSHOT1", then records: u32 kind, u32 bytes, the bytes.
#pragma once

#include <deko3d.h>
#include <unordered_map>

namespace shots {

enum Kind : uint32_t {
    kImage = 1, kUpload, kShader, kTargets, kViewport, kScissor, kClearColor, kClearDepth, kTexture, kUniform,
    kAttribs, kVertices, kIndices, kDraw, kRaster, kColor, kColorWrite, kBlend, kDepth, kCopy, kBlit, kPresent,
    kPointSize, kLineWidth,
};

struct View {
    uint32_t image;  // 0: none
    uint32_t type, format, swizzle[4], depthSource, layer, layers, mip, mips;
};
struct Upload {
    uint32_t mip, layer, x, y, width, height, rowBytes, rows;
    std::vector<char> bytes;
};
struct Picture {
    uint32_t id;
    DkImageLayoutMaker maker;
    DkMemBlock block;
    uint32_t offset;
    std::vector<Upload> uploads;
    bool written = false;
};
struct Command {
    std::vector<char> data;
    Kind kind;
    int what = 0;  // what Run() does before it is written: see there
};
using List = std::vector<Command>;

static std::unordered_map<std::string, uint32_t> g_imageOf;  // a DkImage's bytes -> its number
static std::unordered_map<uint32_t, Picture> g_images;
static std::unordered_map<const void*, DkImageLayoutMaker> g_layouts;
static std::unordered_map<uint64_t, View> g_views;           // by the descriptor's address
static std::unordered_map<uint64_t, DkSampler> g_samplers;
static std::unordered_map<DkCmdBuf, List> g_recording;
static std::unordered_map<uint64_t, List> g_lists;           // finished, not submitted
static std::unordered_map<const void*, List> g_captured;     // (dkCmdBufEndCaptureCmds)
static std::unordered_map<DkCmdBuf, const void*> g_capturing;
static std::vector<std::pair<uint32_t, std::string>> g_shaders{{0, ""}};
static std::vector<uint8_t> g_shaderWritten;
static uint64_t g_imageSet, g_samplerSet, g_listNumber;
static uint32_t g_imageNumber;
static std::vector<uint32_t> g_screens;
static int g_crop[4];
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
struct Lock {
    Lock() { pthread_mutex_lock(&g_lock); }
    ~Lock() { pthread_mutex_unlock(&g_lock); }
};

// ---------- the file

static FILE* g_out;
static std::string g_outPath;
static int g_framesLeft;
static std::atomic<const char*> g_asked{};

static void Write(Kind kind, const void* a, size_t an, const void* b = nullptr, size_t bn = 0) {
    const uint32_t head[2] = {kind, uint32_t(an + bn)};
    fwrite(head, 1, 8, g_out);
    fwrite(a, 1, an, g_out);
    if (bn) fwrite(b, 1, bn, g_out);
}
static void WriteUpload(uint32_t image, const Upload& u) {
    const uint32_t head[9] = {image, u.mip, u.layer, u.x, u.y, u.width, u.height, u.rowBytes, u.rows};
    Write(kUpload, head, sizeof head, u.bytes.data(), u.bytes.size());
}
static void NeedImage(uint32_t id) {
    auto it = g_images.find(id);
    if (g_out == nullptr || it == g_images.end() || it->second.written) return;
    Picture& p = it->second;
    p.written = true;
    const uint32_t head[7] = {id, uint32_t(p.maker.type), uint32_t(p.maker.format), p.maker.dimensions[0], p.maker.dimensions[1],
                              p.maker.dimensions[2], p.maker.mipLevels};
    Write(kImage, head, sizeof head);
    for (const Upload& u : p.uploads) WriteUpload(id, u);
}
static void NeedShader(uint32_t id) {
    if (g_shaderWritten.size() < g_shaders.size()) g_shaderWritten.resize(g_shaders.size());
    if (id == 0 || id >= g_shaders.size() || g_shaderWritten[id]) return;
    g_shaderWritten[id] = 1;
    const uint32_t head[2] = {id, g_shaders[id].first};
    Write(kShader, head, sizeof head, g_shaders[id].second.data(), g_shaders[id].second.size());
}

// ---------- recording

template <typename T>
static void Put(std::vector<char>& to, const T& value) {
    const char* p = reinterpret_cast<const char*>(&value);
    to.insert(to.end(), p, p + sizeof value);
}
enum { kPlain, kPush, kCopyBuffer, kToImage, kBindUniform, kBindVertices, kBindIndices, kDrawing, kBindShaders, kBindTexture,
       kBindTargets, kImages };
static Command& Record(DkCmdBuf cmd, Kind kind, int what = kPlain) {
    List& list = g_recording[cmd];
    list.push_back({});
    list.back().kind = kind;
    list.back().what = what;
    return list.back();
}
static uint32_t ImageOf(const DkImage* image) {
    if (image == nullptr) return 0;
    auto it = g_imageOf.find(std::string(reinterpret_cast<const char*>(image), sizeof *image));
    return it == g_imageOf.end() ? 0 : it->second;
}
static View ViewOf(const DkImageView* v) {
    if (v == nullptr) return {};
    View out{ImageOf(v->pImage), uint32_t(v->type), uint32_t(v->format), {}, uint32_t(v->dsSource), v->layerOffset, v->layerCount,
             v->mipLevelOffset, v->mipLevelCount};
    for (int i = 0; i < 4; ++i) out.swizzle[i] = v->swizzle[i];
    if (out.type == 0) out.type = g_images.count(out.image) ? uint32_t(g_images[out.image].maker.type) : 2;
    if (out.format == 0 && g_images.count(out.image)) out.format = uint32_t(g_images[out.image].maker.format);
    return out;
}

// the bindings a draw reads its memory through, as the lists run
struct {
    DkBufExtents uniform[5][8], vertices;
    DkGpuAddr indices;
    DkIdxFormat indexFormat;
    uint32_t stride;
    std::vector<char> written[5][8];
} g_bound;

static const char* Bytes(uint64_t at, uint64_t size) {
    pthread_mutex_lock(&g_gpuLock);
    const char* p = GpuAt(at, size);
    pthread_mutex_unlock(&g_gpuLock);
    return p;
}

// a finished list, in the order the GPU would have run it
static void Run(const List& list) {
    for (const Command& c : list) {
        const char* d = c.data.data();
        switch (c.what) {
        case kPush: {  // address, bytes
            uint64_t at;
            memcpy(&at, d, 8);
            if (const char* to = Bytes(at, c.data.size() - 8)) memcpy(const_cast<char*>(to), d + 8, c.data.size() - 8);
            continue;
        }
        case kCopyBuffer: {
            uint64_t a[3];
            memcpy(a, d, sizeof a);
            const char *from = Bytes(a[0], a[2]), *to = Bytes(a[1], a[2]);
            if (from && to) memmove(const_cast<char*>(to), from, a[2]);
            continue;
        }
        case kToImage: {
            uint64_t at;
            uint32_t h[9];
            memcpy(&at, d, 8);
            memcpy(h, d + 8, sizeof h);
            auto it = g_images.find(h[0]);
            const uint64_t size = uint64_t(h[7]) * h[8];
            const char* from = Bytes(at, size);
            if (it == g_images.end() || from == nullptr) continue;
            Upload u{h[1], h[2], h[3], h[4], h[5], h[6], h[7], h[8], std::vector<char>(from, from + size)};
            auto& all = it->second.uploads;
            std::erase_if(all, [&](const Upload& o) {
                return o.mip == u.mip && o.layer == u.layer && o.x >= u.x && o.y >= u.y && o.x + o.width <= u.x + u.width &&
                       o.y + o.height <= u.y + u.height;
            });
            if (g_out && it->second.written) WriteUpload(h[0], u);
            all.push_back(std::move(u));
            continue;
        }
        case kBindUniform: {
            uint32_t at[2];
            memcpy(at, d, 8);
            memcpy(&g_bound.uniform[at[0]][at[1]], d + 8, sizeof(DkBufExtents));
            continue;
        }
        case kBindVertices: memcpy(&g_bound.vertices, d, sizeof(DkBufExtents)); continue;
        case kBindIndices:
            memcpy(&g_bound.indices, d, 8);
            memcpy(&g_bound.indexFormat, d + 8, 4);
            continue;
        default: break;
        }
        if (c.kind == kAttribs) memcpy(&g_bound.stride, d, 4);
        if (g_out == nullptr) continue;
        uint32_t w[16] = {};
        memcpy(w, d, std::min(c.data.size(), sizeof w));
        if (c.what == kBindShaders) {
            NeedShader(w[0]);
            NeedShader(w[1]);
        } else if (c.what == kBindTexture) {
            NeedImage(w[1]);
        } else if (c.what == kBindTargets) {
            NeedImage(w[0]);
            NeedImage(w[sizeof(View) / 4]);
        } else if (c.what == kImages) {
            View a, b;
            memcpy(&a, d, sizeof a);
            memcpy(&b, d + sizeof a, sizeof b);
            NeedImage(a.image);
            NeedImage(b.image);
        } else if (c.what == kDrawing) {
            for (uint32_t s = 0; s < 5; ++s)
                for (uint32_t n = 0; n < 8; ++n) {
                    const DkBufExtents& u = g_bound.uniform[s][n];
                    const char* from = u.size ? Bytes(u.addr, u.size) : nullptr;
                    auto& had = g_bound.written[s][n];
                    if (from == nullptr || (had.size() == u.size && memcmp(had.data(), from, u.size) == 0)) continue;
                    had.assign(from, from + u.size);
                    const uint32_t head[2] = {s, n};
                    Write(kUniform, head, sizeof head, from, u.size);
                }
            if (w[1] && g_bound.stride) {  // (indexed: the whole buffer; else as many as it draws)
                const uint64_t size = w[4] ? g_bound.vertices.size : uint64_t(w[1] + w[2]) * g_bound.stride;
                if (const char* from = Bytes(g_bound.vertices.addr, size)) Write(kVertices, from, size);
            }
            if (w[4]) {
                const uint32_t wide = 1u << g_bound.indexFormat;
                if (const char* from = Bytes(g_bound.indices, uint64_t(w[1] + w[2]) * wide))
                    Write(kIndices, &g_bound.indexFormat, 4, from, uint64_t(w[1] + w[2]) * wide);
            }
        }
        Write(c.kind, d, c.data.size());
    }
}

// ---------- the functions taken over

static void H_Shader(DkShader* obj, const DkShaderMaker* maker) {
    const auto cpu = reinterpret_cast<void* (*)(DkMemBlock)>(g_byName.at("dkMemBlockGetCpuAddr"));
    const char* code = static_cast<const char*>(cpu(maker->codeMem)) + maker->codeOffset;
    Lock lock;
    uint32_t stage;
    memcpy(&stage, code + 4, 4);
    const bool ours = memcmp(code, "GLSL", 4) == 0;
    if (ours) g_shaders.emplace_back(stage, code + 8);
    const uint32_t words[2] = {0x51534853u, ours ? uint32_t(g_shaders.size() - 1) : 0};
    memcpy(obj, words, sizeof words);
}
static bool H_ShaderValid(const DkShader*) { return true; }
static int H_Compile(int fragment, const char* glsl, char** dksh, size_t* size) {
    const auto alloc = reinterpret_cast<void* (*)(size_t)>(g_byName.at("malloc"));  // (the program frees it)
    const uint32_t length = uint32_t(strlen(glsl)) + 1, code = (length + 8 + 255) & ~255u;
    char* out = static_cast<char*>(alloc(256 + code));
    memset(out, 0, 256 + code);
    const uint32_t head[6] = {0x48534b44u, 24, 256, code, 64, 1};
    memcpy(out, head, sizeof head);
    memcpy(out + 256, "GLSL", 4);
    memcpy(out + 260, &fragment, 4);
    memcpy(out + 264, glsl, length);
    *dksh = out;
    *size = 256 + code;
    return 1;
}
static const unsigned char* H_NoSeed(size_t* size) { return *size = 0, nullptr; }

static void (*g_layoutInit)(DkImageLayout*, const DkImageLayoutMaker*);
static void H_LayoutInit(DkImageLayout* obj, const DkImageLayoutMaker* maker) {
    g_layoutInit(obj, maker);
    Lock lock;
    g_layouts[obj] = *maker;
}
static void (*g_imageInit)(DkImage*, const DkImageLayout*, DkMemBlock, uint32_t);
static void H_ImageInit(DkImage* obj, const DkImageLayout* layout, DkMemBlock block, uint32_t offset) {
    g_imageInit(obj, layout, block, offset);
    Lock lock;
    uint32_t& id = g_imageOf[std::string(reinterpret_cast<const char*>(obj), sizeof *obj)];
    // (an image whose memory went to this one is gone)
    std::erase_if(g_images, [&](const auto& p) { return p.second.block == block && p.second.offset == offset; });
    id = ++g_imageNumber;
    Picture& p = g_images[id];
    p.id = id;
    p.maker = g_layouts[layout];
    p.block = block;
    p.offset = offset;
}
static void H_ImageDescriptor(DkImageDescriptor* obj, const DkImageView* view, bool, bool) {
    Lock lock;
    g_views[uint64_t(obj)] = ViewOf(view);
}
static void H_SamplerDescriptor(DkSamplerDescriptor* obj, const DkSampler* sampler) {
    Lock lock;
    g_samplers[uint64_t(obj)] = *sampler;
}
static DkSwapchain (*g_swapchainCreate)(const DkSwapchainMaker*);
static DkSwapchain H_SwapchainCreate(const DkSwapchainMaker* maker) {
    {
        Lock lock;
        g_screens.clear();
        for (uint32_t i = 0; i < maker->numImages; ++i) g_screens.push_back(ImageOf(maker->pImages[i]));
    }
    return g_swapchainCreate(maker);
}
static void H_SetCrop(DkSwapchain, int32_t l, int32_t t, int32_t r, int32_t b) {
    g_crop[0] = l, g_crop[1] = t, g_crop[2] = r, g_crop[3] = b;
}
static void (*g_presentImage)(DkQueue, DkSwapchain, int);
static void H_PresentImage(DkQueue queue, DkSwapchain swapchain, int slot) {
    {
        Lock lock;
        if (g_out) {
            const uint32_t w[5] = {slot >= 0 && size_t(slot) < g_screens.size() ? g_screens[size_t(slot)] : 0, uint32_t(g_crop[0]),
                                   uint32_t(g_crop[1]), uint32_t(g_crop[2]), uint32_t(g_crop[3])};
            Write(kPresent, w, sizeof w);
            if (--g_framesLeft == 0) {
                fclose(g_out);
                g_out = nullptr;
                Say("frame -> %s", g_outPath.c_str());
            }
        } else if (const char* path = g_asked.exchange(nullptr)) {
            g_outPath = path;
            g_out = fopen(path, "wb");
            if (g_out == nullptr) {
                Say("shot GAGAL: %s", path);
            } else {
                fwrite("SCHSHOT1", 1, 8, g_out);
                g_framesLeft = 3;  // (what one frame copies, a later one may show)
                for (auto& [id, p] : g_images) p.written = false;
                g_shaderWritten.clear();
                for (auto& stage : g_bound.written)
                    for (auto& w : stage) w.clear();
            }
        }
    }
    g_presentImage(queue, swapchain, slot);
}

static DkCmdList H_Finish(DkCmdBuf cmd) {
    Lock lock;
    g_lists[++g_listNumber] = std::move(g_recording[cmd]);
    g_recording[cmd].clear();
    return DkCmdList(g_listNumber);
}
static void H_Submit(DkQueue, DkCmdList list) {
    Lock lock;
    auto it = g_lists.find(uint64_t(list));
    if (it == g_lists.end()) return;
    Run(it->second);
    g_lists.erase(it);
}
static void H_BeginCapture(DkCmdBuf cmd, uint32_t* words, uint32_t) {
    Lock lock;
    g_recording[cmd].clear();
    g_capturing[cmd] = words;
}
static uint32_t H_EndCapture(DkCmdBuf cmd) {
    Lock lock;
    g_captured[g_capturing[cmd]] = std::move(g_recording[cmd]);
    g_recording[cmd].clear();
    return 1;
}
static void H_Replay(DkCmdBuf cmd, const uint32_t* words, uint32_t) {
    Lock lock;
    List& to = g_recording[cmd];
    const List& from = g_captured[words];
    to.insert(to.end(), from.begin(), from.end());
}

static void H_Shaders(DkCmdBuf cmd, uint32_t, DkShader const* const shaders[], uint32_t n) {
    Lock lock;
    uint32_t ids[2] = {};
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t w[2];
        memcpy(w, shaders[i], sizeof w);
        ids[g_shaders[w[1]].first ? 1 : 0] = w[1];
    }
    Put(Record(cmd, kShader, kBindShaders).data, ids);  // (kShader with 8 bytes: bound; more: its source)
}
static void H_Uniforms(DkCmdBuf cmd, DkStage stage, uint32_t first, DkBufExtents const buffers[], uint32_t n) {
    Lock lock;
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t at[2] = {uint32_t(stage), first + i};
        auto& d = Record(cmd, kUniform, kBindUniform).data;
        Put(d, at);
        Put(d, buffers[i]);
    }
}
static void H_Textures(DkCmdBuf cmd, DkStage, uint32_t first, DkResHandle const handles[], uint32_t n) {
    Lock lock;
    for (uint32_t i = 0; i < n; ++i) {
        const uint64_t image = g_imageSet + (handles[i] & 0xFFFFF) * 32, sampler = g_samplerSet + (handles[i] >> 20) * 32;
        auto& d = Record(cmd, kTexture, kBindTexture).data;
        Put(d, first + i);
        Put(d, g_views[image]);
        Put(d, g_samplers[sampler]);
    }
}
static uint64_t HostOf(uint64_t gpu) { return uint64_t(Bytes(gpu, 32)); }
static void H_ImageSet(DkCmdBuf, DkGpuAddr at, uint32_t) { g_imageSet = HostOf(at); }
static void H_SamplerSet(DkCmdBuf, DkGpuAddr at, uint32_t) { g_samplerSet = HostOf(at); }
static void H_Targets(DkCmdBuf cmd, DkImageView const* const colors[], uint32_t n, DkImageView const* depth) {
    Lock lock;
    auto& d = Record(cmd, kTargets, kBindTargets).data;
    Put(d, ViewOf(n ? colors[0] : nullptr));
    Put(d, ViewOf(depth));
}
#define STATE(name, kind, type)                                       \
    static void H_##name(DkCmdBuf cmd, type const* state) {           \
        Lock lock;                                                    \
        Put(Record(cmd, kind).data, *state);                          \
    }
STATE(Raster, kRaster, DkRasterizerState)
STATE(Color, kColor, DkColorState)
STATE(ColorWrite, kColorWrite, DkColorWriteState)
STATE(DepthStencil, kDepth, DkDepthStencilState)
#undef STATE
static void H_Blends(DkCmdBuf cmd, uint32_t first, DkBlendState const states[], uint32_t n) {
    Lock lock;
    if (first == 0 && n) Put(Record(cmd, kBlend).data, states[0]);
}
static uint32_t g_stride;
static std::vector<DkVtxAttribState> g_attribs;
static void PutAttribs(DkCmdBuf cmd) {
    auto& d = Record(cmd, kAttribs).data;
    Put(d, g_stride);
    for (const auto& a : g_attribs) {
        Put(d, uint32_t(a.offset));
        Put(d, uint32_t(a.size));
        Put(d, uint32_t(a.type));
    }
}
static void H_Attribs(DkCmdBuf cmd, DkVtxAttribState const attribs[], uint32_t n) {
    Lock lock;
    g_attribs.assign(attribs, attribs + n);
    PutAttribs(cmd);
}
static void H_VertexState(DkCmdBuf cmd, DkVtxBufferState const buffers[], uint32_t n) {
    Lock lock;
    g_stride = n ? buffers[0].stride : 0;
    PutAttribs(cmd);
}
static void H_Vertices(DkCmdBuf cmd, uint32_t, DkBufExtents const buffers[], uint32_t n) {
    Lock lock;
    if (n) Put(Record(cmd, kVertices, kBindVertices).data, buffers[0]);
}
static void H_Indices(DkCmdBuf cmd, DkIdxFormat format, DkGpuAddr at) {
    Lock lock;
    auto& d = Record(cmd, kIndices, kBindIndices).data;
    Put(d, uint64_t(at));
    Put(d, uint32_t(format));
}
static void H_Viewports(DkCmdBuf cmd, uint32_t, DkViewport const v[], uint32_t n) {
    Lock lock;
    if (n) Put(Record(cmd, kViewport).data, v[0]);
}
static void H_Scissors(DkCmdBuf cmd, uint32_t, DkScissor const v[], uint32_t n) {
    Lock lock;
    if (n) Put(Record(cmd, kScissor).data, v[0]);
}
static void H_PointSize(DkCmdBuf cmd, float size) { Lock lock; Put(Record(cmd, kPointSize).data, size); }
static void H_LineWidth(DkCmdBuf cmd, float size) { Lock lock; Put(Record(cmd, kLineWidth).data, size); }
static void H_ClearColor(DkCmdBuf cmd, uint32_t target, uint32_t mask, const void* data) {
    Lock lock;
    if (target) return;
    auto& d = Record(cmd, kClearColor).data;
    Put(d, mask);
    float c[4];
    memcpy(c, data, sizeof c);
    Put(d, c);
}
static void H_ClearDepth(DkCmdBuf cmd, bool depth, float value, uint8_t, uint8_t) {
    Lock lock;
    if (depth) Put(Record(cmd, kClearDepth).data, value);
}
static void PutDraw(DkCmdBuf cmd, uint32_t primitive, uint32_t count, uint32_t first, uint32_t indexed) {
    Lock lock;
    const uint32_t w[5] = {primitive, count, first, 0, indexed};
    Put(Record(cmd, kDraw, kDrawing).data, w);
    if (indexed) g_indexed.fetch_add(1), g_indices.fetch_add(count);
    else g_draws.fetch_add(1);
}
static void H_Draw(DkCmdBuf cmd, DkPrimitive p, uint32_t count, uint32_t, uint32_t first, uint32_t) { PutDraw(cmd, p, count, first, 0); }
static void H_DrawIndexed(DkCmdBuf cmd, DkPrimitive p, uint32_t count, uint32_t, uint32_t first, int32_t, uint32_t) {
    PutDraw(cmd, p, count, first, 1);
}
static void H_Push(DkCmdBuf cmd, DkGpuAddr at, uint32_t, uint32_t offset, uint32_t size, const void* data) {
    Lock lock;
    auto& d = Record(cmd, kUniform, kPush).data;
    Put(d, uint64_t(at) + offset);
    d.insert(d.end(), static_cast<const char*>(data), static_cast<const char*>(data) + size);
}
static void H_CopyBuffer(DkCmdBuf cmd, DkGpuAddr from, DkGpuAddr to, uint32_t size) {
    Lock lock;
    const uint64_t a[3] = {from, to, size};
    Put(Record(cmd, kUniform, kCopyBuffer).data, a);
}
static void H_ToImage(DkCmdBuf cmd, DkCopyBuf const* from, DkImageView const* view, DkImageRect const* r, uint32_t) {
    Lock lock;
    const uint32_t h[9] = {ImageOf(view->pImage), view->mipLevelOffset, r->z + view->layerOffset, r->x, r->y, r->width, r->height,
                           from->rowLength, from->imageHeight};
    auto& d = Record(cmd, kUpload, kToImage).data;
    Put(d, uint64_t(from->addr));
    Put(d, h);
}
static void PutCopy(DkCmdBuf cmd, Kind kind, DkImageView const* a, DkImageRect const* ar, DkImageView const* b, DkImageRect const* br,
                    uint32_t flags) {
    Lock lock;
    auto& d = Record(cmd, kind, kImages).data;
    Put(d, ViewOf(a));
    Put(d, ViewOf(b));
    Put(d, *ar);
    Put(d, *br);
    Put(d, flags);
}
static void H_CopyImage(DkCmdBuf cmd, DkImageView const* a, DkImageRect const* ar, DkImageView const* b, DkImageRect const* br, uint32_t flags) {
    PutCopy(cmd, kCopy, a, ar, b, br, flags);
}
static void H_Blit(DkCmdBuf cmd, DkImageView const* a, DkImageRect const* ar, DkImageView const* b, DkImageRect const* br, uint32_t flags, uint32_t) {
    PutCopy(cmd, kBlit, a, ar, b, br, flags);
}

struct Take {
    const char* name;
    void* to;
    void* original;  // where the way to the original goes (null: not needed)
};
#define KEEP(f) reinterpret_cast<void*>(&f)
static const Take kTakes[] = {
    {"dkShaderInitialize", (void*)H_Shader, nullptr}, {"dkShaderIsValid", (void*)H_ShaderValid, nullptr},
    {"dol_dk_compile_glsl", (void*)H_Compile, nullptr}, {"WiinxSeedShaderPack", (void*)H_NoSeed, nullptr},
    {"dkImageLayoutInitialize", (void*)H_LayoutInit, KEEP(g_layoutInit)}, {"dkImageInitialize", (void*)H_ImageInit, KEEP(g_imageInit)},
    {"dkImageDescriptorInitialize", (void*)H_ImageDescriptor, nullptr}, {"dkSamplerDescriptorInitialize", (void*)H_SamplerDescriptor, nullptr},
    {"dkSwapchainCreate", (void*)H_SwapchainCreate, KEEP(g_swapchainCreate)}, {"dkSwapchainSetCrop", (void*)H_SetCrop, nullptr},
    {"dkQueuePresentImage", (void*)H_PresentImage, KEEP(g_presentImage)},
    {"dkCmdBufFinishList", (void*)H_Finish, nullptr}, {"dkQueueSubmitCommands", (void*)H_Submit, nullptr},
    {"dkCmdBufBeginCaptureCmds", (void*)H_BeginCapture, nullptr}, {"dkCmdBufEndCaptureCmds", (void*)H_EndCapture, nullptr},
    {"dkCmdBufReplayCmds", (void*)H_Replay, nullptr}, {"dkCmdBufBarrier", (void*)H_Ok, nullptr},
    {"dkCmdBufReportCounter", (void*)H_Ok, nullptr}, {"dkCmdBufCopyImageToBuffer", (void*)H_Ok, nullptr},
    {"dkCmdBufBindShaders", (void*)H_Shaders, nullptr}, {"dkCmdBufBindUniformBuffers", (void*)H_Uniforms, nullptr},
    {"dkCmdBufBindTextures", (void*)H_Textures, nullptr}, {"dkCmdBufBindImageDescriptorSet", (void*)H_ImageSet, nullptr},
    {"dkCmdBufBindSamplerDescriptorSet", (void*)H_SamplerSet, nullptr}, {"dkCmdBufBindRenderTargets", (void*)H_Targets, nullptr},
    {"dkCmdBufBindRasterizerState", (void*)H_Raster, nullptr}, {"dkCmdBufBindColorState", (void*)H_Color, nullptr},
    {"dkCmdBufBindColorWriteState", (void*)H_ColorWrite, nullptr}, {"dkCmdBufBindBlendStates", (void*)H_Blends, nullptr},
    {"dkCmdBufBindDepthStencilState", (void*)H_DepthStencil, nullptr}, {"dkCmdBufBindVtxAttribState", (void*)H_Attribs, nullptr},
    {"dkCmdBufBindVtxBufferState", (void*)H_VertexState, nullptr}, {"dkCmdBufBindVtxBuffers", (void*)H_Vertices, nullptr},
    {"dkCmdBufBindIdxBuffer", (void*)H_Indices, nullptr}, {"dkCmdBufSetViewports", (void*)H_Viewports, nullptr},
    {"dkCmdBufSetScissors", (void*)H_Scissors, nullptr}, {"dkCmdBufSetPointSize", (void*)H_PointSize, nullptr},
    {"dkCmdBufSetLineWidth", (void*)H_LineWidth, nullptr}, {"dkCmdBufClearColor", (void*)H_ClearColor, nullptr},
    {"dkCmdBufClearDepthStencil", (void*)H_ClearDepth, nullptr}, {"dkCmdBufDraw", (void*)H_Draw, nullptr},
    {"dkCmdBufDrawIndexed", (void*)H_DrawIndexed, nullptr}, {"dkCmdBufPushConstants", (void*)H_Push, nullptr},
    {"dkCmdBufCopyBuffer", (void*)H_CopyBuffer, nullptr}, {"dkCmdBufCopyBufferToImage", (void*)H_ToImage, nullptr},
    {"dkCmdBufCopyImage", (void*)H_CopyImage, nullptr}, {"dkCmdBufBlitImage", (void*)H_Blit, nullptr},
};
#undef KEEP

static bool Enabled() {
    static const bool on = getenv("PCRUN_SHOTS") && atoi(getenv("PCRUN_SHOTS")) != 0;
    return on;
}
static void Ask(const char* path) {
    if (!Enabled()) return Say("shot perlu PCRUN_SHOTS=1");
    static std::deque<std::string> kept;
    kept.push_back(path);
    g_asked = kept.back().c_str();
}

}  // namespace shots
