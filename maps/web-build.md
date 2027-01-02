# web-build

Alur `rupa go dev` / `rupa go build` untuk proyek web dengan penanda
`.spec` `wasm: true`. Dua bentuk didukung:

- **client-only / shell WASM** (`experiment/webwasm`): entry `app/main.rp`,
  `dist/index.html` shell, dev pakai `httpRunDefaultDev`.
- **SSR + hydrate WASM** (`examples/web-reactive/todo`): ada
  `app/client.rp` + `serve.rp`; halaman dirender server lewat `rupa.view`
  (`res/*.rpx`), WASM hanya hydrate DOM yang sudah ada dengan
  `import dom from rupa.dom` (`modules/dom/wasm.rp` + builtin `dom*`).

Keduanya sudah ter-build dan ter-serve; `go dev` sudah watch + rebuild +
reload otomatis (polling); bridge generated memuat binding DOM + platform
host. Target web non-WASM (`serve.rp`) tetap jalur lama.

Konfigurasi `meta.googleVerify` dan `settings.googleVerify` dibaca oleh
`goSpecLoad` dan diekspos sebagai `spec.meta.googleVerify` /
`spec.settings.googleVerify`. Map bertingkat harus dipisah pada koma level
terluar agar `name` dan `content` tetap satu objek; verifikasi integrasi
terlihat pada meta tag hasil `rupa go build`. Workflow docs memakai `spec`
terenkripsi yang sudah disiapkan lokal; `RUPA_SPEC_SECRET` disuplai dari
GitHub Actions secret saat build dan tidak pernah ditulis ke file. Lokal,
`rupa go dev/build --secret=...` dapat menjadi override satu kali.

## Diagram alur

```text
rupa go dev / go build (core/src/prompt/go.c)
  -> baca .spec (goSpecLoad) -> GoSpec.wasm = true
       entry = app/main.rp atau main.rp (goFindEntry)
       clientEntry = app/client.rp (goFindClientEntry)
       target = web
       mode:
         build:
           dest = build.dest / {root}/dist (goBuildDestPath)
           goWasmEmit(spec, clientEntry ? clientEntry : entry, dest,
                      dev=false, reload=false)
           [clientEntry + serve.rp ada (SSR + hydrate)]:
             serveBuild(serve.rp, dest, buildBase)
               -> dist/index.html = halaman SSR + aset hasil crawl
             salin dist/manifest.json + dist/app.wasm -> dist/__rupa/
               (bridge di dist/__rupa/rupa-host.js menemukan aset relatif)
         dev:
           dest = build.dest / {root}/dist
           goWasmEmit(spec, clientEntry ? clientEntry : entry, dest,
                      dev=true, reload=<hot.reload>)
           [clientEntry + serve.rp ada (SSR + hydrate)]:
             [hot.reload] goWasmWatchStart(spec, clientEntry, dest)
             serveRun(serve.rp, entry, port, hot.reload, hotPaths)
               server SSR milik serve.rp (GET /, /__rupa -> dist, /assets)
               hot reload: stop server + eksekusi ulang serve.rp
           [tanpa clientEntry/serve.rp dan tanpa res/**/*.rpx (client-only shell WASM)]:
             [hot.reload] goWasmWatchStart(spec, entry, dest)
             httpRunDefaultDev(NULL, dest, port, hot.reload)
               static mount "/" -> dest
               / -> index.html (text/html)
               /app.wasm -> application/wasm
               /rupa-host.js -> text/javascript

goWasmEmit:
  goCompileWasmEntry(entry, dest/app.wasm.tmp)
    lexer -> parser -> rewrite AST->IR -> compileIRWithBackend(BACKEND_WASM)
      Track B: builtin host (DOM/platform/network) -> hanya helper host yang dipakai
               (program WASI murni: 2 import; dgn host: 2 WASI + helper terpakai, maks 33)
  baca app.wasm.tmp -> goWasmCollectImports (section import id 2)
    tiap import wajib lolos goWasmCapabilityAllowed:
      wasi_snapshot_preview1.{fd_write,proc_exit} atau rupa_host.<allowlist 31>
      gagal -> hapus tmp + return 1 (app.wasm lama tidak ditimpa)
    hitung FNV-1a build id, simpan daftar imports
    [dev] build id di-mix hash sumber .rp/.rpx/spec (goWatchHash) agar
          perubahan template SSR tetap memicu reload bridge
  rename dest/app.wasm.tmp -> dest/app.wasm
  goLoadHostTemplate() -> tolak bila memuat eval(/Function( -> tulis dest/rupa-host.js (tmp + rename)
  asset pipeline:
    hapus dest/assets lama (goRemoveTree)
    root/assets/** -> dest/assets/** (whitelist ext publik, skip hidden/unsafe)
    per file: FNV-1a hash + ukuran -> GoAssetList
  tulis dest/index.html (shell + meta CSP + <pre id="out"> + module script;
    CSP: default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self';
         img-src 'self' data:; connect-src 'self'; object-src 'none'; base-uri 'none';
         form-action 'self';
    bila assets/style.css ada: <link rel="stylesheet" href="./assets/style.css?v=<hash>">, tmp + rename)
  goAuditScanDir(root) -> hitung .js/.mjs/.cjs rekursif (lewati dist/.git/node_modules)
  tulis dest/manifest.json (dev/reload, source_js/generated_js,
    assets: [{path,bytes,hash}], capabilities: ["module.nama", ...], tmp + rename)
  cetak ringkasan + audit (source js files: N, FAIL bila N>0; jumlah asset)
  [flag --audit-js] sourceJs>0 -> manifest sudah ditulis, build exit 1

browser:
  boot -> baca manifest.json (cache no-store)
        -> instantiate app.wasm?v=<build> dengan import WASI + rupa_host
        -> [manifest.reload=true] setInterval(pollReload, 1000)
             build id berubah -> location.reload()
```

