# Rencana: Kamen Rider Super Climax Heroes (Wii) → Nintendo Switch

Status 30 Desember 2026: **v1.0 dengan dua game dimainkan di Switch (tujuh uji); build berikutnya baru lolos uji PC.**
Centang di bawah berarti lolos di PC (qemu, lihat [docs/STATUS.md](docs/STATUS.md)). Gerbang yang menyebut konsol tetap
terbuka sampai ada log dari Switch.

## 1. Tujuan

Satu file `.nro` yang menjalankan game secara native lewat static recompilation (PowerPC → C++ → ARM64), bukan emulator.

| # | Target | Dianggap selesai kalau |
|---|---|---|
| 1 | 60 fps di clock standar, tanpa overclock | Log konsol menunjukkan 60 fps stabil selama 10 menit pertarungan, termasuk saat 4 karakter tampil |
| 2 | 720p handheld, 1080p docked | Resolusi render di log sesuai, dan target 1 tetap tercapai |
| 3 | Renderer deko3d native | Tidak ada lapisan OpenGL/Vulkan di NRO |
| 4 | Widescreen 16:9 | Semua layar memenuhi 16:9; karakter dan HUD tidak gepeng |
| 5 | Tekstur HD langsung aktif | Paket `TEXTURES_HD/` tampil sejak pertama dibuka, tanpa menurunkan fps |
| 6 | 2 pemain, masing-masing cukup satu Joy-Con | Satu pertandingan versus selesai dengan dua Joy-Con miring |
| 7 | Getar (rumble) | Joy-Con pemain yang tepat bergetar saat pertarungan, dan kekuatannya bisa diatur atau dimatikan |
| 8 | Menu utama dan splashscreen sendiri | Sesuai `assets/*-reference.png` |
| 9 | Update dari GitHub | Menu UPDATE GAME mengganti `.nro` dari GitHub Release |

"Stock" di sini berarti clock bawaan Switch: CPU 1020 MHz, GPU 307 MHz (handheld) dan 768 MHz (docked).

## 2. Fakta yang sudah diperiksa

Dibaca langsung dari ISO dengan DolphinTool 2609, pemindai libdol-nx, dan disassembly `main.dol`.

### Disc

| Item | Nilai |
|---|---|
| Game ID | `SKHJAF`, revisi 0, NTSC-J, Title ID `00010000534b484a` |
| ISO | 4.699.979.776 byte, CRC32 `6057369a`, SHA-1 `1b72adff2ee923ec7cbd0fb35bc86573b1aa5fac` |
| Kondisi dump | DolphinTool: tidak ada masalah |
| `main.dol` | 3.264.832 byte, SHA-256 `283f6fbafdebaa0c62a1cf00ff87a03185d0457f28e24bce85407e526d28e684` |
| Entry point | `0x80006310`; `.text` `0x800174A0` + `0x2B7900` |
| r13 / r2 | `0x80440A80` / `0x804421E0` |
| REL/RSO | Tidak ada. Semua kode ada di `main.dol` |
| Isi disc | 1,1 GB: 708 `.fpk` (329 MB), suara 427 MB (1 `.brsar`, 1.316 `.brstm`), 2 video THP (326 MB) |

### Perbandingan dengan Basara 2 Heroes

| | Basara 2 | Super Climax Heroes | Artinya |
|---|---|---|---|
| Kode `.text` | 4,4 MB | 2,7 MB | Terjemahan dan build lebih kecil |
| SDK | 2006–2007 | 11 Des 2009 | Lebih dekat dengan game yang sudah dikenali toolkit |
| Fungsi SDK yang langsung dikenali | 304 | **346** (78 lainnya tidak ditemukan) | Bring-up seharusnya lebih mudah |
| Library | tanpa NW4R | NW4R G3D, LYT, SND, EF (2 Apr 2009) | Toolkit punya bagian NW4R; cakupannya untuk game ini perlu diuji |
| Audio / video | CRI ADX / Sofdec | BRSTM / THP | Dekoder native Basara tidak terpakai |
| Pewaktu frame | Breakpoint FIFO GX khusus Capcom | `VIWaitForRetrace` biasa | Tidak perlu emulasi breakpoint |

