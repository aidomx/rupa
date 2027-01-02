# View

Modul `view` adalah view engine bawaan Rupa: template HTML murni dengan
marker `id="@name"`, dipindai otomatis, dan dirender tanpa file template
pernah ditulis ulang. Render dan parse dijalankan modul native `rupa.rpx`
di balik API `rupa.view` yang sama; buffer antara tidak menumpuk arena GC.

Template `.rpx` di halaman ini adalah template server. Untuk binding client
yang tersedia dan batas compiler template client, lihat
[Client Template](client-template.md).

```rupa
import resources as r, render from rupa.view
```

## Apa yang bisa ditulis?

Template disimpan sebagai file `.rpx` di folder `res/` project:

```html
<!-- res/template.rpx -->
<div id="@card">
  <h1 id="@title">Judul</h1>
</div>
```

Di kode, semua marker sudah tersedia sebagai `r.id.<name>` — tanpa load
manual:

```rupa
import resources as r, render from rupa.view

card  = r.id.card
title = r.id.title

print(card.tag)   // div
print(card.body)  // isi elemen (semua yang di antara open/close tag)

print(render(card, "Hello"))  // <div id="@card">Hello</div>
```

## Kapan digunakan?

Saat project `rupa go` (target web) butuh view: HTML template dipisah dari
logika (`app/`), dan engine mengurus sisanya. Ini bagian dari struktur
project standar:

```rupa
spec           konfigurasi project (legacy: .spec)
app/           logika (entry main.rp)
res/           view (.rpx) — dipindai otomatis
serve.rp       dev server (opsional, untuk rupa go dev)
dist/          hasil emisi statis (rupa go build)
```