## Tabel titik keputusan

| Lokasi | Keputusan |
|---|---|
| `core/src/prompt/go.c` `goSpecApply` | key top-level `wasm: true` menyalakan `GoSpec.wasm` |
| `core/src/prompt/go.c` `goCompile` | `wasmWeb` hanya bila `spec.wasm` dan target web; dengan `app/client.rp` + `serve.rp` menjadi SSR+hydrate (SSR server tetap jalan), tanpa itu tetap shell WASM |
| `core/src/prompt/go.c` `goHasResTemplates` | Tanpa `serve.rp`/`app/client.rp`: bila ada `.rpx` di `res/` -> mode SSR default; bila tidak ada template -> client-only, dev server menyajikan shell WASM statis lewat `httpRunDefaultDev`. |
| `core/src/prompt/go.c` `goCompileWasmEntry` | pipeline frontend sama dengan `run()`, lalu `BACKEND_WASM` (Track B); `rewriteSetWasmStdlib(true)` saat rewrite |
| `core/src/compiler/ir/rewrite_module.c` | `rupa.dom` target WASM di-resolve ke `modules/dom/wasm.rp`; `import dom from rupa.dom` jadi namespace binding (`dom.text(...)` -> `irCall`) |
| `runtime/web/host.js.template` `dom_query` / `assetUrl` | `@nama` -> `[id="@nama"]`; URL manifest/app.wasm relatif terhadap `import.meta.url` |
| `core/src/prompt/go.c` `goWasmEmit` | artefak `app.wasm`, `rupa-host.js`, `index.html`, `manifest.json`, `assets/**`; gagal compile = tidak menulis bridge/index/asset; semua tulis lewat `.tmp` + `rename`; manifest mencatat ukuran + build id + flag `dev`/`reload` + asset `{path,bytes,hash}` + `capabilities`; `index.html` memuat meta CSP |
| `core/src/prompt/go.c` `goWasmCollectImports` / `goWasmCapabilityAllowed` | parse section import WASM + allowlist capability (`wasi_snapshot_preview1.fd_write/proc_exit`, 31 `rupa_host.*`); import lain gagal build sebelum `rename` |
| `: goAssetScanDir` | salin recursive `assets/` dengan whitelist ext publik (css/gambar/font/media/pdf; tanpa .js/.html), skip hidden/unsafe; FNV-1a per file |
| `: goWasmEmit` (CSS link) | bila `assets/style.css` ada, `index.html` menautkan `./assets/style.css?v=<hash>` |
| `core/src/prompt/go.c` `goWasmWatchStart` | hanya saat `dev` dan `hot.reload`; perubahan `.rp`/`.rpx`/`.spec` memicu rebuild |
| `runtime/web/host.js.template` `pollReload` | `manifest.reload=true` + build id berubah -> `location.reload()`; `app.wasm` di-cache-bust dengan `?v=<build>` |
| `runtime/web/host.js.template` `imports` | shim WASI stdout/exit + objek `rupa_host` lengkap (DOM, log, storage, nav, env, timer, microtask, net_fetch/net_abort + AbortController); `rupa_dispatch(handlerId)` memanggil handler WASM, `rupa_resume` memanggil callback fetch |
| `runtime/web/host.js.template` sanitasi DOM | `dom_create` tolak tag script/iframe/object/embed/style/link/meta/base dsb.; `dom_set_attr` tolak `on*`/`style`/`srcdoc`/`http-equiv` + URL `javascript:`/`vbscript:`/`data:` non-gambar; `dom_set_prop` tolak `innerHTML`/`outerHTML`/`srcdoc`/`style`/`__proto__`/`on*` + URL berbahaya; `dom_get_value` hanya membaca `.value`; `dom_set_text` pakai `textContent`; error ke overlay dev |
| `core/src/prompt/go.c` `goLoadHostTemplate` | sumber bridge dari `runtime/web/host.js.template` (env `RUPA_WEB_TEMPLATE` menimpa); `goBridgeUnsafe` menolak `eval(`/`Function(`/`new Function` |
| `tests/wasm/host/check_budget.mjs` | menegakkan budget contoh: `app.wasm` gzip < 150 KB, bridge gzip < 8 KB, manifest `source_js=0`/`generated_js=1`, ukuran cocok file, `assets` ada dengan bytes/hash FNV-1a cocok, `capabilities` valid, `index.html` menautkan CSS ber-hash + meta CSP wajib (tanpa `'unsafe-eval'`), tanpa `eval(`/`Function(`/inline script |
| `tests/wasm/host/run_security.mjs` + `bridge_security.rp` | uji sanitasi batas DOM: tag/attr/prop/URL berbahaya ditolak, teks tetap `textContent`, operasi aman tetap jalan |
| `bade/src/http_server.c` `httpContentTypeFor` | `.wasm` -> `application/wasm` |
| `bade/src/http_server.c` `buildRewriteHtml` | URL `/...` pada atribut HTML `href`/`src` ditulis ulang menjadi relatif untuk build statis; URL yang dibuat saat runtime di kode WASM tidak ikut ditulis ulang |
| `examples/chess/app/client.rp` | URL audio memakai `./assets/sounds/...` agar tetap berada di bawah prefix repository di GitHub Pages |
| `examples/chess/.github/workflows/docs.yml` | Build rupa, build Chess dengan `DOCS_BASE`, dan deploy `dist/` ke GitHub Pages |

