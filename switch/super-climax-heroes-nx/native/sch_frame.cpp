// 60 frames a second all the time in Kamen Rider Super Climax Heroes (SKHJAF).
//
// The game keeps its frame mode in small data at 0x80439624 (r13 - 29788):
// bit 0 "30 Hz", bit 1 "60 Hz whatever bit 0 says". One function reads it,
// 0x8012B940 (= is it 30 Hz now?), and everything that depends on the mode asks
// it: the wait at the frame's end (0x8012C030), the time step of the game's
// logic (0x80123F0C: 1.0 or 2.0 a frame) and the effects and movie code. The
// game goes to 30 Hz when the counter at +1220 of its battle task is four or
// more (0x800F1FF4), or when an event script asks (0x8014DCA8).
//
// With the menu's "60 FPS mode" at Always 60 the answer is no: the frame wait
// and the time step change together, so the speed of the game stays what it was.
// One exception: every frame of that mode is one step of the logic, so a console
// that needs more than one retrace a frame would play in slow motion. Where the
// game itself asked for 30 Hz and 60 has not been reached for about two seconds,
// it gets its 30 Hz until that scene is over. "Original" is the game's own choice.
//
// No #if around the registration: the translator reads it with the runtime's
// defines only (not __SWITCH__), and must see it as the build does.

#include "hle_stubs.h"
#include "abi_bridge.h"
#include "ppc_runtime.h"
#include "memory.h"

#include <cstdint>

extern "C" bool SchAlways60();  // (sch_portmenu.cpp) GRAPHIC tab: 60 FPS

void SwitchBootLogExternal(const char* text) noexcept;  // (app/main.cpp) boot.log

namespace {

// Is 60 out of reach in the scene the game wants at 30? Asked several times a
// frame (game thread), it looks once a frame.
bool TooSlowFor60(bool wants30) {
    constexpr uint32_t kFrames = 0x8038C8E4u;    // frames shown, counted at the frame's end (0x8012C180)
    constexpr uint32_t kRetrace = 0x80439620u;   // the retrace the last frame ended on (r13 - 29792)
    constexpr uint32_t kWindow = 30;             // frames
    static uint32_t startFrame = 0, startRetrace = 0, slowWindows = 0;
    static bool measuring = false, gaveUp = false;
    if (!wants30) {
        if (gaveUp) {
            SwitchBootLogExternal("[frame] back to 60");
        }
        measuring = gaveUp = false;
        slowWindows = 0;
        return false;
    }
    if (gaveUp) {
        return true;
    }
    const uint32_t frame = Memory::Read32(kFrames), retrace = Memory::Read32(kRetrace);
    if (!measuring) {
        measuring = true;
        startFrame = frame;
        startRetrace = retrace;
        return false;
    }
    const uint32_t frames = frame - startFrame;
    if (frames < kWindow) {
        return false;
    }
    // (over 1.2 retraces a frame: more than one frame in five late)
    slowWindows = (retrace - startRetrace) * 5 > frames * 6 ? slowWindows + 1 : 0;
    startFrame = frame;
    startRetrace = retrace;
    if (slowWindows >= 3) {
        gaveUp = true;
        SwitchBootLogExternal("[frame] 60 not reached where the game asks for 30: 30 until the scene is over");
    }
    return gaveUp;
}

}  // namespace

extern "C" uint32_t Sch_Is30Hz() {
    constexpr uint32_t kMode = 0x80439624u;
    const uint32_t mode = Memory::Read32(kMode);
    if ((mode & 2u) != 0) {
        return 0;
    }
    if (SchAlways60()) {
        return TooSlowFor60((mode & 1u) != 0) ? 1u : 0u;
    }
    return mode & 1u;
}

PPC_NATIVE_OVERRIDE(8012B940, Sch_Is30Hz, uint32_t, (), ());
