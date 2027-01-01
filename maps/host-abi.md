# host-abi

Kontrak host WebAssembly Rupa (Fase 2). Status: **Track B sudah
mengimplementasi DOM + platform + network host ABI** dan bridge generated
memuat binding-nya. Program WASI murni tetap hanya mengimpor 2 fungsi
WASI; program yang memakai builtin host hanya mengimpor helper `rupa_host`
yang dipakai (maksimum 38: DOM/platform/network/audio; total maksimum
33 dengan 2 WASI).
`netFetch(url, fn)` mengembalikan id request dan memakai resume callback
`(status, body)` lewat export `rupa_resume`; `netAbort(id)` membatalkan
request aktif sehingga handler tidak dipanggil. `await`/promise masih
belum. Track A (`--target wasm32-c`) belum mendukung builtin host.

## Diagram alur

```text
app.wasm (Track B, --target wasm32)
  [tanpa builtin host: hanya 2 import]
    wasi_snapshot_preview1.fd_write (i32,i32,i32,i32)->i32
    wasi_snapshot_preview1.proc_exit (i32)->()
  [dengan builtin host: 2 WASI + hanya rupa_host yang dipakai]
    rupa_host.dom_* (query/create/create_text/set_text/set_attr/remove_attr/
                    set_prop/get_value/append/insert_before/remove/move/
                    add_event/remove_event/focus/scroll_into_view/
                    batch_begin/end)
    rupa_host.event_type/event_id/event_value/event_checked (handle event)
    rupa_host.log_write, storage_get/set, nav_push/replace/current,
              env_now_ms, env_random, timer_set/clear, queue_microtask,
              net_fetch, net_abort, audio_play
  export memory, _start, rupa_start, rupa_alloc, rupa_free, rupa_gc,
         rupa_dispatch(handler_id, event_handle), rupa_resume

browser:
  index.html
    -> <script type="module" src="./rupa-host.js">
    -> rupa-host.js boot()
         fetch("./manifest.json", cache no-store) -> build id
         fetch("./app.wasm?v=<build>") -> WebAssembly.instantiate(bytes, imports)
         [manifest.reload=true] pollReload tiap 1000 ms -> reload bila id berubah
         imports.wasi_snapshot_preview1.fd_write
           -> decode UTF-8 (ptr,len) di memory.buffer
           -> tulis ke <pre id="out"> (atau console bila #out tidak ada)
         imports.wasi_snapshot_preview1.proc_exit -> simpan exit code
         imports.rupa_host.* -> DOM/localStorage/history/Date/Math/timer/
                                microtask/log/fetch + panggil exports.rupa_dispatch;
                                net_fetch -> fetch(url, AbortController) -> tulis body
                                ke rupa_alloc(len) -> exports.rupa_resume(hid,
                                status, ptr, len); net_abort -> AbortController.abort,
                                tandai cancelled, hapus dari map, resume ditekan;
                                audio_play -> cache Audio per path + clone + play()
         panggil exports._start()
  error instantiate/runtime -> pesan ke #out (console.error) + overlay
                              <pre id="rupa-error"> (dev, showError)
```

## Kontrak import `rupa_host`

String selalu `(ptr i32, len i32)` UTF-8 di linear memory; host wajib
menyalin segera. Pair `{ptr,len}` adalah 8 byte di linear memory. Handle
node adalah integer; `0` berarti null/tidak ada. Handler event/timer/
microtask/fetch disimpan di tabel handler WASM (kapasitas 1024 sel) dan
dipanggil host lewat export `rupa_dispatch(id)` (tanpa argumen) atau
`rupa_resume(id, status, ptr, len)` (dua argumen sel: status number dan
body string hasil fetch).