## Tabel file terkait

| File | Peran |
|---|---|
| `core/src/prompt/go.c` | mode dev/build, `wasmWeb`, `goWasmEmit`, `goCompileWasmEntry` |
| `runtime/web/host.js.template` | bridge host generated (WASI shim + binding DOM/platform + boot) |
| `bade/src/http_server.c` | dev server default + static mount + MIME `.wasm` |
| `codegen/src/backend.c` | dispatch `BACKEND_WASM` |
| `codegen/src/wasm/wasm_backend.c` | import/export module Track B (WASI + `rupa_host`) |
| `experiment/webwasm/.spec` | contoh konfigurasi `target: web`, `wasm: true`, port 8080 |
| `experiment/webwasm/app/main.rp` | contoh counter DOM/event (paragraf + tombol + handler `click`) |
| `experiment/webwasm/assets/style.css`, `logo.svg` | contoh asset pipeline (di-hash + disalin ke `dist/assets/`) |
| `examples/web-reactive/todo/app/main.rp` | contoh SSR: `renderDocument(r.id.page, ...)` |
| `examples/web-reactive/todo/app/client.rp` | contoh hydrate WASM TodoMVC (state + event + daftar lewat `rupa.dom`) |
| `examples/web-reactive/todo/serve.rp` | server SSR + static `/assets` dan `/__rupa` |
| `examples/web-reactive/todo/res/page.rpx` | template SSR dengan marker `@nama` |
| `examples/web-reactive/todo/.spec`, `assets/style.css` | konfigurasi `wasm: true` port 8081 + CSS todo |
| `tests/wasm/host/run_bridge.mjs` | uji bridge generated dengan DOM/localStorage/history palsu + fetch/abort |
| `tests/wasm/host/run_security.mjs` | uji sanitasi DOM bridge terhadap tag/attr/prop/URL berbahaya |
| `tests/wasm/host/check_budget.mjs` | pemeriksa budget + CSP + capability manifest + audit source JS contoh |
| `.github/workflows/wasm.yml` | CI: build, `rupa test wasm`, host/bridge, benchmark, budget |
| `maps/host-abi.md` | kontrak import/export host |
| `maps/wasm-backend.md` | compiler Track B |
| `rupadocs/res/guide/build-web.md` | panduan pengguna build/dev web |

