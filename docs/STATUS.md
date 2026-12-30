# Status: Kamen Rider Super Climax Heroes (Switch)

30 Desember 2026, versi 1.0 (penomoran diulang atas permintaan pemilik). Build terakhir yang dimainkan di Switch: run 7.
**Build sekarang (tekstur HD di game Mod, garis biru disembunyikan) baru diuji di PC** (ELF Switch dijalankan qemu di
WSL). NRO: `output/switch/super-climax-heroes-nx/`, SHA-256 `c25a5a46…9c3a`.

## Uji Switch: run 7, versi 1.0, handheld, clock standar, game Mod

Tanpa crash dan tanpa freeze. Suara tidak lagi terpotong (puncak 32.717 dari 32.767).

| Gejala | Sebab | Perbaikan di build sekarang |
|---|---|---|
| Garis biru putus-putus di tanah arena tebing | bawaan mod: arena 010 berisi model garis cahaya `T_stg_EffectLine_BL00_E` yang digambar tanpa blending | tekstur kosong di `textures-mod.pak` menyembunyikannya; disc tidak diubah |
| Game Mod kurang tajam | paketnya hanya 267 tekstur | tekstur yang tidak ada di paket mod diambil dari `textures.pak` (patch 0039). 3.230 tekstur tambahan; 121 nama yang ada di keduanya memakai milik mod |
| Ledakan finisher 30 fps selama sekitar 3 detik | thread game 21-30 ms per frame | **belum teratasi** |
| Profil otomatis merekam loading, bukan ledakan | pemicunya hanya jumlah frame per detik | sekarang juga melihat waktu prosesor thread game |

Diuji di PC: 267 tekstur mod sama persis dengan paket sebelumnya, dan di satu pertarungan tekstur HD yang dipakai naik dari
53 menjadi 235. Sebagian tulisan Jepang di game Mod ikut menjadi Inggris, seperti di game Original.

## Uji Switch: run 6, versi 1.0 dua game, handheld, clock standar, game Mod

Tanpa freeze dan tanpa crash baru. 247 dari 273 jendela satu detik tepat waktu.

| Gejala | Sebab | Perbaikan sesudahnya | Bukti sejauh ini |
|---|---|---|---|
| Ledakan finisher framedrop | thread game 26,5-27,6 ms per frame (terlama 33), 46-56 dari 60 frame telat; pertarungan biasa sekitar 11 ms | hitungan partikel dibagi ke tiga core (`sch_effects.cpp`) | **belum teratasi.** PC: hanya sekitar 4% lebih cepat (88 vs 92 ms per frame berat), masih dalam rentang derau |
| Detik pertama ledakan juga dibatasi GPU | 18-22 ms pada ukuran 85% lalu 60% | resolusi dinamis turun dua langkah kalau perlu (`sch_dynres.inc`) | simulasi dengan log run 6: 13 dari 16.187 frame telat |
| Suara kresek saat ledakan | jumlah semua suara melewati 16 bit dan terpotong, 3.000-10.000 sampel per detik; bukan penyangga kosong | limiter 1 ms (patch 0037) | PC: 6,1 juta sampel terpotong menjadi 0; suara pelan tidak berubah. Puncak di dalam game 32.645 dari 32.767 |

Efek tidak berkurang: memori game dihitung dengan cara lama dan cara baru lalu dibandingkan byte demi byte, 723 kali di dua
sesi yang memuat ledakan (sampai 28 kelompok partikel sekaligus): 0 beda. Gambar finisher Zolda juga lengkap.

Tekstur mod V11 yang baru sudah dipaketkan (`textures-mod.pak`, 267 tekstur, 103,6 MB, termasuk yang berformat JPG; 4 berkas
bukan tekstur dilewati). Tampil benar di PC, handheld dan docked. NRO sekarang membawa 103 shader.

### Ledakan: apa yang tersisa

Bebannya tersebar: hitungan partikel, penggambaran partikel (sekitar seperenam), dan suara (sekitar seperlima) di uji PC,
tanpa satu fungsi yang menonjol. Yang bisa dibagi ke core lain tanpa mengubah hasil hanya sebagian hitungan partikel.
Build ini merekam sendiri isi thread game selama adegan yang lambat di Switch (`logs/pcsamples*.bin`), jadi langkah berikutnya
bisa memakai angka konsol. Bacanya dengan `tools/analysis/pcprof.py` dan ELF build yang sama (`~/nx-sch/keep/v1.0-<awal SHA>.elf`).

