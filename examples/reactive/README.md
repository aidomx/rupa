# examples/reactive

Contoh awal `rupa.reactive` — sinyal, computed, dan effect yang ditulis
murni dalam Rupa (belum ada native/WebAssembly).

```bash
satria -w -j4          # bangun ulang arsip modul (rupamod → embedded)
./bin/rupa examples/reactive/index.rp   # demo CLI
```

## Demo web — tombol nyata (`rupa.dom`)

Pembagian tugas:

- `serve.rp` — routing saja: `GET /` merender halaman, `POST /event`
  meneruskan marker tombol ke `app.dispatch()`.
- `app/main.rp` — signal, binding DOM, handler event, dan render dokumen.
  Tidak ada file host: adapter server-side sudah menjadi bagian internal
  `rupa.dom`.
- `res/layout.rpx` — akar dokumen memakai shorthand
  `<Layout id="@root" … />`. `resources.rp` memperluasnya menjadi
  `<!doctype html><html><head>…</head><body>…</body></html>`, dan
  `renderDocument` menambahkan doctype serta runtime event.
- `styles/global.css` — CSS global yang diimpor lewat
  `styles="@import#global"` dan disajikan pada `/styles/global.css`.
- `res/components/button.rpx` — tombol `<button id="@abc">click me</button>`.
- Runtime browser — `dom.browserSource()` (adapter DOM asli plus jembatan
  event tanpa reload) disisipkan otomatis oleh `renderDocument`, jadi
  tidak ada route `/dom.js` yang perlu disediakan.

### Shorthand Layout

Satu tag self-closing cukup untuk membangun dokumen utuh:

```html
<Layout id="@root" lang="id"
  components=["button"]
  styles="@import#global"
  meta="@import#meta" />
```

Hasilnya (sebelum render slot):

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

`components` menerima beberapa bentuk:

```html
<!-- seluruh file res/components/button.rpx -->
<Layout components=["button"] />

<!-- sugar untuk { button: { id: "@abc" } } -->
<Layout components=["button#abc"] />

<!-- props untuk template komponen ({{id}}, {{value}}) -->
<Layout components=[{button: {id: "@abc", value: "click me"}}] />
```

Slot `content` dan `scripts` otomatis ditambahkan ke `<body>`, jadi
layout tetap bisa diisi lewat `renderDocument(r.id.root, { content, scripts })`.

State dan binding ditulis di `app/main.rp`; handler memakai marker view:

```rupa
@onclick:abc
handleClick(e: Event) {
  count.update((v) => v + 1)
}
```

`@onclick:abc` adalah marker yang sama dengan `id="@abc"` pada tombol di
`res/components/button.rpx`: compiler mendaftarkannya sebagai handler
`click`, lalu `dom.dispatch` memanggilnya saat form mengirim `event=@abc`.
Tidak ada `dom.on` manual dan tidak ada logika aplikasi di `serve.rp`.

`rupa.dom` sudah membawa **adapter server-side** dan memasangnya otomatis.
Tidak ada `app/host.rp` dan tidak ada `dom.install(...)` di aplikasi:
binding teks mencatat slot per marker, lalu template membacanya lewat
`dom.slot("@count")`. Alert server disimpan sekali pakai, dan selector
`[id="@x"]` diterjemahkan kembali menjadi marker `@x`. `dom.install(...)`
tetap tersedia bila aplikasi ingin memasang host kustom. Handler berjalan
di server, signal berubah, lalu hasilnya dikirim kembali.

Saat halaman dibuka di browser, **host DOM browser** (`window.RupaDOM`)
dipasang oleh runtime yang disisipkan `renderDocument`. Form
`action="/event"` dikirim lewat `fetch` dengan `Accept: application/json`;
server membalas patch teks per marker (`@count`, `@parity`, `@log`) dan
script yang diantrekan. Host menerapkan patch ke node yang sudah ada, jadi
**halaman tidak reload**.

Alert tidak ditulis sebagai HTML di `app/main.rp`. Handler cukup memanggil
`dom.script`:

```rupa
@onclick:alertme
handleAlert(e: Event) {
  dom.script("alert", "Halo dari Rupa reactive!")
}
```

`dom.responseJson()` mengirim script itu ke browser; tanpa JavaScript,
redirect 303 tetap bekerja dan `dom.renderScripts()` merender script pada
dokumen berikutnya (sekali pakai).

```bash
cd examples/reactive
../../bin/rupa go dev
# buka http://127.0.0.1:8090
```

State signal hidup selama proses server dan dipakai bersama semua
pengunjung; restart server mengembalikan count ke 0. DOM browser memakai
patch teks dari server — bukan render ulang seluruh halaman — sehingga
klik tombol memperbarui count tanpa reload. Tanpa JavaScript, alur
POST/redirect tetap menjadi fallback.

## API

```rupa
import signal, computed, effect, untrack, resource from rupa.reactive

count = signal(0)             # count.get() / count.set(n) / count.update(fn)
doubled = computed(() => count.get() * 2)
stop = effect(() => print("%d\n", doubled.get()))
stop()                        # berhenti berlangganan
untrack(() => count.get())    # baca tanpa mencatat dependency

user = resource(() => ({ name: "Rupa" }))
user.loading.get()            # false setelah load selesai
user.data.get().name          # "Rupa"
user.refetch()                # muat ulang lewat async

# Fungsi async memakai return type `promise`.
fetchUser(id): promise { return { id: id, name: "Rupa" } }
promise = fetchUser(1)        # {status, data, error}
name = (await fetchUser(1)).name
opts = (await fetchUser(2)){trace, 5000}   # loader + timeout
```

Semantik:

- perubahan diproses dua fase — semua computed hilir ditandai dirty,
  lalu effect dijalankan sekali (tidak ada nilai basi di tengah flush);
- `set` dengan nilai yang sama (`==`) tidak memicu effect;
- computed lazy dan melepas dependency lama setiap evaluasi;
- semuanya sinkron: flush terjadi di akhir `set`, bukan di frame berikutnya;
- `resource(load)` menjalankan `load` lewat `async` lalu membaca
  handle-nya (status/data/error). Karena promise Rupa eager, `refetch()`
  selesai sebelum kembali: `loading` hanya true selama `load` berjalan.
- `await` mengembalikan data (bukan handle); call `: promise` tanpa await
  memberi handle `{status, data, error}`.
- `async` tidak menangkap error interpreter (mis. `ReferenceError`); handle
  hanya membawa status dari request yang selesai. Pakai `signal`/`effect`
  untuk status aplikasi sendiri.

## Batas versi 0.1

- Hanya `signal`, `computed`, `effect`, `untrack`, `resource`; belum ada
  `batch`, `memo` ber-dispose, atau scope/owner.
- Tidak ada deep equality atau scheduler async. Integrasi DOM ada di modul
  terpisah `rupa.dom`; adapter server-side terpasang otomatis, dan
  `dom.install(...)` hanya diperlukan untuk host kustom.
- Demo web memakai adapter server bawaan untuk render awal dan host DOM
  browser (disisipkan otomatis) untuk update tanpa reload. Patch dibatasi
  pada teks per marker.
- Belum ada target browser/WebAssembly untuk menjalankan Rupa di browser.
  Host browser saat ini adalah JavaScript yang menerapkan patch dari server;
  handler aplikasi tetap berjalan di server.
