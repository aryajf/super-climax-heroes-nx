// Paket tekstur Dolphin (PNG) -> textures.pak (BC7 + mipmap) untuk Switch.
//
//   hdpack FOLDER_PNG KELUARAN.pak [thread]
//   hdpack --replace FOLDER_PNG BERKAS.pak     timpa gambar bernama sama, ukuran sama
//
// Dibaca oleh libdol-nx/src/platform/gpu/custom_textures_switch.cpp (patch 0023).
// Little-endian:
//   header  "SCHTEX01", u32 gambar, u32 nama, u64 ukuran berkas
//   gambar  {u64 offset; u32 ukuran; u16 lebar, tinggi; u16 level, 0; u32 0}
//   nama    {char nama[76]; u32 gambar}, urut; nama Dolphin huruf kecil tanpa .png
//   data    BC7 level 0, 1, ...; tiap gambar mulai di kelipatan 4096
// Tingkat mip dibuat sendiri, jadi berkas _mipN dilewati. Sisi terpanjang
// dibatasi 2048: layar 1080p tidak memerlukan lebih.
#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <string>
#include <thread>
#include <vector>
extern "C" {
#include "bc7enc.h"
}
namespace fs = std::filesystem;

constexpr int kLongest = 2048;

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> p;  // RGBA8
};
struct Header {
    char magic[8];
    uint32_t images, names;
    uint64_t size;
};
struct Entry {
    uint64_t offset;
    uint32_t size;
    uint16_t width, height, levels, zero;
    uint32_t reserved;
};
struct Name {
    char text[76];
    uint32_t image;
};
static_assert(sizeof(Header) == 24 && sizeof(Entry) == 24 && sizeof(Name) == 80);

static uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

// PNG tanpa interlace, semua kedalaman bit
static bool Decode(const std::vector<uint8_t>& f, Image& out) {
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    if (f.size() < 45 || memcmp(f.data(), sig, 8)) return false;
    uint32_t w = 0, h = 0;
    int depth = 0, type = 0, lace = 0;
    std::vector<uint8_t> packed, pal, trns;
    for (size_t at = 8; at + 12 <= f.size();) {
        const uint32_t n = Be32(&f[at]);
        if (n > f.size() - at - 12) return false;
        const uint8_t* b = &f[at + 8];
        if (!memcmp(&f[at + 4], "IHDR", 4) && n >= 13) {
            w = Be32(b), h = Be32(b + 4), depth = b[8], type = b[9], lace = b[12];
        } else if (!memcmp(&f[at + 4], "PLTE", 4)) {
            pal.assign(b, b + n);
        } else if (!memcmp(&f[at + 4], "tRNS", 4)) {
            trns.assign(b, b + n);
        } else if (!memcmp(&f[at + 4], "IDAT", 4)) {
            packed.insert(packed.end(), b, b + n);
        } else if (!memcmp(&f[at + 4], "IEND", 4)) {
            break;
        }
        at += 12 + n;
    }
    const int ch = type == 0 || type == 3 ? 1 : type == 2 ? 3 : type == 4 ? 2 : type == 6 ? 4 : 0;
    if (!w || !h || w > 16384 || h > 16384 || lace || !ch || packed.empty()) return false;
    const size_t bpp = std::max(1, ch * depth / 8), stride = (size_t(w) * ch * depth + 7) / 8;
    std::vector<uint8_t> raw((stride + 1) * h);
    uLongf size = raw.size();
    if (uncompress(raw.data(), &size, packed.data(), packed.size()) != Z_OK || size != raw.size()) return false;
    for (uint32_t y = 0; y < h; ++y) {
        uint8_t* row = &raw[y * (stride + 1) + 1];
        const uint8_t* up = y ? row - (stride + 1) : nullptr;
        for (size_t x = 0; x < stride; ++x) {
            const int a = x >= bpp ? row[x - bpp] : 0, b = up ? up[x] : 0, c = up && x >= bpp ? up[x - bpp] : 0;
            int add = 0;
            switch (row[-1]) {
            case 0: break;
            case 1: add = a; break;
            case 2: add = b; break;
            case 3: add = (a + b) / 2; break;
            case 4: {
                const int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
                add = pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
                break;
            }
            default: return false;
            }
            row[x] = uint8_t(row[x] + add);
        }
    }
    out.w = int(w), out.h = int(h);
    out.p.resize(size_t(w) * h * 4);
    for (uint32_t y = 0; y < h; ++y) {
        const uint8_t* row = &raw[y * (stride + 1) + 1];
        uint8_t* to = &out.p[size_t(y) * w * 4];
        // satu sampel: nilai mentah (indeks atau kunci tRNS), dan 8 bitnya
        const auto rawAt = [&](size_t i) -> int {
            if (depth == 16) return row[i * 2] << 8 | row[i * 2 + 1];
            if (depth == 8) return row[i];
            return row[i * depth / 8] >> (8 - depth - i * depth % 8) & ((1 << depth) - 1);
        };
        const auto to8 = [&](int v) { return uint8_t(depth == 16 ? v >> 8 : depth == 8 ? v : v * 255 / ((1 << depth) - 1)); };
        for (uint32_t x = 0; x < w; ++x, to += 4) {
            if (type == 3) {
                const size_t i = size_t(rawAt(x));
                for (int c = 0; c < 3; ++c) to[c] = i * 3 + 2 < pal.size() ? pal[i * 3 + c] : 0;
                to[3] = i < trns.size() ? trns[i] : 255;
                continue;
            }
            int v[4] = {};
            for (int c = 0; c < ch; ++c) v[c] = rawAt(size_t(x) * ch + c);
            const bool grey = ch < 3;
            for (int c = 0; c < 3; ++c) to[c] = to8(grey ? v[0] : v[c]);
            to[3] = ch == 2 ? to8(v[1]) : ch == 4 ? to8(v[3]) : 255;
            // (tRNS: satu warna yang tembus pandang)
            if (type == 0 && trns.size() >= 2 && v[0] == (trns[0] << 8 | trns[1])) to[3] = 0;
            if (type == 2 && trns.size() >= 6 && v[0] == (trns[0] << 8 | trns[1]) && v[1] == (trns[2] << 8 | trns[3]) &&
                v[2] == (trns[4] << 8 | trns[5]))
                to[3] = 0;
        }
    }
    return true;
}

