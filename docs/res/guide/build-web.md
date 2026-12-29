# Build Web (WASM)

Rupa dapat membangun aplikasi web client sebagai WebAssembly tanpa C
compiler. Source aplikasi hanya file Rupa; compiler menghasilkan `.wasm`,
HTML shell, dan satu bridge host generated.

## Konfigurasi `spec`

Tambahkan `wasm: true` pada proyek dengan `target: web` (nama file utama
`spec`; `.spec` lama tetap didukung):

```text
root: .
name: webwasm
target: web
wasm: true
settings: { host: "127.0.0.1", port: 8080, protocol: http }
```

Entry dicari otomatis: `app/main.rp`, lalu `main.rp`.

## Menjalankan mode dev

```sh
bin/rupa go dev
```

Perintah ini:

1. mengompilasi entry ke `dist/app.wasm` lewat backend Track B,
2. menulis bridge `rupa-host.js` dari template `runtime/web/host.js.template`
   yang di-embed ke binary (override `RUPA_WEB_TEMPLATE` bila perlu),
3. menulis `dist/index.html` dan `dist/manifest.json`,
4. melayani `dist/` di `http://127.0.0.1:<port>`,
5. memantau perubahan `.rp`, `.rpx`, dan `spec`/`.spec`; setiap perubahan memicu
   rebuild lalu browser reload otomatis.

Buka URL tersebut di browser (Chrome/Edge 89+, Firefox 89+, Safari 15+).
Output `print` muncul di elemen `<pre id="out">`.

## Build statis

```sh
bin/rupa go build
```

Menghasilkan di `dist/`:

| File | Isi |
|---|---|
| `app.wasm` | hasil compile entry Rupa |
| `rupa-host.js` | bridge generated (WASI shim stdout/stderr, binding DOM/platform, boot WASM) |
| `index.html` | shell halaman + meta CSP + `<script type="module">` (+ link `assets/style.css?v=<hash>` bila ada) |
| `manifest.json` | ukuran file, build id, flag `dev`/`reload`, jumlah file JS aplikasi/generated, daftar `assets` `{path, bytes, hash}`, daftar `capabilities` import WASM |
| `assets/` | salinan recursive `<root>/assets/**` (CSS, gambar, font, media); nama file tetap, hash FNV-1a 64-bit per file di manifest |

Asset pipeline menyalin `assets/` ke `dist/assets/` saat build dan membuang
salinan lama lebih dulu. Ekstensi yang diizinkan: CSS, gambar
(`svg/png/jpg/jpeg/gif/webp/avif/ico/bmp`), font, `txt/xml/webmanifest`,
media, dan `pdf`; file tersembunyi dan `.js`/`.html` tidak disalin. Bila
`assets/style.css` ada, `index.html` menautkannya dengan query hash untuk
cache busting. Hash dan ukuran setiap asset dicatat di `manifest.json` dan
diperiksa `tests/wasm/host/check_budget.mjs`.

### CSP, capability import, dan sanitasi DOM

`index.html` selalu memuat meta CSP:

```text
default-src 'self'; script-src 'self' 'wasm-unsafe-eval';
style-src 'self'; img-src 'self' data:; connect-src 'self';
object-src 'none'; base-uri 'none'; form-action 'self'
```

Tidak ada `'unsafe-eval'`, `eval`, `Function`, atau inline script. Saat
build, daftar import WASM diaudit: hanya
`wasi_snapshot_preview1.fd_write`/`proc_exit` dan helper `rupa_host.*`
(allowlist 31; backend hanya mengimpor yang dipakai). Import di luar
allowlist menggagalkan build sebelum `app.wasm` lama ditimpa. Daftar import
yang lolos ditulis ke `manifest.json` sebagai `capabilities` (format
`module.nama`).

Bridge `rupa-host.js` menyaring batas DOM: membuat tag
`script`/`iframe`/`object`/`embed`/`style`/`link`/`meta` dan sejenisnya
ditolak; atribut `on*`, `style`, `srcdoc`, `http-equiv` ditolak; properti
`innerHTML`, `outerHTML`, `srcdoc`, `style`, `__proto__` ditolak; URL
`javascript:`, `vbscript:`, dan `data:` selain gambar base64 ditolak.
Teks selalu ditulis lewat `textContent` (bukan HTML mentah). Operasi yang
ditolak dilaporkan ke overlay error dev. Sink HTML mentah memang tidak
disediakan di WASM; di server, slot `{{...}}` tetap di-escape dan HTML
mentah hanya lewat pragma `@unsafe:html`.

