# Kamen Rider Super Climax Heroes (port Switch)

Static recompilation game Wii `SKHJAF` (NTSC-J) ke Switch `.nro`, author Javscode, memakai toolkit nx-mod
(libdol-nx + libwii-nx). Pengguna berbahasa Indonesia; jawab dalam bahasa Indonesia.

**Status:** lihat centang di `PLAN.md` dan ringkasan uji terakhir di `docs/STATUS.md`. Perbarui keduanya setiap kali sebuah
fase selesai atau hasil uji baru masuk.

## Target yang tidak boleh dikorbankan
- 60 fps di clock standar (CPU 1020 MHz, GPU 307 MHz handheld / 768 MHz docked), tanpa overclock
- 720p handheld, 1080p docked, renderer **deko3d**
- 16:9 di semua layar; karakter dan HUD tidak gepeng
- Tekstur HD selalu aktif (tanpa pilihan mati)
- 2 pemain: satu Joy-Con miring per pemain, dua Pro Controller, atau dua pasang Joy-Con, dengan getar
- Dua game (Original dan Mod) dalam satu NRO, save dipakai bersama

## Aturan
- Repo GitHub `aryajf/super-climax-heroes-nx` private. Commit atau push hanya kalau diminta.
- Jangan pernah commit ISO, isi disc, `MODS/`, `TEXTURES_HD/` atau hasil konversinya, kode hasil terjemahan, `output/`, atau
  `*.nro`. `.gitignore` sudah menutup semuanya; periksa `git status` sebelum `git add`.
- NRO memuat kode terjemahan dari disc: lampirkan hanya ke release di repo private. Tekstur tidak ikut release.
- Token GitHub hanya ada di `update.ini` di SD card. Jangan ditanam di NRO, log, atau arsip.
- ISO hanya dibaca. Jangan membacanya utuh ke konteks; ambil offset tertentu saja.
- `D:\basara-2-nx` dan `D:\kamen-rider-ryuki-nx` hanya referensi: jangan diubah, salin yang diperlukan.
- Di WSL, `~/nx` milik Basara 3 dan `~/nx-b2` milik Basara 2. Projek ini memakai `~/nx-sch`.
- Jangan menulis ke Switch pengguna tanpa diminta.
- Bedakan hasil uji PC dan hasil uji Switch. Jangan menyebut 60 fps tercapai tanpa log dari konsol.

## Folder
- `output/switch/super-climax-heroes-nx/`: hasil akhir, siap disalin ke SD card (termasuk `disc/` dan `disc-mod/`)
- `testing_logs/runN/`: satu folder per uji: log, screenshot, dan `RINGKASAN.txt` (versi, perangkat, clock, hasil)
- `assets/`: gambar menu dan splashscreen. `*-reference.png` adalah contoh tampilan akhir, bukan aset
- `TEXTURES_HD/`: paket tekstur asli format Dolphin, jangan diubah
- `switch/super-climax-heroes-nx/`: proyek port. `native/sch_*.cpp` kode kita, `bindings.manual.json` binding yang dicari
  manual, `globals.json` alamat variabel SDK. Disalin ke `~/nx-sch/super-climax-heroes-nx` oleh `tools/build.sh`
- `patches/libdol-nx/`: semua perubahan toolkit. 0001-0022 dari Basara, 0023 dan seterusnya milik projek ini.
  `patches/libwii-nx/`: sama, untuk libwii-nx. Mengubah toolkit di `~/nx-sch` berarti patch-nya harus diperbarui juga,
  lalu diuji dengan menerapkan seluruh seri pada clone bersih

## Fakta teknis
Terbukti dari `main.dol` (SHA-256 `283f6fba…e684`):
- Entry `0x80006310`, r13 `0x80440A80`, r2 `0x804421E0`. Tidak ada REL
- SDK 11 Des 2009, NW4R 2 Apr 2009 (G3D, LYT, SND, EF). `wiinx-scan`: 346 binding, 78 tidak ditemukan
- Pewaktu frame: akhir frame `0x8012C0A4`, tunggu retrace `0x8012C030`
- Mode frame rate di `0x80439624` (r13 − 29788): bit `0x1` = 30 Hz, bit `0x2` = paksa 60 Hz. Bit `0x4` sampai `0x20` adalah
  permintaan yang baru diterapkan di `0x8012BCF0`
