// The player's own splash picture for super-climax-heroes-nx (Kamen Rider Super Climax Heroes,
// SKHJAF), in place of the runtime's boot text and the Wii Remote strap screen.
//
// splash.rgba (beside the NRO, 1280x720 RGBA8, top row first) is made from
// assets/splashscreen.jpg by tools/make-art.py. One picture, without a break:
//
//   - the start menu has gone down to black and handed its framebuffer back;
//     deko3d takes the screen at once and the picture comes up from black in
//     kFadeInPresents frames (WiinxEarlySplash, libdol-nx patch 0030). With libnx's
//     framebuffer showing it first there was a black blink in the middle of the
//     splash when deko3d took over (testing run 2);
//   - from then on it lies over every frame presented, through the port menu's
//     overlay hook, with a loading bar under it; while the game presents nothing
//     the render thread does (WiinxPortMenuIdlePresent), so the bar moves;
//   - the game's strap screen comes up behind it and waits for a button, or
//     about 22 s. The splash presses A for the player (SchSplashKeys) from
//     when the strap screen's file is read until the next one's is - the screen
//     that looks for a save (WiinxDiscFileRead). No other screen gets a button
//     from here: that one may ask whether to make a save;
//   - until then the game runs kSpeed times as fast as it would (WiinxViSpeed,
//     libdol-nx patch 0032): what it does behind the splash is waiting - the strap
//     screen alone is 200 frames, 3.3 s, with A pressed from its first one;
//   - then it fades out over the game's own frames in 0.5 s.
//
// The HD textures are not read ahead before it is gone, nor while the game reads
// its own files (SchDiscBusy): begun with the splash, that took the card from the
// game's start-up, 5.5 s of loading became 20 (testing run 3).
//
// The bar: the time since the start menu against how long the last boot took to
// get past the strap screen (splash_time.txt beside the picture; 8.6 s the first
// time), never past 97% until the game gets there.
//
// Without the picture nothing is shown and the boot text comes back. Should the
// strap screen never end, the picture goes after 40 s all the same.

#include "switch_layout.h"

#include <switch.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>

void SwitchBootLogExternal(const char* text) noexcept;  // (app/main.cpp) boot.log
extern "C" void WiinxViSpeed(uint32_t times);           // (vi.cpp, patch 0032)