Audit yang dicetak mencakup `source js files : N` dan
`status : PASS/FAIL`. Audit memindai file `.js`/`.mjs`/`.cjs` di root
proyek secara rekursif (lewati `dist`, `.git`, `node_modules`). Tambahkan
flag `--audit-js` agar build gagal (exit 1) bila source punya file JS:

```sh
bin/rupa go build --audit-js
```

## Contoh

Lihat `experiment/webwasm` di repositori:

```sh
cd experiment/webwasm
../../bin/rupa go dev
```

Source aplikasinya hanya `app/main.rp`: counter dengan satu paragraf dan
satu tombol. Semua logika dan event ditulis di Rupa. Contoh asset ada di
`experiment/webwasm/assets/style.css` dan `logo.svg`; hasil build menaruhnya
di `dist/assets/` dan mencatat hash-nya di manifest.

Contoh TodoMVC SSR + hydrate WASM ada di `examples/web-reactive/todo`
(`.spec` port 8081). Halaman dirender server lewat `rupa.view` + `.rpx`;
`app/client.rp` menghidrasi DOM yang sudah ada lewat `import dom from rupa.dom`
(tambah, toggle, filter, hapus, bersihkan selesai). Build dan cek:

```sh
cd examples/web-reactive/todo
../../../bin/rupa go build --audit-js
node ../../../tests/wasm/host/check_budget.mjs examples/web-reactive/todo
```

## Builtin host (target WASM)

Backend Track B memetakan builtin berikut ke import `rupa_host.*`. Module
hanya mengimpor helper `rupa_host` yang benar-benar dipanggil (maksimum 31:
18 DOM + 11 platform + 2 network) di samping 2 import WASI; counter contoh
memakai 7 helper (total 9 import), todo contoh 10 helper (total 12 import). Program WASI murni tetap hanya 2 import
sehingga bisa dijalankan wasmtime tanpa stub. Import DOM/platform belum
didukung `--target wasm32-c`.

### DOM

| Builtin | Arti |
|---|---|
| `domQuery(selector)` | cari elemen, hasil handle node |
| `domCreate(tag)` | buat elemen |
| `domText(teks)` | buat text node |
| `domSetText(node, nilai)` | set `textContent` (nilai apa pun jadi teks) |
| `domSetAttr(node, nama, nilai)` | set atribut; `null` menghapus atribut |
| `domSetProp(node, nama, nilai)` | set properti DOM (`checked`, `disabled`, `value`, ...) |
| `domValue(node)` | baca `.value` field form (`input`/`select`/`textarea`) sebagai string; `null` bila tidak ada |
| `domAppend(parent, child)` | append child |
| `domInsertBefore(parent, child, ref)` | sisipkan sebelum `ref` (`ref` null = append) |
| `domRemove(node)` | lepas node dari parent |
| `domMove(parent, node, ref)` | pindahkan node yang sudah ada |
| `domOn(node, event, fn)` | daftarkan handler; `fn` dipanggil lewat `rupa_dispatch` |
| `domOff(node, event)` | lepas listener node+event |
| `domFocus(node)` | fokus elemen |
| `domScrollIntoView(node)` | scroll elemen ke viewport |
| `domBatchBegin()` / `domBatchEnd()` | antre mutasi DOM saat batch, jalankan saat selesai |

### Platform

| Builtin | Arti |
|---|---|
| `logWrite(level, teks)` | log ke console (`0=debug 1=info 2=warn 3=error`) |
| `storageGet(key)` | baca localStorage; `null` bila tidak ada |
| `storageSet(key, nilai)` | tulis localStorage |
| `navPush(path)` / `navReplace(path)` | ubah history browser |
| `navCurrent()` | path saat ini (`pathname + search + hash`) atau `null` |
| `nowMs()` | milidetik Unix (`Date.now()`) |
| `random()` | decimal acak `0 <= x < 1` |
| `timerSet(delayMs, fn)` | jadwalkan `fn`; hasil id timer |
| `timerClear(id)` | batalkan timer |
| `queueMicrotask(fn)` | jadwalkan microtask |
| `netFetch(url, fn)` | fetch GET; hasil id request; `fn(status, body)` dipanggil saat selesai (`status=0` bila gagal jaringan) |
| `netAbort(id)` | batalkan `netFetch` aktif; handler tidak dipanggil |
| `audioPlay(path)` | putar efek suara dari URL/path, mis. `/assets/sounds/move.wav`; cache per path, kegagalan autoplay diabaikan |