- `0x8012B908(r3)` meminta 30 Hz, `0x8012B924(r3)` meminta paksa 60, `0x8012B940` = "sedang 30 Hz?"
- Skala waktu 1,0 atau 2,0 dipilih di `0x80123F0C`. Pemicu 30 Hz: hitungan di +1220 ≥ 4 (`0x800F1FF4`), atau skrip acara
  (`0x8014DCA8`)
- Aspek: `SCGetAspectRatio` (`0x80288540`) dipanggil sekali di `0x8012D27C`, lebar VI 686 atau 640 di `0x8012D4B4`
- Getar: `0x8013409C` memulai (r3 pemain, r5 lama), `0x802982C0` = `WPADControlMotor` (r3 channel, r4 nyala/mati).
  Status input per pemain di `0x80386FE8` + 972 × pemain; tipe di +8: 1 Wii Remote, 2 Nunchuk, 3 Classic, 7 GameCube
- Scheduler OS: run queue `0x804287F0`, thread bawaan `0x804284D8`, `load_context` `0x8027A280`

- Pembungkus thread SDK memakai LR `0x80003188`; `sch_game.cpp` menangkap kembalinya thread di situ
- Tombol: a = lanjut/jurus khusus, x = Rider Finale saat gauge penuh, b = kembali/serangan kuat, y = serangan ringan, R = lompat, ZL = Rider Arts,
  ZR = Rider Cancel, L + R = Rider Counter. L sendiri tidak berefek di pertarungan biasa
- Option Mode → 操作タイプ設定: Tipe A (bawaan) D-pad bergerak dan stik kiri Battle Style, Tipe B sebaliknya. Port
  mengirim stik kiri sebagai D-pad dan stik kanan sebagai stik kiri (`WiinxPortSticks`, patch 0026); satu Joy-Con: SL + stik
- Hash `TEXTURES_HD/` cocok dengan disc ini, dan Classic Controller didukung penuh
- Satu frame = satu langkah logika. Frame yang lewat satu retrace membuat game melambat, bukan melompat. `sch_frame.cpp`
  kembali ke 30 Hz di adegan yang aslinya 30 Hz kalau 60 tidak tercapai
- Layar strap Wii: dimulai saat `fpack/2d/strap/` dibaca, selesai saat `fpack/2d/saveload/` dibaca. Tombol a melewatinya,
  kalau tidak sekitar 22 detik. `sch_splash.cpp` menekan a hanya di antara keduanya, supaya dialog save tidak terjawab
- Setiap frame pertarungan menyalin layar ke `0x92302460` (320x240). Efek kabur menggambar salinan frame **sebelumnya**
- Save: `nand/title/00010004/534b484a/data/{banner,backup}.bin`
- Pembongkar arsip `.fpk` (LZ77): `0x8012910C(tujuan, asal, ukuran terkemas, ukuran asli)`. Pencari berkas menurut nama di
  daftar arsip: `0x801A4100` dan `0x801A42F0`. Ketiganya diganti versi native di `sch_load.cpp`.
  Isi daftar (REFF/REFT): u16 panjang, nama, u32 letak, u32 ukuran

Dugaan yang belum dibuktikan:
- Hitungan di +1220 adalah jumlah karakter aktif
- Semua logika game mengikuti skala waktu, sehingga paksa 60 aman

- Gauge tanpa batas untuk uji finisher: Training → jeda → トレーニング設定 → *Rider Arts Recovery* On, lalu x. Finisher Zolda
  (56 pukulan) adalah adegan terberat yang diketahui
- `main.dol` Mod sama persis dengan yang asli; yang berbeda hanya isi disc. Game dipilih di `kGames[]` (`sch_portmenu.cpp`),
  folder dan paketnya diteruskan ke toolkit lewat `WiinxTexturePackName` (patch 0033)

## Jebakan
- Thread yang masih hidup saat program kembali ke hbloader membuat crash (uji 5). Keluar dari menu awal harus menghentikan
  semua thread; sesudah game mulai, `__nx_applet_exit_mode = 1` meminta sistem menutup proses (patch 0036). pc-run melaporkan
  `GAGAL keluar` bila ini rusak.
- Shader yang belum ada dikompilasi di thread sendiri (patch 0035): gambar transparan dilewati beberapa frame, gambar lain
  tetap menunggu.