## Uji Switch: run 5, versi 1.0, handheld, clock standar

Efek lengkap lagi. Dari 725 selang 60 frame, 669 (92%) tepat waktu, 30 telat 1-3 frame, 26 lebih parah.

| Gejala | Sebab | Perbaikan sesudahnya | Bukti di PC |
|---|---|---|---|
| Freeze 7,8 detik | layar controller sistem sesudah Joy-Con dilepas, dalam mode satu pemain | layar itu tetap ada (memang menghentikan game selama terbuka), tetapi langsung menawarkan 1-2 pemain dan mengatur keduanya (patch 0034) | PC: muncul di menu dan di tengah pertarungan, game lanjut |
| Crash (laporan Atmosphere 29 Des) | EXIT GAME di menu awal: thread pengawas dan log masih hidup saat hbloader melepas program | semua thread dihentikan; dari dalam game, sistem yang menutup proses (patch 0036) | PC: dulu 2 thread tertinggal, sekarang 0 |
| Henti 150-219 ms di pertarungan | shader dikompilasi saat pertama dipakai | dikompilasi di thread sendiri (patch 0035), dan NRO membawa 100 shader (sebelumnya 71) | PC: tercatat di log, gambar normal |
| Ledakan finisher Zolda 30 fps | GPU 17,6 ms per frame di ukuran 60%, dan thread game juga lebih dari 16,7 ms | langkah resolusi 50% (`sch_dynres.inc`), profil kompilasi dilatih dengan finisher ini | **belum teratasi di CPU.** Resolusi: hanya simulasi. Profil baru tidak mempercepat: 91 vs 90 ms per frame di qemu, kira-kira 20 ms di konsol |
| Pilih karakter dan loading: satu frame 177-362 ms | membaca dan membongkar data game | belum ada yang baru | - |

### Ledakan Zolda: apa yang tersisa

Beban thread game tersebar: efek 25%, logika game 27%, runtime 21%, model 12%, suara dan 2D 10%. Fungsi partikel terberat
(`0x801A20E0`) hanya 4,9%. Menulis ulang efek sebagai native paling banyak menghemat sekitar 10%, jadi sendirian tidak cukup
untuk 60 fps, dan kesalahan kecil bisa menghilangkan efek lagi (1.2.0). Belum dikerjakan. Log konsol berikutnya mencatat waktu
thread game yang sebenarnya (`game thread:`), dan itu yang menentukan langkahnya. Adegan ini hanya beberapa detik.

## Dua game dalam satu NRO

- START GAME membuka popup pilih game: Original (`disc/`, `textures.pak`) atau Mod (`disc-mod/`, `textures-mod.pak`). Pilihan
  terakhir diingat. `main.dol` keduanya sama persis, jadi kode terjemahannya satu
- Save dipakai bersama. Dibuktikan di PC: save buatan Mod dibuka di Original, dan save konsol dibuka di keduanya
- Pilihan tekstur HD di SETTINGS dihapus; tekstur selalu aktif
- Pembongkar arsip native diuji dengan semua `.fpk` mod: 0 beda

## Controller

Diuji di PC dalam pertarungan VS 2P: dua Joy-Con miring (dari menu awal), dua Pro Controller, dan dua pasang Joy-Con,
berganti tanpa keluar. Pukulan dan getar sampai ke pemain yang benar.

## Uji Switch: run 4, versi 1.2.0, handheld, clock standar

Tanpa crash, tetapi **hampir semua efek hilang di semua karakter**: api dan kilau jurus pamungkas, percikan pukulan, asap.

- Sebab: `Sch_FindByName` (pencari nama native, baru di 1.2.0) melompati 4 byte di belakang tiap nama, seharusnya 8 (letak
  dan ukuran). Hanya efek pertama di tiap daftar yang ditemukan: 14.000 dari 15.060 nama di disc gagal
- Perbaikan: `sch_load.cpp`. `tools/tests/unpack/run.sh` sekarang membandingkan semua 530 daftar efek di disc dengan
  algoritma asli: 0 beda. Kode 1.2.0 gagal di uji yang sama
- Dari menekan mulai sampai splash hilang: 3,2 detik (run 3: 20,2 detik)
- Henti terlama masuk pilih karakter 235 ms (run 3: 317), loading 255 ms (run 3: 393)
- Pertarungan 95 detik: 5 frame telat, semuanya di thread game. **Bukan bukti 60 fps**, karena efek yang berat tidak digambar

