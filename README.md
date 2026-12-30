# Kamen Rider Super Climax Heroes — Nintendo Switch

Port by **Javscode**. Static recompilation game Wii *Kamen Rider: Super Climax Heroes* (Jepang, `SKHJAF`) untuk Nintendo
Switch. Bukan emulator: kode game diterjemahkan ke C++ lalu dikompilasi langsung untuk Switch.

> **Status: bisa dimainkan di Switch.** Pertarungan biasa berjalan 60 fps di handheld; finisher terberat (ledakan Zolda)
> masih turun. Game kedua (Mod) sudah dimainkan di konsol; perbaikan suara dan controller dua pemain baru lolos uji PC.
> Rinciannya ada di [docs/STATUS.md](docs/STATUS.md).

> **Untuk pemakaian pribadi.** Repo ini tidak berisi disc atau tekstur. File `.nro` hasil build memuat kode yang
> diterjemahkan dari disc, jadi jangan dibagikan.

## Fitur

- 60 fps di clock standar Switch, tanpa overclock (target, belum diukur di konsol)
- 720p di handheld dan 1080p di docked, dengan renderer deko3d
- Widescreen 16:9
- Dua game dalam satu `.nro`: **Original** dan **Mod**, dipilih saat START GAME, dengan save yang dipakai bersama
- Tekstur HD selalu aktif, masing-masing game dengan paketnya sendiri
- 2 pemain: satu Joy-Con miring per pemain, dua Pro Controller, atau dua pasang Joy-Con
- Getar Joy-Con, dengan kekuatan yang bisa diatur atau dimatikan
- Main menu dan splashscreen sendiri, dalam bahasa Inggris (bawaan) atau Indonesia
- Update game langsung dari GitHub

## Yang dibutuhkan

- Switch dengan custom firmware dan Homebrew Menu
- Disc *Kamen Rider: Super Climax Heroes* (Jepang) milik sendiri, dalam bentuk ISO
- Paket tekstur HD format Dolphin (opsional)
- Disc mod milik sendiri dalam bentuk ISO, dan paket teksturnya (opsional, untuk game Mod)
- Ruang SD card sekitar 1,9 GB untuk Original, ditambah `disc-mod/` dan `textures-mod.pak` untuk Mod

## Pasang di Switch

1. Salin folder `output/switch/super-climax-heroes-nx/` ke `sdmc:/switch/`.
2. Buka Homebrew Menu dengan menahan **R** saat membuka sebuah game, bukan dari Album, supaya memori cukup.
3. Pilih **Kamen Rider Super Climax Heroes**.
4. Saat pertama dibuka, game menawarkan membuat save dan kursornya di いいえ (tidak). Geser ke kiri ke **はい** (ya),
   lalu tekan A.

Isi foldernya:

```
sdmc:/switch/super-climax-heroes-nx/
├── super-climax-heroes-nx.nro
├── disc/           isi disc Original
├── textures.pak    tekstur HD Original
├── disc-mod/       isi disc Mod (opsional)
├── textures-mod.pak  tekstur Mod (opsional)
├── splash.rgba     gambar splashscreen
├── main-menu.mp3   musik menu utama
└── system/         save (dipakai kedua game) dan data sistem Wii
```

## Kontrol

Tombol di pertarungan, dengan setelan bawaan:

| Aksi | Pro Controller / sepasang Joy-Con | Joy-Con kiri (miring) | Joy-Con kanan (miring) |
|---|---|---|---|
| Bergerak; tahan mundur untuk menangkis | stik kiri atau D-pad | stik | stik |
| Serangan ringan | Y | ▲ | B |
| Serangan kuat | B | ◀ | A |
| Jurus khusus (kartu, senjata, dan sebagainya) | A | ▼ | X |
| Rider Finale, saat gauge penuh | X | ▶ | Y |
| Lompat | R | SR | SR |
| Rider Arts (memakai Rider Gauge) | ZL | L | R |
| Rider Cancel, saat combo | ZR | ZL | ZR |
| Rider Counter, saat dipukul | L + R | SL + SR | SL + SR |
| Battle Style (ganti wujud, partner) | stik kanan | tahan SL + stik | tahan SL + stik |
| Jeda | PLUS | MINUS | PLUS |

- **Di menu game:** stik atau D-pad untuk memilih, A untuk lanjut, B untuk kembali. Pada satu Joy-Con, itu tombol kanan dan
  tombol bawah.
- **Ingin stik seperti di Wii?** SETTINGS → CONTROLLER → *Left stick* → *As on the Wii*: D-pad bergerak, stik kiri Battle
  Style. Semua tombol juga bisa diganti di tab itu.