### Frame rate

Game ini **tidak selalu 60 fps**. Di `main.dol` ada dua mode, dengan skala waktu yang ikut menyesuaikan:

| Mode | Skala waktu | Kapan |
|---|---|---|
| 60 Hz | 1,0 | Bawaan |
| 30 Hz | 2,0 | Saat sebuah hitungan per frame mencapai 4 atau lebih (`0x800F1FF4`), atau diminta skrip game |

- Hitungan itu kemungkinan besar jumlah karakter aktif, jadi pertarungan tag 2 lawan 2 berjalan 30 fps. **Dugaan ini belum
  dibuktikan di Dolphin.**
- Status mode ada di `0x80439624`: bit `0x1` = 30 Hz, bit `0x2` = paksa 60 Hz. Game sudah punya fungsi untuk
  menyalakan bit paksa itu (`0x8012B924`).
- Karena skala waktunya bawaan game, jalur 60 fps tidak perlu patch besar. Yang belum pasti hanya bebannya: Wii
  menurunkan ke 30 justru di adegan yang berat.
- Video pembuka 29,97 fps dan tetap begitu.

### Widescreen

Game ini **sudah mendukung 16:9 dari aslinya**:
- Game membaca setelan aspek Wii lewat `SCGetAspectRatio`, lalu memakai lebar tampilan 686 (16:9) atau 640 (4:3).
- Ada dua video pembuka: `op1609.thp` dan `op0403.thp`.
- Paket tekstur memuat enam gambar layar penuh 854×480, yaitu ukuran 16:9.

Jadi langkah pertama cukup menyetel aspek sistem ke 16:9. Widescreen hack hanya untuk layar yang ternyata masih 4:3.

### Controller

- Kode input memeriksa tipe perangkat 2 (Classic Controller), dan library controller GameCube ikut terpasang.
- Runtime menyajikan pad Switch sebagai Classic Controller, jadi tombolnya seharusnya langsung terbaca.
- Fungsi tiap tombol sudah dicatat di [README.md](README.md).

### Getar

Game punya getar, tetapi tidak akan terasa tanpa dua perbaikan:
- Fungsi mulai getar (`0x8013409C`) **melewati Classic Controller**, padahal pad Switch disajikan sebagai Classic
  Controller. Di Wii, getar hanya terasa dengan Wii Remote + Nunchuk atau controller GameCube.
- `WPADControlMotor` milik game (`0x802982C0`) tidak dikenali pemindai, dan penggantinya di libwii-nx masih kosong.

Bagian Switch-nya sudah ada: runtime bisa mengirim getar ke tiap pemain, termasuk satu Joy-Con. Motor Wii hanya mengenal
nyala dan mati, jadi kekuatannya ditentukan setelan port.

### Tekstur HD (`TEXTURES_HD/`)

| Item | Nilai |
|---|---|
| Format | Paket Dolphin: `tex1_<ukuran>_<hash>[_<hash palet>]_<format>.png` |
| Isi | 3.389 PNG, 479 MB. 3.360 gambar dasar dan 29 mipmap |
| Skala | Kebanyakan 2× (3.059 gambar), sisanya 3× sampai 8× |
| Memori kalau RGBA8 | 1,9 GB: terlalu besar |
| Memori kalau BC7 | 477 MB, atau sekitar 640 MB dengan mipmap |

Yang perlu ditangani:
- Satu gambar 6832×3840 (105 MB sebagai RGBA8), diperkecil saat konversi.
- 18 PNG dengan kedalaman 1, 2, atau 4 bit; pemuat Basara hanya menerima 8 bit dan paling besar 4096 piksel.
- Beberapa nama tidak standar (`_W2xEX_PPAC`, ` - Copy`). Sebagian ganda dengan nama yang benar.
- 59 gambar berukuran bukan kelipatan 4, perlu bantalan untuk BC7.
- Hash-nya terbukti cocok dengan disc ini.

### Aset

