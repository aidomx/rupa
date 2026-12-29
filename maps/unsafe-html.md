# Map: Pragma `@unsafe:html`, Literal HTML, dan `render`

Peta alur HTML mentah: kapan lexer membaca `<h1>…</h1>` sebagai literal,
kapan `<` tetap operator pembanding, kapan `render()` menolak HTML, dan
mengapa file tanpa pragma sekarang memberi warning alih-alih diam.

Tiga jalur yang harus dibedakan:

```text
                     ┌──────────────────────────────────────────────┐
sumber .rp  ──lex──► │ ada pragma di atas file?                     │
                     │   ya  → htmlMode = true                      │
                     │   no  → htmlMode = false                     │
                     └───────────────┬──────────────────────────────┘
                                     │
              ┌──────────────────────┴───────────────────────┐
              ▼                                              ▼
   htmlMode = true                                 htmlMode = false
   posisi nilai & bukan sesudah operand             '<' selalu operator
   → processHtmlLiteral()                           → processOperator()
   → token HTML (teks apa adanya)                   → perbandingan biasa
                                                     → scanHtmlLiteral() hanya
                                                       untuk warning sekali
```

`render(el, content)` punya gerbang terpisah di runtime: izin dicek dari
flag lexer, pragma file entry di disk, lalu isi `content` diperiksa.

## 1. Aturan pragma

Bentuk yang diterima (satu baris penuh, spasi di tepi diabaikan):

```rupa
@unsafe:html
`unsafe html`
'unsafe html'
```

Pragma hanya sah **sebelum kode**. Baris yang boleh mendahuluinya:

- baris kosong,
- komentar `//`,
- baris `import …`.

Pragma yang ditulis setelah kode bukan diabaikan diam-diam: lexer
mengembalikan `LexerError` di baris pragma:

```text
pragma @unsafe:html must be at the top of the file, before any code
```

Baris pragma tidak menghasilkan token; lexer hanya melewatinya dan
menyalakan `flags->unsafeHtml` (plus `setUnsafeHtmlMode(true)` untuk
runtime). Pragma berlaku untuk seluruh file, bukan per statement.

## 2. Literal HTML di lexer

`scanHtmlLiteral()` adalah satu-satunya pendeteksi bentuk tag. Ia dipakai
dua jalur:

| Pemanggil | Efek |
|---|---|
| `processHtmlLiteral()` | Menambah token `HTML` berisi teks tag apa adanya. |
| `processConstruct()` (file tanpa pragma) | Hanya memicu warning; token tetap operator `<`. |

Bentuk yang dianggap tag utuh:

- `<!doctype …>` / `<!-- … -->` sampai `>` pertama, tanpa newline;
- tag bernama: `<` + huruf, nama `[A-Za-z0-9-]{1,32}`, atribut boleh
  memuat `>` di dalam kutip;
- self-closing / void: `<br>`, `<img … />`, `<input …>`;
- tag berpasangan dengan nama sama dihitung berlapis:
  `<div><div></div></div>`.

Yang **bukan** tag utuh: `a < b`, `x<b`, `<` tanpa `>`, nama tag lebih
dari 32 karakter. Untuk bentuk itu lexer memakai operator `<` biasa.

Literal hanya dikonsumsi di posisi nilai dan **tidak** sesudah operand:

```rupa
@unsafe:html
h = <h1>Hi, {name}!</h1>   // literal HTML
x < y                      // perbandingan, bukan literal
```

Isi `{expr}` di dalam literal tetap diinterpolasi seperti string biasa;
kurung literal ditulis `\{` / `\}`.

## 3. Warning file tanpa pragma

Sebelum perubahan ini, `println(<h1>Hello</h1>)` tanpa pragma:

- `<` dibaca operator pembanding,
- parser tidak menemukan operand kanan yang sah,
- statement hilang tanpa jejak,
- proses tetap `exit 0` tanpa output.

Sekarang lexer mendeteksi bentuk tag utuh pada posisi nilai dan mencetak
warning **sekali per input**, lalu melanjutkan sebagai perbandingan:

```text
experiment/nounsafe.rp:1:9: warning: HTML literal requires @unsafe:html at the top of the file; '<' is treated as comparison
```

| Aspek | Perilaku |
|---|---|
| Sifat | Non-fatal; exit code tidak berubah. |
| Frekuensi | Sekali per file/input (`Flags.warnedUnsafeHtml`). |
| Pemicu | `c == '<'`, `!htmlMode`, `expectValue`, `scanHtmlLiteral()` berhasil. |
| Setelah warning | `processOperator()` menangani `<` sebagai pembanding. |
| Lokasi | `file:line:row` dari `getSourceFilePath()` dan posisi `<`. |
| Tanpa path | `-e` / stdin memakai `<input>`. |

