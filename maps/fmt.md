# Map: Formatter (`rupa fmt`)

Peta alur `rupa fmt` dari argumen CLI sampai source ternormalisasi.
Fokus: formatter berbasis **source** (bukan regenerasi AST), sehingga
aturan yang aman hanya indentasi, baris kosong, object literal, dan
spasi antar-token.

## 1. Alur besar

```text
rupa fmt <file.rp>            → formatFile()   (FMT_FILE)
rupa fmt --path <dir>         → formatList()   (FMT_PATH → fmtRunPaths)
rupa fmt --list [path]        → formatList(..., true)
rupa fmt --select 1,3 [path]  → formatSelect()
rupa fmt -                    → formatStdin()
rupa fmt init [--force]       → formatInit()    (FMT_INIT)
        │
        ▼
core/src/bootstrap/loader.c : loaderDispatchFmt()
        │
        ▼
formatFile / formatString / fmtRunFile
        │
        ├─ fmtLoadConfig()  → .rupa-format (walk-up dari cwd, fallback default)
        │
        ├─ fmtSourceConfigCompliant(src, len, cfg)?
        │        ya  → echo source verbatim (short-circuit, return 0)
        │        tidak
        ▼
runFormat(state, fmt)                       format_engine.c
        │  lexer() + processGenerate()      validasi sintaks; AST hanya dipakai
        │                                    bila fmt->config == NULL
        ▼
fmtNormalizeSource(src, len, cfg, &outLen)  format_normalize.c
        │
        ├─ fmtCollapseObjects()             format_object.c
        │     object literal → inline/ekspansi + spasi kanonik
        │
        ├─ loop per baris
        │     ├─ indentasi blok `{ }` dan bracket `[...]` (depth)
        │     ├─ indentasi colon-body (stack kolom header; block indentasi multi-baris)
        │     ├─ blank line (maxEmpty)
        │     ├─ isi block comment: indentasi dipertahankan
        │     └─ pastikan tepat satu newline di akhir
        │
        └─ fmtNormalizeSpaces()             format_space.c
              `x=1` → `x = 1`, `f(a,b)` → `f(a, b)`
        │
        ▼
stdout (single file) / status MODIFIED|UNCHANGED + isi (batch)
```

Posisi tanpa flag diperlakukan sebagai **file**; mode batch butuh
`--path` (atau `--list`/`--select`). `rupa fmt` **tidak menimpa file**;
output selalu ke stdout. Batch mode (`formatList`/`formatSelect`)
mencetak status per file lalu isinya.

## 2. Titik keputusan penting

| Lokasi | Keputusan |
|---|---|
| `loader.c` | Argumen `fmt` menentukan `fmt_action` (FILE/PATH/LIST/SELECT/STDIN). |
| `format_batch.c : fmtRunFile()` | Compliance check dulu; file yang sudah patuh di-echo tanpa parse ulang. |
| `format_engine.c : runFormat()` | `fmt->config != NULL` → jalur `fmtNormalizeSource`; jika NULL → jalur AST `fmtNode()`. |
| `format_normalize.c : fmtSourceConfigCompliant()` | Wajib ikut memeriksa `fmtNormalizeSpaces`; tanpa itu `x=1` dianggap patuh. |
| `format_normalize.c : colonIndent` | Stack kolom header untuk tiap baris berakhir `:`; block indentasi multi-baris tetap satu level sampai baris kembali ke kolom <= header; baris kosong tidak menutup block; `else:` sejajar header. Dipakai di compliance check dan normalisasi. |
| `format_object.c : fmtObjectInlineSource()` | Bentuk inline mengikuti `objectSpaceTrim`; ekspresi di dalam `{ value: x + y }` dipertahankan. |

## 3. Mengapa bukan AST

Jalur AST (`fmtNode` per node di `format_dispatch.c`) akan menyeragamkan
gaya `:` body menjadi blok `{ }`, menghapus pilihan gaya pengguna, dan
berisiko mengubah urutan komentar/blank line. Karena itu selama config
aktif, AST hanya dipakai untuk **validasi** (`lexer` + parser), bukan
untuk mencetak. Konsekuensinya:

- Pass indentasi dan spasi bekerja pada teks, dengan scanner sendiri
  (`format_scan.c`) yang memahami string, escape, `#`, `//`, `/* */`.
