# SSR dan Hydration

Rupa merender halaman di server dengan `rupa.view`, lalu client
memakai kembali DOM yang sama. Bagian ini menjelaskan `renderHydratable`,
`data-rid`, dan `dom.hydrate()`.

## renderHydratable

`renderHydratable(el, slots)` merender dokumen seperti `renderDocument`
(doctype, runtime event marker, antrean script), lalu menambahkan atribut
`data-rid` berurutan pada setiap elemen pembuka:

```rupa
import resources from rupa.view
import renderHydratable from rupa.view

parsed = resources.parse("<div id=\"@card\"><h1>{{title}}</h1></div>")
html = renderHydratable(parsed[0], { title: "Hai" })
// <!doctype html>
// <div id="@card" data-rid="r1"><h1 data-rid="r2">Hai</h1></div>
```

Aturan penandaan:

- `r1`, `r2`, ... mengikuti urutan tag pembuka pada hasil render.
- Tag yang sudah punya `data-rid` tidak diubah.
- Komentar, doctype, tag penutup, serta isi `<script>`/`<style>` tidak
  disentuh; tag `script`/`style` tidak diberi `data-rid`.
- Untuk template + data yang sama, urutan `data-rid` sama di server dan
  client.

`addRids(html)` tersedia terpisah bila hanya perlu menandai potongan HTML.

## Hydration di client

Di server, `dom.hydrate()` memanggil hook `hydrate` pada host (bila ada),
lalu memasang handler marker `@event:target` ke node yang sudah ada.
Binding seperti `dom.bindText`, `dom.bindValue`, dan `dom.bindChecked`
membuat effect pada node yang sudah ada, jadi DOM tidak dibuat ulang.

```rupa
import dom from rupa.dom

node = dom.query("@count")
dom.bindText(node, count)
dom.hydrate()
```

## Hydrate WASM

Untuk proyek `wasm: true` dengan `serve.rp` dan `app/client.rp`, halaman
`.rpx` dirender server dengan `rupa.view`, sedangkan `app/client.rp`
dikompilasi WASM untuk hydrate DOM yang sudah ada:

```rupa
import dom from rupa.dom

dom.hydrate()
dom.on("@add", "click", () => addNew())
dom.text("@open", 0)
```

Marker `id="@nama"` dicari dengan selector `@nama` (bridge mengubahnya
menjadi `[id="@nama"]`). Contoh lengkap ada di `examples/web-reactive/todo`.

## Batas saat ini

- `data-rid` berasal dari scanner HTML Rupa (menghormati kutip), bukan
  parser penuh.
- Belum ada perbandingan `data-rid` server vs client atau deteksi mismatch.
- Hydrate WASM memakai marker `id="@nama"` dan membangun ulang daftar
  dinamis dari state; belum membandingkan `data-rid`.
- Modul stdlib `rupa.*` di WASM baru didukung untuk `rupa.dom` (adapter
  `modules/dom/wasm.rp`).
- Router client file-based, link interception, dan head manager dinamis
  belum ada. Routing server (`app/*.rp` dan `http.createServer`) serta head
  dari layout server sudah tersedia; lihat [Router](router.md) dan
  [View](../modules/syntax/view.md).
