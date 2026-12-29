# Modul stdlib embedded

`modules/` adalah sumber standard library Rupa yang diarsipkan dan di-embed
ke binary. Tidak ada submodule `rupamod/` atau registry terpisah di repository
saat ini.

## Alur

```
modules/**/*.rp ──► satria (proyek `modules`, mod.archive)
                    │  tar → ~/.rupa/rupa_modules.tar
                    ▼
              bade.embedded.modules (MODULES)
                    │
                    ▼
              libbade / bin/rupa  ── ► import ... from rupa
```

`mod.archive.src = .` dan `projects.modules as mod` di `WsBuildfile`
membuat arsip berisi `database/`, `dom/`, `fs/`, ... tanpa prefix folder.
Build ulang arsip terjadi saat `satria -w -j4`.

## Titik keputusan

| Lokasi | Keputusan |
| --- | --- |
| `WsBuildfile` `projects` | Proyek arsip adalah `modules` |
| `WsBuildfile` `mod.archive.*` | `src = .`, `dir = /home/{user}/.rupa`, `name = rupa_modules` |
| `bade.embedded.modules` | Sumber embedding satu-satunya |
| `design/go.md` | `modules/` milik proyek (seperti `node_modules`) beda dari `modules/` root repo |

## File terkait

| File | Peran |
| --- | --- |
| `WsBuildfile` | Definisi proyek `modules` + embedding arsip |
| `modules/` | Stdlib Rupa yang di-embed (fs, sys, math, database, dom, reactive, view, session, moment) |
| `bade/manager/embedded.c` | Ekstraksi arsip embedded |
| `include/compiler/ir/rewrite.h` | Adapter WASM `modules/<pkg>/wasm.rp` |

## Build & verifikasi

```bash
satria -w -j4
tar tf ~/.rupa/rupa_modules.tar | head   # package dirs at archive root, no `modules/` prefix
./bin/rupa tests/wasm/reactive.rp
printf 'import signal from rupa.reactive\nprint(signal(3).get())\n' > /tmp/m.rp
./bin/rupa /tmp/m.rp
```

`satria --log` membaca `.satria/build.log`. Satria menghapus isi lama saat
build dimulai dan hanya menulis file itu bila build punya stderr, jadi build
tanpa warning menjawab `build.log belum tersedia`.

## Batas

- Nama `modules/` di root repo dan `modules/` di folder proyek (`design/go.md`)
  berbeda peran. Resolver memakai `packageRootOf` proyek, bukan path absolut.
- `moduleTryCandidate` (`core/src/compiler/ir/rewrite_module.c`) menyusun path
  dengan `memcpy` setelah cek panjang, bukan `snprintf`. Path yang melebihi
  `PATH_MAX * 2` langsung gagal, jadi tidak ada pemotongan diam-diam.

## Resolusi sumber stdlib saat introspeksi tipe

Import `from rupa.<package>` dimuat melalui cache stdlib. Sesudahnya,
dispatch dapat memeriksa sumber untuk membedakan enum/struct dari nilai biasa.
`modResolveFullPath` harus mempertahankan kontrak sumber stdlib tersebut:
resolve package dari `stdlibFindModule`, dan jangan mengubah modul native
tanpa file (mis. `rupa.rpx`) menjadi path relatif proyek seperti
`<caller>/rupa/rpx.rp`. Ini adalah resolver interpreter, bukan normalisasi
path shim WASM di `rewrite_module.c`.

| Lokasi | Peran |
| --- | --- |
| `core/src/compiler/interpreter/modules/dispatch.c` | Memuat package/native module dan menjalankan pemeriksaan enum/struct |
| `core/src/compiler/interpreter/modules/loader_path.c:modResolveFullPath` | Resolve path untuk pemeriksaan sumber; package `rupa.*` harus memakai cache stdlib |

Regresi teramati di Chess: import `rupa.view`, `rupa.dom`, `rupa.moment`,
dan native `rupa.rpx` sebelumnya memunculkan pembacaan semu di
`app/rupa/view.rp`, `engine/rupa/moment.rp`, serta
`~/.rupa/extracted/<package>/rupa/<module>.rp`. Uji `tests/execution/view_render.rp`
memuat package `rupa.view` dan `rupa.rpx`.
