# template-client

Alur binding client `modules/dom` (non-WASM) dan hydrate WASM di atas DOM
hasil SSR. Status: binding teks/attr/class/form, keyed diff + LIS,
`keyedApply` (remove/insertBefore/move), adapter host palsu +
`browserSource` ada. Template `.rpx` client (compiler
`wasm_rpx.c`) sudah **dilepas**: template `.rpx` dirender server dengan
`rupa.view` + engine `bade/src/rpx.c`; WASM hanya hydrate DOM yang sudah
ada lewat `app/client.rp` dan `modules/dom/wasm.rp`. Dokumentasi pengguna:
`rupadocs/res/syntax/client-template.md` dan
`rupadocs/res/modules/syntax/dom.md`.

## Diagram alur

```text
modules/dom/dom.rp
  dom.install(adapter)                    host kontrak: query/text/attr/
                                          prop/on/off/class/alert/hydrate
  dom.bindText(@x, signal)  -> effect(() => text(@x, signal.get()))
  dom.bindAttr(@x, k, sig)  -> effect(() => attr(@x, k, sig.get()))
  dom.bindClass(@x, c, sig) -> effect(() => toggleClass(@x, c, truthy))
  dom.bindValue(@x, sig)    -> on(input) -> sig.set(event.value)
                               effect(() => prop(@x, value, asText))
                               onCleanup(dispose: stop + off(input))
    dom.bindChecked(@x, sig)     -> on(change) -> sig.set(truthy(checked))
                               effect(() => prop(@x, checked, truthy))
                               onCleanup(dispose: stop + off(change))
  dom.off(target, event, handler) -> adapter.off(node, event, handler)
  dom.keyedApply(container, prevKeys, nextKeys, prevNodes, createNode)
    -> keyedDiff -> remove / insertBefore / move node yang bertahan
    -> kembalikan node sejajar nextKeys (listener tidak hilang)

modules/dom/browser.rp browserSource()
  host JS: query/text/attr/prop/on/addClass/removeClass/toggleClass/alert
  event form action="/event" -> fetch POST -> patch teks/html + script

keyedDiff(prevKeys, nextKeys)
  removes = key lama yang hilang
  oldPositions = posisi lama key yang bertahan (urutan next)
  lisMarks(oldPositions) -> patience sorting + binary search O(n log n)
  stableKeys = LIS
  pindai next dari belakang -> inserts/moves {key, before}
  reverseList(items) -> loop `rev i = len-1; i >= 0; i -= 1` (out.push)

keyedApply(container, prevKeys, nextKeys, prevNodes, createNode)
  removes -> adapter.remove(node)
  inserts/moves -> apply dari belakang supaya anchor `before` sudah terpasang
                    -> adapter.insertBefore/move(parent, node, before)
  before null -> adapter.append(parent, node)
  hasil: array node sejajar nextKeys
```

```text
SSR + hydrate WASM (examples/web-reactive/todo)
  server:
    app/main.rp -> renderDocument(r.id.page, slots)    (rupa.view + rpx)
    serve.rp    -> GET / halaman SSR; /__rupa -> dist/; /assets -> assets/
  build/dev (wasm: true + app/client.rp ada + serve.rp ada):
    goFindClientEntry() -> app/client.rp (entry WASM)
    goWasmEmit(entry, dist) -> dist/app.wasm, rupa-host.js, manifest.json
    go build: serveBuild menimpa dist/index.html dengan halaman SSR;
              manifest.json + app.wasm disalin ke dist/__rupa/
    go dev:   goWasmWatchStart + serveRun (SSR server + hot reload)
  client (app/client.rp):
    import dom from rupa.dom
      rewrite_module (rewriteSetWasmStdlib) resolve rupa.dom -> wasm.rp
      `import dom from rupa.dom` -> namespace binding (direct funcref)
      `dom.text(...)` -> irCall langsung ke fungsi modul (tanpa object)
    modules/dom/wasm.rp: query/text/attr/prop/on/off/value/create/
      createText/append/appendNode/remove/clear/focus/hydrate
      -> builtin host dom* (IR murni, tanpa interpreter)
    bridge: dom_query("@nama") -> document.querySelector('[id="@nama"]');
            assetUrl() relatif ke import.meta.url
```

## Tabel titik keputusan

