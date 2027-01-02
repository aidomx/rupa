# ssr-hydration

Alur SSR dan hydration di `modules/view` + `modules/dom`. Status:
`renderHydratable` + `data-rid` sudah ada di view (server-side Rupa) dan
`dom.hydrate()` memasang handler marker ke host. Routing server (halaman
`app/*.rp` + `http.createServer`) dan `<head>` dari layout/`resources`
sudah tersedia. **SSR + hydrate WASM** sudah jalan: `.rpx` dirender server
(`rupa.view`), `app/client.rp` dikompilasi WASM untuk hydrate DOM yang
sudah ada lewat `import dom from rupa.dom` (`modules/dom/wasm.rp` +
builtin `dom*`), dan `rupa go dev/build` mendukung mode ini bila
`app/client.rp` + `serve.rp` ada (contoh: `examples/web-reactive/todo`).
Router client file-based, link interception, head manager dinamis, dan
asset pipeline ber-hash tetap seperti sebelumnya. Dokumentasi
`rupadocs/res/guide/router.md`, `rupadocs/res/guide/ssr-hydration.md`, dan
`rupadocs/res/modules/syntax/app.md` sudah ditambahkan (sidebar otomatis
dari `resources.pages`).

## Diagram alur

```text
modules/view/render.rp
  renderDocument(el, slots)
    renderDocumentNative (bade/src/rpx.c)
    -> withRuntime: sisip <script> metadata target + /__rupa/dom.js
    -> appendScripts: sisip antrean dom.renderScripts()
  renderHydratable(el, slots)
    -> renderDocument(el, slots)
    -> addRids(html):
         scan tag pembuka elemen (hormati kutip, komentar, script/style)
         tambah data-rid="r1", "r2", ... berurutan deterministik
         lewati tag yang sudah punya data-rid; isi script/style disalin utuh

modules/dom/dom.rp
  dom.hydrate()
    adapter = runtime.host; adapter.hydrate() (bila ada)
    for marker handler @event:target -> adapter.on(node, event, handler)
  dom.bindText/bindValue/... -> effect pada node yang sudah ada

SSR + hydrate WASM (examples/web-reactive/todo)
  res/page.rpx -> app/main.rp renderDocument(r.id.page, slots)
  serve.rp -> GET / (SSR), /assets, /__rupa -> dist/
  app/client.rp -> wasm app.wasm
    import dom from rupa.dom
      rewrite_module: rupa.dom -> modules/dom/wasm.rp (namespace binding)
      dom.text/on/value/... -> irCall langsung -> builtin host dom*
    bridge dom_query: @nama -> [id="@nama"]; assetUrl() via import.meta.url
  rupa go dev: goWasmWatchStart + serveRun (SSR server, hot reload)
  rupa go build: goWasmEmit + serveBuild (SSR HTML) + salin wasm/manifest
                 ke dist/__rupa/
```

## Tabel titik keputusan

| Lokasi | Keputusan |
|---|---|
| `modules/view/render.rp : addRids` | hanya tag pembuka berhuruf yang diberi `data-rid`; `script`/`style`/komentar/closing/doctype dilewati |
| `: addRids` | rid dihitung deterministik dari urutan tag; tag dengan `data-rid=` dipertahankan |
| `: renderHydratable` | selalu memakai `renderDocument` (doctype + runtime + scripts) lalu `addRids` |
| `modules/dom/dom.rp : hydrate` | host harus ada; hook `adapter.hydrate` opsional; handler marker dipasang ke node yang ada |
| `modules/dom/dom.rp : bind*` | memasang effect ke node yang sudah ada, bukan membuat ulang DOM |
| `modules/dom/wasm.rp` | adapter WASM `rupa.dom`; semua API memanggil builtin host `dom*` |
| `core/src/compiler/ir/rewrite_module.c` | `rewriteSetWasmStdlib(true)` me-resolve `rupa.<pkg>` ke `wasm.rp`; single import nama non-ekspor (mis. `dom`) jadi namespace binding |
| `runtime/web/host.js.template : dom_query` | `@nama` -> `[id="@nama"]` agar cocok dengan marker SSR |
| `core/src/prompt/go.c : goWasmEmit` | dev: build id di-mix hash sumber `.rp/.rpx/spec` agar perubahan template SSR memicu reload |

## Tabel file terkait

