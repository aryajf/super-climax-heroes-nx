// Loading, natively, in Kamen Rider Super Climax Heroes (SKHJAF).
//
// Entering the character select screen held the game thread for 317 ms on the
// console and the start of a fight for up to 393 ms (testing run 3). Sampled in
// tools/tests/pc-run: 45% of the first was the unpacking of the .fpk files and
// 17% the copy of what the disc read (dvd.cpp, libdol-nx patch 0032); a third of
// the second was names compared one guest byte at a time.
//
// (no #if around the registrations: see sch_frame.cpp)

#include "hle_stubs.h"
#include "abi_bridge.h"
#include "ppc_runtime.h"
#include "memory.h"

#include <cstdint>
#include <cstring>

namespace {

uint8_t* Guest(uint32_t address, uint32_t size) {
    return Memory::Contains(address, size) ? Memory::GetPointer(address, size) : nullptr;
}

uint32_t Be16(const uint8_t* p) { return uint32_t(p[0]) << 8 | p[1]; }
uint32_t Be32(const uint8_t* p) { return Be16(p) << 16 | Be16(p + 2); }

}  // namespace

// 0x8012910C(to, from, packed size, size): the size, or 0 when what came out is
// not that long. LZ77 with a bit in front of everything, eight to a byte, taken
// from the stream when the last eight are used up:
//   1          the next byte as it is
//   0 0 a b    2ab + 2 bytes from 256 - byte back
//   0 1        two bytes: 13 bits of distance (from 8192 back), 3 of length + 2;
//              length 0: a third byte + 1, and 0 there is the end
// The two sizes the same: not packed. The game's own, called from its loading
// thread, looked at the clock before every one of these and slept through most
// of the frame; this is over in a few ms.
extern "C" uint32_t Sch_Unpack(uint32_t to, uint32_t from, uint32_t packed, uint32_t size) {
    uint8_t* const begin = Guest(to, size);
    const uint8_t* in = Guest(from, packed);
    if (begin == nullptr || in == nullptr) {
        return 0;
    }
    if (packed == size) {
        std::memmove(begin, in, size);
        return size;
    }
    const uint8_t* const inEnd = in + packed;
    uint8_t* out = begin;
    uint8_t* const end = begin + size;
    uint32_t bits = 0x8000;
    const auto bit = [&] {
        if (bits == 0x8000) {
            bits = (in < inEnd ? uint32_t(*in++) : 0u) << 8 | 0x80;
        }
        const bool set = (bits & 0x8000) != 0;
        bits = bits << 1 & 0xFFFF;
        return set;
    };
    for (;;) {
        if (bit()) {
            if (in >= inEnd || out >= end) {
                return 0;
            }
            *out++ = *in++;
            continue;
        }
        uint32_t count, back;
        if (!bit()) {
            count = bit() ? 4 : 2;
            count += bit() ? 1 : 0;
            if (in >= inEnd) {
                return 0;
            }
            back = 256u - *in++;
        } else {
            if (inEnd - in < 2) {
                return 0;
            }
            const uint32_t word = Be16(in);
            in += 2;
            back = 8192u - (word >> 3);
            count = word & 7;
            if (count != 0) {
                count += 2;
            } else {
                if (in >= inEnd) {
                    return 0;
                }
                count = *in++;
                if (count == 0) {
                    break;
                }
                ++count;
            }
        }
        if (back > static_cast<uint32_t>(out - begin) || count > static_cast<uint32_t>(end - out)) {
            return 0;
        }
        const uint8_t* source = out - back;
        if (back >= count) {
            std::memcpy(out, source, count);
            out += count;
        } else {
            for (; count != 0; --count) {
                *out++ = *source++;
            }
        }
    }
    return out == end ? size : 0;
}
PPC_NATIVE_OVERRIDE(8012910C, Sch_Unpack, uint32_t, (uint32_t to, uint32_t from, uint32_t packed, uint32_t size),
                    (to, from, packed, size));

// 0x801A4100 and 0x801A42F0(file, name): the entry of a table of names, gone
// through from the start: u32 where the table is; there u16 count at +4, and from
// +8 on for each: u16 length, the name, u32 offset from the table, u32 size.
// (the tables of the effect files, REFF and REFT: with the size forgotten only
// the first effect of each was found, and the special moves lost their fire and
// lights - testing run 4. tools/tests/unpack goes through them all)
extern "C" uint32_t Sch_FindByName(uint32_t file, uint32_t name) {
    const uint32_t table = file + Memory::Read32(file);
    const uint32_t count = Memory::Read16(table + 4);
    uint32_t at = table + 8;
    char wanted[256];
    for (uint32_t i = 0;; ++i) {
        if (i == sizeof(wanted)) {
            wanted[0] = '\0';  // (no name is that long)
            break;
        }
        wanted[i] = static_cast<char>(Memory::Read8(name + i));
        if (wanted[i] == '\0') {
            break;
        }
    }
    const size_t length = std::strlen(wanted) + 1;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t bytes = Memory::Read16(at);
        const uint8_t* entry = Guest(at + 2, bytes + 8);
        if (entry == nullptr) {
            return 0;
        }
        if (bytes >= length ? std::memcmp(entry, wanted, length) == 0
                            : std::strncmp(reinterpret_cast<const char*>(entry), wanted, length) == 0) {
            return table + Be32(entry + bytes);
        }
        at += 2 + bytes + 8;
    }
    return 0;
}
PPC_NATIVE_OVERRIDE(801A4100, Sch_FindByName, uint32_t, (uint32_t file, uint32_t name), (file, name));
extern "C" uint32_t Sch_FindByName2(uint32_t file, uint32_t name) { return Sch_FindByName(file, name); }
PPC_NATIVE_OVERRIDE(801A42F0, Sch_FindByName2, uint32_t, (uint32_t file, uint32_t name), (file, name));