// Rata-rata luas; warna ditimbang menurut alfa (sedikit untuk alfa 0, karena
// game Wii juga menyimpan masker di alfa), supaya tepi transparan tidak gelap.
static Image Resize(const Image& a, int w, int h) {
    Image o;
    o.w = w, o.h = h;
    o.p.resize(size_t(w) * h * 4);
    for (int y = 0; y < h; ++y) {
        const double y0 = double(y) * a.h / h, y1 = double(y + 1) * a.h / h;
        for (int x = 0; x < w; ++x) {
            const double x0 = double(x) * a.w / w, x1 = double(x + 1) * a.w / w;
            double sum[3] = {}, weight = 0, alpha = 0, area = 0;
            for (int sy = int(y0); sy < std::min(a.h, int(y1) + 1); ++sy) {
                const double hy = std::min(y1, sy + 1.0) - std::max(y0, double(sy));
                if (hy <= 1e-9) continue;
                for (int sx = int(x0); sx < std::min(a.w, int(x1) + 1); ++sx) {
                    const double k = hy * (std::min(x1, sx + 1.0) - std::max(x0, double(sx)));
                    if (k <= 1e-9) continue;
                    const uint8_t* q = &a.p[(size_t(sy) * a.w + sx) * 4];
                    const double t = k * (q[3] + 8.0);
                    for (int c = 0; c < 3; ++c) sum[c] += t * q[c];
                    weight += t, alpha += k * q[3], area += k;
                }
            }
            uint8_t* d = &o.p[(size_t(y) * w + x) * 4];
            for (int c = 0; c < 3; ++c) d[c] = uint8_t(std::clamp(sum[c] / weight + 0.5, 0.0, 255.0));
            d[3] = uint8_t(std::clamp(alpha / area + 0.5, 0.0, 255.0));
        }
    }
    return o;
}