- **Menu setting di dalam game:** PLUS + MINUS bersamaan. Dengan satu Joy-Con: tahan klik stik, lalu tekan PLUS atau MINUS.
- **Main berdua:** lepas kedua Joy-Con dari konsol. Layar controller bawaan Switch muncul sendiri; pilih satu Joy-Con per
  pemain, dua Pro Controller, atau dua pasang Joy-Con. Layar yang sama bisa dibuka dari menu setting.

## Update game

Menu **UPDATE GAME** mengambil `.nro` dari GitHub Release terbaru. Disc, tekstur, dan save tidak berubah, dan versi lama
disimpan sebagai cadangan.

**Persiapan, sekali saja.** Karena repo private, buat token di GitHub: **Settings → Developer settings → Fine-grained
tokens**, pilih hanya repo ini, izin **Contents: Read-only**. Lalu isi
`sdmc:/switch/super-climax-heroes-nx/system/config/update.ini`:

```ini
repo = aryajf/super-climax-heroes-nx
asset = super-climax-heroes-nx.nro
token = github_pat_ISI_TOKEN_ANDA
```

Jangan commit atau membagikan file ini.

**Merilis versi baru.** Naikkan `version` di `switch/super-climax-heroes-nx/nro.ini` (misalnya `1.1`), build ulang, buat GitHub
Release dengan tag yang sama (`v1.1`), lalu lampirkan `super-climax-heroes-nx.nro` dengan nama persis itu. Menu
membandingkan tag dengan versi yang terpasang: selama keduanya sama, tidak ada yang diunduh.

**Update manual.** Salin `super-climax-heroes-nx.nro` dari release ke `sdmc:/switch/super-climax-heroes-nx/`, timpa yang lama.
Tekstur (`textures.pak`, `textures-mod.pak`) tidak ada di release dan selalu disalin manual.

**Kembali ke versi lama.** Hapus `super-climax-heroes-nx.nro`, lalu ganti nama `super-climax-heroes-nx.nro.old` menjadi `.nro`.

## Build dari source

Kebutuhannya: Windows dengan WSL2 Ubuntu dan devkitPro di `/opt/devkitpro` (`switch-dev`, `deko3d`, `uam`). Sisanya dipasang
`setup-wsl.sh`.

1. Ekstrak disc (PowerShell, dari folder repo):
   ```powershell
   powershell -ExecutionPolicy Bypass -File tools\extract-disc.ps1 -Iso "C:\path\game.iso" -Out output\switch\super-climax-heroes-nx
   ```
   Untuk game Mod, ulangi dengan ISO mod dan tambahkan `-Name disc-mod -SkipVerify`.
2. Siapkan toolkit, sekali saja (WSL, dari folder repo):
   ```bash
   tools/setup-wsl.sh
   ```
3. Konversi tekstur HD dari `TEXTURES_HD/`, sekali saja:
   ```bash
   tools/build-textures.sh
   tools/build-textures.sh --mod     # paket mod di MODS/ menjadi textures-mod.pak
   ```
4. Build dan susun folder kartu SD:
   ```bash
   tools/build.sh --stage output
   ```
   Build penuh memakan waktu sekitar satu jam di laptop 8 thread. Hasilnya ada di `output/switch/super-climax-heroes-nx/`.

## Isi repo

| Path | Isi |
|---|---|
| [PLAN.md](PLAN.md) | Rencana, fakta disc, fase kerja, dan risiko |
| [docs/STATUS.md](docs/STATUS.md) | Hasil uji terakhir dan yang masih terbuka |
| [CLAUDE.md](CLAUDE.md) | Panduan kerja untuk Claude Code |
| `assets/` | Gambar menu utama, splashscreen, logo, cover, dan musik menu |
| `switch/super-climax-heroes-nx/` | Proyek port: konfigurasi terjemahan dan kode native |
| `patches/` | Perubahan pada toolkit nx-mod (`libdol-nx`, `libwii-nx`) |
| `tools/` | Skrip build, konversi tekstur, analisis, dan uji di PC |
| `TEXTURES_HD/`, `MODS/` | Paket tekstur asli, ISO mod dan teksturnya (tidak di-commit) |
| `output/` | Hasil akhir, siap disalin ke SD card (tidak di-commit) |
| `testing_logs/` | Log, screenshot, dan catatan tiap uji (tidak di-commit) |

## Kredit

- Toolkit: [nx-mod](https://github.com/nx-mod) (wii-nx, libdol-nx, libwii-nx), lisensi GPL-3.0
- Tekstur HD: *Remaster* oleh Kantsuna dan terjemahan penggemar, seperti tertulis di layar pembuka paketnya
- *Kamen Rider: Super Climax Heroes* © Ishimori Productions, Toei. Game oleh Bandai Namco Games dan Eighting.
