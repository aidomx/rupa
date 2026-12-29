# Maps

Tujuannya untuk mengurangi beban analisis kode secara liar, dan menjaga peta hubungan antar-domain dalam sistem `rupa language` yang saling berhubungan.

## Daftar peta

- [compiler.md](compiler.md) — alur `rupa file.rp -o binary`: AST → IR → backend C, `IR_INTERP`/AST embedding, `runCC`, build & test.
- [fmt.md](fmt.md) — alur `rupa fmt`: mode CLI, compliance check, normalisasi source (indentasi, colon-body, object literal, spasi), `.rupa-format`, idempotensi.
- [builtin.md](builtin.md) — alur builtin global & modul bawaan: tabel registrasi, native function vs special form, eksekusi di interpreter/IR/backend C, daftar legacy yang dipensiunkan.
- [runtime-memory.md](runtime-memory.md) — alur nilai runtime & memori: registry GC, collector mark-sweep konservatif, `gcsuspend`, string mentah vs literal, escape JSON, buffer native render.
- [annotation.md](annotation.md) — alur deklarasi bertipe: `NODE_ASSIGN`/`NODE_ANNOTATION`, urutan `semDeclare` → validasi, `IR_CHECK`, kontrak permanen, `FILE` ketat, perilaku exit code.
- [cli.md](cli.md) — alur CLI: `-`, `-e`, `-e --`, `--`, angka negatif, `RUPA_ARGS` di interpreter/IR, perbedaan exit code file vs stdin.
- [unsafe-html.md](unsafe-html.md) — alur pragma `@unsafe:html`: deteksi pragma, literal HTML vs operator `<`, warning file tanpa pragma, gerbang `render()` dan cache izin.
- [bench.md](bench.md) — alur benchmark view engine: `bench_render.rp` vs `node_bench.js`, aturan paritas output, stage pengukuran, perintah verifikasi.
- [optimization.md](optimization.md) — alur optimasi runtime: baseline loop Node vs Rupa, fusi biner+store di IR, skip ekstraksi arsip embedded, batas & verifikasi.
- [wasm-backend.md](wasm-backend.md) — alur compile ke WebAssembly (Track A/B): dispatch `BackendKind`, encoder LEB128/section, subset IR yang didukung, host ABI, batas spike.
- [wasm-runtime.md](wasm-runtime.md) — alur nilai & memori runtime WASM: sel 16 byte, shadow stack, bump heap, object/array/string/closure, rencana GC.
- [host-abi.md](host-abi.md) — kontrak host ABI WASM: import WASI/DOM/platform, export, bridge generated `rupa-host.js`, batas.
- [web-build.md](web-build.md) — alur `rupa go dev`/`build`: proyek `wasm: true` (emit `dist/`, manifest, audit, watch + rebuild + reload) dan dev server default non-WASM/SSR (`/__rupa/dev` + auto reload browser).
- [reactive.md](reactive.md) — alur reactive core `modules/reactive`: signal/computed/effect/batch/scope/resource, dependency graph, flush.
- [template-client.md](template-client.md) — alur binding `modules/dom` + hydrate WASM di atas DOM hasil SSR (`wasm.rp`, namespace `rupa.dom`).
- [ssr-hydration.md](ssr-hydration.md) — alur SSR + hydration: `renderHydratable`, `data-rid`, `dom.hydrate`, batas router/head.
- [modules-layout.md](modules-layout.md) — alur `modules/` (stdlib yang di-embed ke binary), arsip `rupa_modules.tar`, dan resolusi sumber stdlib.
- [module-cache.md](module-cache.md) — kontrak cache modul + registry tipe: satu program baru = cache modul kosong, akibatnya pada `new T()` bila hanya analyzer yang direset.
- [class-visibility.md](class-visibility.md) — alur visibility member class: parser modifier `public`, metadata `_decl`/`_pub` di IR dan interpreter, cek akses baca/tulis, render.
- [struct-import.md](struct-import.md) — alur `import:struct AType from ./a`: parser, registrasi type di IR + interpreter, penolakan import biasa untuk struct.
- [test-web.md](test-web.md) — alur uji WASM/browser: differential `rupa test wasm`, host/bridge mock Node, benchmark boundary, dan `rupa test web` (Firefox headless + Marionette).

## Kaidah penulisan peta

Satu peta per kasus/alur kerja, bukan per file. Isi minimum:

1. diagram alur dari entry point sampai output;
2. tabel titik keputusan (lokasi → keputusan);
3. tabel file terkait dengan perannya;
4. perintah build & verifikasi yang benar-benar dipakai;
5. batas/known issues yang masih ada.

Peta menjelaskan **hubungan** antar-unit; detail implementasi tetap di
kode dan dokumen `design/`. Setiap perubahan alur wajib memperbarui
peta terkait.
