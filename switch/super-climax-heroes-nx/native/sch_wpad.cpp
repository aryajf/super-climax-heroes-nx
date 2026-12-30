// The Wii Remote library's small functions that read its control blocks.
//
// WPADInit is native (libwii-nx), so the table of per-channel control blocks at
// 0x80431A30 stays empty: a translated function that goes through it would read
// from address 0 + field. The ones the game or KPAD reach outside the sampling
// callback (which is never called here, KPADRead being native) are these.
#include "hle_stubs.h"
#include "abi_bridge.h"
#include "ppc_runtime.h"
#include "memory.h"

#include <cstdint>

// WPADDisconnect (0x80297C60): asked for a channel the game does not want; a
// Switch controller stays connected.
extern "C" void Sch_WPADDisconnect(uint32_t chan) { (void)chan; }

// 0x8029B910: the attachment's state for a channel (0: no MotionPlus)
extern "C" uint32_t Sch_WPADMplsState(uint32_t chan) {
    (void)chan;
    return 0;
}

// 0x8029A5D0: whether the pointer (DPD) of a channel is on; 0x8029A620: put it
// back as it was. The pointer is not used through these.
extern "C" uint32_t Sch_WPADDpdEnabled(uint32_t chan) {
    (void)chan;
    return 0;
}
extern "C" void Sch_WPADDpdRestore(uint32_t chan) { (void)chan; }

PPC_NATIVE_OVERRIDE_VOID(80297C60, Sch_WPADDisconnect, (uint32_t chan), (chan));
PPC_NATIVE_OVERRIDE(8029B910, Sch_WPADMplsState, uint32_t, (uint32_t chan), (chan));
PPC_NATIVE_OVERRIDE(8029A5D0, Sch_WPADDpdEnabled, uint32_t, (uint32_t chan), (chan));
PPC_NATIVE_OVERRIDE_VOID(8029A620, Sch_WPADDpdRestore, (uint32_t chan), (chan));

// GameCube controllers. The Switch has no such ports, and the SDK's own code
// asks the serial interface, which is not here: every port then answers "still
// transferring" (-3) and the start of the game (0x801286F4) reads them again
// for ever. All four ports are empty, as on a Wii with nothing plugged in.
extern "C" uint32_t Sch_PADInit() { return 1; }
extern "C" uint32_t Sch_PADReset(uint32_t mask) { return (void)mask, 1; }
extern "C" uint32_t Sch_PADRecalibrate(uint32_t mask) { return (void)mask, 1; }
extern "C" uint32_t Sch_PADRead(uint32_t status) {
    for (uint32_t port = 0; port < 4; ++port, status += 12) {
        Memory::Write32(status, 0);       // buttons, stick
        Memory::Write32(status + 4, 0);   // C stick, triggers
        Memory::Write32(status + 8, 0x0000FF00u);  // analog A and B, error -1: no controller
    }
    return 0;  // (which ports have a motor)
}
PPC_NATIVE_OVERRIDE(80285CF0, Sch_PADInit, uint32_t, (), ());
PPC_NATIVE_OVERRIDE(80285AD0, Sch_PADReset, uint32_t, (uint32_t mask), (mask));
PPC_NATIVE_OVERRIDE(80285BE0, Sch_PADRecalibrate, uint32_t, (uint32_t mask), (mask));
PPC_NATIVE_OVERRIDE(80285E50, Sch_PADRead, uint32_t, (uint32_t status), (status));