- Setiap aturan baru harus idempoten (format dua kali = sama) dan tidak
  mengubah AST (dibandingkan `rupa ast` sebelum vs sesudah).

## 4. File terkait

| File | Peran |
|---|---|
| `core/src/bootstrap/loader.c` | Parsing argumen `fmt` → `formatFile/List/Select/Stdin`. |
| `core/src/formatter/format_api.c` | Entry `formatFile` / `formatString` / `formatStdin`. |
| `core/src/formatter/format_batch.c` | Batch `fmtRunPaths`, `formatList`, `formatSelect`, buffer per file. |
| `core/src/formatter/format_config.c` | Default config, parser `.rupa-format`, dan `formatInit` (`rupa fmt init`). |
| `core/src/formatter/format_engine.c` | `runFormat`: validasi lexer/parser lalu pilih jalur source vs AST. |
| `core/src/formatter/format_normalize.c` | Compliance check, indentasi blok/colon, blank line, pemanggilan pass spasi. |
| `core/src/formatter/format_object.c` | Collapse & spasi object literal (`fmtCollapseObjects`). |
| `core/src/formatter/format_space.c` | Normalisasi spasi antar-token per baris. |
| `core/src/formatter/format_scan.c` | State machine lexical bersama untuk scanner. |
| `core/src/formatter/format_dispatch.c` | `fmtNode` (jalur AST, hanya bila config NULL). |
| `core/src/prompt/test_fmt.c` | `rupa test fmt`: bandingkan source vs output per file. |
| `tests/formatter/spacing.rp` | Fixture kanonik: nested colon-body, operator, ternary, object. |

## 5. Build & verifikasi

```bash
satria -w -j4

# satu file (stdout, tidak menimpa)
./bin/rupa fmt tests/formatter/spacing.rp

# stdin
printf 'x=1\n' | ./bin/rupa fmt -

# regresi: fixture harus UNCHANGED
./bin/rupa test fmt

# bukti aman: AST sebelum vs sesudah harus identik
./bin/rupa ast tests/formatter/spacing.rp > /tmp/before.txt
./bin/rupa fmt tests/formatter/spacing.rp > /tmp/after.rp
./bin/rupa ast /tmp/after.rp > /tmp/after.txt
diff /tmp/before.txt /tmp/after.txt
```

Korpus penuh: format semua `tests/**/*.rp`, lalu cek (a) AST identik dan
(b) hasil format kedua tidak berubah (idempoten).

## 6. Konfigurasi `.rupa-format`

`rupa fmt init` menulis template `.rupa-format` ke cwd (menolak menimpa
tanpa `--force`). Saat formatting, config dicari walk-up dari cwd sampai `/`.
Default:

| Opsi | Default | Efek |
|---|---|---|
| `Indentation.width` | 2 | Lebar satu level indentasi. |
| `Lines.maxEmpty` | 1 | Maksimum baris kosong berurutan. |
| `ObjectLiteral.limit` | 100 | Ambang panjang untuk collapse object. |
| `ObjectLiteral.collapse` | true | Object multi-baris boleh jadi inline. |
| `ObjectLiteral.spaceTrim` | false | `{ name: "x" }` vs `{name:"x"}`. |
| `Blocks.keepEmpty` | false | Pertahankan blok `{ }` kosong. |
| `ClassBlock.keepEmpty` | false | Blok class kosong. |
| `ClassBlock.members.keepEmptyBlock` | false | Body member class kosong. |
| `ClassBlock.members.keepEmptyMember` | false | Member kosong dipertahankan. |

Hanya key di atas yang diparse; key lain (mis. `tabWidth`, `useTab`,
`Sort`, `Comments`) diabaikan (kompatibel maju).

## 7. Batas yang masih ada

- Formatter tidak menyusun ulang urutan statement; ia hanya menormalkan
  teks pada posisi aslinya. Jalur AST (`getDeclNeedle`) hanya aktif bila
  `fmt->config == NULL` dan bukan jalur yang dipakai `rupa fmt` saat ini.
- Gaya spasi sebelum `:` dan di dalam `{ }` sengaja tidak dipaksa agar
  object literal dan ternary tidak berubah gaya.
- `1e-9` bukan urusan formatter: lexer Rupa menolaknya (`LexerError`).
- Perubahan aturan harus lewat fixture `tests/formatter/` dan uji
  idempotensi; jangan mengandalkan satu contoh manual.
