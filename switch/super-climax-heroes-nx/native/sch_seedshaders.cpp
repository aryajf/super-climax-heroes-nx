// Shaders compiled before this build was made: a new shader is compiled the first
// time it is needed and the game stands still for it, so what the PC runs
// (tools/tests/pc-run) met already comes with the NRO. The toolkit reads them
// for what the console's own cache (cache/shaders.pack) does not have; a shader
// whose text changed has another key, so a stale pack only stops helping.
// switch/super-climax-heroes-nx/seed-shaders.pack, made by tools/merge-shader-packs.py.

#include <cstddef>

#if __has_include("sch_seed_path.inc")
#include "sch_seed_path.inc"  // (tools/build.sh: SCH_SEED_FILE)
__asm__(".pushsection .rodata.sch_seed, \"a\"\n"
        ".balign 8\n"
        ".global sch_seed_begin\n"
        "sch_seed_begin:\n"
        ".incbin \"" SCH_SEED_FILE "\"\n"
        ".global sch_seed_end\n"
        "sch_seed_end:\n"
        ".popsection\n");
extern "C" const unsigned char sch_seed_begin[] __attribute__((visibility("hidden")));
extern "C" const unsigned char sch_seed_end[] __attribute__((visibility("hidden")));

extern "C" const unsigned char* WiinxSeedShaderPack(size_t* size) {
    *size = static_cast<size_t>(sch_seed_end - sch_seed_begin);
    return sch_seed_begin;
}
#endif
