// Membandingkan pembuka arsip native (native/sch_load.cpp) dengan versi asli
// game, 0x8012910C, yang ditulis ulang instruksi demi instruksi, untuk setiap isi
// arsip .fpk di disc.
//
//   tools/tests/unpack/run.sh [folder disc/files/fpack]
#include "../../../switch/super-climax-heroes-nx/native/sch_load.cpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <vector>

static uint32_t Original(uint8_t* m, uint32_t r24, uint32_t r25, uint32_t r31, uint32_t r26) {
    uint32_t r30 = r24;
    if (r31 == r26) {
        std::memcpy(m + r24, m + r25, r26);
        return r26;
    }
    r31 = 0x8000;
    const auto bit = [&] {
        if (r31 == 0x8000) r31 = (m[r25++] << 8 | 0x80) & 0xFFFF;
        const uint32_t r3 = r31 & 0x8000;
        r31 = r31 << 1 & 0xFFFF;
        return r3 != 0;
    };
    for (;;) {
        if (bit()) { m[r30++] = m[r25++]; continue; }
        uint32_t r4, r5;
        if (!bit()) {
            r4 = 0;
            if (bit()) r4 = 2;
            if (bit()) r4 += 1;
            r4 += 1;
            r5 = r30 + m[r25++] - 256;
        } else {
            r5 = r30 + ((m[r25] << 8 | m[r25 + 1]) >> 3) - 8192;
            const uint32_t r3 = m[r25 + 1] & 7;
            r25 += 2;
            if (r3 == 0) {
                r4 = m[r25++];
                if (r4 == 0) break;
            } else {
                r4 = r3 + 1;
            }
        }
        for (r4 += 1; r4 != 0; --r4) m[r30++] = m[r5++];
    }
    return r30 == r24 + r26 ? r26 : 0;
}

// 0x801A4100 (dan 0x801A42F0) seperti aslinya: nama demi nama dengan strcmp
static uint32_t OriginalFind(const uint8_t* m, uint32_t file, const char* name) {
    const uint32_t r28 = file + Be32(m + file);
    uint32_t r27 = r28 + 8;
    for (int32_t i = 0; i < int32_t(Be16(m + r28 + 4)); ++i) {
        const uint32_t length = Be16(m + r27);
        r27 += 2;
        const char* entry = reinterpret_cast<const char*>(m + r27);
        r27 += length;
        const uint32_t offset = Be32(m + r27);
        r27 += 8;
        if (std::strcmp(name, entry) == 0) return r28 + offset;
    }
    return 0;
}

struct Names { size_t tables = 0, names = 0, wrong = 0, missing = 0; };
// setiap daftar nama berkas efek (REFF, REFT) di `size` byte mulai `at`
static void FindNames(uint8_t* m, uint32_t at, uint32_t size, Names& n) {
    constexpr uint32_t kName = 79u << 20;
    for (uint32_t p = at; p + 32 < at + size; p += 4) {
        if (std::memcmp(m + p, "REF", 3) != 0 || (m[p + 3] != 'F' && m[p + 3] != 'T') || Be16(m + p + 4) != 0xFEFF) continue;
        const uint32_t file = p + Be16(m + p + 12) + 8, table = file + Be32(m + file), count = Be16(m + table + 4);
        ++n.tables;
        uint32_t entry = table + 8;
        for (uint32_t i = 0; i <= count; ++i) {
            const char* name = i < count ? reinterpret_cast<const char*>(m + entry + 2) : "tidak ada";
            std::strcpy(reinterpret_cast<char*>(m + kName), name);
            const uint32_t o = OriginalFind(m, file, name);
            ++n.names;
            n.missing += i < count && o == 0;
            if (Sch_FindByName(file, kName) != o || Sch_FindByName2(file, kName) != o) {
                if (n.wrong++ < 5) std::printf("BEDA nama %s (%u dari %u)\n", name, i, count);
            }
            if (i < count) entry += 2 + Be16(m + entry) + 8;
        }
    }
}

int main(int argc, char** argv) {
    Names names;
    using Clock = std::chrono::steady_clock;
    std::vector<uint8_t> memory(80u << 20), again(80u << 20);
    Memory::base = memory.data();
    Memory::bytes = memory.size();
    size_t files = 0, entries = 0, packed = 0, wrong = 0, bytes = 0;
    double native = 0;
    for (const auto& e : std::filesystem::recursive_directory_iterator(argv[1])) {
        if (e.path().extension() != ".fpk") continue;
        FILE* f = std::fopen(e.path().c_str(), "rb");
        const size_t size = std::fread(memory.data(), 1, 32u << 20, f);
        std::fclose(f);
        std::memcpy(again.data(), memory.data(), size);
        ++files;
        const uint32_t count = Be32(&memory[4]), table = Be32(&memory[8]);
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t at = table + i * 0x30;
            const uint32_t from = Be32(&memory[at + 0x24]), in = Be32(&memory[at + 0x28]), out = Be32(&memory[at + 0x2C]);
            constexpr uint32_t to = 33u << 20;
            const auto a = Clock::now();
            const uint32_t n = Sch_Unpack(to, from, in, out);
            native += std::chrono::duration<double>(Clock::now() - a).count();
            const uint32_t o = Original(again.data(), to, from, in, out);
            FindNames(memory.data(), to, out, names);
            ++entries;
            packed += in != out;
            bytes += out;
            if (n != o || n != out || std::memcmp(&memory[to], &again[to], out) != 0) {
                ++wrong;
                std::printf("BEDA %s #%u: %u %u %u\n", e.path().c_str(), i, n, o, out);
            }
        }
    }
    std::printf("%zu arsip, %zu isi (%zu dimampatkan), %.1f MB, %zu beda; native %.0f MB/dtk di PC\n", files, entries, packed,
                double(bytes) / 1e6, wrong, double(bytes) / 1e6 / native);
    std::printf("%zu daftar efek, %zu nama, %zu beda, %zu tak ditemukan yang asli\n", names.tables, names.names, names.wrong, names.missing);
    return wrong != 0 || names.wrong != 0 || names.missing != 0 || names.tables == 0;
}