| Import | Signature | Builtin Rupa |
|---|---|---|
| `dom_query` | `(ptr,len)->i32` | `domQuery(selector)` |
| `dom_create` | `(ptr,len)->i32` | `domCreate(tag)` |
| `dom_create_text` | `(ptr,len)->i32` | `domText(teks)` |
| `dom_set_text` | `(node,ptr,len)->()` | `domSetText(node, nilai)` |
| `dom_set_attr` | `(node,namePtr,nameLen,valuePairPtr)->()` | `domSetAttr(node, nama, nilai)` |
| `dom_remove_attr` | `(node,namePtr,nameLen)->()` | `domSetAttr(node, nama, null)` |
| `dom_set_prop` | `(node,namePtr,nameLen,valuePairPtr)->()` | `domSetProp(node, nama, nilai)` |
| `dom_get_value` | `(node,outPtr,outCap)->i32` | `domValue(node)`; baca `.value` field form, `null` bila tidak ada |
| `dom_get_checked` | `(node)->i32` | `domChecked(node)`; boolean `.checked`, `false` bila tidak ada (`-1`) |
| `dom_toggle_class` | `(node,namePtr,nameLen,on)->()` | `domToggleClass(node, nama, on)`; `classList.toggle(nama, !!on)` |
| `dom_append` | `(parent,child)->()` | `domAppend(parent, child)` |
| `dom_insert_before` | `(parent,child,ref)->()` | `domInsertBefore(parent, child, ref)` |
| `dom_remove` | `(node)->()` | `domRemove(node)` |
| `dom_move` | `(parent,node,ref)->()` | `domMove(parent, node, ref)` |
| `dom_add_event` | `(node,eventPtr,eventLen,handlerId)->()` | `domOn(node, event, fn)`; host memanggil `rupa_dispatch(handlerId, eventHandle)` |
| `dom_remove_event` | `(node,eventPtr,eventLen)->()` | `domOff(node, event)` |
| `dom_focus` | `(node)->()` | `domFocus(node)` |
| `dom_scroll_into_view` | `(node)->()` | `domScrollIntoView(node)` |
| `dom_batch_begin` / `dom_batch_end` | `()->()` | `domBatchBegin()` / `domBatchEnd()` |
| `log_write` | `(level,ptr,len)->()` | `logWrite(level, teks)` |
| `storage_get` | `(keyPtr,keyLen,outPtr,outCap)->i32` | `storageGet(key)` |
| `storage_set` | `(keyPtr,keyLen,valPtr,valLen)->()` | `storageSet(key, nilai)` |
| `nav_push` / `nav_replace` | `(ptr,len)->()` | `navPush(path)` / `navReplace(path)` |
| `nav_current` | `(outPtr,outCap)->i32` | `navCurrent()` |
| `env_now_ms` | `()->f64` | `nowMs()` |
| `env_random` | `()->f64` | `random()` |
| `timer_set` | `(delayMs,handlerId)->i32` | `timerSet(delay, fn)` |
| `timer_clear` | `(timerId)->()` | `timerClear(id)` |
| `queue_microtask` | `(handlerId)->()` | `queueMicrotask(fn)` |
| `net_fetch` | `(urlPtr,urlLen,handlerId)->i32` | `netFetch(url, fn)`; hasil id request; `fn(status, body)` |
| `net_abort` | `(requestId)->()` | `netAbort(id)`; batalkan request aktif |
| `audio_play` | `(pathPtr,pathLen)->()` | `audioPlay(path)`; putar efek suara, gagal autoplay diabaikan |
| `audio_loop` | `(pathPtr,pathLen)->()` | `audioLoop(path)`; musik latar loop (satu aktif) |
| `audio_stop_loop` | `()->()` | `audioStopLoop()`; hentikan musik latar |

String hasil `storageGet`/`navCurrent`/`domValue` memakai buffer WASM 4096
yang dialokasikan helper; host menulis ke `(outPtr,outCap)` dan mengembalikan
panjang atau `-1` untuk null/missing. Nilai lebih dari 4096 byte dipotong.
`audioPlay` hanya berjalan setelah gestur pengguna (kebijakan autoplay
browser); bridge tidak melempar error bila `play()` ditolak.

`storageGet` mengembalikan `null` bila key tidak ada; `navCurrent`
mengembalikan `null` bila location tidak tersedia. `navPush`/
`navReplace` tidak memicu resume/render ulang otomatis.

`netFetch(url, fn)` mengembalikan id request (number). Host memanggil
`fn(status, body)` bila fetch selesai; gagal jaringan memberi `status=0`
dan `body=""`. Body dialokasikan di heap WASM lewat `rupa_alloc` sebelum
`rupa_resume`. `netAbort(id)` menandai request dibatalkan, memanggil
`AbortController.abort()` bila tersedia, menghapus dari map request, dan
menekan `rupa_resume` sehingga handler tidak dipanggil. Belum ada opsi
method/header/body maupun `response.ok`/header.

## Bridge host dihasilkan generator

`runtime/web/host.js.template` sekarang **dihasilkan**, bukan ditulis manual. Sumber kebenarannya
`host/src/host.cpp` (`kSource`, proyek `host` di `Satriafile`). Jangan edit template langsung; ubah `host.cpp`, lalu build dan generate:

    satria -w -j4
    bin/host runtime/web/host.js.template --check include/runtime/wasm/host.h

Generator meminifikasi bridge secara default (`--minify`): komentar dihapus, spasi/indentasi
dirapatkan, dan baris baru hanya dipertahankan bila diperlukan aturan ASI; isi string, regex, dan
template literal tidak diubah. `--no-minify` menulis `kSource` apa adanya. `--check` memastikan
setiap import `rupa_host` di `host.h` punya implementasi di bridge (exit 1 bila ada yang hilang).
Hasil generate sudah diuji: `run_bridge` dan `run_security` lulus.

## Tabel titik keputusan

