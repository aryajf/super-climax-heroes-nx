// The SDK's matrix functions (PSMTX*) on guest memory, as NEON on host
// pointers. Used by Lean::DirectCall (guest_lean.h) in place of the toolkit's
// natives (accel/sdk/mtx/mtx.cpp), whose way there and back - a call through
// the register file, a table of functions for every register and every address -
// cost a quarter of this game's thread in a fight. Same operations in the same
// order, every multiply-add fused: the results are the same bits
// (tools/tests/fast-mtx compares them).
//
// A guest Mtx is 3 rows of 4 big-endian floats. The sources are read whole
// before anything is written: they may be the destination.
#pragma once

#include <arm_neon.h>
#include <cstdint>

namespace FastMtx {

#define FAST_MTX_INLINE __attribute__((always_inline)) inline

struct Rows {
    float32x4_t r[3];
};
FAST_MTX_INLINE float32x4_t LoadRow(const uint8_t* p) { return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(p))); }
FAST_MTX_INLINE void StoreRow(uint8_t* p, float32x4_t v) { vst1q_u8(p, vrev32q_u8(vreinterpretq_u8_f32(v))); }
FAST_MTX_INLINE Rows Load(const uint8_t* p) { return {{LoadRow(p), LoadRow(p + 16), LoadRow(p + 32)}}; }
FAST_MTX_INLINE void Store(uint8_t* p, const Rows& m) {
    StoreRow(p, m.r[0]);
    StoreRow(p + 16, m.r[1]);
    StoreRow(p + 32, m.r[2]);
}

// `v` with `add` added to its last lane (the others gain -0, which changes no number)
FAST_MTX_INLINE float32x4_t AddLast(float32x4_t v, float32x4_t add) {
    static const uint32_t kNegativeZero[4] = {0x80000000u, 0x80000000u, 0x80000000u, 0};
    const uint32x4_t last = vsetq_lane_u32(0xFFFFFFFFu, vdupq_n_u32(0), 3);
    return vaddq_f32(v, vreinterpretq_f32_u32(vbslq_u32(last, vreinterpretq_u32_f32(add), vld1q_u32(kNegativeZero))));
}

FAST_MTX_INLINE void Concat(const uint8_t* a, const uint8_t* b, uint8_t* ab) {
    const Rows ma = Load(a), mb = Load(b);
    Rows out;
    for (int row = 0; row < 3; ++row) {
        float32x4_t v = vmulq_laneq_f32(mb.r[0], ma.r[row], 0);
        v = vfmaq_laneq_f32(v, mb.r[1], ma.r[row], 1);
        v = vfmaq_laneq_f32(v, mb.r[2], ma.r[row], 2);
        out.r[row] = AddLast(v, ma.r[row]);
    }
    Store(ab, out);
}

FAST_MTX_INLINE void Copy(const uint8_t* from, uint8_t* to) {
    const uint8x16_t a = vld1q_u8(from), b = vld1q_u8(from + 16), c = vld1q_u8(from + 32);
    vst1q_u8(to, a);
    vst1q_u8(to + 16, b);
    vst1q_u8(to + 32, c);
}

FAST_MTX_INLINE void Scale(uint8_t* to, float x, float y, float z) {
    const float32x4_t zero = vdupq_n_f32(0.0f);
    StoreRow(to, vsetq_lane_f32(x, zero, 0));
    StoreRow(to + 16, vsetq_lane_f32(y, zero, 1));
    StoreRow(to + 32, vsetq_lane_f32(z, zero, 2));
}
FAST_MTX_INLINE void Identity(uint8_t* to) { Scale(to, 1.0f, 1.0f, 1.0f); }

FAST_MTX_INLINE void ScaleApply(const uint8_t* from, uint8_t* to, float x, float y, float z) {
    Rows m = Load(from);
    m.r[0] = vmulq_n_f32(m.r[0], x);
    m.r[1] = vmulq_n_f32(m.r[1], y);
    m.r[2] = vmulq_n_f32(m.r[2], z);
    Store(to, m);
}

FAST_MTX_INLINE void TransApply(const uint8_t* from, uint8_t* to, float x, float y, float z) {
    Rows m = Load(from);
    m.r[0] = AddLast(m.r[0], vdupq_n_f32(x));
    m.r[1] = AddLast(m.r[1], vdupq_n_f32(y));
    m.r[2] = AddLast(m.r[2], vdupq_n_f32(z));
    Store(to, m);
}

}  // namespace FastMtx
