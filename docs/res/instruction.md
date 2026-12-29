# Development and Contribution Guide

Dokumen ini menjelaskan cara membangun, menjalankan, memahami proyek, dan berkontribusi pada Rupa.

## 1. Memulai

Clone repository Rupa dan masuk ke root project. Dari sana, jalur utama untuk development adalah `satria` dengan konfigurasi `WsBuildfile` — workspace berisi proyek `core` (compiler + CLI), `bade` (runtime native C), `modules` (modul Rupa yang dikemas ke binary), dan `codegen` (backend native + WASM). Registry module terpisah ada di [aidomx/rupamod](https://github.com/aidomx/rupamod) dan tidak ikut binary.

satria wajib terpasang sebelum build:

```bash
curl -fsSL https://raw.githubusercontent.com/aidomx/satria/main/install.sh | sh
```

Atau kunjungi reponya untuk build dari source: `https://github.com/aidomx/satria`

Build dalam mode development:

```bash
satria
```

Binary hasil build berada di:

```rupa
bin/rupa
```

Jalankan Rupa dengan:

```bash
./bin/rupa
```

Untuk melihat command yang tersedia:

```bash
./bin/rupa --help
```

Seluruh konfigurasi build — compiler, flags, header, library, output, hingga embedded modules — dibaca dari `WsBuildfile` di root project.

## 2. Syarat yang diperlukan

### Wajib

- satria (lihat [getting-started](guide/getting-started) untuk cara install)
- Compiler C yang kompatibel, umumnya `cl`, `gcc` atau `clang`
- Utilitas dasar sistem Linux/POSIX

### Disarankan untuk development

- `clangd` untuk tooling editor
- `gdb`, `valgrind` untuk debugging

Contoh pada Debian:

```bash
sudo apt update
sudo apt install build-essential clangd gdb valgrind
```

Sesuaikan nama paket dengan distribusi atau environment yang digunakan.

## 3. Cara build dan test

Build development:

```bash
satria
```

Jalankan test:

```bash
./bin/rupa test
```

Test kategori lain:

```bash
./bin/rupa test ast      # struktur AST
./bin/rupa test exec     # execution tests
./bin/rupa test repl     # semantik REPL (state lintas baris)
./bin/rupa test fmt      # formatter
```

Daftar file test dan seleksi per nomor:

```bash
./bin/rupa test --all            # jalankan semua kategori test
./bin/rupa test --list           # semua tests/**/*.rp
./bin/rupa test --list ast       # hanya tests/ast/*.rp
./bin/rupa test --select 1,3     # filter dari tests/syntax/*.rp
```

Bentuk pendek yang setara:

```bash
./bin/rupa -t syntax 1
./bin/rupa -t ast
./bin/rupa -l
./bin/rupa -lt ast
```

Rincian lengkap: `./bin/rupa help test`.

Disassembler IR (lihat struktur opcode hasil rewrite):

```bash
./bin/rupa ir file.rp
```

Profiler runtime per stage (cache/load/lexer/parser/rewrite/execute):

```bash
./bin/rupa profile file.rp
```

Analisis duplikasi pekerjaan lintas file + saran perbaikan (pindai
file .rp rekursif dari direktori sekarang atau root yang diberikan):

```bash
./bin/rupa profile --optimizer [root]
```

Laporan cache in-process dan pembersihannya:

```bash
./bin/rupa profile --cache    # daftar cache + hit/miss
./bin/rupa profile --clean    # reset semua cache in-process
```

Cache rupa hidup selama proses (pipeline AST+IR, pool canonical,
FileCache, module cache) — `--cache` paling berguna pada proses
berumur panjang (REPL, dev server, test multi-grup).

Jika ingin melakukan perubahan pada compiler atau syntax, jalankan test setelah perubahan dibuat.

Untuk perubahan yang lebih besar, gunakan urutan sederhana:

```rupa
ubah source
   ↓
build
   ↓
test
   ↓
jalankan contoh secara langsung bila diperlukan
```

Jangan hanya menganggap perubahan benar karena project berhasil dikompilasi. Build yang sukses tidak selalu berarti perilaku bahasa sudah benar.

## 4. Memahami struktur project

Struktur direktori dan tanggung jawab setiap bagian project dijelaskan di:

[structure.md](structure.md)

Baca dokumen tersebut sebelum memindahkan file, membuat modul baru, atau mengubah batas tanggung jawab antar bagian sistem.

Secara umum, Rupa terdiri dari beberapa alur utama:

```rupa
Source / REPL
      ↓
Lexer
      ↓
Processor
      ↓
Token
      ↓
Parser
      ↓
AST
      ↓
Runtime
```

Setiap bagian memiliki tanggung jawab sendiri. Perubahan pada satu tahap tidak selalu harus menyebabkan perubahan pada seluruh tahap.

## 5. Memahami dan menulis syntax Rupa

Dokumentasi syntax ditujukan dari sudut pandang pengguna bahasa.

Mulai dari:

[syntax/](syntax/)

Setiap dokumen syntax berfokus pada tiga hal:

1. Apa yang bisa ditulis?
2. Kapan digunakan?
3. Apa hasilnya?

Contohnya:

```rupa
docs/res/syntax/
├── assignment.md
├── function.md
├── if.md
├── loop.md
├── object.md
└── ...
```

Jika ingin memahami bagaimana syntax tersebut dibentuk oleh sistem, bagaimana parser membaca construct, atau bagaimana bentuk AST-nya, lihat:

[grammar/](grammar/)

Pembagiannya adalah:

```rupa
docs/res/syntax/
└── Perspektif pengguna bahasa

docs/res/grammar/
└── Perspektif desain bahasa dan sistem
```

Jangan menggunakan implementasi C sebagai satu-satunya acuan untuk menentukan syntax resmi. Syntax yang didukung dan cara penggunaannya harus memiliki acuan di dokumentasi syntax.

## 6. Sistem memori dan GC

Rupa memiliki sistem pengelolaan memori terpusat melalui `GarbageCollector`.

GC Rupa bekerja sebagai **registry alokasi + collector mark-sweep
konservatif**. Pointer yang dialokasikan lewat API GC dicatat bersama
ukuran, jumlah elemen, dan tipe elemennya. Saat collection, collector
memindai stack/register/segmen data, menandai blok registry yang masih
terjangkau, lalu menyapu sisanya. Program Rupa tidak punya `free` manual.

Alur sederhananya:

```rupa
gcinit()
   ↓
alokasi melalui API GC (registry: size, elemen, tipe)
   ↓
runtime menggunakan pointer
   ↓
collector: mark root (stack/data) → sweep blok tak bertanda
   ↓
gcclean()
   ↓
seluruh pointer terdaftar dibersihkan
```

API utama:

```c
gcinit(capacity);              // Membuat konteks GC

gcmall(size);                  // malloc + register ke GC
gccalloc(count, size);         // calloc-like + register
gcrealloc(ptr, size);          // realloc sambil memperbarui registry
gcresize(ptr, old, new);       // resize + zero-initialize bagian baru

gcstrdup(str);                 // duplicate string yang dikelola GC
gcstrndup(str, n);             // duplicate string dengan panjang tertentu
gcarray(ptr, count, size);     // semantik reallocarray (NULL jika overflow)
gcset(dest, value, n);         // memset-like pada blok yang ada (gc_extra.c)

gcreg(ptr);                    // register pointer
gcremove(ptr);                 // hapus dari registry tanpa free
gcfree(ptr);                   // free pointer dan hapus dari registry
gcfind(ptr);                   // mencari pointer di registry

gccollect();                   // jalankan mark-sweep sekali (bila aktif)
gcsetcollect(on);              // aktif/nonaktifkan collector otomatis
gcsuspend(delta);              // tahan collection selama thread lain aktif

gcclean();                     // membersihkan seluruh pointer terdaftar
```

`RUPA_GC=0` mematikan collector untuk debugging alokasi mentah; buffer
kerja native (mis. render `.rpx`) memakai `malloc`/`free` sendiri dan
hanya hasil akhirnya masuk arena GC.

### Ownership

Aturan pentingnya adalah memahami siapa yang memiliki pointer.

Jika memori dibuat dengan:

```c
void *data = gcmall(size);
```

pointer tersebut telah terdaftar pada GC. Jangan memperlakukannya sebagai alokasi biasa tanpa memperhatikan registry.

Khusus saat ukuran pointer berubah, gunakan:

```c
data = gcrealloc(data, new_size);
```

bukan langsung:

```c
data = realloc(data, new_size);
```

Alasannya, `realloc()` dapat menghasilkan alamat baru. Jika registry GC masih menyimpan alamat lama, registry dan pointer aktual akan tidak sinkron.

`gcrealloc()` memperbarui pointer di registry ketika alamat berubah.

### Pembersihan manual

Jika sebuah alokasi ingin dibersihkan sebelum seluruh runtime selesai:

```c
gcfree(data);
```

Jika pointer tidak lagi ingin dikelola GC tetapi tidak ingin langsung dibebaskan:

```c
gcremove(data);
```

Setelah pointer dihapus dari registry, ownership-nya harus ditangani oleh bagian lain. Jangan membiarkan pointer kehilangan pemilik yang jelas.

### Prinsip kontribusi untuk memori

Sebelum menambahkan `malloc()`, `calloc()`, `realloc()`, atau `free()`, tanyakan:

- Siapa pemilik memori ini?
- Berapa lama memori harus hidup?
- Apakah memori ini harus terdaftar pada GC?
- Siapa yang membebaskannya?
- Apakah pointer dapat berubah alamat?

Jangan mencampur alokasi biasa dan alokasi yang dikelola GC tanpa memahami ownership-nya.

## 7. Cara berkontribusi

Sebelum mengubah kode, tentukan terlebih dahulu masalah dan tahap sistem yang benar-benar terkait.

Contoh:

```rupa
Syntax
  ↓
docs/res/syntax/
  ↓
Lexer / Processor
  ↓
Token
  ↓
Parser / AST
  ↓
Runtime
```

Tidak semua perubahan harus melewati seluruh jalur tersebut.

### Perubahan syntax

Jika ingin menambah atau mengubah syntax:

1. Baca `docs/res/syntax/*.md`.
2. Tentukan perilaku yang ingin didukung pengguna.
3. Periksa `docs/res/grammar/*.md` untuk dampaknya terhadap grammar dan sistem.
4. Ubah implementasi di `core/` (atau `bade/`/`modules/` bila modul).
5. Tambahkan atau perbarui test.
6. Jalankan build (`satria`) dan test (`./bin/rupa test`).
7. Perbarui dokumentasi jika syntax resmi berubah.

### Perubahan internal

Untuk perubahan lexer, parser, AST, runtime, atau modul internal:

1. Pahami alur data dan context yang sudah ada.
2. Temukan titik ownership dan tanggung jawab modul.
3. Ubah bagian yang relevan terlebih dahulu.
4. Hindari merombak bagian lain tanpa kebutuhan yang jelas.
5. Build (`satria`) dan test (`./bin/rupa test`) setelah perubahan.

Struktur project yang ada lebih penting daripada memaksakan pola umum dari project lain. Perubahan struktur harus dilakukan karena memang menyelesaikan masalah arsitektur, bukan hanya karena terlihat lebih familiar.

## 8. Sebelum mengirim perubahan

Minimal lakukan:

```bash
satria
./bin/rupa test
```

Kemudian pastikan:

1. Build berhasil.
2. Test terkait berhasil.
3. Perubahan menghasilkan perilaku yang memang diinginkan.
4. Context tidak bocor ke input atau construct berikutnya.
5. Ownership memori tetap jelas.
6. Dokumentasi diperbarui jika perilaku resmi berubah.
7. Perubahan tidak mencampurkan masalah yang tidak berkaitan.

## 9. Titik awal

| Jenis pekerjaan                | Mulai dari                              |
| ------------------------------ | --------------------------------------- |
| Memahami project               | `structure.md`                          |
| Memahami syntax                | `syntax/*.md`                           |
| Memahami grammar dan sistem    | `grammar/*.md`                          |
| Mengubah lexer                 | `core/src/compiler/lexer/`              |
| Mengubah parser atau AST       | `core/src/compiler/parser/`             |
| Mengubah token                 | `core/src/compiler/parser/token/`       |
| Mengubah runtime               | `core/src/runtime/`                     |
| Mengubah GC                    | `core/src/runtime/gc/` + `include/runtime/gc/` |
| Mengubah build                 | `WsBuildfile` (workspace satria)         |
| Menambah atau memperbarui test | `tests/`                                |

Jika tidak yakin harus mulai dari mana, mulai dari dokumentasi terlebih dahulu. Pahami apa yang seharusnya dilakukan sistem sebelum mengubah bagaimana sistem melakukannya.