| Lokasi | Keputusan |
|---|---|
| `runtime/web/host.js.template` | bridge generated: shim WASI `fd_write`/`proc_exit`, boot otomatis saat ada `document`, output ke `#out`; binding DOM (handle node integer + event delegation satu listener per jenis event di `document`), localStorage, history/location, Date/Math, timer map, microtask, `net_fetch` (`rupa_alloc` + `rupa_resume` + map request + `AbortController`), `net_abort`, `rupa_dispatch` dengan pelaporan error; cache-bust `?v=<build>` + `pollReload` untuk dev |
| `codegen/src/wasm/wasm_backend.c` | `hostImportId`/`irCollectHostImports`: kumpulkan builtin host yang dipanggil IR lalu impor hanya helper yang dipakai (maksimum 38; program WASI murni tetap 2 import). `gWasmImportMap` memetakan id `IMP_*` ke indeks import aktual; helper tak terpakai memakai body `unreachable` agar module valid. Wrapper `rupa_resume` membangun dua sel argumen (status number, body string) di heap lalu `call_indirect` tipe 2 argumen |
| `codegen/src/wasm/wasm_codegen.c` | tabel `hostBuiltins` memetakan nama/arity builtin ke helper `H_*` dan flag hasil (termasuk `netFetch` hasil id, `netAbort`) |
| `codegen/src/wasm/wasm_runtime_dom.c` | helper DOM termasuk prop/insert/remove/move/off/focus/scroll/batch/value/checked/toggle_class; konversi nilai ke teks lewat `H_TEXT`, pemanggilan import |
| `codegen/src/wasm/wasm_runtime_host.c` | helper platform log/storage/nav/now/random/timer/microtask/netFetch/netAbort + tabel handler heap |
| `include/runtime/wasm/host.h` | kontrak dokumentasi import/export (selaras implementasi) |
| `core/src/prompt/go.c` `goWasmEmit` | `manifest.json` memuat `dev`/`reload` + `capabilities` (import WASM allowlist); `reload=true` hanya saat mode dev; audit `source_js` rekursif + `--audit-js`; template bridge ditolak bila memuat `eval(`/`Function(` |
| `runtime/web/host.js.template` sanitasi | tag terlarang (`script`/`iframe`/`object`/`embed`/`style`/`link`/`meta`/`base` dsb.), attr `on*`/`style`/`srcdoc`/`http-equiv`, prop `innerHTML`/`outerHTML`/`srcdoc`/`style`/`__proto__`/`on*`, dan URL `javascript:`/`vbscript:`/`data:` non-gambar ditolak; teks via `textContent` |
| `core/src/prompt/go.c` (`goLoadHostTemplate`) | urutan cari template: `RUPA_WEB_TEMPLATE`, relatif cwd, relatif binary (`bin/../runtime/web/host.js.template`) |
| `bade/src/http_server.c` | `.wasm` diizinkan di static mount dan dikirim dengan `Content-Type: application/wasm` |

## Tabel file terkait

| File | Peran |
|---|---|
| `runtime/web/host.js.template` | sumber bridge generated (disalin ke `dist/rupa-host.js`) |
| `include/runtime/wasm/host.h` | kontrak host ABI |
| `codegen/src/wasm/wasm_backend.c` | penentu import/export module WASM Track B |
| `codegen/src/wasm/wasm_codegen.c` | tabel builtin host |
| `codegen/src/wasm/wasm_runtime_dom.c` | helper DOM |
| `codegen/src/wasm/wasm_runtime_host.c` | helper platform |
| `core/src/prompt/go.c` | `goWasmEmit`, `goCompileWasmEntry`, `goLoadHostTemplate` |
| `bade/src/http_server.c` | static mount, MIME `.wasm`, `httpRunDefaultDev` |
| `tests/wasm/host/run_host.mjs` + `dom_platform.rp` | uji host ABI dengan mock `rupa_host` + WASI di Node |
| `tests/wasm/host/run_bridge.mjs` + `bridge_platform.rp` | uji bridge generated dengan DOM/localStorage/history palsu |
| `tests/wasm/host/run_security.mjs` + `bridge_security.rp` | uji sanitasi batas DOM bridge terhadap input berbahaya |
| `experiment/webwasm/` | contoh counter DOM/event yang dijalankan lewat `bin/rupa go dev` |
| `examples/web-reactive/todo/` | contoh TodoMVC client-only (tambah/toggle/filter/hapus lewat `domValue`, tanpa JS aplikasi) |
| `design/wasm.md` | keputusan arsitektur host ABI |
| `todos/5_12_2026.md` | rencana Fase 2 |

## Perintah verifikasi

