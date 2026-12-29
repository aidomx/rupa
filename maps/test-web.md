# test-web

Alur pengujian WASM/browser: differential `rupa test wasm` (28/28: 27 differential
+ 1 expect-fail), uji host/bridge dengan mock Node, benchmark boundary + update
10k baris, leak test reactive/dom (`tests/stress/leak.rp`), uji browser headless
`rupa test web` (Firefox + Marionette), dan CI `.github/workflows/wasm.yml`
(termasuk headless browser). Status: differential Track B/A vs interpreter
lewat wasmtime sudah berjalan; leak test 1000x/100k lulus (heap stabil);
browser test keyedApply lulus di Firefox headless dan dijalankan CI.

## Diagram alur

```text
rupa test wasm [category] [--select n,n]
  loader -> testDispatch (core/src/prompt/test_dispatch.c)
    kategori "wasm" -> dir tests/wasm, flag wasm
    testCollectPaths: fmtCollectRp(tests/wasm) + filter top-level
                      (subfolder host/, modules/ = fixture/helper)
    testRunGroup("wasm") -> testWasm (core/src/prompt/test_wasm.c)

testWasm:
  cek wasmtime di PATH; cek clang (Track A opsional)
  untuk tiap file top-level (27 differential + unsupported.rp expect-fail):
    marker "wasm: expect-fail"?
      compile --target wasm32 + wasm32-c -> wajib status != 0
      dan file output tidak ada -> PASS
    selain itu:
      baseline: runnerCaptureStdoutTo(rupa file.rp) -> stdout + status
      Track B : run(rupa file --target wasm32 -o tmp.wasm)
                wasmtime run tmp.wasm > out -> stdout + exit code
      Track A : bila clang ada, sama dengan --target wasm32-c
      bandingkan stdout + exit code -> PASS/FAIL

rupa test web [category] [--select n,n]
  loader -> testDispatch (core/src/prompt/test_dispatch.c)
    kategori "web" -> dir tests/browser, flag web
    testCollectPaths: testCollectBrowserScripts -> top-level .pl saja
                      (subfolder keyed/ = fixture proyek uji)
    testRunGroup("web") -> testWeb (core/src/prompt/test_web.c)

testWeb:
  cek perl + Firefox::Marionette (libfirefox-marionette-perl)
  untuk tiap harness tests/browser/*.pl:
    perl tests/browser/run_keyed.pl
      rupa go dev -> app.wasm + rupa-host.js + static server port 8099
        (dist/{app.wasm,rupa-host.js,index.html,manifest.json})
      Firefox headless (RUPA_FIREFOX_BIN/FIREFOX_BIN/FIREFOX, PATH, fallback)
        via Marionette -> klik rotate/remove/add/reorder, cek node identity
    exit code 0 -> PASS, selain itu FAIL
```

