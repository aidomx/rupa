# 0% JavaScript

Rupa menargetkan aplikasi web **tanpa JavaScript aplikasi**. Browser hanya
mengekspos DOM lewat JavaScript, jadi target ini dibagi menjadi tiga level.

## Level A — 0% JavaScript aplikasi (target v1)

- Tidak ada file `.js`/`.mjs`/`.cjs` di source aplikasi.
- Tidak ada `npm`, `package.json`, bundler, atau framework JS.
- Semua state, view, event, dan router ditulis dalam Rupa.
- Build boleh menghasilkan **satu** bridge host, `dist/rupa-host.js`.
  Bridge hanya berisi:
  - `WebAssembly.instantiateStreaming`,
  - binding DOM (`dom_create`, `dom_set_text`, `dom_add_event`, ...),
  - `fetch`, timer, storage, History API, log,
  - dispatch event dari host ke export WASM.
- Bridge adalah artefak generated, bukan kode aplikasi. Budget: **< 8 KB
  gzip**, tanpa dependensi.

## Level B — 0 byte JavaScript (riset)

Tidak ada satu byte pun JavaScript, termasuk bridge. Di browser standar
saat ini ini belum mungkin. Jalur riset:

1. Rupa Shell / WebView native dengan host DOM sendiri (bukan browser
   standar).
2. WebAssembly DOM/Web IDL bindings atau browser yang menyediakan host
   import DOM tanpa JS.
3. Renderer non-DOM (WebGPU/Canvas) dengan host native.

Level B tidak menjadi blocker v1.

## Level C — 0 JS termasuk tooling

Dev server, test runner, dan browser E2E boleh memakai alat bantu selama
tidak ikut dikirim ke aplikasi.

## Audit

`rupa go build --audit-js` memindai source aplikasi secara rekursif dan
gagal (exit 1) bila ada `.js`/`.mjs`/`.cjs`. `manifest.json` mencatat
`source_js`/`generated_js`, `assets`, dan `capabilities` (import WASM yang
lolos allowlist); `index.html` memuat meta CSP tanpa `'unsafe-eval'` dan
tanpa inline script:

```text
audit: source js files : 0
audit: generated bridge: rupa-host.js
audit: status : PASS (0% JavaScript aplikasi)
```

Aturan yang ditegakkan:

- Gagal bila ada `.js`/`.mjs`/`.cjs` di source aplikasi (flag `--audit-js`).
- Budget bridge < 8 KB gzip dan `app.wasm` < 150 KB gzip ditegakkan
  `tests/wasm/host/check_budget.mjs`.
- Output hanya satu file JS generated (`rupa-host.js`).
- Template bridge ditolak bila memuat `eval(`/`Function(`; bridge tidak
  boleh memuat logika aplikasi (hanya binding host + sanitasi batas DOM).
- Import WASM di luar `wasi_snapshot_preview1.{fd_write,proc_exit}` dan
  `rupa_host.*` menggagalkan build.

## Status

- Definisi Level A/B/C: terkunci (Fase 0).
- Backend WASM (Track B/Track A): subset inti sudah berjalan (lihat
  [WebAssembly](webassembly.md)).
- Bridge generated (`runtime/web/host.js.template` -> `dist/rupa-host.js`)
  sudah memuat shim WASI + binding `rupa_host` DOM/platform, dispatch event
  `rupa_dispatch`, boot, dan polling reload. Contoh counter
  `experiment/webwasm` sudah ter-build/ter-serve dan diuji lewat Node +
  fake DOM (`tests/wasm/host/`); browser nyata belum diuji di mesin ini.
  Bridge contoh 17397 B mentah / 4854 B gzip (< 8 KB gzip); CSP meta,
  audit capability import, dan sanitasi batas DOM (tag/attr/prop/URL)
  sudah aktif dan diuji `tests/wasm/host/run_security.mjs`.
- `fetch`/async, reactive WASM, dan template `.rpx` belum ada. Lihat
  `todos/5_12_2026.md`.