| Lokasi | Keputusan |
|---|---|
| `modules/dom/dom.rp : resolve` | selector string -> `toSelector` (`@nama` -> `[id="@nama"]`); non-string node diteruskan |
| `: off` | panggil `adapter.off(node, event, handler)` bila host menyediakan `off`; host lama tanpa `off` tetap aman (no-op) |
| `: bindValue/bindChecked dispose` | hentikan effect + `off` listener; didaftarkan lewat `onCleanup` agar ikut dilepas saat scope/effect unmount |
| `: prop` | pakai `adapter.prop` bila ada, fallback `adapter.attr` |
| `: eventValue/eventChecked` | ambil `event.target.value/checked` atau `event.value/checked` (objek) atau nilai mentah |
| `: lisMarks` | binary search pada `tails`; `prev[pos]` merekonstruksi LIS |
| `: keyedDiff` | key tidak ada di prev -> insert; bertahan di luar LIS -> move; sisanya stabil |
| `: reverseList` | membalik urutan array dengan loop `rev` mundur (bukan sort) |
| `modules/dom/browser.rp` | `prop` set properti DOM (boolean/number/string); `on`/`off` melacak wrapper listener di `node.__rupaHandlers`; event delegation dicocokkan selector target |
| `modules/dom/wasm.rp` | adapter WASM subset `rupa.dom`; hanya memanggil builtin host `dom*` |
| `core/src/compiler/ir/rewrite_module.c` | saat `rewriteSetWasmStdlib(true)`, `rupa.<pkg>` di-resolve ke `modules/<pkg>/wasm.rp`; single import yang bukan nama ekspor (mis. `import dom from rupa.dom`) menjadi namespace binding |
| `core/src/compiler/ir/rewrite_expr.c` | member call `alias.member(...)` pada namespace modul -> `irCall` langsung; nama builtin host tidak ikut di-prefix saat modul di-inline |
| `runtime/web/host.js.template : dom_query` | selector berawalan `@` diterjemahkan ke `[id="@..."]` |
| `runtime/web/host.js.template : assetUrl` | URL manifest/app.wasm relatif terhadap `import.meta.url` (fallback `./`) |
| `core/src/prompt/go.c : goWasmEmit` | mode dev: build id di-mix dengan hash sumber `.rp/.rpx/spec` agar perubahan template SSR memicu reload |
| `core/src/prompt/go.c : build` | setelah `serveBuild`, `manifest.json` + `app.wasm` disalin ke `dist/__rupa/` untuk bridge di `dist/__rupa/rupa-host.js` |

## Tabel file terkait

| File | Peran |
|---|---|
| `modules/dom/dom.rp` | binding API, keyed diff + LIS, keyedApply, host adapter server/palsu |
| `modules/dom/keyed.rp` | keyedDiff/lisMarks/keyIndex bersama untuk adapter server |
| `modules/dom/index.rp` | export package `rupa.dom` |
| `modules/dom/wasm.rp` | adapter WASM `rupa.dom` (builtin host `dom*`) + keyedApply (salinan keyed lokal) |
| `codegen/src/wasm/wasm_rpx.c` | ekspansi source-to-source `res/view/**/*.rpx` menjadi renderer Rupa untuk client WASM |
| `modules/dom/browser.rp` | sumber host DOM browser (JS generated server-side) |
| `tests/execution/dom.rp` | unit test binding/form/keyed diff/off listener |
| `tests/browser/run_keyed.pl` + `tests/browser/keyed/` | keyedApply pada Firefox headless: multi-insert, reorder, remove, node identity |
| `tests/stress/leak.rp` | leak test mount/unmount 1000x + update 100k (listener form dilepas) |
| `modules/view/render.rp` | server-side `.rpx` render |
| `core/src/compiler/ir/rewrite_module.c` | inline modul lokal + adapter WASM stdlib |
| `core/src/compiler/ir/rewrite_expr.c` | namespace member call + builtin host di modul |
| `core/src/prompt/go.c : goCompileWasmEntry` | rewrite dengan mode stdlib WASM; entry client.rp |
| `examples/web-reactive/todo/res/page.rpx` | template SSR TodoMVC |
| `examples/web-reactive/todo/app/main.rp` | SSR `renderDocument(r.id.page, ...)` |
| `examples/web-reactive/todo/app/client.rp` | hydrate DOM + state/event memakai `rupa.dom` |
| `examples/web-reactive/todo/serve.rp` | server SSR + static `/assets`, `/__rupa` |
| `tests/wasm/host/run_bridge.mjs` | uji bridge + DOM palsu |
| `tests/wasm/host/run_rpx_codegen.mjs` | build fixture web untuk source expander `.rpx`: bind/class/key, event, include, dan error raw HTML |
| `tests/wasm/host/run_security.mjs` | uji sanitasi DOM bridge |
| `todos/5_12_2026.md` | rencana Fase 3–4 |

