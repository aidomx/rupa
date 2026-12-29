# DOM

Modul `dom` menyediakan binding DOM dan helper hydration untuk aplikasi
Rupa yang berjalan di browser. Kode aplikasi tetap ditulis dengan Rupa;
modul ini tidak mengakses DOM secara langsung, melainkan lewat **host**
yang dipasang runtime browser. Di server, adapter host bawaan sudah
terpasang otomatis, sehingga aplikasi tidak perlu menulis file host
sendiri.

```rupa
import dom from rupa.dom
```

> Halaman yang punya handler marker (`@onclick:abc`) **tidak perlu**
> menulis tag `<script>`, route `/dom.js`, atau menyajikan
> `dom.browserSource()` sendiri. Saat `renderDocument(...)` dipanggil,
> runtime browser disisipkan otomatis ke dokumen, sehingga `@onclick:abc`
> langsung bekerja seperti `onclick`. `dom.install(...)` hanya diperlukan
> untuk memasang host kustom; adapter server-side sudah aktif tanpa
> pemanggilan apa pun.

## Contoh

```rupa
import dom from rupa.dom
import signal, computed from rupa.reactive

pub main() {
  count = signal(0)
  parity = computed(() => count.get() % 2 == 0 ? "genap" : "ganjil")

  dom.hydrate()

  dom.bindText("@count", count)
  dom.bindText("@parity", parity)
}

// Marker event: `@onclick:clickme` = klik untuk elemen id="@clickme".
@onclick:clickme
handleClick(e: Event) {
  count.update((v) => v + 1)
}
```

Di server, adapter bawaan mencatat binding teks per marker. Template
membacanya lewat `dom.slot`, tanpa host file dan tanpa `dom.install`:

```rupa
import dom from rupa.dom
import renderAll from rupa.view
import resources as r

dom.bindText("@count", count)

pub page() {
  return renderAll(r.id.page, {
    count: dom.slot("@count"),
    parity: dom.slot("@parity")
  })
}
```

`dom.slot("count")` dan `dom.slot("@count")` sama-sama diterima; string
kosong dikembalikan bila slot belum pernah diisi.

HTML dari server cukup memakai marker view engine seperti biasa:

```html
<button id="@clickme">click me</button>
<span id="@count">0</span>
<span id="@parity">genap</span>
```

`hydrate()` tidak membuat ulang elemen. Binding hanya mengambil node yang
sudah dirender server, sehingga isi awal tidak berkedip dan listener
langsung terpasang di node tersebut.

## Selector

| Target | Perilaku |
|---|---|
| `"@nama"` | Diterjemahkan ke `[id="@nama"]` — marker view engine Rupa |
| `"#id"`, `".class"`, `"tag"` | Diteruskan apa adanya ke `host.query()` |
| node | Dipakai langsung tanpa query |

## Fungsi

| Fungsi | Deskripsi |
|---|---|
| `install(host)` | Memasang host kustom; `install(null)` melepas host (termasuk adapter bawaan) |
| `available()` | `true` bila host sudah terpasang (default: adapter server bawaan) |
| `host()` | Host aktif atau `null` |
| `query(target)` | Mengambil node |
| `text(target, value)` | Mengisi text node; `null` menjadi string kosong |
| `slot(name)` | Teks terakhir untuk marker; `"count"`/`"@count"` sama, `""` bila kosong |
| `attr(target, name, value)` | Mengisi atribut; `null` menghapus atribut |
| `on(target, event, handler)` | Memasang listener; handler menerima event |
| `off(target, event, handler)` | Melepas listener lewat host (bila host punya `off`) |
| `addClass(target, name)` | Menambah class |
| `removeClass(target, name)` | Menghapus class |
| `toggleClass(target, name, force)` | `true` menambah, `false` menghapus, `null` membalik |
| `alert(message)` | Menampilkan alert lewat host (di server disimpan sekali pakai) |
| `takeAlert()` | Ambil dan kosongkan alert server-side |
| `script(name, message)` | Antrekan script untuk host browser; tanpa menulis HTML |
| `takeScripts()` | Ambil dan kosongkan antrean script |
| `renderScripts()` | Tag `<script>` untuk antrean (render dokumen penuh) |
| `html(target, value)` | Ganti elemen marker dengan HTML baru (patch `outerHTML`) |
| `patchesHtml()` | HTML pengganti terakhir per marker `{marker, html}` |
| `patches()` | Nilai teks terakhir per marker `{marker, text}` |
| `responseJson()` | JSON `{patches, html, scripts}` untuk respons event tanpa reload |
| `browserSource()` | Sumber host DOM browser (JavaScript) |
| `handlers()` | Handler dari marker `@event:target` sebagai `{marker, event, handler}` |
| `dispatch(target, event, payload)` | Memanggil handler marker yang cocok; mengembalikan jumlah handler |
| `hydrate()` | Memanggil hook `hydrate` host (dan memasang handler marker); `false` bila host belum ada |
| `bindText(target, source)` | Teks mengikuti signal/computed; mengembalikan `dispose()` |
| `bindAttr(target, name, source)` | Atribut mengikuti signal/computed; mengembalikan `dispose()` |
| `bindClass(target, name, source)` | Class mengikuti truthiness signal/computed; mengembalikan `dispose()` |
| `bindValue(target, source)` | Binding dua arah properti `value` + event `input`; `dispose()` melepas effect + listener |
| `bindChecked(target, source)` | Binding dua arah properti `checked` + event `change`; `dispose()` melepas effect + listener |

Semua operasi mengembalikan `null` bila host belum terpasang atau node
tidak ditemukan, sehingga binding tidak membuat program berhenti.
`slot()` mengembalikan string kosong untuk slot yang belum pernah diisi.

## Handler marker `@event:target`