Konsekuensi yang disengaja: `a < b` tetap `true`, dan file tanpa pragma
yang memang berniat menulis HTML tetap tidak mengeksekusi HTML tersebut —
warning memberi tahu cara memperbaikinya.

## 4. Gerbang runtime `render()`

`render(el, content)` menolak HTML mentah bila **tidak** ada izin:

```rupa
render(r.id.card, "<h1>Hello</h1>")
// UnsafeHtmlError: render() rejects raw HTML; add @unsafe:html ...
```

Izin dianggap ada bila salah satu benar:

1. `unsafeHtmlMode()` — flag global yang dinyalakan lexer saat menemukan
   pragma di file mana pun yang dimuat;
2. `viewEntryAllowsUnsafeHtml()` — membaca ulang file entry (maks. 8192
   byte pertama) dan mencari pragma; hasil di-cache per path per proses.

`viewLooksLikeHtml()` hanya menolak bila ada `<` diikuti huruf, `/`, atau
`!`, dan ada `>` setelahnya. Tanpa izin, hasilnya `FLOW_ERROR` dengan
`UnsafeHtmlError`; isi tidak pernah disisipkan.

Jalur aman tanpa pragma tetap:

- `{{path}}` — teks di-escape,
- `{{{path}}}` — HTML teks dipercaya (tetap eksplisit di template).

## 5. File terkait

| File | Peran |
|---|---|
| `core/src/compiler/lexer/processor/construct/construct.c` | `findUnsafeHtmlPragma`, `findPragmaLine`, `processConstruct`, warning, konsumsi token HTML. |
| `core/src/compiler/lexer/processor/construct/literal.c` | `scanHtmlLiteral()` + `processHtmlLiteral()`. |
| `include/compiler/lexer/processor/processor.h` | Deklarasi scanner/literal. |
| `include/state/types/flags.h` | `unsafeHtml`, `warnedUnsafeHtml`. |
| `core/src/state/input/flags.c` | Inisialisasi/reset flag. |
| `core/src/compiler/interpreter/modules/loader_state.c` | `setUnsafeHtmlMode`, `resetUnsafeHtmlMode`, path sumber. |
| `bade/src/rpx.c` | Penolakan HTML mentah di `render()` + cache izin entry. |
| `modules/view/render.rp` | Facade `render`, `renderAll`, `renderDocument`, `renderHtml`. |
| `rupadocs/res/syntax/view.md` | Dokumentasi pengguna: pragma, literal, `render`. |
| `experiment/unsafe_html.rp` | Contoh positif (pragma + literal + render). |
| `experiment/nounsafe.rp` | Contoh warning (tanpa pragma). |

## 6. Build & verifikasi

```bash
satria -w -j4

# warning sekali, exit 0
./bin/rupa experiment/nounsafe.rp
# experiment/nounsafe.rp:1:9: warning: HTML literal requires @unsafe:html ...

# pragma + literal + render tetap bekerja
./bin/rupa experiment/unsafe_html.rp

# perbandingan tidak berubah
printf 'a = 1\nb = 2\nprintln(a < b)\n' > /tmp/cmp.rp
./bin/rupa /tmp/cmp.rp          # true

# warning hanya sekali walau ada dua literal
printf 'println(<h1>A</h1>)\nprintln(<p>B</p>)\n' > /tmp/twice.rp
./bin/rupa /tmp/twice.rp 2>&1 | grep -c 'warning:'   # 1

./bin/rupa test exec
./bin/rupa test syntax
./bin/rupa test ast
./bin/rupa test ir
./bin/rupa test irexec
./bin/rupa test semantic
./bin/rupa test codegen
./bin/rupa test fmt
./bin/rupa test stress
```

## 7. Batas yang masih ada

- Warning hanya muncul saat lexer benar-benar berjalan. Jalur pipeline
  cache yang memakai hasil parse lama tidak mengulang warning.
- Lokasi warning memakai `getSourceFilePath()` saat lex. Untuk file yang
  di-`import`, lexer modul berjalan sebelum path modul dipasang, sehingga
  warning bisa menunjuk file pemanggil. Posisi baris/kolom tetap benar
  untuk isi modul itu.
- `viewEntryAllowsUnsafeHtml()` hanya membaca 8192 byte pertama file entry
  dan hanya file entry; pragma yang lebih jauh atau hanya ada di modul
  tidak terlihat oleh gerbang fallback ini (flag lexer tetap menjadi jalur
  utama).
- Warning tidak mengubah exit code atau menghentikan eksekusi; file tetap
  perlu diperbaiki manual (tambah pragma atau ubah menjadi string).
- Cache izin `render()` per path bertahan selama proses hidup; mengubah
  pragma perlu restart `rupa serve` / `rupa go dev`.
