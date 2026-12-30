// The effects' particles on three cores in Kamen Rider Super Climax Heroes (SKHJAF).
//
// An explosion of the big finishers keeps some hundred and fifty particles alive.
// Every frame nw4r::ef moves each of them: 0x80195440 goes over the emitters of an
// effect, 0x80197EE0 over the particle managers of an emitter, 0x801A20E0 over the
// particles of a manager. That was a third of what the explosion added to the game
// thread, on one core, with two others nearly idle.
//
// The managers do not know of each other: a particle is worked out from its own
// tracks, its own state and its emitter's matrix. So before the first emitter of an
// effect gets its turn, the managers of all of them are handed out to the game's
// thread and two helpers, which run the game's own translated function, each with
// registers and a stack of its own. Nothing is calculated any other way than before.
//
// What a particle may share with others stays on the game's thread, at its old place
// in the order. 0x801A20E0 marks each particle it has done (+216) and where it got to
// in the list (+84), and passes over both. A helper marks a particle that dies this
// frame before it starts, so the function leaves it out, takes the mark off again
// and puts the manager's place back; the game then comes by as it always did and
// finds only the dying ones to do. A manager with a track that makes new effects
// (type 5) or collides (type 2), or with a callback of its own, is not touched.
//
// `g_schFxCheck` (tools/tests/pc-run: `set g_schFxCheck N`) compares: the same
// memory is worked out both ways, N times, and every byte must agree.

#include "hle_stubs.h"
#include "abi_bridge.h"
#include "ppc_runtime.h"
#include "memory.h"
#include "lean/guest_lean.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

#if defined(__SWITCH__)
#include <switch.h>
#endif

void SwitchBootLogExternal(const char* text) noexcept;  // (app/main.cpp) boot.log
void SwitchPinCurrentThread(int core) noexcept;         // (app/switch/switch_thread_stack.cpp)

extern "C" void func_801A20E0(CpuContext* ctx);  // particles of a manager
extern "C" void func_801984B0(CpuContext* ctx);  // an emitter's matrix, worked out if it changed

extern "C" {
volatile int g_schFxCheck = 0;      // comparisons left to do
volatile int g_schFxSerial = 0;     // 1: as the game did it
volatile uint32_t g_schFxChecked = 0, g_schFxDiffer = 0, g_schFxJobs = 0, g_schFxStack = 0;
}

namespace sch_effects {

using Lean::At;
inline uint32_t R32(uint32_t p, int32_t o) { return Lean::Read32(At{p, o}); }
inline uint32_t R16(uint32_t p, int32_t o) { return Lean::Read16(At{p, o}); }
inline uint32_t R8(uint32_t p, int32_t o) { return Lean::Read8(At{p, o}); }
inline void W32(uint32_t p, int32_t o, uint32_t v) { Lean::Write32(At{p, o}, v); }

constexpr uint32_t kManagerCalc = 0x801A20E0u, kEmitterCalc = 0x80197EE0u;
constexpr int kHelpers = 2;
constexpr uint32_t kMaxJobs = 1024;
constexpr uint32_t kWorthIt = 12;  // particles
// Stacks: between the exception vectors and the system's globals, where neither the
// SDK nor the runtime keeps anything. The deepest use is far below their size.
constexpr uint32_t kStackLow = 0x80001800u, kStackSize = 0x0C00u;
constexpr uint32_t kStackFill = 0xA5A5A5A5u;

uint32_t g_jobs[kMaxJobs];
uint32_t g_jobCount = 0;
std::atomic<uint32_t> g_nextJob{0};
std::atomic<int> g_helpersBusy{0};

std::mutex g_lock;
std::condition_variable g_wake;
uint32_t g_round = 0;   // (g_lock)
bool g_started = false, g_available = false;
CpuContext g_contexts[kHelpers];
uint64_t g_fpcr = 0;
bool g_checking = false;

uint32_t VirtualFunction(uint32_t object, int32_t slot) { return R32(R32(object, 28), slot); }
// nw4r::ut::List: the head, or what comes after `object`
uint32_t Next(uint32_t list, uint32_t object) {
    return object == 0 ? R32(list, 0) : R32(object + R16(list, 10), 4);
}

// Only tracks that write to the particle alone, and no callbacks.
bool StandsAlone(uint32_t manager) {
    if (VirtualFunction(manager, 24) != kManagerCalc) {
        return false;
    }
    const uint32_t system = R32(R32(manager, 32), 188);
    if (R32(system, 72) != 0 || R32(system, 76) != 0) {
        return false;
    }
    const uint32_t resource = R32(manager, 36);
    const uint32_t at = resource + R32(resource, 4) + 8;
    const uint32_t tracks = at + R32(at, 0);
    const uint32_t count = R16(tracks, 4);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t type = R8(R32(tracks + i * 4, 8), 2);
        if (type == 2 || type == 5) {
            return false;
        }
    }
    return true;
}