```sh
satria -w -j4 --dev
node tests/wasm/host/run_host.mjs      # mock host + net_fetch/resume: OK (22 call, 72 write)
node tests/wasm/host/run_bridge.mjs    # bridge + fake DOM + fetch palsu + abort: OK
node tests/wasm/host/run_security.mjs  # sanitasi DOM: tag/attr/prop/URL berbahaya ditolak
node tests/wasm/host/bench_boundary.mjs
node tests/wasm/host/bench_update.mjs
cd experiment/webwasm
../../bin/rupa go build --audit-js     # dist/app.wasm + rupa-host.js + index.html + manifest.json
node ../../tests/wasm/host/check_budget.mjs
cd ../../examples/web-reactive/todo
../../../bin/rupa go build --audit-js
node ../../../tests/wasm/host/check_budget.mjs examples/web-reactive/todo
cd ../../experiment/webwasm
../../bin/rupa go dev &                # http://127.0.0.1:8080
curl -sSI http://127.0.0.1:8080/       # 200 text/html
curl -sSI http://127.0.0.1:8080/app.wasm  # 200 application/wasm
curl -sSI http://127.0.0.1:8080/rupa-host.js
curl -s http://127.0.0.1:8080/manifest.json   # dev=true, reload=true saat go dev
```

## Batas dan known issues

- `netFetch` hanya callback fetch GET sederhana; `net_abort` sudah ada,
  tetapi opsi method/header/body, promise/`await`, atau resume lanjutan
  belum. Global `fetch(url, config?)` yang ada di runtime native
  (POSIX/curl) belum tersedia di target WASM.
- Handler event DOM dengan satu parameter menerima handle event (`e: Event`
  atau `e: HTMLElement`) lewat `rupa_dispatch(handlerId, eventHandle)`;
  handler nol parameter tetap didukung. Properti yang dikenali: `type`, `id`,
  `value`, `checked`. Handle event belum dibebaskan dan validasi properti tak
  dikenal di compiler belum lengkap.
- `domBatchBegin`/`domBatchEnd` mengantre mutasi DOM di bridge dan
  menjalankannya saat batch selesai; belum memakai `requestAnimationFrame`
  atau scheduler reactive.
- Delegasi event menyimpan daftar `{node, handlerId}` per jenis event di
  bridge; `domOff` melepas entri node+event tersebut (listener root dilepas
  bila daftar kosong). Tabel handler WASM menampung 1024 handler dan tidak
  dibebaskan.
- `timerSet`/`queueMicrotask` memakai `setTimeout`/`queueMicrotask` host
  (fallback `Promise.resolve()` untuk microtask); timer id dikelola `Map`
  di bridge dan tidak persisten.
- Storage/history string hasil dibatasi buffer 4096 byte (dipotong);
  `storageSet`/`navPush`/`navReplace` mengabaikan error akses
  (localStorage/history tidak tersedia atau ditolak).
- Bridge memakai `fetch().arrayBuffer()` + `WebAssembly.instantiate`,
  belum `WebAssembly.instantiateStreaming`.
- Budget bridge < 8 KB gzip: contoh `experiment/webwasm` 17397 B mentah /
  ~4.9 KB gzip, `app.wasm` 13901 B / ~5.2 KB gzip (9 import: 2 WASI + 7
  helper); contoh `examples/web-reactive/todo` bridge 17607 B / ~4.9 KB
  gzip, `app.wasm` 29099 B / ~9.1 KB gzip (12 import: 2 WASI + 10 helper,
  sumber JS 0). `tests/wasm/host/check_budget.mjs` (arg proyek opsional)
  menegakkan
  budget ini (juga `source_js=0`, `generated_js=1`, CSP meta, capability
  manifest, dan larangan `eval(`/`Function(`) serta dipanggil di CI
  `.github/workflows/wasm.yml`.
- Benchmark: `bench_boundary.mjs` mengukur ~66-142 ns/panggilan host di
  atas loop kosong (Node 24, mock no-op, variasi mesin); `bench_update.mjs`
  mengukur 10.000 baris create+update (50.000 call host) ~12–15 ms total
  (create ~7–9 ms, update ~5–6 ms) di mock Node. Angka DOM/browser nyata belum
  diukur.
- Verifikasi lewat HTTP + simulasi Node dengan `document` palsu
  (`run_host.mjs`, `run_bridge.mjs`, `run_security.mjs`). Counter + reload otomatis juga
  terverifikasi di Firefox ESR 153.9.0esr (Marionette) dan Chrome
  159.0.8154.112; Safari belum diuji.
- Audit memindai `.js/.mjs/.cjs` rekursif di root proyek dan `--audit-js`
  menggagalkan build bila ada; template bridge juga ditolak bila memuat
  `eval(`/`Function(`.
\n\n## Catatan 31 Des 2026: status alert
- `alert` ada di runtime browser (`modules/dom/browser.rp`), tetapi belum menjadi import
  host ABI wasm. Segmen client yang memanggil `alert` belum bisa dikompilasi.\n