- 16:9 sudah ada di game. Jangan memasang pengubah matriks ×0,75 dari Basara di atasnya: gambar menyempit dua kali.
- `assets/logo.png` dan `cover-art.png` sebenarnya WebP; ubah dulu sebelum dibaca alat yang hanya menerima PNG.
- Tekstur HD: `textures.pak` (BC7, dibuat `tools/build-textures.sh`) dibaca `custom_textures_switch.cpp` (patch 0023).
  Formatnya ada di kepala `tools/hdpack/hdpack.cpp`; ubah keduanya bersamaan.
- Getar: game melewati Classic Controller dan `WPADControlMotor_HLE` kosong. Keduanya ditangani `sch_rumble.cpp`. Jangan
  mengubah tipe perangkat di +8, karena pembacaan tombol bergantung padanya.
- Native `basara2_*` penuh alamat khusus Basara. Salin hanya menu, splash, updater, dan input.
- Binding manual hanya untuk fungsi yang terbukti menyentuh hardware. Di Basara, `DVDInit` native merusak pembacaan disc.
- Save di Basara gagal karena `nand.s_homeDir` dan `nand.s_currentDir` tidak ada di `globals.json`. Periksa sejak awal.
- Jangan memanggil layanan clock (`sysclk`, `hocclk`) dari game: di Basara boot jadi layar hitam.
- `GXSetCurrentMtx(60)` adalah matriks identitas. Tanpa patch 0025 layar 2D hitam, juga di konsol.
- `GXSetDstAlpha` hanya berlaku pada EFB yang punya alpha dan saat tulis alpha menyala (patch 0025).
- `ISFS_ReadDir` pada sebuah berkas harus menjawab -101, bukan -106; kalau tidak, save dianggap tidak ada (libwii-nx 0001).
- `PADRead` harus menjawab "tidak ada controller" (-1); -3 membuat boot berputar selamanya (`sch_wpad.cpp`).
- Mengubah `lean/*.h` atau `tools/lean-shards.py` mengompilasi ulang semua shard (sekitar 45 menit).
- Gambar tombol di paket tekstur aslinya tombol Xbox; `tools/switch-buttons.py` menggantinya dengan tombol Switch.
- deko3d menumpuk mipmap di atas level 0 untuk gambar bermipmap setinggi 6-8 baris blok (patch 0027). pc-run tidak meniru
  tata letak gambar GPU, jadi kerusakan seperti itu hanya tampak di konsol; `tools/tests/image-layout/` menghitungnya.
- Tekstur HD tidak boleh dibaca di latar belakang selama splash atau loading: itu merebut SD dan CPU dari game
  (`SchDiscBusy()`). Di 1.1.0 inilah yang membuat splash 20 detik.
- Satu blok memori GPU per tekstur itu lambat; tekstur kecil memakai blok bersama (`ImagePool`, patch 0031). Salinan layar
  penuh lewat mesin 2D memakan 0,86 ms di 720p, jadi dipakai shader (`draw_picture`).
- Selama splash VI berjalan 4x (`WiinxViSpeed`, patch 0032) dan harus kembali ke 1 begitu strap selesai.
- `Texture::width/height` bisa berisi bagian yang dipakai (1280x720 dari EFB 1920x1080). Koordinat tekstur dihitung dari
  `image_width/height`.
- Video dan screenshot game ini ada di folder album "1-2-Switch", bercampur dengan homebrew lain.
- Jangan menulis ke `stderr` dari thread game atau render saat bermain: itu `console.log` di SD, 1-2 ms per baris.
- Penghitung waktu GPU di pc-run berisi angka acak. Beban GPU hanya bisa dibaca dari log konsol.
- `clock_gettime` libnx menambahkan detik RTC; jangan dibandingkan langsung dengan `CNTPCT_EL0`.
- `/tmp` di WSL hilang saat WSL berhenti. Simpan hasil kerja di `~/nx-sch`.
- Setiap fungsi game yang diganti versi native harus diuji terhadap kode aslinya dengan semua data dari disc sebelum
  dirilis, dan gambar efeknya dibandingkan dengan build sebelumnya. Di 1.2.0 satu langkah 4 byte yang salah
  menghilangkan 93% efek tanpa satu pun galat di log; tandanya hanya jumlah draw per frame yang turun.
- `std::thread::detach()` tidak didukung libnx: melempar galat dan program berhenti dengan `std::terminate`. Simpan objek
  thread-nya.
- Jumlah semua suara bisa melewati 16 bit saat ledakan (suara kresek). Ditangani limiter di `ax_limiter.h` (patch 0037),
  bukan dengan mengecilkan volume.