Untuk dokumentasi berbasis markdown, set `view.engine: markdown` di
`spec` (legacy `.spec`) agar `res/**/*.md` ikut dirender dan bisa diakses lewat
`resources.pages` / `resources.page()` — rincian di
[Modules — View](../modules/syntax/view.md#engine-markdown--viewengine).

## Apa hasilnya?

### r.id — auto-scan

Saat modul `resources` dimuat di bawah `rupa go`, SEMUA file `.rpx` di
`res/` (rekursif ke subfolder) dipindai. Setiap marker `id="@name"`
menjadi anggota `r.id.<name>`:

```rupa
r.id.card.name    // "card"
r.id.card.tag     // "div"
r.id.card.open    // open tag lengkap: <div id="@card">
r.id.card.body    // isi elemen
r.id.card.html    // elemen utuh (open + body + close)
r.id.card.pos     // offset elemen dalam file
r.id.card.source  // path relatif file sumber ("res/template.rpx")
r.id.card.children // marker yang berada di dalam elemen ini (langsung)
```

`children` memungkinkan komposisi bertingkat: untuk template
`<div id="@card"><h1 id="@title">Judul</h1></div>`, `r.id.card.children`
berisi `[r.id.title]` (child langsung, urut posisi).

### nama marker ganda

`r.id.<name>` tetap handle tunggal untuk nama yang dipakai berulang:
kemunculan **pertama** yang dipilih, dan scan **tidak** berhenti lagi.
Marker per file tersedia lewat `r.file(path)`, jadi nama seperti `@root`
boleh berulang antar komponen:

```rupa
r.file("res/pages/landing.rpx").root   // marker @root di file itu
r.find("landing")                      // lookup dinamis, sama dengan r.id
r.parse("<div id=\"@x\">hi</div>")     // scan potongan HTML langsung
```

### render — suntik konten

`render(el, content)` mengganti isi elemen dengan konten baru dan
mengembalikan HTML utuh. Hasil hanya hidup di memori / respons server —
file `.rpx` tidak pernah ditulis:

```rupa
render(r.id.card, "Halo")
// <div id="@card">Halo</div>
```

#### HTML mentah ditolak

`render` menolak isi yang mengandung tag HTML:

```rupa
render(r.id.card, "<h1>Hello world</h1>")
// UnsafeHtmlError: render() rejects raw HTML; add @unsafe:html ...
```

Alasannya: `render` menyisipkan isi apa adanya, jadi string biasa yang
berisi tag bisa menjadi XSS. Jalur aman = marker `{{path}}` di template
(teks di-escape) atau `{{{path}}}` untuk HTML yang memang tepercaya.

Bila file memang perlu menulis HTML mentah, tulis pragma sekali di
bagian atas file (sebelum kode, boleh sesudah `import`):

```rupa
@unsafe:html
import render from rupa.view

render(r.id.card, "<h1>Hello world</h1>")
```

Ejaan lain yang setara: `` `unsafe html` `` dan `'unsafe html'`. Pragma
berlaku untuk seluruh program, jadi tidak perlu diulang di tiap `render`.
Modul yang menyuntik HTML juga boleh menulis pragma di file modul itu.

#### Literal HTML

Dengan pragma yang sama, tag HTML bisa ditulis langsung sebagai nilai
string. Isi `{expr}` tetap diinterpolasi seperti string biasa; kurung
literal ditulis `\{` dan `\}`:

```rupa
@unsafe:html

name = "Rupa"
h = <h1>Hi, {name}!</h1>
print(h)           // <h1>Hi, Rupa!</h1>
print(h.length)    // 20
```

Tanpa pragma, `<` tetap operator pembanding. Lexer hanya membaca literal
HTML di file ber-pragma, dan hanya di posisi nilai (bukan sesudah
operand), jadi `x<y` tidak berubah arti.

### Binding teks — `{{path}}` / `{{{path}}}`

Saat elemen dirender (`render`, `renderAll`, `renderDocument`, atau
`renderHtml`), body dan nilai atribut menerima binding:

- `{{path}}` — teks di-escape otomatis (`& < > " '`).
- `{{{path}}}` — HTML mentah, tanpa escape.
- `\{` / `\}` — kurung literal di dalam string Rupa.

`path` boleh bertingkat (`user.name`) dan menembus object literal maupun
`new Object()`:

```html
<!-- res/components/card.rpx -->
<article id="@card" class="card">
  <h3>{{title}}</h3>
  <p>{{body}}</p>
</article>
```

```rupa
render(r.id.card, { title: "Halo", body: "<b>dunia</b>" })
// <h3>Halo</h3><p>&lt;b&gt;dunia&lt;/b&gt;</p>
```

### repeat — daftar

Atribut `repeat="slot"` menggandakan elemen untuk setiap item array.
Scope di dalam elemen = item, ditambah `{{@index}}`, `{{@first}}`,
`{{@last}}`. Path yang tidak ada di item dicari ke scope induk. Array
kosong membuat elemen hilang seluruhnya.

```html
<ul id="@list" class="steps">
  <li id="@row" repeat="steps" class="step">
    <h3>{{title}}</h3>
    <code id="@rowCmd" if="cmd">{{cmd}}</code>
  </li>
</ul>
```

```rupa
render(r.id.list, { steps: [
  { title: "Pasang", cmd: "rupa go dev" },
  { title: "Tulis", cmd: "" }
] })
```

### if — kondisional

`if="path"` menghapus elemen bila nilainya falsy; `if="!path"` untuk
negasi. Hanya menerima path, bukan ekspresi penuh. `repeat` dan `if`
boleh digabung pada elemen yang sama, dan atribut direktif (`repeat`,
`if`) dibuang dari output.

Direktif hanya diproses pada elemen bermarker `id="@..."` — binding
`{{...}}` tetap bekerja di teks mana pun. Jadi elemen kondisional/repeat
perlu marker (mis. `id="@rowCmd"` seperti contoh di atas).

### include — partial

`<include src="pages/hero.rpx">` diperluas relatif ke `res/` sebelum
scan, sehingga partial tidak perlu dipindai terpisah dan boleh dipakai
di beberapa halaman.

### renderHtml — potongan HTML

`renderHtml(source, slots)` memakai jalur sintaks yang sama untuk string
HTML langsung (tanpa file `.rpx`), berguna untuk komponen string dan
test:

```rupa
renderHtml("<p>Halo {{nama}}</p>", { nama: "Rupa" })
// <p>Halo Rupa</p>
```

### Marker event — `@event:target`

Handler event client dapat dideklarasikan di sumber Rupa dengan marker yang
merujuk elemen. Bentuk lama memakai id marker tanpa `@`:

```rupa
@onclick:abc
handleClick(e: Event) {
  count.update((v) => v + 1)
}
```

```html
<button id="@abc">click me</button>
```

`@onclick:abc` berarti event `click` untuk elemen `id="@abc"` (prefix `on`
dibuang). Target juga boleh memakai selector CSS dengan tanda kutip, sehingga
tidak bergantung pada id yang unik:

```rupa
@onclick: ".card"
handleCard(e: Event) { ... }

@onclick: "#picker"
handlePicker(e: Event) { ... }

@onclick: "button.primary"
handlePrimary(e: Event) { ... }
```

Tanpa kutip, `abc.class` adalah sugar untuk `id="@abc"` + class `.class`,
dan `.card` tetap dianggap selector class. Target berkutip adalah selector
CSS apa adanya. Marker membungkus function berikutnya; function tetap dapat
dipanggil biasa. Registry handler dibaca oleh `rupa.dom` lewat
`dom.handlers()` / `dom.dispatch()`. Saat `renderDocument(...)`
menghasilkan dokumen yang memuat handler tersebut, metadata target dan
runtime browser (penangkap event) disisipkan otomatis — tidak ada tag
`<script>` atau route `/dom.js` yang perlu ditulis aplikasi. Semantik
lengkap ada di [dom](../modules/syntax/dom.md).

### renderAll / renderDocument — banyak slot

`renderAll(el, slots)` merender satu pohon marker sekaligus. `slots`
berisi nama marker → string; child dirender lebih dulu, lalu body induk
diganti dari slot bila namanya ada. Object literal maupun `new Object()`
sama-sama diterima:

```html
<!-- res/layout.rpx -->
<layout lang="id">
  <head><title id="@title">Rupa</title></head>
  <body><main id="@page"></main></body>
</layout>
```

```rupa
import resources as r, renderDocument from rupa.view

main() {
  slots = { title: "Beranda", page: "<h1>Halo</h1>" }
  return renderDocument(r.id.layout, slots)
}
```

`<layout>` adalah pseudo-tag akar dokumen: elemen ini otomatis terdaftar
sebagai marker `layout` meski tanpa `id="@..."`, dan saat dirender tag-nya
menjadi `<html>` (atribut seperti `lang` dipertahankan). Jadi cukup
menulis `<layout></layout>` untuk mendapat `<!doctype html>` + `<html>`;
tag `<layout>` mentah tidak pernah muncul di output.

`renderAll` mengembalikan elemen `<html>` saja; `renderDocument`
menambahkan `<!doctype html>` di depan sehingga hasilnya siap dikirim
sebagai respons. Marker di luar elemen yang dirender (mis. penutup)
tetap ikut karena seluruh dokumen berada di dalam elemen `layout`.

### Shorthand `<Layout … />`

Untuk dokumen yang seluruh kepalanya dibangun otomatis, tulis satu tag
self-closing:

```html
<!-- res/layout.rpx -->
<Layout id="@root" lang="id"
  components=["button"]
  styles="@import#global"
  meta="@import#meta" />
```

`resources.rp` memperluasnya **sebelum** scan marker menjadi:

```html
<!doctype html>
<html id="@root" lang="id">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<link rel="stylesheet" href="/styles/global.css">
</head>
<body>
<button id="@abc">click me</button>
{{{content}}}
{{{scripts}}}
</body>
</html>
```

Atribut:

- `id` — marker akar (`id="@root"` → `r.id.root`). Tanpa `id`, marker
  menjadi `layout`.
- `lang` dan atribut HTML lain — diteruskan ke `<html>`.
- `meta="@import#meta"` — membaca `res/meta.rpx` lalu menerjemahkannya
  menjadi tag `<meta>` (lewat `rupa.view.meta`). Nilai array juga
  didukung.
- `styles="@import#global"` — mencari `styles/global.css`,
  `res/styles/global.css`, `res/global.*`, dst. File `.css` menjadi
  `<link rel="stylesheet">`; file `.rpx` di-build menjadi `<style>`
  inline.
- `favicon` — menambahkan `<link rel="icon" …>` di `<head>`. Nilai boleh
  URL biasa/data URI, atau pasangan atribut `key:value`:
  `favicon="/icon.ico"`, `favicon="data:,"` (favicon kosong, tanpa
  request tambahan), atau
  `favicon="rel:apple-touch-icon, href:/apple.png, sizes:180x180"`.
  Data URI utuh juga boleh lewat pasangan atribut:
  `favicon="href:data:image/svg+xml,…,"` (perhatikan `:` setelah
  `data`).
- `components=[…]` — isi `<body>`:
  - `"button"` → seluruh `res/components/button.rpx`;
  - `"button#abc"` → sugar untuk `{button: {id: "@abc"}}`;
  - `{button: {id: "@abc", value: "click me"}}` → template komponen
    dirender dengan props tersebut; `value`/`text`/`content`/`label`
    mengganti isi elemen akar, key lain menjadi atribut.
- `title` — menambahkan `<title>` di `<head>`.

Slot `{{{content}}}` dan `{{{scripts}}}` selalu disediakan (kecuali sudah
ditulis eksplisit di `components`), sehingga shorthand tetap bisa dipakai
sebagai layout dan diisi lewat
`renderDocument(r.id.root, { content: …, scripts: … })`.

### Dev server (rupa go dev)

Dengan `serve.rp` di root project, `rupa go dev` menjalankan dev server
dengan hot reload. `handle(method, path)` menyuplai respons tiap request.
Fungsi ini opsional: tanpa `handle`, server tetap jalan dan membalas teks
`rupa` (perilaku dev server default), jadi `serve.rp` bisa dipakai hanya
untuk kustomisasi lain seperti import dan inisialisasi.

```rupa
// serve.rp
import resources as r, render from rupa.view

card  = r.id.card
title = r.id.title

handle(method, path) {
  if path.startsWith("/card/") {
    return render(card, path.slice(6, path.length))
  }
  return render(card, "Hello dari " + method + " " + path) +
         render(title, "rpxweb")
}
```

```sh
$ rupa go dev
serve: http://127.0.0.1:8000 (dev server — serve.rp)
serve: hot reload aktif — Ctrl+C untuk berhenti
/ GET 200 text/html 4339 4.6ms
/styles/global.css GET 200 text/css 1322 4.0ms
/tidak-ada GET 404 text/html 9 1.6ms
```

Setiap request menghasilkan satu baris catatan network dengan format
`PATH METHOD STATUS TYPE SIZE TIME`. `TIME` adalah durasi request dalam
milidetik, `SIZE` panjang body, dan `TYPE` MIME type tanpa parameter
charset. Log ini hanya muncul di `rupa go dev`; server biasa dan build
statis tetap tenang. Catatan berlaku sama untuk server app-style
(`http.createServer`), `handle(method, path)`, dan dev server default.

**Port sendiri.** Binding `port` di `serve.rp` menang atas
`spec.settings.port` (fallback `.spec`, dan default 8000):

```rupa
// serve.rp
port = 3000

handle(method, path) {
  return "Hello " + path
}
```

Mengubah `port` saat dev server berjalan ikut diterapkan lewat rebind saat
hot reload, bukan cuma dianggap perubahan file biasa.

**Routing halaman otomatis.** Gaya app (`http.createServer`) membuat
`serve.rp` cukup jadi peta route; halaman dilayani dari `app/`:

```rupa
// serve.rp
import http, spec from rupa

app = http.createServer()
app.get('/', _)          // app/main.rp
app.get('/card', _)      // app/card.rp (atau app/card/main.rp)
app.listen(spec.settings.port)
```

```rupa
// app/main.rp
import resources as r, render from rupa.view

main() {
  render(r.id.card, "Hello dari " + req.path)
}
```

`main` dipanggil server tiap request; tidak perlu import dari
`serve.rp`. Param `req, res` opsional (tanpa param, keduanya tetap
tersedia sebagai binding halaman). Body diambil dari `res.body`, string
hasil `return`, atau expression statement terakhir — `render(...)` cukup
ditulis sebagai statement, tidak perlu dibungkus `res.body =`.

Halaman `app/main.rp` boleh memakai function `main()` atau `class main`
dengan `construct()`. Keduanya dipanggil per request; pada class,
`construct()` menerima `this` = instance dan boleh memakai `req`/`res`
seperti function main.

Route berparameter memakai `:nama` dan nilainya ada di `req.params`:

```rupa
app.get('/card/:id', (req, res) => {
  res.body = "card " + req.params.id
})
``` `app.listen` memblokir setelah bind — log siap bisa jadi
argumen ke-2: `app.listen(8000, "Server run on ...")`. Karena listen
memblokir, runner `rupa go dev` tidak membuka port lain: halaman dan port
sepenuhnya milik `serve.rp`. Runner tetap memantau `hot.list` lalu
menjalankan ulang `serve.rp` saat file berubah.

### Tanpa serve.rp — server default

`serve.rp` tidak wajib. Bila file itu tidak ada, `rupa go dev` menjalankan
server default dari `spec.settings` (`host`/`port`; fallback `.spec`) yang langsung menyajikan
aplikasi:

- `/` dijalankan dari entry project — `app/main.rp`, atau `main.rp` bila
  `app/main.rp` tidak ada;
- path lain dicoba sebagai halaman otomatis: `/about` → `app/about.rp`,
  `app/about/main.rp`, atau `app/about/index.rp`; `/card` → `app/card.rp`,
  `app/card/main.rp`, atau `app/card/index.rp`;
- segmen dinamis memakai folder `[nama]`: `/user/42` →
  `app/user/[id]/index.rp` dan `/user/42/profile` →
  `app/user/[id]/profile.rp`, dengan nilai `id` di `req.params.id`;
- bila tidak ada halaman yang cocok, file statis di akar project dilayani
  (termasuk `index.html` untuk `/`), mirip `python3 -m http.server`.

File statis hanya dilayani bila ekstensinya masuk whitelist aset publik:
`.html`, `.htm`, `.css`, `.js`, `.mjs`, `.json`, `.map`, `.svg`, `.webp`,
`.png`, `.jpg`, `.jpeg`, `.gif`, `.ico`, `.avif`, `.bmp`, `.woff`, `.woff2`,
`.ttf`, `.otf`, `.eot`, `.txt`, `.xml`, `.webmanifest`, `.wasm`, `.mp4`,
`.webm`, `.mp3`, `.wav`, `.ogg`, `.pdf`, dan `.php` (dijalankan, bukan
diunduh). Path dengan segmen berawalan titik (`.env`, `.git`, `.rupa-format`)
selalu 404. Jadi data seperti `data/app.db`, `app/main.rp`, atau `spec`
tidak bisa diambil lewat URL walaupun ada di akar project, dan `rupa go build`
tidak menyalinnya ke `dist/`.

Situs statis murni (tanpa `main.rp`/`app/main.rp` dan tanpa `spec`/`.spec`) yang
punya `index.html`, `index.htm`, atau `index.php` juga jalan dengan
`rupa go dev`: port default 8000, `/` menyajikan index di akar project
(urutan prioritas `index.html`, `index.htm`, `index.php`), `/sub/`
menyajikan index di folder itu, dan file lain dilayani bila ekstensinya
masuk whitelist di atas.
File `.php` dijalankan lewat binary `php` yang terpasang di mesin (output-nya
dilayani sebagai `text/html`, query string tersedia di `$_GET`); bila `php`
tidak ada, server membalas 500 `php not found`.

Entry dan halaman memakai `main()` atau `class main` dengan `construct()`,
dan boleh mengembalikan object respons lengkap:

```rupa
// app/main.rp
@unsafe:html
import render, resources as r from rupa.view

main() {
  return {
    status: 200,
    location: "",
    contentType: "text/html",
    body: render(r.id.document, { content: r.id.content.html })
  }
}
```

Halaman di-parse ulang tiap request (modul lokal ikut di-reset), jadi
perubahan `app/`, `res/`, dan file yang diimpor langsung terlihat tanpa
restart. Ini adalah hot reload bawaan server default; `hot.reload` tetap
mengatur polling watcher untuk project yang memakai `serve.rp`.

**Ambil alih server.** Tanpa `handle`, `serve.rp` boleh memutar server-nya
sendiri. Runner lalu tidak membuka listener sama sekali:

```rupa
// serve.rp — loop milik serve.rp, runner tidak bind
import http from rupa

own(req, res) {
  res.body = "dari serve.rp: " + req.path
}

http.server(3000, own)
```

Untuk loop manual, pakai `net.listen(...)` + `net.accept(...)`; selama loop
itu berjalan, blok `rupa go dev` ikut menahan proses sehingga runner tidak
pernah membuka port 8000. Di mode ambil-alih runner memantau `hot.list`
dan me-reload `serve.rp` (server lama dihentikan, lalu re-bind).

### Build statis (rupa go build)

`rupa go build` menghasilkan situs statis dari `serve.rp` yang sama —
tanpa `build.rp`. Runner menjalankan `serve.rp` tanpa membuka listener,
lalu meng-crawl route app dari `/`:

- HTML ditulis sebagai `<path>/index.html` (clean URL).
- Aset dari `<link>` / `<script>` / `<img>` ikut ditulis apa adanya.
- URL absolut same-origin (`href="/..."`, `src="/..."`) diubah menjadi
  relatif, jadi hasilnya jalan di akar domain maupun subpath.
- `app.notFound(...)` ditulis ke `404.html`.

Tujuan emisi diatur dari `spec` (legacy `.spec`):

```rupa
build: "{root}/dist"
```

Bentuk map dipakai bila `404.html` butuh base absolut untuk subpath:

```rupa
build: { dest: "{root}/dist", base: "/rupa/" }
```

`base` juga bisa dibaca dari env `DOCS_BASE`. Route non-app (serve.rp
dengan `handle(method, path)` atau tanpa `app.get`) tidak bisa di-crawl;
runner lalu jatuh ke `build.rp` bila ada. Tanpa `build.rp` dan tanpa
serve.rp app-style, halaman server default (entry `app/main.rp` +
`app/<path>.rp`, fallback aset statis) di-crawl seperti `rupa go dev` —
jadi `rupa go build` tetap menghasilkan HTML di `dist/`, bukan sekadar
menjalankan entry sekali.

Mode dev/build dan `spec` dijelaskan di
[Spec](spec.md#mode-dev--build-rupa-go).

Di luar `rupa go` (mis. eksekusi file langsung), `spec.root` tidak ada —
auto-scan tidak jalan dan `r.id` tetap object kosong. Guard yang tepat:

```rupa
if type(r.id.card) != "object" {
  print("marker @card tidak ditemukan")
}
```