namespace sch_splash {
namespace {

constexpr uint32_t kWidth = 1280, kHeight = 720;
// the bar's part of the picture, and the fill inside its rim (tools/make-art.py
// draws the rim to the same numbers; sch_portmenu.cpp has kBarY as kSplashBarY)
constexpr uint32_t kBarX = 247, kBarY = 643, kBarWidth = 786, kBarHeight = 34;
constexpr int kFillLeft = 256, kFillRight = 1024, kFillCentre = 660, kFillHalf = 10;
constexpr const char* kPath = WIINX_GAME_PATH("splash.rgba");
constexpr const char* kTimePath = WIINX_GAME_PATH("splash_time.txt");
constexpr uint64_t kFadeMs = 500;
constexpr uint32_t kFadeInPresents = 16;
constexpr uint64_t kGiveUpMs = 40000;
constexpr uint32_t kSpeed = 4;
constexpr uint64_t kDefaultLoadMs = 8600;

uint64_t now_ms() { return armTicksToNs(armGetSystemTick()) / 1000000ull; }

void log_line(const char* format, ...) __attribute__((format(printf, 1, 2)));
void log_line(const char* format, ...) {
    char text[160] = "[splash] ";
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(text + 9, sizeof(text) - 9, format, arguments);
    va_end(arguments);
    SwitchBootLogExternal(text);
}

std::mutex g_lock;
std::vector<uint32_t> g_pixels;  // (g_lock until shown; then the render thread's)
bool g_tried = false, g_loaded = false;
uint64_t g_bootMs = now_ms();  // (restarted when the start menu lets the game begin: SchSplashRestartClock)
uint64_t g_expectedMs = kDefaultLoadMs;  // (read with the picture)

// 0 shown, 1 fading out since g_fadeFrom, 2 gone
std::atomic<int> g_stage{0};
std::atomic<uint64_t> g_fadeFrom{0};
std::atomic<uint64_t> g_strapAt{0};    // when the strap screen's file was read; 0 not yet
std::atomic<bool> g_strapDone{false};  // the next screen's was
std::atomic<uint32_t> g_speed{0};      // the game's (0: not set yet)
std::atomic<uint64_t> g_lastRead{0};   // the game's last read that was not music

void set_speed(uint32_t times) {
    if (g_speed.exchange(times, std::memory_order_acq_rel) != times) {
        WiinxViSpeed(times);
    }
}
uint32_t g_fadeIn = 0;                 // presents the fade in still has (counted by WiinxEarlySplash's)

uint32_t g_bar[kBarWidth * kBarHeight];  // (render thread)
uint32_t g_barFilled = ~0u;

constexpr uint32_t rgb(uint32_t r, uint32_t g, uint32_t b) { return 0xFF000000u | b << 16 | g << 8 | r; }

bool load_locked() {
    if (g_tried) {
        return g_loaded;
    }
    g_tried = true;
    if (FILE* file = std::fopen(kTimePath, "r")) {
        char line[32] = {};
        if (std::fgets(line, sizeof(line), file)) {
            const long ms = std::atol(line);
            if (ms >= 1000 && ms <= 60000) {
                g_expectedMs = static_cast<uint64_t>(ms);
            }
        }
        std::fclose(file);
    }
    FILE* file = std::fopen(kPath, "rb");
    if (!file) {
        log_line("no %s: the boot text instead", kPath);
        g_stage.store(2, std::memory_order_relaxed);
        return false;
    }
    g_pixels.resize(static_cast<size_t>(kWidth) * kHeight);
    const size_t read = std::fread(g_pixels.data(), 4, g_pixels.size(), file);
    std::fclose(file);
    if (read != g_pixels.size()) {
        log_line("%s: %zu of %zu pixels, not shown", kPath, read, g_pixels.size());
        std::vector<uint32_t>().swap(g_pixels);
        g_stage.store(2, std::memory_order_relaxed);
        return false;
    }
    g_loaded = true;
    log_line("%ux%u read in %llu ms since boot; loading expected to take %llu ms", kWidth, kHeight,
             static_cast<unsigned long long>(now_ms() - g_bootMs), static_cast<unsigned long long>(g_expectedMs));
    return true;
}

// how far the loading is, of 1000
uint32_t progress() {
    if (g_stage.load(std::memory_order_acquire) != 0) {
        return 1000;
    }
    const uint64_t elapsed = now_ms() - g_bootMs;
    return static_cast<uint32_t>(std::min<uint64_t>(elapsed * 1000 / std::max<uint64_t>(g_expectedMs, 1), 970));
}

// the splash's opacity now, of 255 (0: gone)
uint32_t opacity() {
    const int stage = g_stage.load(std::memory_order_acquire);
    if (stage == 2) {
        return 0;
    }
    if (stage == 0) {
        return 255 - 255 * g_fadeIn / kFadeInPresents;
    }
    const uint64_t since = now_ms() - g_fadeFrom.load(std::memory_order_acquire);
    return since >= kFadeMs ? 0 : static_cast<uint32_t>(255 - since * 255 / kFadeMs);
}

// The bar as assets/splashscreen-reference.png has it: a dark hexagonal bar
// with a pale rim, filling with magenta. The rim and the empty bar are in the
// picture itself (tools/make-art.py), so they are there from the first frame;
// this is the picture's own part around the bar with the fill laid over.
void draw_bar(uint32_t filled) {
    for (uint32_t y = 0; y < kBarHeight; ++y) {
        const uint32_t* under = g_pixels.data() + static_cast<size_t>(kBarY + y) * kWidth + kBarX;
        std::copy(under, under + kBarWidth, g_bar + static_cast<size_t>(y) * kBarWidth);
        const int fromCentre = std::abs(static_cast<int>(kBarY + y) - kFillCentre);
        if (fromCentre > kFillHalf) {
            continue;
        }
        const int left = kFillLeft + fromCentre, right = kFillRight - fromCentre;
        const int end = std::min(right, kFillLeft + static_cast<int>(filled));
        // (brighter along its upper third)
        const int shade = static_cast<int>(kBarY + y) - (kFillCentre - kFillHalf);
        const uint32_t color = shade < 7 ? rgb(255, 78 - shade * 6, 206) : rgb(240 - shade * 3, 24, 176 - shade * 2);
        for (int x = left; x < end; ++x) {
            g_bar[y * kBarWidth + static_cast<uint32_t>(x) - kBarX] = color;
        }
    }
}

}  // namespace
}  // namespace sch_splash