## Perintah verifikasi

```sh
satria -w -j4 --dev
./bin/rupa exec tests/execution/dom.rp
./bin/rupa exec tests/execution/view_render.rp
./bin/rupa exec tests/stress/leak.rp

# keyedApply browser test (Firefox headless + Marionette)
./bin/rupa test web
# atau langsung: perl tests/browser/run_keyed.pl

# SSR + hydrate WASM
cd examples/web-reactive/todo && ../../../bin/rupa go build
../../../bin/rupa go dev
node tests/wasm/host/run_bridge.mjs
node tests/wasm/host/run_security.mjs
node tests/wasm/host/run_rpx_codegen.mjs
# uji hydrate DOM palsu (query `@...`, add/toggle/filter/remove/clear)
```

## Batas dan known issues

- Hydrate WASM memakai subset IR murni + builtin host; modul stdlib `rupa.*`
  lain di luar `rupa.dom` belum punya adapter `wasm.rp`.
- Build web WASM memindai `res/view/**/*.rpx`, menambahkan fungsi
  `rpx_<path>(root, scope)` ke source client, dan mengharuskan client
  memanggil renderer secara eksplisit. Ini source-to-source, bukan descriptor;
  yang didukung: markup, path interpolation, `if`, `repeat`, event,
  `bind:value`/`bind:checked`, `class:<nama>`, `key` (menulis
  `data-key`), dan include. Lihat `codegen/src/wasm/wasm_rpx.c` serta
  `tests/wasm/host/run_rpx_codegen.mjs`.
- `bind:` menulis balik ke property path di scope (bukan signal); renderer
  belum menjalankan ulang effect. `key` baru menandai identitas lewat
  `data-key`; keyed diff/update granular belum diintegrasikan.
- `dom.value`/`dom.focus`/`dom.clear` dan varian `*Node` adalah tambahan
  adapter WASM; API server `modules/dom/index.rp` belum mengekspornya.
- `keyedApply` memakai `remove`/`insertBefore`/`move` (server, JS browser, WASM). Penempatan berjalan dari kanan ke kiri atas `nextKeys`; anchor adalah node di sebelah kanannya yang sudah masuk DOM. Hanya node baru (tidak ada di `prevKeys`) dan node `movedKey` yang dipindah, jadi anchor selalu child yang sah. Uji browser nyata ada di `tests/browser/run_keyed.pl`.
- Bridge mengirim handle event ke handler WASM lewat `rupa_dispatch(handlerId, eventHandle)`; properti `type`/`id`/`value`/`checked` tersedia untuk parameter bertipe `Event`/`HTMLElement` (lihat `host-abi.md`, `wasm-backend.md`).
- `dom.on`/`dom.off` butuh host yang menyediakan `off` untuk melepas
  listener; adapter tanpa `off` (host lama) hanya menghentikan effect.
- Leak test mount/unmount 1000x + update 100k lulus (`tests/stress/leak.rp`, heap stabil).
\n\n## Catatan 31 Des 2026: jalur @post dan alert (design/clientssr.md §10)
- Handler `@post: <target>` (statement.c: prefix `on` dibuang) diambil oleh
  `pageDispatchPost` (page.c) bila POST membawa field `event` yang cocok. Kode halaman
  tidak dijalankan; objek balikan handler menjadi respons (403 untuk penolakan).
- `alert` ada di runtime browser (`modules/dom/browser.rp`), belum di host ABI wasm.\n

## Catatan binding marker WASM
- Di `.rpx`, handler `@on<event>:target` pada `id="@target"` menggantikan `on:<event>` untuk event yang sama; marker juga mengikat tanpa atribut `on:`. Regresi ada di `tests/wasm/host/run_rpx_codegen.mjs`.
