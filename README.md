<p align="center">
  <img src="rupa_logo.webp" alt="Rupa logo" width="320">
</p>

# Memulai dengan Rupa

[![Docs](https://img.shields.io/badge/docs-rupa-blue)](https://aidomx.github.io/rupa/)
[![Language](https://img.shields.io/badge/language-C-blue)](https://github.com/aidomx/rupa)
[![Build Tool](https://img.shields.io/badge/build-satria-orange)](https://github.com/aidomx/satria)

Rupa adalah bahasa pemrograman _general-purpose_ yang dapat digunakan untuk berbagai kebutuhan.

Panduan ini akan membawamu dari nol sampai menjalankan program Rupa pertamamu — install `satria`, build dari source, sampai menulis kode. Butuh referensi lengkap? Kunjungi **[dokumentasi resmi Rupa](https://aidomx.github.io/rupa/)**.

### Catatan
Panduan masih ditulis dalam bahasa `Indonesia`, dukungan untuk bahasa lain akan menyusul.

---

## Install satria

Rupa dibangun menggunakan [satria](https://github.com/aidomx/satria) — build tool berbasis konfigurasi `Satriafile`. satria wajib terpasang sebelum build:

```bash
curl -fsSL https://raw.githubusercontent.com/aidomx/satria/main/install.sh | sh
```

Atau kunjungi reponya untuk build dari source:

```text
https://github.com/aidomx/satria
```

Verifikasi instalasi:

```bash
satria --version
```

## Syarat

### Wajib

- satria (lihat langkah di atas)
- Compiler C yang kompatibel, umumnya `gcc` atau `clang`
- Utilitas dasar sistem Linux/POSIX

### Disarankan untuk development

- `gdb` untuk debugging

Contoh pada Debian/Ubuntu:

```bash
sudo apt update
sudo apt install build-essential libssl-dev gdb
```

## Library yang digunakan

Proses link yang dijalankan satria (sesuai `Satriafile or Satriafile`) menggunakan empat library sistem:

| Library                                  | Fungsi                                                                    |
| ---------------------------------------- | ------------------------------------------------------------------------- |
| `libm` (`lm`)                            | Fungsi matematika C (`sqrt`, `pow`, `sin`, `cos`) — dipakai module `math` |
| `libpthread` (`pthread`)                 | Thread POSIX — dipakai module `thread`, async/event loop, dan GC lock     |
| `libssl` + `libcrypto` (`ssl`, `crypto`) | OpenSSL — dipakai module `crypto` (hash, base64) dan `http`/`net` (TLS)   |

> ️ `libssl-dev` **wajib** terpasang sebelum build; tanpa itu link akan gagal. Contoh di atas sudah menyertakannya.

Selain library sistem, build juga meng-embed modul Rupa ke binary: seluruh file `modules/**/*.rp` diarsipkan oleh satria (`mod.archive` pada `Satriafile`) ke `~/.rupa/rupa_modules.tar`, lalu arsip itu di-embed ke library `bade` dan di-link bersama binary — jadi `import ... from rupa` langsung bekerja tanpa file eksternal. Semua modul berada di satu tempat, `~/.rupa` (`%USERPROFILE%/.rupa` di Windows); `bade list`, `bade add`, dan `bade remove` mengelola arsip yang sama. Cache turunan `~/.rupa/extracted` dapat dibersihkan dengan `bade cache --clean` (arsip dan paket tetap aman); `bade cache --clean --all` mereset arsip modul ke arsip embedded dan ikut menghapus paket hasil `bade add`.

`modules/` hanya berisi modul yang ikut binary. Registry module terpisah ada di
[aidomx/rupamod](https://github.com/aidomx/rupamod): isinya bisa bertambah,
misalnya `phpmyadmin` atau `pq-client`, tanpa menambah ukuran binary. Build
hanya membaca `modules/`, jadi perubahan di repo `rupamod` tidak masuk
`rupa_modules.tar`.

## Build dari source

Clone repository dan masuk ke root project:

```bash
git clone https://github.com/aidomx/rupa.git
cd rupa
```

Build menggunakan satria. Konfigurasi build dibaca dari `Satriafile` di root project:

```bash
satria -w -j4
```

satria memilih compiler yang tersedia (`gcc`/`clang`), mengompilasi seluruh source di `src/`, menyiapkan `compile_commands.json`, dan menulis binary ke:

```text
bin/rupa
```

Perintah satria lain yang berguna:

```bash
satria clean   # bersihkan artefak build (aturan: Satriafile: clean)
satria init    # buat Satriafile default jika belum ada
satria help    # bantuan satria
```

## Program pertama

Buat file `hello.rp`:

```rupa
print("Halo, Rupa!\n")
```

Jalankan:

```bash
./bin/rupa hello.rp
```

Output:

```text
Halo, Rupa!
```

Tanpa argumen file, Rupa masuk ke REPL interaktif — cocok untuk eksperimen cepat:

```bash
./bin/rupa
```

## Formatter

Rupa menyertakan formatter bawaan yang merapikan spasi operator, comment, dan indentasi:

```bash
./bin/rupa fmt hello.rp
```

Format dari stdin (berguna untuk integrasi editor seperti Vim):

```bash
./bin/rupa fmt - < hello.rp
```

Buat konfigurasi `.rupa-format` di direktori aktif (gunakan `--force` untuk menimpa yang sudah ada):

```bash
./bin/rupa fmt init
```

Contoh sebelum dan sesudah:

```rupa
x=1
y=primary|fallback|default
z?=true->x
```

Menjadi:

```rupa
x = 1
y = primary | fallback | default
z ?= true -> x
```

## Menjalankan test

Test dijalankan langsung lewat binary rupa. Kategori test: `syntax` (default), `ast`, `ir`, `irexec`, `exec`, `semantic`, `stress`, `repl`, `fmt`, `codegen`, dan `wasm`.

```bash
./bin/rupa test                  # jalankan tests/syntax/*.rp
./bin/rupa test --all            # jalankan semua kategori test
./bin/rupa test ast              # jalankan tests/ast/*.rp
./bin/rupa test exec             # jalankan tests/execution/*.rp
./bin/rupa test repl             # jalankan tests/repl/*.rp (semantik REPL)
./bin/rupa test fmt              # source asli vs hasil formatter
```

Melihat daftar file test:

```bash
./bin/rupa list           # per kategori, nomor ulang tiap kategori
./bin/rupa list ast       # hanya tests/ast/*.rp
```

Menjalankan sebagian file lewat nomor pada `list`:

```bash
./bin/rupa test syntax 1,3       # filter dari tests/syntax/*.rp
```

Tersedia juga bentuk pendek:

```bash
./bin/rupa -t                    # sama dengan: rupa test
./bin/rupa -t ast 1              # test ast, pilih file 1
./bin/rupa -l                    # sama dengan: rupa list (file test)
./bin/rupa -l ast                # daftar tests/ast/*.rp
./bin/rupa -lt                   # daftar per kategori
```

Untuk test satu file tertentu (tanpa batch, bebas tidak terikat tests/):

```bash
./bin/rupa ast tests/syntax/module.rp
./bin/rupa ir tests/syntax/module.rp
```

> Jika ingin melakukan perubahan pada compiler atau syntax, jalankan test setelah perubahan dibuat. Build yang sukses tidak selalu berarti perilaku bahasa sudah benar.

## Langkah berikutnya

Sudah bisa build dan jalanin program pertama? Lanjut ke dokumentasi lengkap di **[aidomx.github.io/rupa](https://aidomx.github.io/rupa/)**.

## Penutup

> **Dari indonesia untuk indonesia**