## Perintah verifikasi

```sh
satria -w -j4 --dev
./bin/rupa test wasm
node tests/wasm/host/run_host.mjs
node tests/wasm/host/run_bridge.mjs
node tests/wasm/host/run_security.mjs
node tests/wasm/host/bench_boundary.mjs
node tests/wasm/host/bench_update.mjs
cd experiment/webwasm
../../bin/rupa go build --audit-js
cat dist/manifest.json                    # cek assets: [{path,bytes,hash}]
grep stylesheet dist/index.html           # link CSS ?v=<hash>
find dist/assets -type f | sort
node ../../tests/wasm/host/check_budget.mjs
gzip -c dist/rupa-host.js | wc -c     # budget < 8 KB gzip
cd ../../examples/web-reactive/todo
../../../bin/rupa go build --audit-js
node ../../../tests/wasm/host/check_budget.mjs examples/web-reactive/todo
../../bin/rupa go dev
# terminal lain:
curl -sSI http://127.0.0.1:8080/
curl -sSI http://127.0.0.1:8080/app.wasm
curl -sS http://127.0.0.1:8080/app.wasm -o /tmp/dl.wasm
cmp /tmp/dl.wasm dist/app.wasm
# uji watch: ubah app/main.rp, tunggu ~2 s, build id manifest harus berubah
curl -s http://127.0.0.1:8080/manifest.json | grep build
touch app/main.rp && sleep 2
curl -s http://127.0.0.1:8080/manifest.json | grep build
```

## Batas dan known issues

- Watch memakai polling mtime/ukuran, bukan inotify; menunggu 400 ms +
  250 ms settle sebelum rebuild. Folder `dist`, `.git`, `node_modules`
  dilewati. Reload otomatis sudah dikonfirmasi jalan di Firefox ESR
  headless dan Chrome 159; Safari belum diuji.
- Rebuild memakai global state compiler di thread watcher; aman selama
  server statis tidak memanggil compiler, tetapi build paralel belum
  didukung.
- Audit memindai source aplikasi untuk `.js/.mjs/.cjs` secara rekursif
  di root proyek (lewati `dist`, `.git`, `node_modules`), menulis
  `source_js` di manifest, dan mencetak FAIL bila >0; flag `--audit-js`
  membuat build gagal (exit 1). Budget ukuran artefak + daftar asset
  (bytes/hash FNV-1a) ditegakkan `tests/wasm/host/check_budget.mjs`
  (dipanggil CI `.github/workflows/wasm.yml`).
- Hanya satu entry (`app/main.rp`/`main.rp`); modul lokal `./` ikut
  di-inline lewat lowering IR murni (`rewrite_module.c`), module stdlib
  `rupa.*` masih fallback `IR_INTERP`.
- `wasm: true` khusus client Track B; proyek web server (`serve.rp`)
  tanpa `wasm: true` tetap memakai alur SSR lama.
- Hash manifest build id dan asset memakai FNV-1a 64-bit, belum SHA-256;
  asset disalin dengan nama asli (hash dipakai di manifest + query `?v=`
  pada CSS otomatis, bukan diganti nama file).
- Hanya `assets/style.css` yang ditautkan otomatis di `index.html`; asset
  lain tersedia di `dist/assets/...` dan tercatat di manifest.
- Untuk deployment GitHub Pages pada URL project `/<repo>/`, URL asset yang
  dibentuk saat runtime harus relatif (`./assets/...`), bukan root-relative
  (`/assets/...`): emitter hanya bisa me-rewrite atribut HTML `href`/`src`,
  bukan string URL yang dikirim ke host WASM seperti `Audio`.
- Watcher `rupa go dev` hanya memantau `.rp/.rpx/.spec`; perubahan file
  asset belum memicu rebuild (jalankan build ulang atau ubah file Rupa).