// app/main.cpp (patch 0005), at boot on the main thread: the picture for the
// framebuffer, or null for the console text.
extern "C" const uint32_t* WiinxBootSplash(uint32_t* width, uint32_t* height) {
    using namespace sch_splash;
    std::lock_guard<std::mutex> lock(g_lock);
    if (!load_locked()) {
        return nullptr;
    }
    *width = kWidth;
    *height = kHeight;
    return g_pixels.data();
}

// app/main.cpp (patch 0030), after the start menu, main thread: how many frames
// the splash is given to come up in; 0 without its picture (the boot text).
extern "C" uint32_t WiinxEarlySplash() {
    using namespace sch_splash;
    std::lock_guard<std::mutex> lock(g_lock);
    if (!load_locked()) {
        return 0;
    }
    g_fadeIn = kFadeInPresents;
    return kFadeInPresents;
}

// sch_portmenu.cpp, while the start menu is up
extern "C" void SchSplashPreload() {
    std::lock_guard<std::mutex> lock(sch_splash::g_lock);
    sch_splash::load_locked();
}

// sch_portmenu.cpp, game thread, each controller read: true while the splash
// covers the game, with what the game sees instead of the player's buttons:
// nothing, or A on and off while the strap screen waits for one.
extern "C" bool SchSplashKeys(int player, uint64_t* held) {
    using namespace sch_splash;
    if (g_stage.load(std::memory_order_acquire) != 0 || !g_loaded) {
        return false;
    }
    *held = 0;
    const uint64_t strap = g_strapAt.load(std::memory_order_acquire);
    if (player == 0 && strap != 0 && !g_strapDone.load(std::memory_order_acquire) && ((now_ms() - strap) / 50 & 1) != 0) {
        *held = HidNpadButton_A;
    }
    return true;
}

// The strap screen is over. How long that took is the next boot's bar.
static void SchSplashStrapDone() {
    using namespace sch_splash;
    int shown = 0;
    set_speed(1);
    if (g_stage.compare_exchange_strong(shown, 1)) {
        const uint64_t now = now_ms();
        g_fadeFrom.store(now, std::memory_order_release);
        log_line("strap screen done at %llu ms: fading out", static_cast<unsigned long long>(now - g_bootMs));
        if (FILE* file = std::fopen(kTimePath, "w")) {
            std::fprintf(file, "%llu\n", static_cast<unsigned long long>(now - g_bootMs));
            std::fclose(file);
        }
    }
}