Gambar uji PC di 720p dan 1080p: percikan pukulan, perisai, tebasan, ledakan, *Climax Time*, dan kilatan finisher Ibuki
sudah ada lagi. Finisher Wizard belum terpotret di PC. Semua shader yang dipakai sudah dibawa NRO (71).

Satu sesi 4 menit sendirian tanpa perekaman, sampai pertarungan: tanpa crash, 1 suara putus, keluar normal. Henti saat
loading tetap sependek 1.2.0 (pilih karakter 544 ms, pertarungan 675 ms di PC; 1.1.0: 737 dan 1475 ms).

NRO 1.0: `output/switch/super-climax-heroes-nx/`, SHA-256 `0f028e98…7dc95e65`.

## Uji Switch: run 3, versi 1.1.0, handheld, clock standar

Tanpa crash. Pertarungan biasa jauh lebih stabil daripada run 2, tetapi masih ada sendatan. Rincian di
`testing_logs/run3/RINGKASAN.txt`.

| Gejala | Sebab | Perbaikan di 1.2.0 |
|---|---|---|
| Splash ke game 20,2 detik | tekstur HD dibaca sejak splash muncul (efek samping 1.1.0), daftar disc 4,8 detik, penjaga macet menulis 160 MB memori ke SD, log awal ditulis langsung. Strap dengan A otomatis hanya 3,3 detik: **bukan** penyebabnya | baca-duluan tekstur berhenti selama splash dan loading, daftar disc dibaca saat menu awal, dump memori hanya untuk log pengembang, log boot di latar belakang, VI 4x selama splash (patch 0032, `sch_splash.cpp`) |
| Jurus Wizard: GPU 26-30 ms per frame di 720p | api menutupi layar; salinan layar untuk efek kabur 4,7-7 ms | resolusi dinamis turun sampai 60% dan bereaksi dalam 2 frame berat (`sch_dynres.inc`), salinan layar 4 ketukan dan tampilan digambar shader (patch 0031) |
| Masuk pilih karakter: satu frame 317 ms | bongkar arsip `.fpk`, salin disc, cari nama, unggah tekstur | pembongkar dan pencari nama native (`sch_load.cpp`), `strcmp` per 64 byte, blok memori bersama untuk tekstur, unggah dibatasi 3 MB per frame (patch 0031/0032) |
| Layar VS / loading: henti 200-393 ms, 4 shader dikompilasi saat main | sama, ditambah shader yang belum dibawa NRO | sama, dan shader dari log konsol masuk ke `seed-shaders.pack` (71 shader) |
| Tampilan akhir 1,7 ms GPU per frame di 720p | dua salinan layar penuh lewat mesin 2D | digambar shader (`draw_picture`) |

Bukti di PC untuk 1.2.0:

- Splash: dari menekan mulai sampai splash turun sekitar 2,4 detik, strap 0,9 detik, dialog save tidak terjawab sendiri
  (dengan dan tanpa save). Waktu di konsol belum diukur
- Pembongkar native dibandingkan dengan algoritma asli pada 708 arsip (8152 isi, 729,6 MB): 0 perbedaan
  (`tools/tests/unpack/run.sh`)
- Resolusi dinamis, simulasi dengan beban run 3: 27 dari 14973 frame telat (tanpa: 480), 89% waktu di ukuran penuh
- Gambar pertarungan di 720p dan 1080p benar, termasuk efek kabur. Beban GPU tidak bisa diukur di PC
- Loading, waktu sibuk thread game dibandingkan dengan build 1.1.0 pada urutan tombol yang sama: henti terlama saat masuk
  pilih karakter 737 menjadi 480-512 ms, saat memuat pertarungan 1475 menjadi 771-927 ms (dua pengukuran), total waktu sibuk
  turun sekitar seperempat. **Sendatannya lebih pendek, belum hilang.** PC jauh lebih lambat daripada Switch, jadi yang
  berarti perbandingannya, bukan angkanya
- Ketahanan: dua sesi sekitar 5 menit dengan tombol acak (satu dengan ganti handheld/docked), tanpa crash dan tanpa macet.
  Masing-masing 1 suara putus di awal sesi (detik 35-75); build 1.1.0 yang diukur ulang juga mengalaminya sekali