Node mock + CI (manual/lokal):
  run_host.mjs    -> compile *.rp Track B, instantiate mock WASI + rupa_host
                     (21 call, 64 write)
  run_bridge.mjs  -> compile bridge_platform.rp, instantiate host.js.template
                     dengan FakeNode/localStorage/history/fetch palsu + netAbort
  run_security.mjs -> compile bridge_security.rp, cek tag/attr/prop/URL
                     berbahaya ditolak + teks tetap textContent
  bench_boundary.mjs -> loop kosong vs 100000 domSetText (mock host, ~66-142 ns/call)
  bench_update.mjs   -> 10000 baris create+update (50000 call host, ~12–15 ms total)
  check_budget.mjs   -> cek experiment/webwasm: app/bridge gzip, manifest,
                        source_js=0, generated_js=1, assets bytes/hash FNV-1a,
                        capabilities valid, meta CSP + tanpa 'unsafe-eval'/
                        inline script, link CSS ber-hash, tanpa eval(/Function(
  leak test (exec):  tests/stress/leak.rp -> mount/unmount 1000x, update 100k,
                        heap stabil, listener form dilepas lewat onCleanup/off
  .github/workflows/wasm.yml -> setup Firefox ESR + Marionette Perl, build
                                satria, rupa test wasm, rupa test web,
                                reactive/dom/view, leak test,
                                host/bridge/security, benchmark, build web +
                                budget
```

## Tabel titik keputusan

| Lokasi | Keputusan |
|---|---|
| `core/src/prompt/test_dispatch.c : testCategories` | kategori `wasm` -> dir `wasm`, flag `wasm`; kategori `web` -> dir `browser`, flag `web` |
| `: testCollectPaths` | khusus dir `wasm`: hanya file top-level yang dihitung/dipilih; dir `browser`: hanya harness `.pl` top-level |
| `: testRunGroup` | kind `wasm` memanggil `testWasm`; kind `web` memanggil `testWeb` |
| `core/src/prompt/test_wasm.c : testWasm` | marker `wasm: expect-fail` -> negatif (kedua track harus gagal tanpa output) |
| `: testWasm` | file normal -> interpreter vs Track B (wajib) vs Track A (bila clang ada) |
| `: testWasm` | wasmtime tidak ada -> pesan error + return 1; `testWasm` return nonzero bila ada FAIL |
| `core/src/prompt/runner.c : test` | `testWasm` memakai jalur CLI `--target` yang sama dengan build |
| `core/src/prompt/test_web.c : testWeb` | cek `perl -MFirefox::Marionette`; jalankan tiap harness `perl <path>`; return nonzero bila ada FAIL |
| `tests/browser/run_keyed.pl` | jalankan `rupa go dev` untuk proyek `tests/browser/keyed`, tunggu port siap, Firefox headless via Marionette; browser dicari dari env/PATH/fallback |
| `tests/wasm/host/check_budget.mjs` | budget contoh web (arg proyek opsional): bridge gzip < 8 KB, app gzip < 150 KB, manifest + CSP + capabilities |
| `tests/wasm/host/run_security.mjs` | sanitasi DOM bridge: tag/attr/prop/URL berbahaya ditolak, teks aman tetap `textContent` |

## Tabel file terkait

| File | Peran |
|---|---|
| `core/src/prompt/test_wasm.c` | runner differential WASM |
| `core/src/prompt/test_web.c` | runner browser headless (harness Perl/Firefox) |
| `core/src/prompt/test_dispatch.c` | kategori `wasm` + `web`, filter top-level |
| `core/src/prompt/test_internal.h` | prototipe `testWasm` + `testWeb` |
| `tests/wasm/*.rp` | 27 differential + `unsupported.rp` expect-fail (`async_await.rp`, `stream.rp`, `string_slot.rp`, `builtin_len.rp`, `builtin_conv.rp`, `try.rp`, `sizeof.rp`, `stdlib.rp` termasuk) |
| `tests/browser/run_keyed.pl` | harness browser keyedApply (Firefox headless + Marionette) |
| `tests/browser/keyed/` | fixture proyek WASM uji browser (`app/main.rp`, `.spec`) |
| `tests/wasm/run_wasm.mjs` | jalankan satu `.wasm` dengan Node WASI |
| `tests/wasm/host/run_host.mjs` | uji host ABI Track B + mock `rupa_host` (22 call, 72 write) |
| `tests/wasm/host/run_bridge.mjs` | uji bridge + DOM palsu + delegasi event root + fetch/abort |
| `tests/wasm/host/run_security.mjs` | uji sanitasi DOM bridge + `bridge_security.rp` |
| `tests/wasm/host/bench_boundary.mjs` | benchmark biaya boundary (Node mock) |
| `tests/wasm/host/bench_update.mjs` | benchmark 10k baris create+update (Node mock) |
| `tests/wasm/host/check_budget.mjs` | cek budget ukuran + manifest + capabilities + assets bytes/hash + CSS link + CSP contoh web |
| `tests/stress/leak.rp` | leak test reactive/dom: mount/unmount 1000x + update 100k |
| `.github/workflows/wasm.yml` | CI build, test, benchmark, budget |
| `design/wasm.md` | angka ukuran/startup/boundary/update |
| `todos/5_12_2026.md` | rencana Fase 1/5/6 |

## Perintah verifikasi

```sh
satria -w -j4 --dev
./bin/rupa test wasm
./bin/rupa -lt web
./bin/rupa test web
node tests/wasm/host/run_host.mjs
node tests/wasm/host/run_bridge.mjs
node tests/wasm/host/run_security.mjs
node tests/wasm/host/bench_boundary.mjs
node tests/wasm/host/bench_update.mjs
(cd experiment/webwasm && ../../bin/rupa go build --audit-js)
node tests/wasm/host/check_budget.mjs
(cd examples/web-reactive/todo && ../../../bin/rupa go build --audit-js)
node tests/wasm/host/check_budget.mjs examples/web-reactive/todo
./bin/rupa exec tests/stress/leak.rp
```

## Batas dan known issues

- CI `.github/workflows/wasm.yml` menjalankan build + differential +
  mock host/bridge/security + benchmark + budget + `rupa test web` dengan
  Firefox ESR (`browser-actions/setup-firefox`) dan modul Perl
  `Firefox::Marionette` (apt atau CPAN).
- `rupa test web` butuh `perl`, `Firefox::Marionette`, dan Firefox headless;
  bila prasyarat belum ada, command gagal dengan pesan jelas. Harness memakai
  `rupa go dev` sendiri sebagai static/dev server (tanpa python3).
- Bila `wasmtime` tidak ada, command gagal (return 1); bila `clang` tidak
  ada, Track A dilewati. `testWasm` mengembalikan exit code nonzero bila ada
  FAIL.
- `tests/wasm/host/*.rp` bukan test differential (butuh import host);
  diuji lewat skrip Node terpisah.
- Expect-fail mencetak pesan error compiler ke stderr (tidak disembunyikan).
- Benchmark boundary/update memakai host mock Node, belum DOM/browser
  nyata; `bench_boundary` bervariasi ~66-142 ns/call dan `bench_update`
  ~12–15 ms total untuk 10k baris (50k call host).
- Leak test mount/unmount 1000x dan update 100k ada di
  `tests/stress/leak.rp` (interpreter, ~80 detik; heap stabil ~6 MB).
  Versi WASM belum ada karena reactive package belum di-link ke WASM.