static void Encode(const Image& im, const bc7enc_compress_block_params& par, std::vector<uint8_t>& out) {
    const int bw = (im.w + 3) / 4, bh = (im.h + 3) / 4;
    size_t at = out.size();
    out.resize(at + size_t(bw) * bh * 16);
    uint8_t px[64];
    for (int by = 0; by < bh; ++by)
        for (int bx = 0; bx < bw; ++bx, at += 16) {
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 4; ++x)
                    memcpy(px + (y * 4 + x) * 4,
                           &im.p[(size_t(std::min(im.h - 1, by * 4 + y)) * im.w + std::min(im.w - 1, bx * 4 + x)) * 4], 4);
            bc7enc_compress_block(&out[at], px, &par);
        }
}

struct Source {
    fs::path path;
    Entry entry{};
    std::vector<uint8_t> data;
    std::string error;
};

static bool Encoded(Image im, const bc7enc_compress_block_params& par, Entry& entry, std::vector<uint8_t>& data) {
    // ukuran kelipatan 4 (blok BC7), tidak lebih dari kLongest
    const double k = std::min(1.0, double(kLongest) / std::max(im.w, im.h));
    const auto four = [&](int v) { return std::max(4, int(v * k + 2) / 4 * 4); };
    if (four(im.w) != im.w || four(im.h) != im.h) im = Resize(im, four(im.w), four(im.h));
    entry.width = uint16_t(im.w), entry.height = uint16_t(im.h);
    for (;;) {
        Encode(im, par, data);
        ++entry.levels;
        if (im.w < 8 || im.h < 8) break;
        im = Resize(im, im.w / 2, im.h / 2);
    }
    entry.size = uint32_t(data.size());
    return true;
}

static int Replace(const char* folder, const char* pak) {
    std::fstream f(pak, std::ios::binary | std::ios::in | std::ios::out);
    Header head{};
    if (!f.read(reinterpret_cast<char*>(&head), sizeof head) || memcmp(head.magic, "SCHTEX01", 8)) return fprintf(stderr, "bukan pak: %s\n", pak), 1;
    std::vector<Entry> entries(head.images);
    std::vector<Name> names(head.names);
    f.read(reinterpret_cast<char*>(entries.data()), std::streamsize(entries.size() * sizeof(Entry)));
    f.read(reinterpret_cast<char*>(names.data()), std::streamsize(names.size() * sizeof(Name)));
    bc7enc_compress_block_init();
    bc7enc_compress_block_params par;
    bc7enc_compress_block_params_init(&par);
    for (const auto& e : fs::directory_iterator(folder)) {
        std::ifstream png(e.path(), std::ios::binary);
        const std::vector<uint8_t> file((std::istreambuf_iterator<char>(png)), {});
        const std::string stem = e.path().stem().string();
        Image im;
        Entry fresh{};
        std::vector<uint8_t> data;
        const auto n = std::find_if(names.begin(), names.end(), [&](const Name& x) { return stem == x.text; });
        if (n == names.end() || !Decode(file, im) || !Encoded(im, par, fresh, data) || data.size() != entries[n->image].size)
            return fprintf(stderr, "tidak bisa diganti: %s\n", stem.c_str()), 1;
        f.seekp(std::streamoff(entries[n->image].offset));
        f.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
        printf("diganti: %s\n", stem.c_str());
    }
    return f.flush() ? 0 : 1;
}

