// Kamen Rider Super Climax Heroes (SKHJAF): what the libraries cannot know
// about this game.
//
// The scheduler's globals, from `libdol-nx/tools/wiinx-scan os-globals
// disc/sys/main.dol` (found at SelectThread, 0x802817BC). The SDK's VI, GX,
// AX, DSP and other variables are in ../globals.json.
#include "guest_os_layout.h"
#include "ppc_runtime.h"

namespace {

RuntimeGuestOs::Layout GuestOsLayout() {
    RuntimeGuestOs::Layout layout;
    layout.run_queue = 0x804287F0u;
    layout.run_queue_bits = 0x80439E08u;
    layout.reschedule = 0x80439E04u;
    layout.scheduler_disable_count = 0x80439E00u;
    layout.default_thread = 0x804284D8u;
    layout.idle_thread = 0x804288F0u;
    layout.interrupt_handler_table_ptr = 0x80439DD8u;
    layout.alarm_queue_r13_offset = 0x00006D00u;
    layout.load_context = 0x8027A280u;
    // switch_thread_callback_ptr: not confirmed by the scanner, so left out
    return layout;
}

struct Install {
    Install() { RuntimeGuestOs::install(GuestOsLayout()); }
};
const Install g_install;

}  // namespace

void SchCheckLeanMemory();  // (sch_lean.cpp)

// system_bridge.cpp (patch 0005): guest memory exists, none of the game's code
// has run yet
extern "C" void WiinxAfterDataSections() { SchCheckLeanMemory(); }

// A thread whose function returns goes on in OSExitThread on the console (its
// link register points there). The runtime (patch 0009) would resume the
// game's main thread instead, with no current thread set: OSSleepTicks then
// returns at once and nothing else is scheduled again. The sound archive's
// opener (0x8007EE38) is such a thread, and the loading screen waits for the
// thread behind it.
extern "C" void OSExitThread_HLE_801aa0f0(CpuContext* ctx);
extern "C" void WiinxThreadReturned(CpuContext* cpu, uint32_t) { OSExitThread_HLE_801aa0f0(cpu); }