| File | Ukuran | Catatan |
|---|---|---|
| `main-menu.png` | 1672×941 | Belum 1080p. Logonya menyatu dengan gambar, dan ada tokoh di area tombol |
| `splashscreen.jpg` | 1920×1080 | Siap pakai |
| `logo.png` | 760×247, transparan | Sebenarnya **WebP** |
| `cover-art.png` | 509×720 | Sebenarnya **WebP**, dengan watermark di bagian bawah; ikon dipotong dari bagian atas |
| `*-reference.png` | 1672×941 | Contoh hasil akhir, bukan aset |

## 3. Keputusan teknis

1. **Toolkit: nx-mod** (libdol-nx `2f8b8cb`, libwii-nx `7b9e217`), sama dengan Basara 2. Sudah terbukti menghasilkan game
   Wii yang bisa dimainkan di Switch.
2. **Patch Basara dipakai ulang, tetapi disalin dan diperiksa satu per satu.** Isi `native/basara2_*` yang memakai alamat
   game tidak boleh ikut.
3. **Pohon build sendiri: `~/nx-sch` di WSL.** `~/nx` dipakai Basara 3 dan `~/nx-b2` dipakai Basara 2; keduanya tidak
   disentuh.
4. **60 fps lewat mekanisme game sendiri** (bit paksa 60), bukan interpolasi frame.
5. **16:9 lewat setelan asli game.** Pengubah matriks Basara (×0,75) tidak dipakai bersamaan, karena gambar akan
   menyempit dua kali.
6. **Tekstur dikonversi di PC** menjadi satu `textures.pak` (BC7 + mipmap). Membaca ribuan PNG di Switch lambat dan boros
   memori.
7. **Resolusi dinamis hanya jaring pengaman.** Kalau aktif terus di satu adegan, adegan itu dianggap belum memenuhi
   target 2.
8. **Tidak menyentuh clock.** Di Basara, mengubah clock dari dalam game ditimpa Horizon OC, dan memanggil layanannya
   membuat layar hitam.

### Yang dipakai ulang

| Bagian | Sumber | Perlakuan |
|---|---|---|
| Patch toolkit 0001–0022 (0008 tidak ada) | Basara | Terapkan, lalu buang yang tidak relevan |
| Menu setting, splash, updater, layar controller | Basara `native/` | Salin, ganti nama, buang alamat Basara |
| Pemetaan satu Joy-Con miring | Basara patch 0005 | Pakai langsung, uji di konsol |
| Skrip build, ekstrak disc, log, profiler, uji qemu | Basara `tools/` | Salin dan sesuaikan |
| Kekuatan getar 0–100% | Kamen Rider Ryuki `src/krr_input.c` | Salin caranya |
| Konversi PNG → BC7 | Kamen Rider Ryuki `tools/hdpack` | Sesuaikan ke format nama Dolphin |
| Breakpoint GX, skinning, MPEG, tabrakan, cheat | Basara | **Tidak dipakai**: alamatnya khusus Basara |

## 4. Alur layar

```
Buka .nro → Main menu ─ START GAME  → Pilih game: Original / Mod → Splashscreen "NOW LOADING..." → Game
                       ├ SETTINGS
                       ├ UPDATE GAME → cek versi → unduh → buka ulang
                       └ EXIT GAME
Di dalam game: PLUS + MINUS → menu setting
```

- **Main menu:** latar gelap di kiri, empat tombol miring merah-hitam, tombol terpilih berwarna emas, logo besar di kanan
  bawah, dan teks "Port by Javscode v…" di kiri atas. Angka versi diambil dari `nro.ini`. Kendali: stik, D-pad, sentuh.
- **Splashscreen:** `splashscreen.jpg` dengan tulisan "NOW LOADING..." dan bar magenta yang digambar program. Bar mengikuti
  pekerjaan nyata: disc, tekstur, shader, lalu boot game.
- **Settings:** tampilkan FPS, resolusi handheld dan docked, resolusi dinamis, tombol, getar
  0–100% (bawaan 50%), bahasa menu, serta backup dan pulihkan save.

## 5. Kontrol

Pemetaan satu Joy-Con miring yang sudah ada di runtime:

