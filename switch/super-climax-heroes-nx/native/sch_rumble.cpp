// Rumble in Kamen Rider Super Climax Heroes (SKHJAF).
//
// The game keeps one input state a player at 0x80386FE8 + 972 * player:
//
//   +0    flags: bit 0 rumble waiting to start, bit 1 rumble running
//   +8    type: 1 Wii Remote, 2 with Nunchuk, 3 Classic Controller, 7 GameCube
//   +128  what the motor is stopped with (0)
//   +132  frames until it starts   +136 frames it runs
//
// 0x8013409C(player, delay, length) starts one, but returns at once for types 1
// and 3: only a Nunchuk's remote and a GameCube pad shook. The Switch's
// controllers are Classic Controllers to the game (libwii-nx), so nothing ever
// would. The replacement below is the same function without that test. The rest
// is the game's own: 0x80133F88 counts the two down each frame, asks the
// player's rumble option before starting, and turns the motor on and off with
// WPADControlMotor (0x802982C0), which here drives the controller's motors.
// (The type itself is left alone: the buttons are read by it.)
//
// The motors are only ever told of a change, and are stopped while the port's
// menu is open, when the option is off or when one was left on for longer than
// any of the game's own (a scene that ends without the "off").

#include "hle_stubs.h"
#include "abi_bridge.h"
#include "ppc_runtime.h"
#include "memory.h"
#include "native_input.h"

#include <cstdint>

extern "C" int SchRumblePercent();   // (sch_portmenu.cpp) CONTROLLER tab: 0 off
extern "C" uint64_t SchMenuNowMs();  // (sch_portmenu.cpp)

namespace sch_rumble {

constexpr uint32_t kStates = 0x80386FE8u, kStateSize = 972;
constexpr int kPlayers = 4;
constexpr uint32_t kTypeGameCube = 7;
constexpr uint64_t kLongestMs = 4000;

struct Motor {
    bool wanted = false;  // what the game asked for
    uint64_t since = 0;
    int sent = 0;         // percent last sent to the controller
};
Motor g_motors[kPlayers];

void apply(int player, bool muted) {
    Motor& motor = g_motors[player];
    if (motor.wanted && SchMenuNowMs() - motor.since > kLongestMs) {
        motor.wanted = false;
    }
    const int percent = motor.wanted && !muted ? SchRumblePercent() : 0;
    if (percent == motor.sent) {
        return;
    }
    motor.sent = percent;
    const float strength = static_cast<float>(percent) / 100.0f;
    dol::input::rumble(player, strength, strength * 0.8f);
}

}  // namespace sch_rumble

// (sch_portmenu.cpp) once a pad read, game thread
extern "C" void SchRumbleTick(bool muted) {
    for (int player = 0; player < sch_rumble::kPlayers; ++player) {
        sch_rumble::apply(player, muted);
    }
}

// a short shake as the strength is chosen in the menu
extern "C" void SchRumblePreview(int player, bool on) {
    if (player < 0 || player >= sch_rumble::kPlayers) {
        return;
    }
    const float strength = on ? static_cast<float>(SchRumblePercent()) / 100.0f : 0.0f;
    sch_rumble::g_motors[player].sent = on ? SchRumblePercent() : 0;
    dol::input::rumble(player, strength, strength * 0.8f);
}

// WPADControlMotor(chan, command): 1 on, 0 off
extern "C" void Sch_WPADControlMotor(uint32_t chan, uint32_t command) {
    using namespace sch_rumble;
    if (chan >= static_cast<uint32_t>(kPlayers)) {
        return;
    }
    Motor& motor = g_motors[chan];
    const bool on = command != 0;
    if (on && !motor.wanted) {
        motor.since = SchMenuNowMs();
    }
    motor.wanted = on;
    apply(static_cast<int>(chan), false);
}

// 0x8013409C, for every type of controller
extern "C" void Sch_StartRumble(CpuContext* ctx) {
    using namespace sch_rumble;
    const uint32_t player = ctx->gpr[3], delay = ctx->gpr[4], length = ctx->gpr[5];
    if (player >= static_cast<uint32_t>(kPlayers)) {
        return;
    }
    const uint32_t state = kStates + kStateSize * player;
    if (Memory::Read32(state + 8) != kTypeGameCube) {
        Sch_WPADControlMotor(player, 0);
    }
    Memory::Write32(state, (Memory::Read32(state) | 1u) & ~2u);
    Memory::Write32(state + 128, 0);
    Memory::Write32(state + 132, delay);
    Memory::Write32(state + 136, length);
}

PPC_NATIVE_OVERRIDE_VOID(802982C0, Sch_WPADControlMotor, (uint32_t chan, uint32_t command), (chan, command));
PPC_NATIVE_OVERRIDE_VOID(8013409C, Sch_StartRumble, (CpuContext* ctx), (ctx));
