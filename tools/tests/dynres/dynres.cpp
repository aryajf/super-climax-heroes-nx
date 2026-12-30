// Uji aturan resolusi dinamis (native/sch_dynres.inc) terhadap beban GPU tiruan
// dan beban dari boot.log konsol.
//   dynres               kasus tiruan, keluar 1 kalau ada yang gagal
//   dynres boot.log      beban per detik dari log, lalu ringkasannya
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>
#include "../../../switch/super-climax-heroes-nx/native/sch_dynres.inc"

struct Result { int frames = 0, late = 0, changes = 0, atFull = 0, end = 0; double ms = 0; };

// load(t ms) = waktu GPU pada ukuran penuh; `error`: penghematan nyata dibanding dugaan
Result run(double lengthMs, const std::function<double(double)>& load, double error = 1.0) {
    DynamicResolution d;
    Result r;
    double t = 0, pending[2] = {0, 0};  // waktu GPU baru diketahui dua frame kemudian
    unsigned seed = 1;
    while (t < lengthMs) {
        seed = seed * 1103515245u + 12345u;
        const double noise = 1.0 + ((seed >> 16 & 255) - 127.5) / 127.5 * 0.04;
        const double cost = std::pow(DynamicResolution::kSteps[d.step].cost, error);
        const double us = load(t) * cost * noise;
        r.late += us > 16667;
        r.atFull += d.step == 0;
        ++r.frames;
        t += us > 16667 ? 33.333 : 16.667;
        const uint32_t seen = static_cast<uint32_t>(pending[0]);
        pending[0] = pending[1];
        pending[1] = us;
        r.changes += d.frame(seen, static_cast<uint64_t>(t));
    }
    r.end = DynamicResolution::kSteps[d.step].percent;
    r.ms = t;
    return r;
}

int failures = 0;
void check(const char* name, const Result& r, bool ok) {
    std::printf("%s %-44s %5d frame, %3d telat, %3d perubahan, %3d%% di ukuran penuh, akhir %d%%\n", ok ? "lulus" : "GAGAL", name,
                r.frames, r.late, r.changes, r.atFull * 100 / std::max(r.frames, 1), r.end);
    failures += !ok;
}

int main(int argc, char** argv) {
    if (argc > 1) {
        std::vector<double> full;  // per 60 frame
        FILE* f = std::fopen(argv[1], "r");
        char line[1024];
        while (f && std::fgets(line, sizeof(line), f)) {
            int frames, draws, copies, pass, w, h;
            const char* at = std::strstr(line, "gpu: ");
            if (at && std::sscanf(at, "gpu: %d frames: draws %d ms, texture copies %d ms, screen pass %d ms; target %dx%d",
                                  &frames, &draws, &copies, &pass, &w, &h) == 6 && frames >= 30) {
                const double share = std::pow(w * h / (1280.0 * 720.0), 0.9);
                full.push_back(((draws + copies) / share + pass) * 1000.0 / frames);
            }
        }
        if (f) std::fclose(f);
        int none = 0;
        for (double us : full) none += us > 16667 ? 60 : 0;
        const Result r = run(full.size() * 1000.0, [&](double t) { return full[std::min<size_t>(static_cast<size_t>(t / 1000), full.size() - 1)]; });
        std::printf("%zu detik dari log; tanpa resolusi dinamis %d frame melewati anggaran GPU\n", full.size(), none);
        std::printf("dengan aturan baru: %d dari %d frame telat, %d perubahan, %d%% frame di ukuran penuh\n", r.late, r.frames,
                    r.changes, r.atFull * 100 / r.frames);
        return 0;
    }
    Result r = run(60000, [](double) { return 9000.0; });
    check("beban ringan", r, r.changes == 0 && r.late == 0);
    r = run(60000, [](double) { return 13500.0; });
    check("beban sedang, masih muat", r, r.changes == 0);
    for (double error : {0.8, 1.0, 1.2}) {
        r = run(20000, [](double t) { return t > 5000 && t < 7000 ? 25000.0 : 9000.0; }, error);
        check("jurus 2 detik, 25 ms", r, r.late <= 14 && r.end == 100 && r.atFull * 100 / r.frames >= 78 && r.changes <= 6);
        r = run(60000, [](double) { return 17500.0; }, error);
        check("berat terus, 17,5 ms", r, r.late <= 40 && r.changes <= 20);
        r = run(60000, [](double) { return 15900.0; }, error);
        check("tepat di batas, 15,9 ms", r, r.late <= 60 && r.changes <= 20);
    }
    r = run(60000, [](double) { return 40000.0; });
    check("tidak pernah muat", r, r.end == 50 && r.changes <= 3);
    // jurus Wizard di konsol (uji 3): kamera masuk ke dalam api
    r = run(20000, [](double t) { return t > 5000 && t < 6800 ? 29500.0 : t < 8300 ? 9000.0 : t < 9300 ? 27000.0 : 9000.0; });
    check("jurus Wizard, 29,5 ms", r, r.late <= 14 && r.end == 100);
    r = run(60000, [](double t) { return static_cast<int>(t / 16.667) % 120 == 0 ? 30000.0 : 9000.0; });
    check("satu frame berat tiap 2 detik", r, r.changes == 0);
    std::printf(failures ? "%d GAGAL\n" : "semua lulus\n", failures);
    return failures != 0;
}