// dvd.cpp (patch 0030), before each read of the disc: the file.
extern "C" void WiinxDiscFileRead(const char* path) {
    using namespace sch_splash;
    // (music is read all through a fight)
    if (!std::strstr(path, "/sound/")) {
        g_lastRead.store(now_ms(), std::memory_order_relaxed);
    }
    if (g_strapDone.load(std::memory_order_relaxed)) {
        return;
    }
    if (g_speed.load(std::memory_order_relaxed) == 0 && g_loaded && g_stage.load(std::memory_order_acquire) == 0) {
        set_speed(kSpeed);
    }
    if (std::strstr(path, "/2d/strap/")) {
        uint64_t none = 0;
        if (g_strapAt.compare_exchange_strong(none, now_ms())) {
            log_line("strap screen at %llu ms", static_cast<unsigned long long>(now_ms() - g_bootMs));
        }
    } else if (std::strstr(path, "/2d/saveload/")) {
        g_strapDone.store(true, std::memory_order_release);
        SchSplashStrapDone();
    }
}

// sch_portmenu.cpp: whether the game is loading - the splash is up, or it has
// read from the disc within the last moment. The HD textures are not read ahead
// then.
extern "C" bool SchDiscBusy() {
    using namespace sch_splash;
    return (g_loaded && g_stage.load(std::memory_order_acquire) == 0) ||
           now_ms() - g_lastRead.load(std::memory_order_relaxed) < 400;
}

// (the same) the game runs ahead of the screen: only some of its frames are drawn
extern "C" bool SchSplashFast() { return sch_splash::g_speed.load(std::memory_order_acquire) > 1; }

// whether the splash is on the screen (the renderer then presents by itself
// while the game does not)
extern "C" bool SchSplashShown() {
    return sch_splash::g_stage.load(std::memory_order_acquire) != 2 && sch_splash::g_loaded;
}

// The port menu's overlay hook (render thread), before its own pictures: the
// splash as the first picture, stretched, at `alpha` of 255, or false once it
// is gone.
extern "C" bool SchSplashOverlay(const uint32_t** pixels, uint32_t* width, uint32_t* height,
                                     uint32_t* version, uint32_t* alpha) {
    using namespace sch_splash;
    if (g_stage.load(std::memory_order_acquire) == 2) {
        // (the picture freed once, here: the renderer has its own copy)
        static bool freed = false;
        if (!freed) {
            freed = true;
            std::lock_guard<std::mutex> lock(g_lock);
            std::vector<uint32_t>().swap(g_pixels);
        }
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(g_lock);
        if (!load_locked()) {
            return false;
        }
    }
    if (g_stage.load(std::memory_order_acquire) == 0 && now_ms() - g_bootMs > kGiveUpMs) {
        log_line("no strap screen in %llu s: taken down", static_cast<unsigned long long>(kGiveUpMs / 1000));
        set_speed(1);
        g_stage.store(2, std::memory_order_release);
        return false;
    }
    if (g_fadeIn != 0) {
        --g_fadeIn;
    }
    const uint32_t a = opacity();
    if (a == 0) {
        g_stage.store(2, std::memory_order_release);
        log_line("gone");
        return false;
    }
    *pixels = g_pixels.data();
    *width = kWidth;
    *height = kHeight;
    *version = 0x5A000001u;
    *alpha = a;
    return true;
}

// The loading bar under it (render thread): kBarWidth x kBarHeight, as
// opaque as the splash.
extern "C" bool SchSplashBar(const uint32_t** pixels, uint32_t* width, uint32_t* height, uint32_t* version,
                                 uint32_t* alpha) {
    using namespace sch_splash;
    if (!g_loaded || g_stage.load(std::memory_order_acquire) == 2) {
        return false;
    }
    const uint32_t a = opacity();
    if (a == 0) {
        return false;
    }
    const uint32_t filled = static_cast<uint32_t>(kFillRight - kFillLeft) * progress() / 1000;
    if (filled != g_barFilled) {
        draw_bar(filled);
        g_barFilled = filled;
    }
    *pixels = g_bar;
    *width = kBarWidth;
    *height = kBarHeight;
    *version = 0x5B000000u | filled;
    *alpha = a;
    return true;
}

// sch_portmenu.cpp's start menu, before the splash: the loading bar counts
// from when the game begins, not from when the program did.
extern "C" void SchSplashRestartClock() { sch_splash::g_bootMs = sch_splash::now_ms(); }