int main(int argc, char** argv) {
    if (argc == 4 && !strcmp(argv[1], "--replace")) return Replace(argv[2], argv[3]);
    if (argc < 3) {
        fprintf(stderr, "hdpack FOLDER_PNG KELUARAN.pak [thread]\n");
        return 2;
    }
    // satu gambar per nama; nama tanpa akhiran menang atas "_W2xEX_PPAC" dan sejenisnya
    static const std::regex shape(R"(^(tex1_\d+x\d+(?:_m)?_(?:[0-9a-f]{16}|\$)(?:_(?:[0-9a-f]{16}|\$))?_\d+)(.*)\.png$)");
    std::map<std::string, std::pair<std::string, fs::path>> names;
    size_t skipped = 0;
    for (const auto& e : fs::recursive_directory_iterator(argv[1])) {
        std::string name = e.path().filename().string();
        for (char& c : name) c = char(tolower(uint8_t(c)));
        std::smatch m;
        if (!e.is_regular_file() || !std::regex_match(name, m, shape)) {
            if (e.is_regular_file()) ++skipped, fprintf(stderr, "dilewati: %s\n", name.c_str());
            continue;
        }
        const std::string key = m[1], tail = m[2];
        if (tail.rfind("_mip", 0) == 0) continue;
        auto [it, fresh] = names.try_emplace(key, tail, e.path());
        if (!fresh && tail < it->second.first) it->second = {tail, e.path()};
    }
    std::vector<Source> src;
    for (const auto& [key, v] : names) {
        if (key.size() >= sizeof(Name::text)) return fprintf(stderr, "nama terlalu panjang: %s\n", key.c_str()), 1;
        src.push_back({});
        src.back().path = v.second;
    }
    if (src.empty()) return fprintf(stderr, "tidak ada tekstur di %s\n", argv[1]), 1;
    printf("%zu tekstur, %zu berkas lain dilewati\n", src.size(), skipped);

    bc7enc_compress_block_init();
    bc7enc_compress_block_params par;
    bc7enc_compress_block_params_init(&par);
    par.m_uber_level = 0;
    par.m_max_partitions_mode = 16;
    std::atomic<size_t> next{0}, done{0};
    const auto work = [&] {
        for (size_t i; (i = next++) < src.size();) {
            Source& s = src[i];
            std::ifstream f(s.path, std::ios::binary);
            const std::vector<uint8_t> file((std::istreambuf_iterator<char>(f)), {});
            Image im;
            if (!Decode(file, im)) {
                s.error = "tidak terbaca";
                continue;
            }
            Encoded(std::move(im), par, s.entry, s.data);
            if (++done % 500 == 0) printf("  %zu selesai\n", done.load()), fflush(stdout);
        }
    };
    std::vector<std::thread> pool;
    const int threads = argc > 3 ? atoi(argv[3]) : int(std::max(1u, std::thread::hardware_concurrency() - 1));
    for (int i = 0; i < threads; ++i) pool.emplace_back(work);
    for (auto& t : pool) t.join();
    int bad = 0;
    for (const Source& s : src)
        if (!s.error.empty()) ++bad, fprintf(stderr, "%s: %s\n", s.error.c_str(), s.path.filename().c_str());
    if (bad) return 1;

    Header head{};
    memcpy(head.magic, "SCHTEX01", 8);
    head.images = head.names = uint32_t(src.size());
    uint64_t at = sizeof(Header) + src.size() * (sizeof(Entry) + sizeof(Name));
    for (Source& s : src) {
        s.entry.offset = at = (at + 4095) & ~4095ull;
        at += s.entry.size;
    }
    head.size = at;
    const std::string part = std::string(argv[2]) + ".part";
    FILE* f = fopen(part.c_str(), "wb");
    if (!f) return perror(part.c_str()), 1;
    fwrite(&head, sizeof head, 1, f);
    for (const Source& s : src) fwrite(&s.entry, sizeof(Entry), 1, f);
    uint32_t index = 0;
    for (const auto& [key, v] : names) {
        Name n{};
        memcpy(n.text, key.data(), key.size());
        n.image = index++;
        fwrite(&n, sizeof n, 1, f);
    }
    static const uint8_t pad[4096] = {};
    for (const Source& s : src) {
        fwrite(pad, 1, size_t(s.entry.offset - uint64_t(ftello(f))), f);
        fwrite(s.data.data(), 1, s.data.size(), f);
    }
    const bool failed = ferror(f);
    if (fclose(f) || failed || rename(part.c_str(), argv[2])) return perror("tulis"), 1;
    printf("%s: %.1f MB\n", argv[2], double(at) / 1048576);
    return 0;
}
