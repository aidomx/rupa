# Router

Halaman ini menjelaskan routing yang tersedia di Rupa saat ini: routing
server/file, parameter route, navigasi client dasar, dan bagian router
client yang belum dibuat.

## Routing server dan halaman file

Saat `rupa go dev` berjalan di proyek web tanpa `serve.rp`, halaman dicari
berdasarkan path:

- `/` → `app/main.rp` (atau `main.rp` bila tidak ada);
- `/about` → `app/about.rp`, `app/about/main.rp`, atau `app/about/index.rp`;
- `/card` → `app/card.rp`, `app/card/main.rp`, atau `app/card/index.rp`;
- `/user/42` → `app/user/[id]/index.rp` (parameter `id` = `42`);
- `/user/42/profile` → `app/user/[id]/profile.rp` (parameter `id` = `42`).

Folder `[nama]` mencocokkan satu segmen path dan nilainya tersedia di
`req.params.nama` (selalu string, belum di-decode). `index.rp`/`main.rp`
di dalam folder adalah akar rute. Segmen literal menang atas segmen
dinamis, jadi `app/user/new.rp` dipakai untuk `/user/new` walau ada
`app/user/[id]/index.rp`.

Path yang tidak punya halaman dicoba sebagai file statis di akar proyek.
Dengan `serve.rp`, `handle(method, path)` atau
`http.createServer()` menjadi peta route:

```rupa
// serve.rp
import http, spec from rupa

app = http.createServer()
app.get("/", _)                 // app/main.rp
app.get("/card/:id", (req, res) => {
  res.body = "card " + req.params.id
})
app.listen(spec.settings.port)
```

- Parameter route ditulis `:nama` dan tersedia di `req.params.nama`.
- Slash penutup dinormalisasi; method yang didukung `get`, `post`, `put`,
  `patch`, `delete`, `head`, `options`.
- `app.notFound(handler)` untuk 404 dan `app.static(prefix, dir)` untuk
  aset statis.
- `rupa go build` meng-crawl route app dari `/` untuk menghasilkan HTML
  statis bila proyek tidak memakai `wasm: true`.

Detail: [Modules — http](../modules/syntax/http.md), [View](../modules/syntax/view.md).

## Navigasi client

Di target WASM Track B, aplikasi dapat mengubah URL lewat builtin host:

```rupa
navPush("/card/1")      // history.pushState
navReplace("/card/2")   // history.replaceState
path = navCurrent()     // pathname + search + hash, atau null
```

`navPush`/`navReplace` hanya memperbarui History API; bridge tidak
memuat ulang halaman dan tidak memicu render ulang otomatis. Handler klik
tetap didaftarkan lewat `domOn`, sehingga aplikasi perlu memutuskan
kapan merender ulang setelah navigasi.

Di luar WASM, `modules/dom` menyediakan hydration server-side dan marker
`@event:target` lewat `dom.hydrate()`/`dom.dispatch()`. Lihat
[DOM](../modules/syntax/dom.md) dan [SSR dan Hydration](ssr-hydration.md).

## Head

`<head>` dokumen dibangun di server oleh view engine: `<Layout>` di
`res/layout.rpx` menerima `meta`, `styles`, `title`, `favicon`, dan
`components`; `renderDocument` menambahkan doctype dan runtime yang
diperlukan. Lihat [View](../modules/syntax/view.md).

## Belum tersedia

- Router file-based di client WASM (`app/routes`/`[id]`).
- Intercept klik link (`<a href>`) dan navigasi tanpa reload terintegrasi
  dengan router/render.
- Head manager dinamis dari client (title/meta per route).
- Asset pipeline ber-hash dan manifest aset.
- `hydrate(template, scope)` client berbasis template `.rpx`/WASM.

Status ini dicatat di `maps/ssr-hydration.md` dan
`todos/5_12_2026.md` (Fase 4).
