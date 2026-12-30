// Kamen Rider Super Climax Heroes: what a profiling build (tools/build.sh
// --profile-build) asks of the gcov runtime, and no more. Its counters are read
// from outside, by the PC harness (`profile` in tools/tests/pc-run/pcrun.cpp),
// so nothing here writes files. An ordinary build refers to none of this and
// the linker drops it.
#include <cstdint>

struct gcov_info;

extern "C" {
gcov_info* sch_gcov_list[256];
uint32_t sch_gcov_count = 0;
int64_t __gcov_time_profiler_counter = 0;

void __gcov_init(gcov_info* info) {
    if (sch_gcov_count < 256) sch_gcov_list[sch_gcov_count++] = info;
}
void __gcov_exit() {}
void __gcov_merge_add(int64_t*, uint32_t) {}
void __gcov_merge_time_profile(int64_t*, uint32_t) {}
}

// (sch_portmenu.cpp, WiinxProfilerActive: the watchdog, once a second) Where does a slow scene's time go?
// While the game is behind, the threads' places are sampled a thousand times a
// second into logs/pcsamples*.bin, read later against the ELF of this build
// (tools/analysis/pcprof.py). Only fights that fall behind are worth it: not
// loading, and no more than a minute a run.
#include "memory.h"

#include <atomic>

extern "C" bool SchDiscBusy();  // (sch_splash.cpp)
extern "C" std::atomic<uint32_t> g_wiinxBusyFrames;  // (gx_native_switch.cpp) over 16 ms of processor time

extern "C" bool SchSlowScene() {
    constexpr uint32_t kFrames = 0x8038C8E4u;  // frames shown
    static uint32_t last = 0;
    static int seconds = 0, sessions = 0;
    static bool active = false;
    uint32_t frames = 0;
    try {
        frames = Memory::Read32(kFrames);
    } catch (...) {
        return false;
    }
    const uint32_t shown = frames - last;
    last = frames;
    // (a second of loading shows few frames too, but the thread sleeps then: testing run 7)
    static uint32_t lastBusy = 0;
    const uint32_t busyNow = g_wiinxBusyFrames.load(std::memory_order_relaxed), busy = busyNow - lastBusy;
    lastBusy = busyNow;
    const bool slow = shown >= 10 && busy >= 15 && !SchDiscBusy() && seconds < 60 && (active || sessions < 9);
    if (slow && !active) {
        ++sessions;
    }
    seconds += slow;
    return active = slow;
}