| Classic Controller | Joy-Con kiri | Joy-Con kanan |
|---|---|---|
| Stik kiri | stik | stik |
| A (kanan) / B (bawah) / X (atas) / Y (kiri) | ▼ / ◀ / ▶ / ▲ | X / A / Y / B |
| L / R | SL / SR | SL / SR |
| Plus | MINUS | PLUS |

- Game bergerak dengan D-pad dan memakai stik kiri untuk Battle Style. Port membuat stik kiri bergerak juga; Battle Style
  pindah ke stik kanan, atau SL + stik pada satu Joy-Con. ZL/ZR ada di L/ZL (kiri) dan R/ZR (kanan). Daftar lengkap di
  [README.md](README.md).
- Pro Controller dan sepasang Joy-Con tetap didukung. Pemain 1 = channel Wii 1, pemain 2 = channel Wii 2.
- Dua pemain dengan Joy-Con miring belum pernah tercatat diuji di konsol, termasuk di Basara.

## 6. Fase kerja

Fase berikutnya tidak dimulai sebelum gerbangnya lolos.

### Fase 0: Fondasi (selesai)
- [x] `.gitignore` sebelum commit pertama: ISO, `TEXTURES_HD/`, `output/`, `testing_logs/`, `*.nro`, `*.pak`, hasil
      terjemahan, `update.ini`
- [x] `~/nx-sch` dengan commit toolkit yang dipin dan patch; seluruh seri diuji pada clone bersih
- [x] `tools/` disalin dan disesuaikan
- [x] Disc diekstrak ke `output/switch/super-climax-heroes-nx/disc/`

### Fase 1: Acuan
Dikerjakan langsung di port lewat uji PC, bukan di Dolphin.
- [x] Fungsi setiap tombol, dari Tutorial game dan dari percobaan di Training Mode
- [x] Hash `TEXTURES_HD/` cocok dengan disc ini
- [x] Kapan game bergetar: saat pemain kena pukul
- [x] Kecepatan game sama di 30 dan 60 Hz (hitungan ronde dibandingkan)
- [ ] Buktikan kapan game sendiri meminta 30 Hz
- [ ] Bandingkan gambar dengan Dolphin (warna, efek, pencahayaan)

### Fase 2: Terjemahan dan `.nro` pertama
- [x] `main.dol` diterjemahkan tanpa instruksi yang dilewati
- [x] Fungsi yang tidak dikenali diperiksa; yang menyentuh hardware diberi binding atau pengganti
- [x] `.nro` dibangun, dan frame game tampil di uji PC
- [x] **Konsol:** `boot.log` menunjukkan kode game berjalan dan frame pertama tampil (run 2)

### Fase 3: Bisa dimainkan
- [x] Logo, judul, menu, pilih karakter, pertarungan
- [x] Musik BRSTM, efek suara, dan video THP
- [x] Save dan load, termasuk setelah game dibuka ulang
- [x] Arcade, VS CPU, VS 2P, Training, Gallery, dan Super Heroes terbuka dan bisa dimainkan
- [ ] Semua mode sampai tamat

### Fase 4: 60 fps di clock standar
- [x] Beban CPU diukur per fungsi (`sample` di uji PC)
- [x] Fungsi panas dijadikan native, PGO, render dibagi ke core lain
- [x] Pengaman: adegan yang aslinya 30 fps kembali ke 30 kalau 60 tidak tercapai, supaya tidak jadi gerak lambat
- [x] Hitungan partikel dibagi ke tiga core, hasilnya sama byte demi byte dengan aslinya
- [ ] Ledakan finisher: thread game 26,5-27,6 ms di konsol (run 6), harus di bawah 16,7 ms
- [ ] **Konsol:** target 1 tercapai di 720p handheld dan 1080p docked

### Fase 5: Tekstur HD
- [x] Alat konversi PNG → `textures.pak`, termasuk nama tidak standar dan mipmap
- [x] Pemuat BC7 di renderer deko3d dengan batas memori, aktif secara bawaan, bisa dimatikan di SETTINGS
- [x] Ikon tombol Xbox di paket diganti tombol Switch
- [ ] **Konsol:** target 1 tetap tercapai, tanpa sendatan saat karakter masuk