- Adegan lambat di konsol direkam sendiri ke `logs/pcsamples*.bin`; dibaca `tools/analysis/pcprof.py` dengan ELF build yang
  sama. Simpan ELF tiap build yang dikirim di `~/nx-sch/keep/`.
- Game Mod membaca `textures-mod.pak` dulu, lalu `textures.pak` untuk yang tidak ada di sana (patch 0039). Tekstur mod
  tidak boleh tertimpa.
- Arena 010 di disc mod diganti pembuat mod. Garis birunya disembunyikan tekstur kosong dari `tools/build-textures.sh`.
- Nomor versi diulang ke 1.0 (`nro.ini`); tag rilisnya harus `v1.0`, karena updater membandingkan teksnya persis.

## Referensi di D:\basara-2-nx
- `docs/STATUS.md`: riwayat masalah per uji. Cari gejalanya di sini sebelum menyelidiki dari nol
- `patches/libdol-nx/`: patch toolkit, diterapkan berurutan
- `tools/build-basara.sh`, `extract-disc.ps1`, `setup-wsl.sh`: contoh alur build
- `tools/analysis/`: disassembly, xref, dan profil; `tools/tests/pc-run/`: menjalankan ELF Switch di PC lewat qemu
- DolphinTool: `output/dolphin/Dolphin-x64/`
- Konversi tekstur BC7: `D:\kamen-rider-ryuki-nx\tools\hdpack`

## Perintah
Dari Windows: `MSYS_NO_PATHCONV=1 wsl -d Ubuntu --exec bash -c '...'`. Paling banyak 6 job kompilasi (WSL 11 GB RAM).
Tanpa `MSYS_NO_PATHCONV=1`, Git Bash merusak jalur `/mnt/...`.

- Build penuh dan susun kartu SD: `tools/build.sh --stage output`. Penuh sekitar 1 jam; hanya native berubah: beberapa menit
- Tanpa menerjemahkan ulang: tambah `--skip-translate`. **Wajib terjemahkan ulang** bila ada `PPC_NATIVE_OVERRIDE` baru
  atau `bindings.manual.json` berubah
- Gambar menu, splash, ikon, font: `tools/make-art.py` (dijalankan build bila bahannya berubah)
- Uji di PC: `tools/tests/pc-run/session.sh NAMA BERKAS_TOMBOL [detik]`. Hasil di `~/nx-sch/runs/NAMA`
  - Gambar game: `PCRUN_SHOTS=1` dan perintah `shot BERKAS`, lalu `shot2png.sh` (digambar ulang dengan OpenGL)
  - Mencari kesalahan: `calls`, `trace`, `peek`, `poke`, `ram`, `guest`; daftar lengkap di kepala `pcrun.cpp`
  - Beban CPU: `sample DETIK BERKAS` (`sample&` = tanpa menunggu), lalu `samples.py BERKAS`. Ukur tanpa `PCRUN_SHOTS`. Patokan dari Basara: waktu
    thread game di qemu kira-kira 3,4 kali waktu di konsol
  - Mengubah variabel port: `set NAMA NILAI` (nama berawalan `g_sch`). Jumlah panggilan per frame: `PCRUN_COUNTS=BERKAS`
    dengan `PCRUN_CALLS=8012C0A4,...`
  - Partikel tiga core (`sch_effects.cpp`): `set g_schFxCheck N` membandingkan N kali dengan cara asli, harus 0 beda;
    `set g_schFxSerial 1` memakai cara asli
  - Docked: `PCRUN_DOCKED=1` atau perintah `dock on|off`
- Shader bawaan NRO: `cache/shaders.pack` dari sesi `PCRUN_SHOTS=1` hanya berisi teks. Ubah dulu dengan
  `PCRUN_UAM=KELUARAN,PAKET,PAKET...` (kepala `CompilePacks` di `pcrun.cpp`), lalu `tools/merge-shader-packs.py` ke
  `switch/super-climax-heroes-nx/seed-shaders.pack`, lalu build
- Uji fungsi matriks NEON: `tools/tests/fast-mtx/run.sh`
- Uji pembongkar arsip native terhadap algoritma aslinya, semua `.fpk` di disc: `tools/tests/unpack/run.sh`
- Uji resolusi dinamis: `tools/tests/dynres/dynres.cpp [boot.log]`; tata letak tekstur: `tools/tests/image-layout/`
- PGO: `tools/build.sh --profile-build`, mainkan di pc-run dan tulis `profile ~/nx-sch/super-climax-heroes-nx/profile`,
  lalu build biasa