| File | Peran |
|---|---|
| `modules/view/render.rp` | `renderDocument`, `renderHydratable`, `addRids` |
| `modules/view/index.rp` | export package `rupa.view` |
| `modules/dom/dom.rp` | `hydrate`, handler marker, binding effect |
| `modules/dom/browser.rp` | host browser server-side (listener target) |
| `modules/dom/wasm.rp` | adapter WASM `rupa.dom` (builtin host `dom*`) |
| `examples/web-reactive/todo/app/client.rp` | contoh hydrate WASM: query marker, event, render daftar ulang |
| `examples/web-reactive/todo/res/page.rpx` | template SSR + marker `@nama` |
| `bade/src/rpx.c` | parser/render native `.rpx` (slot, repeat, if, document) |
| `tests/execution/view_render.rp` | test `renderDocument`/`renderHydratable`/`addRids` |
| `tests/execution/dom.rp` | test `dom.hydrate` + binding |
| `rupadocs/res/guide/ssr-hydration.md` | panduan pengguna SSR/hydration |
| `rupadocs/res/guide/router.md` | routing server, navigasi client dasar, batas router client |
| `rupadocs/res/modules/syntax/app.md` | pola app server (`http.createServer`, `app/*.rp`), hydration, head, batas |
| `todos/5_12_2026.md` | rencana Fase 4 |

## Perintah verifikasi

```sh
satria -w -j4 --dev
./bin/rupa exec tests/execution/view_render.rp
./bin/rupa exec tests/execution/dom.rp
```

## Batas dan known issues

- `addRids` memakai scanner string, bukan parser HTML penuh; attribute
  `>` di dalam nilai tak berkutip belum didukung (kutip didukung).
- Belum ada perbandingan `data-rid` server vs client atau deteksi mismatch.
- Hydrate WASM tidak membandingkan `data-rid`; client memakai marker
  `id="@nama"` dan membangun ulang daftar dinamis dari state.
- Modul stdlib `rupa.*` di WASM baru didukung untuk `rupa.dom` (adapter
  `wasm.rp`); modul lain belum punya adapter.
- Router client file-based, link interception, head manager dinamis, dan
  asset pipeline (hash CSS/gambar) belum ada. Routing server sudah ada:
  halaman `app/*.rp` dan `http.createServer` (`rupadocs/res/guide/router.md`);
  head server dibentuk layout/meta/styles/favicon (`rupadocs/res/syntax/view.md`).
- Dokumentasi `router.md`/`app.md` sudah ada; sidebar docs terbentuk
  otomatis dari `resources.pages` (tidak perlu edit config sidebar).
\n\n## Catatan 31 Des 2026: dev dengan wasm
- `go dev` dengan `wasm: true` tidak lagi menyajikan `dist/index.html` untuk halaman
  SSR. Wasm dibangun ke `dist`; bridge belum disuntikkan ke HTML SSR.
- Tanpa `serve.rp`, `app/client.rp`, dan template `.rpx` di `res/`, halaman
  diperlakukan client-only dan dev server menyajikan shell WASM statis.
- Kegagalan build wasm di dev menjadi peringatan (`go.c`); SSR tetap dilayani.
- POST ke halaman diperiksa dulu oleh `pageDispatchPost` (page.c) untuk `@post`.\n

## Catatan 31 Des 2026: dispatch route POST
- `pageDispatchPost` (page.c) mencoba `@post: <target>` dulu, lalu `@route: "POST"`
  (atau `@request`). Handler route menerima `req.form` dan menjawab; `construct()` tidak
  lagi memeriksa method.
- Alias `@request` belum diuji.

## Catatan 2 Jan 2027: routing file-based `[id]` (design/clientssr.md langkah 3)
- `core/src/prompt/page.c` `pageResolvePath` sekarang menelusuri `app/` per
  segmen: literal dulu (`<dir>/<seg>.rp`, `<dir>/<seg>/main.rp`,
  `<dir>/<seg>/index.rp`), lalu folder dinamis `[nama]` (urut nama).
- `/user/42` → `app/user/[id]/index.rp`; `/user/42/profile` →
  `app/user/[id]/profile.rp`. Nilai segmen masuk ke `req.params.<nama>`
  lewat `pageApplyRouteParams` di `pageRun`; segmen literal menang atas
  dinamis (`/user/new` → `app/user/new.rp`).
- Segmen `:param` pada route explicit `_` tetap dilewati seperti dulu
  (`/card/:id` → `app/card.rp`/`main.rp`/`index.rp`).
- Berlaku di `rupa go dev` tanpa `serve.rp` (server default). router
  `http.createRouter`/`app.use`/`@routes` belum ada.
- Verifikasi manual: proyek sementara port 8099, `GET /`, `/user`,
  `/user/42`, `/user/42/profile`, `/user/new`, `/user/42/nope` → 200/200/
  `user:42`/`profile:42`/`static-new`/404. Build `satria -w -j4` sukses.