### Fase 6: Widescreen
- [x] 16:9 bawaan game menyala; menu, video, dialog, dan pertarungan diperiksa lewat gambar
- [ ] Periksa 4 arena dan layar yang tersisa

### Fase 7: Dua pemain dan getar
- [x] VS 2P dengan dua Joy-Con miring, dari menu sampai pertarungan
- [x] Stik menggerakkan karakter, dan Battle Style terjangkau di satu Joy-Con (SL + stik)
- [x] Getar diterima Classic Controller dan dikirim ke pemain yang kena pukul saja
- [x] Dua Pro Controller dan dua pasang Joy-Con; layar controller Switch muncul saat Joy-Con dilepas
- [ ] **Konsol:** rasa getar, melepas dan menyambung Joy-Con, campuran Pro Controller dan Joy-Con

### Fase 8: Menu, splashscreen, update
- [x] Menu utama, splashscreen, musik, dan SETTINGS dua bahasa sesuai gambar referensi
- [x] Updater: cek versi, unduh, periksa, simpan `.nro` lama
- [x] EXIT GAME kembali ke Homebrew Menu tanpa thread tersisa (penyebab crash di uji 5)
- [ ] **Konsol:** update dari GitHub Release asli, dan `.nro` lama bisa dikembalikan

### Fase 8b: Dua game dalam satu NRO
- [x] `main.dol` mod sama persis dengan yang asli, jadi satu terjemahan untuk keduanya
- [x] Popup pilih game, `disc-mod/`, dan `textures-mod.pak`
- [x] Game Mod memakai tekstur HD game asli untuk yang tidak ada di paket mod
- [x] Save dipakai bersama: dibuat di Mod lalu dibuka di Original, dan sebaliknya
- [ ] **Konsol:** kedua game dan save bersama

### Fase 9: Rilis 1.0
- [ ] Semua karakter, arena, dan mode; main 1 jam tanpa crash
- [ ] Save tetap ada setelah update
- [x] Tag `v1.0` dan GitHub Release (30 Desember 2026)

Fase 5 sampai 8 boleh ditukar urutannya setelah Fase 4 lolos.

## 7. Risiko

| Risiko | Penanganan |
|---|---|
| Adegan 4 karakter terlalu berat untuk 60 fps di clock standar | Diukur di Fase 4 sebelum kerja lain. Cadangan: 30 Hz asli hanya di adegan itu, dengan persetujuan pemilik |
| Sebagian logika mengabaikan skala waktu, sehingga paksa 60 mengubah kecepatan | Diuji di Dolphin di Fase 1, sebelum ada kode |
| 1080p docked dengan tekstur HD melebihi kemampuan GPU | BC7 dan mipmap dulu, resolusi dinamis sebagai jaring pengaman |
| Hash tekstur tidak cocok dengan disc | Diketahui di Fase 1 |
| Memori kurang | Buka lewat Homebrew Menu dengan menahan **R** pada sebuah game, bukan dari Album |
| Fungsi SDK salah dikenali | Bandingkan dengan disassembly. Di Basara, binding yang salah pernah merusak pembacaan disc dan save |
| Toolkit berubah atau hilang | Commit dipin, dan salinannya disimpan |

## 8. Keputusan pemilik

| Hal | Keputusan |
|---|---|
| Repo | `aryajf/super-climax-heroes-nx`, private; token baca-saja di `update.ini` di SD card |
| Musik menu utama | `assets/main-menu.mp3` |
| Bahasa menu port | English (bawaan) dan Indonesia |
| Tekstur HD | Selalu aktif; pilihan mati di SETTINGS dihapus |
| Game kedua | Mod dari `MODS/`, dipilih di popup START GAME, save dipakai bersama |

Masih terbuka:
1. **Izin paket tekstur.** Layar pembukanya menyebut Kantsuna (*Remaster*) dan terjemahan penggemar. Sampai izinnya jelas,
   tekstur tidak ikut GitHub Release dan disalin manual ke SD card.
2. **Cadangan 30 fps** di adegan yang aslinya 30 fps (Fase 4). Bila tidak diinginkan, game akan melambat di adegan itu
   ketika konsol tidak sanggup 60.