Selain `dom.on`, handler event dapat dideklarasikan langsung di sumber Rupa
dengan marker. Bentuk lama memakai id marker tanpa `@`:

```rupa
@onclick:abc
handleClick(e: Event) {
  count.update((v) => v + 1)
}
```

```html
<button id="@abc">click me</button>
```

Prefix `on` dibuang menjadi nama event: `@onclick` → `click`,
`@onsubmit` → `submit`. Marker tanpa prefix itu memakai namanya apa adanya.

Target berkutip adalah selector CSS apa adanya — berguna saat id marker
tidak unik atau elemen tidak punya id:

```rupa
@onclick: ".card"
handleCard(e: Event) { ... }

@onclick: "#picker"
handlePicker(e: Event) { ... }

@onclick: "button.primary"
handlePrimary(e: Event) { ... }
```

Tanpa kutip, `abc.class` berarti `id="@abc"` + class `.class`, sedangkan
`.card`/`#id` tetap selector CSS. Handler menerima payload event dari
pemanggil. `hydrate()` ikut memasang handler ini ke host (untuk host yang
punya DOM), sedangkan `dispatch(target, event, payload)` dipakai host
server yang menerima event lewat request — inilah jalur yang dipakai
runtime browser otomatis.

```rupa
dom.dispatch("@abc", "click", { type: "click" })   // 1 bila handler jalan
dom.dispatch("abc", "click", { type: "click" })    // marker sama
dom.dispatch(".card", "click", { type: "click" })  // selector class
```

`dom.eventTargets()` mengembalikan metadata ringan
`[{ target, selector, event }]` (tanpa function handler) yang disisipkan
`renderDocument` ke halaman; `dom.eventTargetsJson()` adalah versi JSON-nya.
Browser mencocokkan klik dengan `selector`, lalu mengirim `target` kembali
ke server.

## Script dan update tanpa reload

Handler tidak perlu menulis tag `<script>` sendiri. Antrekan script lewat
`dom.script`:

```rupa
@onclick:alertme
handleAlert(e: Event) {
  dom.script("alert", "Halo dari Rupa")
}
```

Pada render dokumen penuh, `dom.renderScripts()` mengembalikan tag script
(sehingga layout cukup memakai `{{{scripts}}}`). Pada alur event browser,
`dom.responseJson()` mengirim patch teks, HTML pengganti, dan script sebagai JSON:

```json
{"patches":[{"marker":"@count","text":"1"}],"html":[{"marker":"@list","html":"<div id=\"@list\">…</div>"}],"scripts":[{"name":"alert","message":"Halo dari Rupa"}]}
```

Form `POST` ber-`action` yang punya field `event` dikirim lewat `fetch`
beserta field lain (mis. `id`, `worklist`); patch `html` mengganti elemen
marker lewat `outerHTML`, sehingga daftar bisa ditambah/diubah/dihapus tanpa
reload. `dom.html("@list", renderAll(r.id.list, slots))` cukup diisi elemen
lengkap dengan marker yang sama.

`dom.browserSource()` mengembalikan JavaScript host browser. Host itu
memasang adapter DOM asli (`query`, `text`, `attr`, `on`, class, `alert`),
mencocokkan klik dengan selector dari `window.__rupaTargets` (atau id
`@...` lama sebagai fallback), dan menangkap submit form `action="/event"`.
Target dikirim lewat `fetch` (dengan `Accept: application/json`), lalu
patch diterapkan ke node yang sudah ada — tanpa reload. Script dijalankan
dengan nama yang sama; `alert` langsung memanggil `window.alert`.

Sumber itu tidak perlu disajikan sendiri: `renderDocument(...)`
menyisipkannya inline begitu dokumen memuat marker dan program punya
handler `@event:target`. Yang masih perlu disediakan server hanyalah
endpoint dispatch — satu route, bukan dua:

```rupa
server.post("/event", (req, res) => {
  dom.dispatch(req.form.event, "click", { type: "click", marker: req.form.event })
  res.setHeader("Content-Type", "application/json")
  res.body = dom.responseJson()
})
```

Tanpa JavaScript, POST yang sama tetap bisa membalas redirect 303; halaman
berikutnya menjalankan script yang diantrekan lewat `renderScripts()`.

## Kontrak host

Runtime browser menyediakan object dengan fungsi berikut. Node adalah nilai
opaque milik host — di browser berupa elemen DOM, di tes boleh object apa pun.

```rupa
host = {
  query: (selector) => node,
  text: (node, value) => null,
  attr: (node, name, value) => null,
  on: (node, event, handler) => null,
  off: (node, event, handler) => null,   // opsional: lepas listener
  addClass: (node, name) => null,
  removeClass: (node, name) => null,
  toggleClass: (node, name, force) => null,
  alert: (message) => null,
  hydrate: () => null   // opsional
}
```

Adapter server-side bawaan memenuhi kontrak ini: `query` menerjemahkan
`[id="@x"]` kembali menjadi marker `@x`, `text` dicatat untuk `slot()`,
`alert` disimpan sekali pakai, dan operasi DOM lain tidak berefek. Kamu
hanya perlu menulis host sendiri bila ingin perilaku khusus; pasang lewat
`dom.install(...)`.

`off` opsional untuk host lama. Bila host menyediakan `off`,
`dom.bindValue` dan `dom.bindChecked` mendaftarkan pembersihan lewat
`onCleanup` (`rupa.reactive`), sehingga listener ikut dilepas saat
`dispose()` dipanggil atau saat scope pemilik unmount. `browserSource()`
menyediakan `on`/`off` dengan melacak wrapper listener per node.

Contoh host palsu untuk pengujian ada di
[`tests/execution/dom.rp`](../../../tests/execution/dom.rp).
