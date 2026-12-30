# Memulai

Panduan ini menjelaskan cara meng-install satria, membangun, dan menjalankan Rupa dari source.

## Install satria

Rupa dibangun menggunakan [satria](https://github.com/aidomx/satria) — build tool berbasis konfigurasi workspace (`Satriafile`). satria wajib terpasang sebelum build:

```bash
curl -fsSL https://raw.githubusercontent.com/aidomx/satria/main/install.sh | sh
```

Atau kunjungi reponya untuk build dari source:

```rupa
https://github.com/aidomx/satria
```

Verifikasi instalasi:

```bash
satria --version
```

## Syarat

Daftar lengkap ada di `DEPENDENCIES.md` pada root repo. Ringkasnya:

### Wajib

- satria (lihat langkah di atas)
- `gcc` sebagai compiler utama, atau `clang`
- `clangd` >= 21 untuk language server C/C++
- OpenSSL (`libssl-dev`) untuk modul `crypto` dan TLS `http`/`net`
- SQLite 3 dev (`libsqlite3-dev`) untuk backend `db.open("sqlite://…")`
- libpq dev (`libpq-dev`) untuk backend `db.open("psql://…")`
- MariaDB Connector/C dev (`libmariadb-dev`) untuk `db.open("mariadb://…")`
  dan `db.open("mysql://…")`. Jangan pasang `libmysqlclient-dev` atau
  `default-libmysqlclient-dev` karena simbolnya bentrok.
- Utilitas dasar sistem Linux/POSIX

### Opsional (development dan pengujian)

- `gdb` untuk debugging
- `valgrind` untuk pemeriksaan memori
- `wasmtime` untuk tes diferensial WASI (`rupa test wasm`)
- Node.js untuk tes mock host/bridge WASM dan runner WASI
- Firefox ESR + `libfirefox-marionette-perl` untuk tes browser headless
  (`experiment/webwasm`, tanpa X11)

Contoh pada Debian/Ubuntu:

```bash
sudo apt update
sudo apt install build-essential libssl-dev libsqlite3-dev libpq-dev libmariadb-dev clangd-21 gdb valgrind
```

`wasmtime` tidak ada di apt; pasang dari rilis resmi wasmtime. `nodejs` boleh
lewat apt atau Node resmi.

## Library yang digunakan

Library sistem yang dipakai proyek (sesuai `Satriafile`):

| Library | Fungsi |
|---------|--------|
| `libm` (`lm`) | Fungsi matematika C (`sqrt`, `pow`, `sin`, `cos`) — dipakai module `math` |
| `libpthread` (`pthread`) | Thread POSIX — dipakai module `thread`, async/event loop, dan GC lock |
| `libssl` + `libcrypto` (`ssl`, `crypto`) | OpenSSL — dipakai module `crypto` (hash, base64) dan `http`/`net` (TLS) |
| `libsqlite3` (`sqlite3`) | SQLite — dipakai modul `db` untuk `db.open("sqlite://…")` |
| `libpq` (`pq`) | PostgreSQL — dipakai modul `db` untuk `db.open("psql://…")` |
| `libmariadb` (`mariadb`) | MariaDB dan MySQL — dipakai modul `db` untuk `db.open("mariadb://…")` dan `db.open("mysql://…")` |

`libssl-dev`, `libpq-dev`, dan `libmariadb-dev` wajib terpasang sebelum build; tanpa itu link akan gagal. Contoh di atas sudah menyertakannya.

Selain library sistem, build juga meng-embed modul Rupa ke binary: seluruh file `modules/**/*.rp` diarsipkan oleh satria (`mod.archive` pada `Satriafile`) ke `~/.rupa/rupa_modules.tar`, lalu arsip itu di-embed ke library `bade` (`bade.embedded.modules`) dan ikut di-link bersama binary, sehingga `import ... from rupa` bekerja tanpa file eksternal. Semua modul berada di satu tempat, `~/.rupa` (`%USERPROFILE%/.rupa` di Windows); `bade list`, `bade add`, dan `bade remove` mengelola arsip yang sama. Cache turunan `~/.rupa/extracted` dapat dibersihkan dengan `bade cache --clean` (arsip dan paket tetap aman); `bade cache --clean --all` mereset arsip modul ke arsip embedded dan ikut menghapus paket hasil `bade add`.

## Build dari source

Clone repository dan masuk ke root project:

```bash
git clone https://github.com/aidomx/rupa.git
cd rupa
```

Build menggunakan satria. Konfigurasi workspace dibaca dari `Satriafile` di root project (proyek `bade`, `core`, `modules`, `codegen`):

```bash
satria -w -j4
```

satria memilih compiler yang tersedia (`gcc`/`clang`), mengompilasi source `core/`, `bade/`, dan mengemas `modules/`, menyiapkan `compile_commands.json`, dan menulis binary ke:

```rupa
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

```rupa
Halo, Rupa!
```

Tanpa argumen file, Rupa masuk ke REPL interaktif:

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
./bin/rupa test repl             # jalankan tests/repl/*.rp
./bin/rupa test fmt              # source asli vs hasil formatter
```

Melihat daftar file test:

```bash
./bin/rupa test --list           # per kategori, nomor ulang tiap kategori
./bin/rupa test --list ast       # hanya tests/ast/*.rp
```

Menjalankan sebagian file lewat nomor pada `--list`:

```bash
./bin/rupa test --select 1,3     # filter dari tests/syntax/*.rp
./bin/rupa test --path ast --select 1
```

Flag dan kategori boleh dikombinasikan dalam urutan apa pun. Tersedia juga bentuk pendek:

```bash
./bin/rupa -t                    # sama dengan: rupa test
./bin/rupa -t -p syntax -s 1     # -p = --path, -s = --select
./bin/rupa -tps syntax 1         # gabungan cluster: -t -p -s
./bin/rupa -ts ast 1             # test ast, pilih file 1
./bin/rupa -l                    # sama dengan: rupa test --list
./bin/rupa -lp ast               # -l -p ast: daftar tests/ast/*.rp
```

Untuk test satu file tertentu (tanpa batch):

```bash
./bin/rupa --test tests/syntax/module.rp
./bin/rupa --test-ir tests/syntax/module.rp
```

Jika ingin melakukan perubahan pada compiler atau syntax, jalankan test setelah perubahan dibuat. Build yang sukses tidak selalu berarti perilaku bahasa sudah benar.

## Langkah berikutnya

- [Referensi Syntax](../syntax/) — semua syntax yang tersedia
- [Module](../modules/syntax/math) — stdlib bawaan: os, io, json, thread, math, http, dan lainnya
- [Instruction](../instruction) — cara membangun, menjalankan, dan berkontribusi pada proyek