NRO 1.2.0 (sudah diganti 1.0): SHA-256 `a236dc8f…0fff72fd`, 71 shader jadi, tanpa token di dalamnya.

## Uji Switch: run 2, versi 1.0.0, handheld, clock standar

Berjalan tanpa crash, tetapi 60 fps stabil belum tercapai: dari 265 selang 60 frame, hanya 24 yang tepat waktu dan 196
kehilangan 1-2 frame.

| Gejala | Sebab | Perbaikan di 1.1.0 | Bukti sejauh ini |
|---|---|---|---|
| Tekstur hijau/ungu berbintik | deko3d menumpuk mipmap di atas level 0 untuk gambar setinggi 6-8 baris blok (65 dari 3351 gambar) | patch 0027 | hitungan tata letak: 65 menjadi 0. pc-run tidak meniru tata letak GPU |
| Tersendat hampir setiap detik | thread render menulis log langsung ke SD, 13-22 ms per detik | patch 0028 | belum bisa diukur di PC |
| Lambat di jurus besar | resolusi dinamis bereaksi setelah 60 frame dan tertahan 80 detik | `sch_dynres.inc`: bereaksi dalam sekitar 8 frame, langkah baru 75%, kembali dalam 0,5 detik | simulasi dengan beban run 2 (`tools/tests/dynres`) |
| GPU terpakai 4-6,6 ms per frame untuk salinan layar | game menyalin layar tiap frame, tetapi hanya memakainya untuk efek kabur | patch 0029: ditunda sampai dipakai | gambar pertarungan di PC |
| Splash berkedip, layar strap terlihat | dua serah terima layar; splash turun begitu game menggambar | patch 0030, `sch_splash.cpp`: satu splash dari deko3d, strap dilewati otomatis | urutan boot di PC, dengan dan tanpa save |

Uji PC build 1.1.0 (NRO SHA-256 `38715204…8ea39`): dua sesi sekitar 160 detik waktu game dengan tombol acak, satu dengan save dan
ganti handheld/docked, satu tanpa save. Tanpa crash, 0 suara putus. Layar strap lewat dalam 3,3 detik, dialog save tidak
terjawab sendiri, dan salinan layar yang ditunda dibuat lagi setiap kali efeknya muncul.

## Ringkasan uji PC dan konsol

| Target | PC | Konsol |
|---|---|---|
| Boot sampai menu, pertarungan, kembali ke menu | lolos | lolos (run 2) |
| 60 fps di clock standar | thread game cukup ringan (di bawah) | pertarungan biasa membaik di 1.1.0, 1.2.0 stabil tetapi tanpa efek; 1.0 (efek lengkap) belum diuji |
| 720p / 1080p, deko3d | 1280x720 dan 1920x1080, berganti saat bermain tanpa masalah | handheld jalan, docked belum |
| 16:9 | lolos di semua layar yang dilihat | belum |
| Tekstur HD selalu menyala | lolos | jalan di 1.1.0 (65 gambar rusak di 1.0.0) |
| 2 pemain, satu Joy-Con masing-masing | lolos di VS 2P | belum |
| Getar | dikirim ke pemain yang kena pukul saja | belum dirasakan |
| Menu utama, splash, SETTINGS English/Indonesia | lolos | jalan; splash ke game 20 detik di 1.1.0 |
| Save dan load | lolos, juga sesudah dibuka ulang | belum |
| UPDATE GAME | menu dan pesan galatnya jalan | belum pernah mengunduh rilis asli |

## Beban CPU

Waktu thread game per gambar di qemu, pertarungan VS 2P Decade lawan Wizard, arena pertama:

| Build | ms per gambar |
|---|---|
| Sebelum optimasi | 65 |
| Fungsi matriks SDK sebagai NEON di dalam pemanggil (`lean/fast_mtx.h`), PGO | 28-32 |
| Build akhir, VS CPU (bukan pertarungan yang sama), perekam gambar benar-benar mati | 17-31 |

Perkiraan konsol memakai patokan Basara 2 (50-69 ms di qemu = 17,7 ms di Switch): sekitar 9 ms, di bawah batas 16,7 ms.
Ini **perkiraan**, bukan hasil ukur. Beban GPU sama sekali tidak terlihat di PC.

