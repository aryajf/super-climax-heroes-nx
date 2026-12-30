// Kamen Rider Super Climax Heroes: the run-time half of lean/guest_lean.h (taken over from basara3-nx,
// docs/STATUS.md): the table that takes a call through a pointer to translated
// code, and a start-up check of what the leaner accesses take for granted.
#include "abi_bridge.h"
#include "memory_access.h"

#include "lean/guest_lean.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

void SwitchBootLogExternal(const char* text) noexcept;

namespace Lean {

CallEntry g_calls[kCallEntries] = {{1, nullptr}};  // (slot 0 is empty for target 0 too)

// A target not in its slot. Only translated code entered from the running
// register file and with nothing to restore afterwards is remembered: such a
// call is a plain branch. The rest keeps the ordinary dispatch, every time.
void IndirectCallMiss(uint32_t target, CpuContext* ctx) {
    // (the ones whose nonvolatile FPRs are put back afterwards, remembered here)
    struct Guarded {
        uint32_t target, mask;
        void (*entry)(CpuContext*);
    };
    static Guarded guarded[256] = {};
    Guarded& known = guarded[(target >> 2 ^ target >> 10) & 255];
    if (known.target == target && target != 0) {
        PpcNonvolatileFprGuard guard(ctx, known.mask);
        known.entry(ctx);
        return;
    }
    if (ctx != nullptr && TryGetCpuContext() == ctx) {
        const auto* record = TranslatedFunctionRegistry::FindRawByAddressPtr(target);
        if (record && record->entry && !record->preserveNonvolatileGprs) {
            const auto entry = record->entry;
            if (record->nonvolatileFprWriteMask == 0) {
                CallEntry& slot = CallSlot(target);
                slot.entry = entry;
                slot.target = target;
                entry(ctx);
                return;
            }
            known = {target, record->nonvolatileFprWriteMask, entry};
            PpcNonvolatileFprGuard guard(ctx, record->nonvolatileFprWriteMask);
            entry(ctx);
            return;
        }
    }
    InvokeIndirectCpu(target, ctx);
}

// NaN and infinities become 0; a large number the angle it stands for. The first
// ones are logged with who asked: whatever made them is a fault of its own.
double InsaneAngle(double angle, uint32_t caller) {
    // (by its bits: this file may be compiled with -ffast-math, which takes every
    // number for a finite one and std::isfinite for true)
    const bool finite = (std::bit_cast<uint64_t>(angle) >> 52 & 0x7FF) != 0x7FF;
    const double sane = finite ? std::remainder(angle, 6.283185307179586) : 0.0;
    static uint32_t seen = 0;
    if (++seen <= 20 || seen % 10000 == 0) {
        char line[128];
        std::snprintf(line, sizeof(line), "[angle] %g from 0x%08X taken as %g (%u so far)", angle, caller, sane, seen);
        SwitchBootLogExternal(line);
    }
    return float(sane);
}

}  // namespace Lean

// Accesses to MEM1 through r1 or a known address have no test (guest_lean.h):
// all of it has to be mapped, in one piece, on the short way. Called once guest
// memory exists (sch_version.cpp).
void SchCheckLeanMemory() {
    // (the last megabyte, 0x817, is on the checked way by the toolkit's rule: an
    // access running off the end of a mapping must be caught. It is backed all the
    // same, in the same piece, so the short forms reach it.)
    const uintptr_t first = Lean::kMapped[0x800];
    bool whole = first != 0;
    for (uint32_t page = 0x801; page < 0x817; ++page) whole = whole && Lean::kMapped[page] == first;
    if (!whole) {
        SwitchBootLogExternal("[lean] MEM1 is not one mapped piece: the translated code's short accesses cannot work");
        std::abort();
    }
    // (thread stacks can be in MEM2 as well; its last page belongs to IOS)
    uint32_t mem2 = 0;
    while (mem2 < 0x40 && Lean::kMapped[0x900 + mem2] != 0) ++mem2;
    char line[96];
    std::snprintf(line, sizeof(line), "[lean] MEM1 whole, MEM2 %u MB on the short way", mem2);
    SwitchBootLogExternal(line);
}