// One manager, all of its particles that live on.
void Work(uint32_t manager, CpuContext* ctx) {
    if (!StandsAlone(manager)) {
        return;
    }
    const uint32_t list = manager + 56, place = R32(manager, 84);
    constexpr uint32_t kMaxDying = 256;
    uint32_t dying[kMaxDying], dead = 0, alive = 0;
    for (uint32_t p = Next(list, place); p != 0; p = Next(list, p)) {
        if (R32(p, 12) != 1 || R32(p, 216) != 0) {
            continue;
        }
        if (R16(p, 224) > R16(p, 220)) {
            ++alive;
        } else if (dead < kMaxDying) {
            dying[dead++] = p;
        } else {
            return;  // (nothing has been written yet)
        }
    }
    if (alive == 0) {
        return;
    }
    for (uint32_t i = 0; i < dead; ++i) {
        W32(dying[i], 216, 1);
    }
    ctx->gpr[3] = manager;
    func_801A20E0(ctx);
    if (dead != 0) {
        for (uint32_t i = 0; i < dead; ++i) {
            W32(dying[i], 216, 0);
        }
        W32(manager, 84, place);
    }
}

void TakeJobs(CpuContext* ctx) {
    for (;;) {
        const uint32_t job = g_nextJob.fetch_add(1, std::memory_order_acq_rel);
        if (job >= g_jobCount) {
            return;
        }
        Work(g_jobs[job], ctx);
    }
}

uint64_t ReadFpcr() {
    uint64_t v = 0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0, fpcr" : "=r"(v));
#endif
    return v;
}
void WriteFpcr(uint64_t v) {
#if defined(__aarch64__)
    __asm__ volatile("msr fpcr, %0" : : "r"(v));
#else
    (void)v;
#endif
}

void Helper(int index) {
#if defined(__SWITCH__)
    // The game is on core 0; both others have time to spare. As urgent as the game,
    // which waits for this.
    SwitchPinCurrentThread(index + 1);
    svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2C);
#endif
    uint32_t seen = 0;
    for (;;) {
        {
            std::unique_lock<std::mutex> lock(g_lock);
            g_wake.wait(lock, [&] { return g_round != seen; });
            seen = g_round;
        }
        WriteFpcr(g_fpcr);
        CpuContext* ctx = &g_contexts[index];
        TakeJobs(ctx);
        g_helpersBusy.fetch_sub(1, std::memory_order_release);
    }
}

void Start() {
    g_started = true;
    for (uint32_t at = kStackLow; at < kStackLow + kHelpers * kStackSize; at += 4) {
        if (Memory::Read32(at) != 0) {
            SwitchBootLogExternal("[effects] low memory in use: particles on one core");
            return;
        }
    }
    for (uint32_t at = kStackLow; at < kStackLow + kHelpers * kStackSize; at += 4) {
        Memory::Write32(at, kStackFill);
    }
    try {
        for (int i = 0; i < kHelpers; ++i) {
            new std::thread(Helper, i);  // (kept for good: libnx cannot detach a thread)
        }
        g_available = true;
        SwitchBootLogExternal("[effects] particles on three cores");
    } catch (...) {
        SwitchBootLogExternal("[effects] no helper threads: particles on one core");
    }
}