Satu frame selalu satu langkah logika. Kalau konsol tidak sanggup 60, game melambat. Di adegan yang aslinya 30 fps ada
pengaman: port kembali ke 30 sampai adegan itu selesai, dan mencatat `[frame]` di `boot.log`. Diuji di PC dengan menyalakan
bit 30 Hz lewat harness: beralih sesudah 4 detik, kembali ke 60 begitu bitnya mati. Hitungan ronde berjalan sama cepat di
kedua mode (8 angka dalam 8 detik).

## Ketahanan dan cakupan

- Dua sesi 11 menit waktu game (VS CPU dan tag) dengan tombol acak: tanpa crash, tanpa macet, 0 suara putus, memori
  berhenti naik di sekitar 1,26 GB
- Pertarungan acak beruntun: tanpa crash. Seluruh uji memuat 39 dari 67 folder karakter dan 12 dari 16 arena
- NRO membawa 71 shader jadi, jadi tidak ada kompilasi saat main di uji akhir. Kombinasi yang belum pernah ditemui masih
  dikompilasi di konsol dan bisa terasa sebagai sendatan singkat, sekali saja

Log dan gambar: `testing_logs/run1/`.

## Kesalahan yang ditemukan dan diperbaiki

| Gejala | Sebab | Perbaikan |
|---|---|---|
| Layar 2D hitam | `GXSetCurrentMtx(60)` (matriks identitas) diabaikan toolkit | patch 0025 |
| Lapisan menu hilang | alpha tujuan 0 dipakai saat EFB tidak punya alpha | patch 0025 |
| "Tidak ada save" sesudah save dibuat | `ISFS_ReadDir` pada berkas menjawab -106, seharusnya -101 | libwii-nx 0001 |
| Boot berputar selamanya | `PADRead` menjawab "masih transfer" terus-menerus | `sch_wpad.cpp` |
| Satu Joy-Con tidak bisa bergerak di pertarungan | game bergerak dengan D-pad, stik untuk Battle Style | patch 0026, `WiinxPortSticks` |
| Log menulis dua baris per frame selama tombol ditahan | ingatan tombol terakhir dipakai bersama semua channel | libwii-nx 0002 |
| Ikon tombol Xbox di layar | gambar bawaan paket tekstur | `tools/switch-buttons.py` |
| Gambar hanya mengisi 2/3 layar (saat mengembangkan 1.2.0, belum dirilis) | ukuran EFB yang dipakai dianggap ukuran teksturnya | `Texture::image_width/height` (patch 0031) |

## Yang perlu dilihat di uji Switch berikutnya

1. Buka dari Homebrew Menu dengan menahan **R** pada sebuah game (bukan Album).
2. SETTINGS → GAME → *FPS display* → *Statistics*.
3. Catat berapa lama dari menekan mulai sampai layar save.
4. Buka Original dan Mod bergantian; save harus sama di keduanya.
5. Finisher Zolda (x saat gauge penuh): lihat FPS dan gambarnya.
6. Lepas Joy-Con saat bermain: layar controller muncul. Coba dua Joy-Con miring, lalu dua Pro Controller, dengan getarnya.
7. EXIT GAME di menu awal, dan keluar dari dalam game: tidak boleh ada layar error.
8. Dengarkan ledakan finisher: tidak boleh ada kresek.
9. Salin `logs/` (termasuk `pcsamples*.bin`), `screenshots/`, dan `cache/shaders.pack` ke `testing_logs/run8/`.

Baris log yang dicari: `gx-late` (frame telat dan penyebabnya), `gx-lazycopy`, `dynamic resolution`, `time: last 60 frames`, `gx-native: gpu:`, `gx-hd:`, `[frame]`, `[splash]`, `[audio] underruns`, `game thread:` (waktu prosesor thread game per frame), `shader compiled beside the game`.

## Masih terbuka

- Mode 30 Hz asli belum pernah muncul sendiri di uji PC, termasuk saat memanggil partner tag
- 28 folder karakter dan 4 arena belum pernah dimuat, dan belum ada mode yang dimainkan sampai tamat
- Garis hitam tipis di atas dan bawah layar VS digambar oleh game sendiri; belum dibandingkan dengan Dolphin
- Warna dan efek belum dibandingkan dengan Dolphin
- Strip "B Cancel" di layar daftar jurus masih gambar tombol Xbox (tekstur belum diganti)
- Izin paket tekstur (Kantsuna, terjemahan penggemar) belum jelas: jangan ikut dirilis
