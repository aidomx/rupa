# webwasm

Contoh minimal aplikasi web client Rupa yang dikompilasi ke WebAssembly
(Track B, tanpa C compiler). Source aplikasi hanya Rupa; bridge host
`rupa-host.js` dihasilkan compiler dari `runtime/web/host.js.template`.

Contoh ini adalah counter: satu paragraf, satu tombol, dan satu handler
`click`. Semua logika dan event ada di Rupa; bridge hanya menyediakan
binding DOM ke browser. Contoh asset ada di `assets/style.css` dan
`assets/logo.svg`.

## Jalankan

Dari folder contoh ini:

```sh
../../bin/rupa go dev
```

(Dari root repositori gunakan path `bin/rupa` setelah `cd experiment/webwasm`.)

Buka `http://127.0.0.1:8080` di browser (Chrome/Edge 89+, Firefox 89+,
Safari 15+). Output `print` muncul di elemen `<pre id="out">`; counter
tampil di `<main id="app">`.

Saat `app/main.rp` diubah, dev server me-rebuild `dist/app.wasm` dan
browser reload otomatis (polling manifest, sekitar 1 detik).

## Build statis

```sh
../../bin/rupa go build
```

Menghasilkan di `dist/`:

- `index.html` — shell halaman (+ link `assets/style.css?v=<hash>`)
- `app.wasm` — hasil compile `app/main.rp` lewat backend Track B
- `rupa-host.js` — bridge host generated (WASI stdout/stderr + import DOM)
- `manifest.json` — ukuran, build id, audit 0 file JS aplikasi, daftar asset `{path, bytes, hash}`
- `assets/` — salinan asset proyek dengan hash FNV-1a di manifest

## Builtin host (khusus target WASM)

Semua nama ini dipetakan ke import `rupa_host.*` dan hanya ada di backend
Track B. Program memakai builtin host mengimpor 30 fungsi `rupa_host`
(17 DOM + 11 platform + 2 network; + 2 WASI = 32 import); program tanpa
builtin host tetap 2 import.

### DOM

| Builtin | Arti |
|---|---|
| `domQuery(selector)` | cari elemen, hasil handle node |
| `domCreate(tag)` | buat elemen |
| `domText(teks)` | buat text node |
| `domSetText(node, nilai)` | set `textContent` (nilai apa pun diubah ke teks) |
| `domSetAttr(node, nama, nilai)` | set/hapus atribut (`null` menghapus) |
| `domSetProp(node, nama, nilai)` | set properti DOM (`checked`, `disabled`, `value`, ...) |
| `domAppend(parent, child)` | append child |
| `domInsertBefore(parent, child, ref)` | sisipkan sebelum `ref` (`ref` null = append) |
| `domRemove(node)` | lepas node dari parent |
| `domMove(parent, node, ref)` | pindahkan node yang ada |
| `domOn(node, event, fn)` | daftarkan handler; `fn` dipanggil lewat `rupa_dispatch` |
| `domOff(node, event)` | lepas listener node+event |
| `domFocus(node)` | fokus elemen |
| `domScrollIntoView(node)` | scroll elemen ke viewport |
| `domBatchBegin()` / `domBatchEnd()` | antre mutasi DOM saat batch |

### Platform

| Builtin | Arti |
|---|---|
| `logWrite(level, teks)` | log ke console (`0=debug 1=info 2=warn 3=error`) |
| `storageGet(key)` | baca localStorage; `null` bila tidak ada |
| `storageSet(key, nilai)` | tulis localStorage |
| `navPush(path)` / `navReplace(path)` | ubah history browser |
| `navCurrent()` | path saat ini atau `null` |
| `nowMs()` | milidetik Unix |
| `random()` | decimal acak `0 <= x < 1` |
| `timerSet(delayMs, fn)` / `timerClear(id)` | jadwalkan/batalkan timer |
| `queueMicrotask(fn)` | jadwalkan microtask |
| `netFetch(url, fn)` | fetch GET; hasil id request; `fn(status, body)` saat selesai |
| `netAbort(id)` | batalkan `netFetch` aktif; handler tidak dipanggil |

Batasan: handler harus fungsi tanpa argumen, payload event belum
diteruskan; string hasil `storageGet`/`navCurrent` dibatasi buffer WASM
4096 byte (dipotong). `netFetch` baru mendukung GET callback; opsi
method/header/body dan promise/`await` belum ada.

## Batas saat ini

- Subset IR backend WASM: null/number/decimal/boolean/string, array/object,
  aritmetika, kontrol alur, fungsi, closure, format string, stream
  `print(stdout, ...)`, class/struct dasar, import modul lokal, variabel
  string bertipe, dan builtin host DOM/platform/network di atas. `sizeof`,
  `new T(n)`, enum `color`/non-literal, dan modul stdlib `rupa.*` ditolak
  dengan error jelas.
- Reactive di WASM, template `.rpx`, hydration `hydrate(template, scope)`,
  dan GC mark-sweep belum jalan.
- Handler event tanpa argumen; event payload penuh dan scheduler reactive
  belum ada (batch DOM di bridge mengantre mutasi sinkron).
- `rupa go dev` sudah watch + rebuild + reload lewat polling (teruji di
  Firefox ESR headless dan Chrome 159).
- Bridge generated contoh ini 15142 B mentah / ~4.2 KB gzip (< 8 KB gzip);
  `app.wasm` ~15 KB / ~5.7 KB gzip. Uji host/bridge ada di
  `tests/wasm/host/` (`run_host.mjs`, `run_bridge.mjs`, benchmark, dan
  `check_budget.mjs`); Safari belum diuji di mesin ini.
