# Rupa Documentation

Dokumentasi ini adalah pintu masuk utama untuk memahami dan berkontribusi pada Rupa.

Dokumen referensi ditulis sebagai markdown di `res/` dan dirender oleh
Rupa sendiri (`view.engine: markdown`). Landing page memakai template
`res/components/landing.rpx`; navbar dan layout dokumen tetap memakai
`res/components/layout.rpx`. Situs yang dipublikasikan ada di
**[aidomx.github.io/rupadocs](https://aidomx.github.io/rupadocs/)**.

## Menjalankan dokumentasi

Dari folder `docs/`:

```bash
../bin/rupa go dev      # preview http://127.0.0.1:5173
../bin/rupa go build    # emisi statis ke dist/
```

`rupa go dev` menjalankan `serve.rp` (server dinamis dengan hot reload)
dan `rupa go build` meng-crawl route `serve.rp` yang sama untuk emisi
statis (tanpa `build.rp`) ke `dist/`. Keduanya membaca konfigurasi
`.spec` dan memakai compiler Rupa dari repo utama, jadi build Rupa
(`satria -w -j4`) harus sudah dijalankan.

Dokumentasi dipisahkan berdasarkan tujuan agar syntax, grammar, struktur
proyek, dan cara kontribusi tidak tercampur dalam satu dokumen.

## Mulai dari sini

| Dokumen | Isi |
|---|---|
| [res/about.md](res/about.md) | Latar belakang dan sejarah Rupa |
| [res/mission.md](res/mission.md) | Tujuan utama proyek |
| [res/vision.md](res/vision.md) | Arah jangka panjang |
| [res/instruction.md](res/instruction.md) | Cara membangun, menjalankan, memahami proyek, dan berkontribusi |
| [res/structure.md](res/structure.md) | Struktur direktori dan tanggung jawab bagian proyek |
| [res/syntax/index.md](res/syntax/index.md) | Daftar syntax Rupa |
| [res/grammar/index.md](res/grammar/index.md) | Bentuk dan aturan syntax dari sisi sistem |
| [res/modules/syntax/index.md](res/modules/syntax/index.md) | Modul bawaan (`fs`, `http`, `view`, `markdown`, …) |
| [res/TODO.md](res/TODO.md) | Status fitur dan rencana |

## Memahami Rupa

Urutan yang disarankan:

1. Baca [res/about.md](res/about.md) untuk mengenal latar belakang Rupa.
2. Baca [res/mission.md](res/mission.md) dan [res/vision.md](res/vision.md)
   untuk memahami arah proyek.
3. Baca [res/syntax/index.md](res/syntax/index.md) untuk melihat syntax
   yang tersedia.
4. Baca [res/grammar/index.md](res/grammar/index.md) jika bekerja pada
   lexer, processor, parser, AST, atau runtime.
5. Baca [res/structure.md](res/structure.md) untuk memahami susunan source.
6. Baca [res/instruction.md](res/instruction.md) sebelum membangun atau
   mengubah proyek.

## Syntax dan Grammar

Dokumentasi syntax dan grammar memiliki tujuan berbeda.

```text
res/syntax/
→ cara pengguna menulis Rupa

res/grammar/
→ bentuk dan aturan syntax dari sisi sistem
```

Dokumentasi syntax menjawab:

```text
Apa yang bisa ditulis?
Kapan digunakan?
Apa hasilnya?
```

Dokumentasi grammar menjelaskan bagaimana sebuah syntax dibentuk dan
dipahami oleh sistem.

Jangan menganggap seluruh bentuk yang dibahas dalam grammar sudah selesai
diimplementasikan hanya karena dokumentasinya sudah tersedia.

## Struktur repo

```text
docs/
├── .spec                # root, view.engine, build, hot.list
├── serve.rp             # dev server + route (`rupa go dev`)
├── app/main.rp          # data + alur halaman (tanpa markup)
├── res/
│   ├── index.md         # metadata/judul beranda dan entri navigasi
│   ├── meta.rpx         # meta global → <meta>
│   ├── components/      # landing.rpx, layout.rpx, not-found.rpx
│   ├── syntax/
│   ├── grammar/
│   ├── modules/
│   └── ...
├── styles/global.css    # CSS ditulis tangan
└── dist/                # hasil build (gitignored)
```

Halaman markdown dipindai dari `res/` dan diekspos lewat
`resources.pages` / `resources.page()`. `app/main.rp` memakai metadata
`index.md` untuk route beranda lalu merender landing page dari
`res/components/landing.rpx`; halaman dokumentasi lain tetap memakai body
markdown di layout bersama.

## Schema.org dan aksesibilitas

Setiap halaman membawa JSON-LD `schemaFor()` dari `app/main.rp`: graf
`Organization`, `WebSite`, `SoftwareSourceCode`, `BreadcrumbList`,
`ItemList` seluruh halaman (peta navigasi untuk agen AI), dan satu node
halaman — `TechArticle` untuk dokumen, `CollectionPage` untuk index.
URL schema sengaja absolut ke `https://aidomx.github.io/rupadocs` agar
`@id` stabil antara build lokal dan GitHub Pages.

Markup layout memakai landmark (`header`, `nav.Sidebar`, `main`,
`footer`), label ARIA untuk navigasi dan tautan ikon, `aria-current="page"`
pada item sidebar aktif, serta tautan "Langsung ke konten" yang muncul
saat menerima fokus keyboard. Item sidebar aktif dirender sebagai dua
varian `<a if="…">` karena template tidak punya atribut kondisional.

## Performa

`styles/global.css` di-inline ke `<style>` oleh `stylesheet()` di
`app/main.rp`, jadi tidak ada request CSS terpisah yang memblokir render
dan rantai dependensi pertama hanya HTML. Dev membaca file per request
sehingga perubahan CSS tetap langsung terlihat; build statis tidak lagi
menyalin aset CSS terpisah. Cache TTL HTML sepenuhnya ditentukan GitHub
Pages, bukan `.spec`.

## Untuk Contributor

Sebelum mengubah kode:

1. Pahami tujuan perubahan.
2. Periksa dokumentasi syntax yang terkait.
3. Periksa grammar jika perubahan memengaruhi lexer, processor, parser,
   AST, atau runtime.
4. Periksa [res/structure.md](res/structure.md) sebelum menambah atau
   memindahkan source.
5. Build dan jalankan Rupa sebelum dan sesudah perubahan.
6. Uji perubahan dengan kasus sekecil mungkin yang benar-benar mewakili
   fitur yang diubah.
7. Jalankan `rupa go dev` di `docs/` untuk memastikan halaman yang
   berubah tetap dirender.

Prinsip umum:

```text
docs/res/syntax/
→ perilaku dan penggunaan dari sisi pengguna

docs/res/grammar/
→ kontrak bentuk dan perilaku dari sisi sistem

docs/app/ + docs/res/components/
→ data/alur dan markup situs dokumentasi

core/, bade/, modules/
→ implementasi
```

Jika dokumentasi dan implementasi berbeda, jangan langsung mengubah salah
satunya. Pastikan terlebih dahulu apakah perubahan yang diperlukan adalah
pada desain syntax, grammar, atau implementasinya.

`README.md` adalah pintu masuk dokumentasi. Setiap dokumen lain memiliki
tanggung jawab yang lebih spesifik.
