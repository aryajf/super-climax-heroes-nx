// Memori tamu tiruan untuk unpack.cpp.
#pragma once
#include <cstddef>
#include <cstdint>
struct Memory {
    static inline uint8_t* base = nullptr;
    static inline size_t bytes = 0;
    static bool Contains(uint32_t a, size_t n) { return size_t(a) + n <= bytes; }
    static uint8_t* GetPointer(uint32_t a, size_t) { return base + a; }
    static uint8_t Read8(uint32_t a) { return base[a]; }
    static uint32_t Read16(uint32_t a) { return uint32_t(base[a]) << 8 | base[a + 1]; }
    static uint32_t Read32(uint32_t a) { return Read16(a) << 16 | Read16(a + 2); }
};
