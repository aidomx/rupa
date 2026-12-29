# View

Modul `view` menyediakan view engine: pemindaian marker `id="@name"` pada
template `.rpx` di folder `res/`, dan render konten ke elemen. API publiknya
tetap `rupa.view`; hot path render/parse dijalankan modul native
`rupa.rpx`, sementara wrapper `modules/view` mengurus pemindaian file dan
`r.id`/`r.file`/`r.find`. Buffer antara memakai `malloc`/`free`, jadi render
berulang tidak menumpuk arena GC.

```rupa
import resources as r, render from rupa.view
```

## resources — marker auto-scan

Saat project dijalankan lewat `rupa go`, semua file `.rpx` di `res/`
(rekursif) dipindai sekali saat modul dimuat. Hasilnya object `id`:

```rupa
r.id.card.tag     // "div"
r.id.card.body    // isi elemen
r.id.card.html    // elemen utuh
r.id.card.source  // "res/template.rpx"
r.id.card.children // marker child langsung di dalam html elemen
```

Nama marker boleh berulang; `r.id`/`r.find` memakai kemunculan
**pertama** dan scan tidak berhenti. Marker milik satu file diambil lewat
`r.file(path)` (nama seperti `@root` boleh berulang antar komponen), dan
`r.parse(html)` memindai potongan HTML langsung.

## Referensi gambar — `@image#nama`

Di dalam `.rpx`, `@image#nama` pada atribut `src` diterjemahkan menjadi
`/images/nama`; teks lain yang menyebut `@image#` dibiarkan apa adanya.
Sumbernya **selalu** `res/images/nama`, bukan relatif terhadap file yang
memuatnya:

```html
<!-- res/components/layout.rpx -->
<image src="@image#rupa_logo.webp" alt="rupa logo" />
```

```html
<!-- hasil render -->
<image src="/images/rupa_logo.webp" alt="rupa logo" />
```

Agar bisa diakses browser, pasang folder gambar sebagai aset statis:

```rupa
// serve.rp
app.static("/images", "res/images")
```

`renderHtml()` juga menerjemahkan `@image#nama` dengan aturan yang sama.

## render — suntik konten

```rupa
render(el, content)
```

Mengganti isi elemen dengan `content`, mengembalikan HTML utuh sebagai
string. File `.rpx` tidak pernah dimodifikasi — hasil hanya hidup di
memori atau respons server.

```rupa
// res/template.rpx: <div id="@card">placeholder</div>
html = render(r.id.card, "Hello")
print(html)
// <div id="@card">Hello</div>
```

`render()` menolak isi yang mengandung tag HTML (`UnsafeHtmlError`). Isi
yang perlu HTML mentah harus lewat file yang menulis pragma
`@unsafe:html` di bagian atas. Tanpa pragma, pakai marker `{{path}}`
(auto-escape) atau `{{{path}}}` (HTML tepercaya) di template, atau
`renderHtml` untuk template statis.

## Binding, repeat, if

Saat elemen dirender, body dan nilai atribut menerima `{{path}}`
(auto-escape) dan `{{{path}}}` (HTML mentah). `repeat="slot"` menggandakan
elemen per item array (scope item + `{{@index}}`/`{{@first}}`/`{{@last}}`,
fallback ke scope induk); `if="path"`/`if="!path"` menghapus elemen
falsy. Atribut direktif dibuang dari output. Direktif hanya diproses pada
elemen bermarker `id="@..."`; binding `{{...}}` berlaku di teks mana pun.

```rupa
html = renderAll(r.id.list, {
  items: [{ nama: "a" }, { nama: "b" }]
})
// <li id="@row">a</li><li id="@row">b</li>
```

`renderHtml(source, slots)` memakai jalur yang sama untuk string HTML
langsung (tanpa file `.rpx`). `<include src="...">` diperluas relatif ke
`res/` sebelum scan.

## Engine markdown — `view.engine`

Selain template `.rpx`, `resources` bisa merender dokumen `.md` di `res/`
sebagai halaman. Aktifkan lewat `spec` (legacy `.spec`):

```rupa
view.engine: markdown
```

Saat aktif, setiap `*.md` di `res/` (rekursif) dirender sekali saat modul
dimuat dan disimpan di `resources.pages`; pemindaian `.rpx` tetap jalan
seperti biasa. Frontmatter `--- … ---` di awal dokumen dibuang, judul
diambil dari heading `# ` pertama (fallback `"Rupa"`), link `.md`
dibersihkan (akhiran `.md` dan fragmen anchor), dan referensi gambar
`@image#` pada atribut `src` ikut diterjemahkan.
Key halaman adalah path relatif tanpa `res/` dan tanpa `.md`, dengan
`index` dikuncikan sebagai halaman itu sendiri (`res/syntax/index.md` →
`syntax`).

```rupa
import json from rupa
import resources as r from rupa.view

keys = json.keys(r.pages).sort()   // ["index", "syntax/import", ...]
r.pages.get("syntax/import").title
r.pages.get("syntax/import").body   // HTML hasil render markdown
```

Lookup path memakai `resources.page(name)`. Bentuk `name` yang diterima:
`/`, `/syntax/`, `/syntax/import`, `syntax/import.md`, atau
`res/syntax/import.md`. Hasilnya object `{ source, title, body, html }`;
object kosong bila halaman tidak ada — cek `type(page.body) == "string"`
sebelum memakainya:

```rupa
doc = r.page("/syntax/import")
if type(doc.body) == "string" {
  return renderAll(r.id.document, { title: doc.title, body: doc.body })
}
```

`body` sudah HTML, jadi masukkan sebagai HTML mentah (`{{{body}}}` atau
slot `renderAll`). Default engine adalah `"rpx"`, sehingga proyek yang
tidak menulis `view.engine` berperilaku sama seperti sebelumnya. Halaman
ini sendiri dibangun dengan `view.engine: markdown`.

## style — style.rpx → CSS

`style.buildCss(source)` menerjemahkan isi `styles/style.rpx` menjadi teks
CSS. Sumbernya tetap satu file; CSS hasil build ditulis ke `public/` dan
disajikan sebagai aset statis.

```rupa
// serve.rp
import fs from rupa
import style from rupa.view

css = style.buildCss(fs.read("styles/style.rpx"))
fs.write("public/style.css", css)
```

Aturan terjemahan:

| Sumber `style.rpx` | Hasil CSS |
|---|---|
| `<style name="AppTheme">` | `:root` |
| `<style name="Title">` | `.Title` |
| `<item name="maxWidth">` | `max-width` |
| `textSize` / `textColor` | `font-size` / `color` |
| `textStyle` | `font-weight` (`italic` → `font-style`) |
| `fontFamily` / `rootColor` | `font-family` / `--root-color` |
| hex tanpa `#`, mis. `0f172a` | `#0f172a` |

`*.rpx` adalah view: tulis di `res/` (template) atau `styles/` (style),
bukan di `app/` yang hanya berisi logic.

## meta — `res/meta.rpx` → `<meta>`

`res/meta.rpx` mendefinisikan tag `<meta>` global dengan sintaks assignment.
Setiap baris `key = value` diterjemahkan otomatis; hasilnya tersedia sebagai
`resources.meta` (string HTML berisi tag `<meta>` dipisah baris baru).

```rupa
# res/meta.rpx
charset = "UTF-8"
viewport = {
  width: "device-width",
  initialScale: 1
}
description = "Contoh aplikasi Rupa."
themeColor = "#2563eb"
```

```html
<!-- resources.meta -->
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="description" content="Contoh aplikasi Rupa.">
<meta name="theme-color" content="#2563eb">
```

Aturan terjemahan:

| Sumber | Hasil |
|---|---|
| `content = "..."` / `charset = "..."` | `<meta charset="...">` |
| `viewport = "..."` / `view = "..."` | `<meta name="viewport" content="...">` |
| `viewport = { width: ..., initialScale: ... }` | `<meta name="viewport" content="width=..., initial-scale=...">` |
| `key = "..."` lain | `<meta name="key" content="...">` |
| `key = { ... }` dengan `name`/`property`/`httpEquiv` | atribut dari pasangan object |

Nilai object boleh memakai key/kutip tanpa kutip (`content`, `"content"`).
Key camelCase otomatis menjadi kebab-case (`themeColor` → `theme-color`,
`initialScale` → `initial-scale`, `httpEquiv` → `http-equiv`). Object
`viewport` tanpa `content` merangkai pasangannya menjadi content; bila
`content`/`name` ditulis eksplisit, object diperlakukan sebagai atribut.
Baris diawali `#` atau `//` adalah komentar. Object boleh multi-baris
selama kurung kurawal seimbang.

Slot `meta` otomatis disuntikkan oleh `renderAll`, `renderDocument`, dan
`renderHtml` kecuali pemanggil sudah menyediakannya sendiri. Cukup letakkan
`{{{meta}}}` (HTML mentah) di template:

```html
<!-- res/layout.rpx -->
<layout>
  {{{meta}}}
  <link rel="stylesheet" href="/styles/global.css">
  <main id="@content"></main>
</layout>
```

Tag `<layout>` terdaftar implisit sebagai marker `layout` dan dirender
sebagai `<html>`; `renderDocument` menambahkan `<!doctype html>`.

Translatornya juga diekspor sebagai `meta.build(source)` untuk dipakai
langsung pada string:

```rupa
import meta from rupa.view
print(meta.build("view = \{ content: device-width \}\n"))
// <meta name="viewport" content="device-width">
```

## Contoh end-to-end

```rupa
project/
├── spec
├── app/main.rp
├── res/template.rpx
└── serve.rp
```

```html
<!-- res/template.rpx -->
<div id="@card">
  <h1 id="@title">Judul</h1>
</div>
```

```rupa
// app/main.rp
import resources as r, render from rupa.view

print(r.id.card.tag)
// div
print(render(r.id.title, "Halo Rupa"))
// <h1 id="@title">Halo Rupa</h1>
```

```rupa
// serve.rp — dev server (rupa go dev)
import resources as r, render from rupa.view

card = r.id.card
title = r.id.title

handle(method, path) {
  return render(card, "Hello dari " + method + " " + path) +
         render(title, "rpxweb")
}
```

Penjelasan lengkap (struktur project, dev server, guard di luar
`rupa go`): [Syntax — View](../../syntax/view.md).