Contoh counter:

```rupa
state = { n: 0 }
root = domQuery("#app")
label = domCreate("p")
domAppend(root, label)
domSetText(label, "Klik: 0")

btn = domCreate("button")
domSetText(btn, "Tambah")
domAppend(root, btn)

domOn(btn, "click", () => {
  state.n = state.n + 1
  domSetText(label, state.n)
})
```

Handler event harus fungsi tanpa argumen; payload event belum diteruskan.
Handler `netFetch` menerima `(status, body)`. Contoh:

```rupa
req = netFetch("/data.json", (status, body) => {
  println("status=%d body=%s", status, body)
})
// batalkan bila perlu: netAbort(req)
```

String hasil `storageGet`/`navCurrent` dibatasi buffer WASM 4096 byte
(dipotong bila lebih panjang).

## Batas saat ini

- Subset bahasa mengikuti backend WASM Track B: scalar, string, array/
  object dasar, kontrol alur, fungsi, closure, `print`/format string,
  stream `print(stdout, ...)`, class/struct dasar, import modul lokal,
  dan variabel string bertipe (`IR_STRSLOT_GET`/`SET`). Enum
  `color`/non-literal, `sizeof`, `new T(n)` gagal dengan pesan error jelas.
  Modul stdlib `rupa.*` di WASM didukung lewat adapter `wasm.rp`
  (saat ini `rupa.dom` -> `modules/dom/wasm.rp`).
- `netFetch` callback GET + `netAbort(id)` sudah ada; opsi method/header/
  body dan await beropsi loader/timeout di WASM belum (promise/`await`
plain sudah didukung). Reactive WASM, GC mark-sweep,
  dan event payload penuh belum ada; hydrate DOM hasil SSR sudah tersedia
  lewat `app/client.rp` + `rupa.dom`. `rupa test wasm` sudah ada (19/19 hijau).
- `domBatchBegin`/`domBatchEnd` mengantre mutasi DOM di bridge (belum
  memakai scheduler reactive/`requestAnimationFrame`). Delegasi event
  memakai satu listener root per jenis event; handler WASM dibatasi tabel
  1024 sel.
- `domQuery`, `domCreate`, dan builtin host lain khusus target Track B;
  `--target wasm32-c` belum mendukungnya.
- `rupa go dev` memakai polling (400 ms + settle) untuk watch, bukan
  inotify; reload otomatis hanya aktif saat `hot.reload` (default true)
  dan sudah dikonfirmasi jalan di browser (Firefox dan Chrome 159).
  Watcher hanya memantau `.rp/.rpx/spec/.spec`; perubahan file `assets/` belum
  memicu rebuild.
- Asset pipeline memakai hash FNV-1a 64-bit di manifest + query `?v=`
  pada link CSS, bukan mengganti nama file; hanya `assets/style.css` yang
ditautkan otomatis. Semua asset tersedia di `dist/assets/...`.
- Bridge memakai `fetch().arrayBuffer()` + `WebAssembly.instantiate`,
  belum `WebAssembly.instantiateStreaming`; ukuran contoh
  `experiment/webwasm`: `app.wasm` 13901 B / ~5.2 KB gzip,
  `rupa-host.js` 17397 B / ~4.9 KB gzip (< 8 KB gzip);
  `capabilities=9` (2 WASI + 7 helper yang dipakai). Contoh todo:
  `app.wasm` 29099 B / ~9.1 KB gzip, bridge 17607 B / ~4.9 KB gzip,
  `capabilities=12` (2 WASI + 10 helper), `source_js=0`.
- `wasm: true` dengan `serve.rp` + `app/client.rp` memakai mode SSR +
  hydrate (server merender `.rpx`, WASM hydrate DOM). Tanpa `app/client.rp`
  mode tetap shell WASM client-only.
- Uji otomatis host/bridge ada di `tests/wasm/host/` (`run_host.mjs`,
  `run_bridge.mjs`, `bench_boundary.mjs`, `bench_update.mjs`,
  `check_budget.mjs`) memakai mock Node + DOM palsu. Counter dan reload
  otomatis sudah dicoba di Firefox ESR 153.9.0esr dan Chrome 159.0.8154.112;
  Safari belum diuji.