- Contoh sudah counter DOM/event (`domCreate`/`domAppend`/`domSetText`/
  `domOn`) dan TodoMVC client-only (`domValue` + `domOn`/`domRemove`);
  `netFetch(url, fn)` + `netAbort(id)` tersedia untuk GET callback, tetapi
  belum memakai template `.rpx` atau reactive WASM.
- Bridge generated contoh `experiment/webwasm`: 17397 B mentah /
  ~4.9 KB gzip (< 8 KB gzip); `app.wasm` 13901 B / ~5.2 KB gzip
  (9 capability: 2 WASI + 7 helper terpakai); contoh
  `examples/web-reactive/todo`: bridge 17607 B / ~4.9 KB gzip, `app.wasm`
  29099 B / ~9.1 KB gzip (12 capability: 2 WASI + 10 helper); keduanya
  `source_js=0`, `generated_js=1`, dan dicek `check_budget.mjs`.

## Dev server default non-WASM (SSR/statis, tanpa `serve.rp`)

Dipakai `rupa go dev` untuk proyek tanpa `wasm: true` dan tanpa `serve.rp`
(mis. `examples/todos`): entry `app/main.rp`/`main.rp` di-parse ulang tiap
request, lalu fallback file statis di akar project.

```text
rupa go dev (tanpa serve.rp, tanpa wasm)
  -> goDevProbeRun(entry)            (main.rp sekali, stderr dibisukan)
  -> goDevServer(spec, entry)
       -> httpRunDefaultDev(entry, root, port, hot.reload)
            devReloadEnabled = hot.reload
            app server default: / -> entry, /x -> app/x.rp, fallback statis
  -> httpDevWatchThread (hot.reload, bukan root wasm)
       polling stamp tiap 400 ms -> cetak "watch: perubahan file terdeteksi"
  -> GET /__rupa/dev   -> stamp XOR hash (path,mtime,size) file sumber
  -> respons HTML 200  -> script polling disisipkan sebelum </body>
       (dilewati bila body memuat rupa-host.js atau hot.reload false)
browser: setInterval(fetch('/__rupa/dev'), 1000)
         stamp berubah -> location.reload()
```

| Lokasi | Keputusan |
|---|---|
| `bade/src/http_server.c` `httpDevStamp` / `httpDevStampDir` | XOR hash file `.rp/.rpx/.css/.js/.mjs/.html/.htm`; lewati hidden, `dist`, `build`, `node_modules`, `vendor`, `target`; depth maks 12 |
| `core/src/prompt/page.c` `pageResolvePath` | Default dev tanpa `serve.rp`: halaman dicari per segmen; literal `<dir>/<seg>.rp` / `main.rp` / `index.rp`, lalu folder dinamis `[nama]` (nilai masuk `req.params.nama`). Catatan 2 Jan 2027, detail di `maps/ssr-hydration.md`. |
| `bade/src/http_server.c` `httpDevInjectReload` | hanya status 200 + `Content-Type: text/html`; lewati halaman `rupa-host.js`; tambah `Cache-Control: no-store` |
| `bade/src/http_server.c` `httpDevWatchThread` | thread detached saat `hot.reload` dan root bukan `dist/` wasm (cek `manifest.json`); bandingkan stamp tiap 400 ms dan cetak satu baris log saat berubah |
| `core/src/prompt/go.c` `goDevServer` | meneruskan `spec->hot.reload` ke `httpRunDefaultDev` |

| File | Peran |
|---|---|
| `bade/src/http_server.c` | dev server default, endpoint `/__rupa/dev`, injeksi script reload |
| `core/src/prompt/go.c` | `goDevProbeRun`, `goDevServer` |

Verifikasi:

```text
satria -w -j4
cd examples/todos && ../../bin/rupa go dev
curl -s http://127.0.0.1:8000/            # HTML memuat script __rupa/dev
curl -s http://127.0.0.1:8000/__rupa/dev  # stamp berubah saat file sumber berubah
# buat/ubah satu .rp -> log: watch: perubahan file terdeteksi
../../bin/rupa go build                   # dist tanpa script reload
```

Batas: hanya mode `rupa go dev` server default (bukan `serve.rp` runner,
bukan `rupa go build`). Browser belum diuji langsung (tidak ada browser di
mesin); yang diuji adalah injeksi script + perubahan stamp via curl.
