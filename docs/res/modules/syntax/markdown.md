# Markdown

Modul `markdown` mengubah teks markdown menjadi HTML. Renderer-nya
native C di `bade/src/markdown.c` dan terdaftar sebagai modul bawaan
`rupa.markdown`; tidak ada paket Rupa terpisah di `~/.rupa/rupa_modules.tar`.

```rupa
import markdown from rupa
```

## `markdown.render(text)`

Render dokumen markdown (block + inline) menjadi HTML. Baris kosong
memisahkan blok; baris bersambung digabung dalam satu `<p>`.

```rupa
print(markdown.render("# Halo\n\nTeks **tebal**."))
// <h1>Halo</h1>
// <p>Teks <strong>tebal</strong>.</p>
```

## `markdown.inline(text)`

Render potongan inline saja, tanpa membungkusnya dengan `<p>`. Berguna
untuk satu baris komentar, judul tabel, atau label:

```rupa
print(markdown.inline("Halo *dunia* dan `kode`"))
// Halo <em>dunia</em> dan <code>kode</code>
```

## `markdown.escape(text)`

Escape entity HTML (`&`, `<`, `>`, `"`, `'`). Dipakai internal oleh
renderer, tapi diekspor untuk teks yang mau dimasukkan ke HTML mentah:

```rupa
print(markdown.escape("<b>"))
// &lt;b&gt;
```

## Yang didukung

### Blok

| Markdown              | Hasil                          |
| --------------------- | ------------------------------ |
| `# Judul` .. `######` | `<h1>` .. `<h6>`               |
| ``` ``` ``` / `~~~`   | `<pre><code>` (info string jadi `class="language-…"`) |
| `---`, `***`, `___`   | `<hr>`                         |
| `> kutipan`           | `<blockquote>` (dirender rekursif) |
| `- item` / `*` / `+`  | `<ul><li>`                     |
| `1. item`             | `<ol><li>`                     |
| baris teks            | `<p>`                          |

### Tabel (GFM)

Baris diawali `|` diikuti baris pemisah wajib menjadi `<table>` dengan
`<thead>` + `<tbody>`. Sel dirender inline (bold, code, link, dst.), dan
baris pemisah menentukan perataan kolom:

```rupa
print(markdown.render("| Nama | Qty |\n| :--- | --: |\n| Apel | 2 |"))
// <table>
// <thead><tr><th align="left">Nama</th><th align="right">Qty</th></tr></thead>
// <tbody>
// <tr><td align="left">Apel</td><td align="right">2</td></tr>
// </tbody>
// </table>
```

| Pemisah | `align` |
|---|---|
| `:---` | `left` |
| `:---:` | `center` |
| `---:` | `right` |
| `---` | tanpa atribut |

Tanpa baris pemisah, baris berawalan `|` tetap diperlakukan sebagai teks
paragraf biasa. Jumlah sel baris data tidak wajib sama dengan header.

### Inline

| Markdown              | Hasil              |
| --------------------- | ------------------ |
| `**tebal**`, `__tebal__` | `<strong>`      |
| `*miring*`, `_miring_` | `<em>`            |
| `~~coret~~`           | `<del>`            |
| `` `kode` ``          | `<code>`           |
| `[teks](url)`         | `<a href>`         |
| `![alt](url)`         | `<img src alt>`    |
| `\*`                  | karakter literal   |
| dua spasi + newline   | `<br>`             |

Semua teks di-escape lebih dulu, jadi HTML di dalam markdown tampil
sebagai teks, bukan tag aktif. Hanya tag hasil renderer yang mentah.

```rupa
import markdown from rupa

print(markdown.render("> **Catatan**\n> baris kedua"))
// <blockquote>
// <p><strong>Catatan</strong>
// baris kedua</p>
// </blockquote>
```

## Batasan

Subset ini sengaja kecil dan tanpa parser penuh:

- daftar bersarang belum didukung — item daftar berisi satu baris teks;
- belum ada reference link (`[teks][id]`), footnote, setext heading
  (`===` / `---` di bawah teks), dan HTML block mentah;
- URL pada link/gambar tidak divalidasi maupun di-encode;
- satu baris ``` ``` ``` di dalam fenced code dianggap penutup.

Perlu fitur di atas? Tambahkan di `bade/src/markdown.c` lalu rebuild
(`satria -w -j4`).

## Implementasi

| Bagian              | Isi                                             |
| ------------------- | ----------------------------------------------- |
| `mdInlineTo`        | renderer inline (emphasis, link, code span, dsb.) |
| `mdRenderTo`        | renderer block (heading, list, fence, dsb.)     |
| `mdEscapeTo`        | escape entity HTML                              |
| `stdMarkdownInit`   | registrasi modul `rupa.markdown`                |

Test: `tests/execution/markdown.rp` (`rupa test exec`, file no. 13).

Benchmark: `experiment/bench_markdown.rp`.