void MatrixReady(uint32_t emitter, CpuContext* ctx) {
    if (R8(emitter, 288) == 0) {
        return;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[1] -= 4128;  // (as from 0x80197EE0)
    ctx->gpr[3] = emitter;
    ctx->gpr[4] = 0;
    func_801984B0(ctx);
    *ctx = saved;
}

// All managers of the effect whose first emitter this is.
void Ahead(uint32_t system, CpuContext* ctx) {
    uint32_t particles = 0;
    g_jobCount = 0;
    const uint32_t emitters = system + 36;
    for (uint32_t emitter = Next(emitters, 0); emitter != 0; emitter = Next(emitters, emitter)) {
        if (VirtualFunction(emitter, 28) != kEmitterCalc || (R32(emitter, 32) & 0x200u) != 0) {
            continue;
        }
        bool any = false;
        const uint32_t managers = emitter + 192;
        for (uint32_t manager = Next(managers, 0); manager != 0; manager = Next(managers, manager)) {
            if (Next(manager + 56, R32(manager, 84)) == 0 || g_jobCount == kMaxJobs) {
                continue;
            }
            any = true;
            particles += R16(manager, 64);
            g_jobs[g_jobCount++] = manager;
        }
        if (any) {
            MatrixReady(emitter, ctx);
        }
    }
    if (g_jobCount < 2 || particles < kWorthIt) {
        return;
    }
    // (the longest first, so that no one is left waiting for it at the end)
    std::sort(g_jobs, g_jobs + g_jobCount, [](uint32_t a, uint32_t b) {
        const uint32_t left = R16(a, 64), right = R16(b, 64);
        return left != right ? left > right : a < b;
    });
    g_schFxJobs = g_schFxJobs + g_jobCount;
    g_fpcr = ReadFpcr();
    for (int i = 0; i < kHelpers; ++i) {
        g_contexts[i] = *ctx;
        g_contexts[i].gpr[1] = kStackLow + (i + 1) * kStackSize - 64;
    }
    g_nextJob.store(0, std::memory_order_relaxed);
    g_helpersBusy.store(kHelpers, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(g_lock);
        ++g_round;
    }
    g_wake.notify_all();
    const CpuContext saved = *ctx;
    ctx->gpr[1] -= 4128;
    TakeJobs(ctx);
    *ctx = saved;
    while (g_helpersBusy.load(std::memory_order_acquire) != 0) {
#if defined(__SWITCH__)
        svcSleepThread(0);
#else
        std::this_thread::yield();
#endif
    }
}

// The game's own 0x80197EE0: each manager's calculation, in order.
void InOrder(uint32_t emitter, CpuContext* ctx) {
    if ((R32(emitter, 32) & 0x200u) != 0) {
        return;
    }
    uint32_t list[kMaxJobs], count = 0;
    for (uint32_t m = Next(emitter + 192, 0); m != 0 && count < kMaxJobs; m = Next(emitter + 192, m)) {
        list[count++] = m;
    }
    ctx->gpr[1] -= 4128;  // (its frame: what runs below it sees the stack it had)
    for (uint32_t i = 0; i < count; ++i) {
        ctx->gpr[3] = list[i];
        const uint32_t target = VirtualFunction(list[i], 24);
        if (target == kManagerCalc) {
            if (Next(list[i] + 56, R32(list[i], 84)) != 0) {
                func_801A20E0(ctx);
            }
        } else {
            InvokeIndirectCpu(target, ctx);
        }
    }
    ctx->gpr[1] += 4128;
}

// ---- the comparison (PC only) ----

struct Copy {
    uint8_t* ram[2] = {};
    static constexpr uint32_t kAt[2] = {0x80000000u, 0x90000000u}, kSize[2] = {24u << 20, 64u << 20};
    bool Room() {
        for (int i = 0; i < 2; ++i) {
            if (ram[i] == nullptr) ram[i] = static_cast<uint8_t*>(std::malloc(kSize[i]));
        }
        return ram[0] != nullptr && ram[1] != nullptr;
    }
    static const uint8_t* Live(int i) { return Lean::Host(Lean::kMapped[kAt[i] >> MemoryInline::kPageShift], kAt[i], 0); }
    void Take() {
        for (int i = 0; i < 2; ++i) {
            std::memcpy(ram[i], Lean::Host(Lean::kMapped[kAt[i] >> MemoryInline::kPageShift], kAt[i], 0), kSize[i]);
        }
    }
    void Put() const {
        for (int i = 0; i < 2; ++i) {
            std::memcpy(Lean::Host(Lean::kMapped[kAt[i] >> MemoryInline::kPageShift], kAt[i], 0), ram[i], kSize[i]);
        }
    }
};

// The whole pass over an effect's emitters, both ways from the same memory.
void Compare(uint32_t system, CpuContext* ctx) {
    static Copy before, parallel;
    if (!before.Room() || !parallel.Room()) {
        SwitchBootLogExternal("[effects] banding: memori tidak cukup");
        g_schFxCheck = 0;
        return;
    }
    const CpuContext saved = *ctx;
    g_checking = true;
    // As 0x80195440 does it: all emitters noted first (one may leave the list on the
    // way), each held (+228) during its turn.
    auto pass = [&] {
        static uint32_t emitters[kMaxJobs];
        uint32_t count = 0;
        for (uint32_t e = Next(system + 36, 0); e != 0 && count < kMaxJobs; e = Next(system + 36, e)) {
            emitters[count++] = e;
        }
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t e = emitters[i];
            if (R32(e, 180) == 0) W32(e, 228, R32(e, 228) + 1);
            InOrder(e, ctx);
            if (R32(e, 180) == 0) W32(e, 228, R32(e, 228) - 1);
        }
    };
    before.Take();
    Ahead(system, ctx);
    const bool used = g_jobCount >= 2;
    pass();
    *ctx = saved;
    parallel.Take();
    before.Put();
    pass();
    *ctx = saved;  // (and goes on from here: what the game had always done)
    g_checking = false;
    if (!used) {
        return;
    }
    uint32_t differ = 0;
    for (int i = 0; i < 2; ++i) {
        for (uint32_t at = 0; at < Copy::kSize[i]; at += 4096) {
            if (std::memcmp(parallel.ram[i] + at, Copy::Live(i) + at, 4096) == 0) continue;
            for (uint32_t b = at; b < at + 4096; ++b) {
                const uint32_t guest = Copy::kAt[i] + b;
                if (parallel.ram[i][b] == Copy::Live(i)[b] || (guest >= kStackLow && guest < 0x80003000u) ||
                    (guest < saved.gpr[1] && guest >= saved.gpr[1] - 0x10000u)) {
                    continue;
                }
                if (differ++ < 8) {
                    char line[120];
                    std::snprintf(line, sizeof line, "[effects] BEDA di %08x: %02x, seharusnya %02x", guest,
                                  parallel.ram[i][b], Copy::Live(i)[b]);
                    SwitchBootLogExternal(line);
                }
            }
        }
    }
    uint32_t deepest = 0;
    for (int i = 0; i < kHelpers; ++i) {
        uint32_t at = kStackLow + i * kStackSize;
        while (at < kStackLow + (i + 1) * kStackSize && Memory::Read32(at) == kStackFill) at += 4;
        deepest = std::max(deepest, kStackLow + (i + 1) * kStackSize - at);
    }
    g_schFxStack = std::max<uint32_t>(uint32_t(g_schFxStack), deepest);
    g_schFxChecked = g_schFxChecked + 1;
    g_schFxDiffer = g_schFxDiffer + (differ != 0);
    g_schFxCheck = g_schFxCheck - 1;
    char line[160];
    std::snprintf(line, sizeof line, "[effects] banding %u: %u bagian, %u byte beda (total %u beda), stack %u",
                  unsigned(g_schFxChecked), g_jobCount, differ, unsigned(g_schFxDiffer), deepest);
    SwitchBootLogExternal(line);
}

}  // namespace sch_effects

// (platform/os/os_safepoint.cpp) no interrupts on a helper's registers
extern "C" bool WiinxHelperContext(const CpuContext* ctx) {
    using namespace sch_effects;
    return (ctx >= g_contexts && ctx < g_contexts + kHelpers) || g_checking;
}

extern "C" void Sch_EmitterCalc(CpuContext* ctx) {
    using namespace sch_effects;
    const uint32_t emitter = ctx->gpr[3];
    const uint32_t system = R32(emitter, 188);
    if (g_schFxSerial == 0 && Next(system + 36, 0) == emitter) {
        if (!g_started) {
            Start();
        }
        if (g_available) {
            if (g_schFxCheck > 0) {
                Compare(system, ctx);
            }
            Ahead(system, ctx);
        }
    }
    InOrder(emitter, ctx);
}

PPC_NATIVE_OVERRIDE_VOID(80197EE0, Sch_EmitterCalc, (CpuContext* ctx), (ctx));
