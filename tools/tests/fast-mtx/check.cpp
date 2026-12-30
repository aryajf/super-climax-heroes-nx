// lean/fast_mtx.h against the toolkit's natives (accel/sdk/mtx/mtx.cpp, whose
// arithmetic is repeated here element by element): same bits, over ordinary
// numbers, zeros of both signs, denormals, infinities, and with the
// destination lying on a source.
#include "lean/fast_mtx.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>

struct M { float m[3][4]; };
static float Swap(float f) { uint32_t u; memcpy(&u, &f, 4); u = __builtin_bswap32(u); memcpy(&f, &u, 4); return f; }
static M Get(const uint8_t* p) { M o; memcpy(&o, p, 48); for (auto& r : o.m) for (float& f : r) f = Swap(f); return o; }
static void Put(uint8_t* p, M o) { for (auto& r : o.m) for (float& f : r) f = Swap(f); memcpy(p, &o, 48); }

static std::mt19937 g_random(20121129);
static float Number() {
    static const float kOdd[] = {0.0f, -0.0f, 1.0f, -1.0f, 1e-40f, -1e-42f, 3e38f, -3e38f, INFINITY, 1e-20f};
    if (g_random() % 12 == 0) return kOdd[g_random() % 10];
    return std::ldexp(float(int32_t(g_random())) / 2147483648.0f, int(g_random() % 24) - 8);
}
static M Matrix() { M o; for (auto& r : o.m) for (float& f : r) f = Number(); return o; }

int main() {
    alignas(16) uint8_t a[48], b[48], got[48], want[48];
    long wrong = 0, runs = 0;
    const auto same = [&](const char* name) {
        ++runs;
        const M g = Get(got), w = Get(want);
        for (int i = 0; i < 12; ++i) {
            const float x = g.m[i / 4][i % 4], y = w.m[i / 4][i % 4];
            if (memcmp(&x, &y, 4) != 0 && !(std::isnan(x) && std::isnan(y))) {
                if (++wrong <= 5) printf("%s [%d]: %a, want %a\n", name, i, double(x), double(y));
                return;
            }
        }
    };
    for (int n = 0; n < 400000; ++n) {
        const M ma = Matrix(), mb = Matrix();
        const float s[3] = {Number(), Number(), Number()};
        Put(a, ma), Put(b, mb);
        M o;
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 4; ++c) {
                float v = ma.m[r][0] * mb.m[0][c];
                v = std::fma(ma.m[r][1], mb.m[1][c], v);
                v = std::fma(ma.m[r][2], mb.m[2][c], v);
                if (c == 3) v = std::fma(ma.m[r][3], 1.0f, v);
                o.m[r][c] = v;
            }
        Put(want, o);
        FastMtx::Concat(a, b, got), same("Concat");
        memcpy(got, a, 48), FastMtx::Concat(got, b, got), same("Concat onto a");
        memcpy(got, b, 48), FastMtx::Concat(a, got, got), same("Concat onto b");
        for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) o.m[r][c] = ma.m[r][c] * s[r];
        Put(want, o), FastMtx::ScaleApply(a, got, s[0], s[1], s[2]), same("ScaleApply");
        o = ma;
        for (int r = 0; r < 3; ++r) o.m[r][3] = ma.m[r][3] + s[r];
        Put(want, o), memcpy(got, a, 48), FastMtx::TransApply(got, got, s[0], s[1], s[2]), same("TransApply");
        o = M{};
        for (int r = 0; r < 3; ++r) o.m[r][r] = s[r];
        Put(want, o), FastMtx::Scale(got, s[0], s[1], s[2]), same("Scale");
        for (int r = 0; r < 3; ++r) o.m[r][r] = 1.0f;
        Put(want, o), FastMtx::Identity(got), same("Identity");
        memcpy(want, a, 48), FastMtx::Copy(a, got), same("Copy");
    }
    printf("fast-mtx: %ld perbandingan, %ld beda\n", runs, wrong);
    return wrong != 0;
}
