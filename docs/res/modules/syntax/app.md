# App

Rupa belum memiliki package `import app from rupa.app`. Halaman ini
menjelaskan pola aplikasi yang tersedia sekarang: server app-style
(`http.createServer`), halaman `app/*.rp`, hydration `rupa.dom`, dan
batas bagian client yang belum diimplementasi.

## Server app-style

`import http from rupa` menyediakan `http.createServer()` dengan tabel
route. Untuk proyek web, `serve.rp` cukup mendaftarkan route dan
`rupa go dev`/`rupa go build` menjalankannya.

```rupa
// serve.rp
import http, spec from rupa

app = http.createServer()
app.get("/", _)            // app/main.rp
app.get("/card/:id", (req, res) => {
  res.body = "card " + req.params.id
})
app.listen(spec.settings.port)
```

- Route string tanpa handler menjalankan halaman `app/<path>.rp` atau
  `app/<path>/main.rp`.
- Handler eksplisit menerima `(req, res)` opsional; `req.params` berisi
  parameter `:nama`, `res.status`/`res.body` membentuk respons.
- `app.notFound(handler)` menangani path yang tidak cocok.
- `app.static(prefix, dir)` melayani aset statis.

Referensi lengkap: [HTTP](../grammar/http.md) dan
[Modules — http](http.md).

## Hydration dan DOM

`rupa.dom` memasang binding ke DOM yang sudah dirender server. Adapter
server-side aktif otomatis; `dom.hydrate()` memanggil hook host dan
memasang handler marker `@event:target`.

```rupa
import dom from rupa.dom
import signal from rupa.reactive

count = signal(0)
dom.hydrate()
dom.bindText("@count", count)
```

Lihat [DOM](dom.md) dan [SSR dan Hydration](../../guide/ssr-hydration.md).

## Router dan head

- **Server**: routing otomatis berdasarkan file `app/*.rp` dan route
  `http.createServer` sudah ada.
- **Client WASM**: primitif `navPush`, `navReplace`, `navCurrent` tersedia
  lewat builtin host Track B.
- **Belum ada**: package `app`, `mount`, router file-based di client,
  intercept link, head manager, dan `hydrate(template, scope)` client.
  Lihat [Router](../../guide/router.md) untuk pembagian ini.

## Head

Di server, `<head>` dokumen dibentuk oleh view engine lewat shorthand
`<Layout>` dan atribut `meta`, `styles`, `title`, `favicon`, serta
`components` di `res/layout.rpx`. Lihat [View](view.md). Pengubahan head
dari client setelah halaman dimuat belum tersedia.
