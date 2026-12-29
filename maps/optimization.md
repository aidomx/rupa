# Map: Optimasi Runtime (loop IR & startup)

Peta alur kerja optimasi yang dipakai saat membandingkan
`experiment/sum_loop.rp` dengan baseline `experiment/sum_loop.js`.
Tujuannya dua: memangkas biaya per-iterasi loop di mesin IR, dan
memangkas biaya startup yang mendominasi wall-clock program pendek.
Angka di bawah snapshot satu mesin; yang penting adalah **metode** dan
titik-titik yang boleh/tidak boleh disentuh.

## 1. Alur kerja

```text
baseline (ukur, bukan tebak)
  ├─ ./bin/rupa experiment/sum_loop.rp   → loop internal + wall
  ├─ node experiment/sum_loop.js         → loop internal + wall
  └─ pisahkan waktu: startup vs eksekusi loop
        │
        ▼
profil per lapisan
  ├─ startup  → loader: tulis ekstrak arsip embedded tiap run
  └─ loop     → hitung instruksi IR per iterasi (7 insn)
        │
        ▼
optimasi (satu perubahan, satu klaim)
  ├─ loader: skip tulis/ekstrak bila arsip embedded identik
  └─ IR: fusi `binop → store` bila temp hasil single-use
        │
        ▼
verifikasi (wajib sebelum lanjut)
  ├─ hasil numerik sama: sum = 499999500000
  ├─ ConstError tetap muncul: `const c = 1; c += 2`
  └─ seluruh kategori tes (codegen, ir, irexec, exec, ...)
```

Aturan kerja:

1. Ukur baseline lebih dulu; jangan mengklaim speedup tanpa angka
   sebelum/sesudah pada mesin yang sama.
2. Satu perubahan = satu penyebab. Jangan campur optimasi loader dengan
   optimasi IR dalam satu pengukuran.
3. Setiap fusi IR wajib mempertahankan semantik error (cek `const`) dan
   urutan efek samping.

## 2. Titik keputusan

| Lokasi | Keputusan |
|---|---|
| `experiment/sum_loop.rp`, `experiment/sum_loop.js` | Harness pembanding: `sum += i` untuk `i < 1000000`, output numerik harus identik. |
| `bade/src/loader.c` (`sameEmbeddedFile`, `extractEmbeddedArchive`) | Lewati tulis + ekstrak arsip modul embedded bila arsip identik dan `extracted/` sudah ada. Ini yang memangkas startup. |
| `core/src/compiler/ir/rewrite.c` | Panggil `irOptimize(module)` setelah rewrite, sebelum eksekusi/codegen. |
| `core/src/compiler/ir/optimize.c` | Peephole: `binop t <- a, b` + `store x <- t` → `binop x <- a, b`, hanya bila `t` temp single-use dan opcode ada di `fusableBinary`. |
| `include/compiler/ir/ir.h` | Field `checkedStore` + `storeNodeId` pada `IRInstruction` untuk membawa info cek `const` dan node assignment asal. |
| `core/src/compiler/ir/execute_function.c` | `writeBinaryResult`: bila `checkedStore`, tulis lewat `machineStoreCheckedFast` dan laporkan `ConstError` di `storeNodeId`. |
| `codegen/src/c.c` | Hasil fusi dengan target bernama ditulis lewat `rupa_store(env, name, value, false, err, line, row)`, bukan temp. |
| `tests/codegen/compound_assign.rp` | Regresi `+=` / `*=` di backend C (jalur fusi yang sama). |

## 3. Bentuk IR loop sebelum/sesudah

Sebelum (9 insn/iterasi):

```text
add   t11 <- sum, i
store sum <- t11
```

Sesudah fusi (7 insn/iterasi):

```text
add   sum <- sum, i      ; hasil langsung ke target store
```

Kondisi loop (`lt` + `branch`) dan step (`i = i + 1`) tetap dua
instruksi; fusi keduanya sengaja **tidak** dilakukan (lihat §6).

## 4. Snapshot hasil (2026-12, mesin aarch64)

| Metrik | Sebelum | Sesudah |
|---|---|---|
| Loop internal `sum_loop.rp` | 341 ms | 292 ms |
| Startup `rupa` | ~200 ms | ~110 ms |
| Wall `sum_loop.rp` | 540 ms | 420 ms |
| Referensi Node (loop) | ~15–20 ms | — |
| Referensi Node (wall) | ~260–280 ms | — |

Selisih loop Rupa vs Node masih besar; optimasi berikutnya harus
menyasar dispatch per instruksi, bukan lagi peephole kecil.

## 5. Build & verifikasi

```bash
# build workspace (incremental ~9–11 detik; ubah header bisa ~3 menit)
satria -w -j4

# benchmark
./bin/rupa experiment/sum_loop.rp
node experiment/sum_loop.js

# hasil harus sama
#   sum = 499999500000

# semantik error tidak boleh hilang
printf 'const c = 1\nc += 2\n' > /tmp/const_assign.rp
./bin/rupa /tmp/const_assign.rp    # ConstError: cannot reassign const variable 'c'

# suite (semua harus lulus; stress punya kasus by-design)
./bin/rupa test codegen
./bin/rupa test ir
./bin/rupa test irexec
./bin/rupa test exec
./bin/rupa test syntax
./bin/rupa test ast
./bin/rupa test semantic
./bin/rupa test stress
```

Status terakhir: codegen 19/19, ir 65/65, irexec 65/65, exec 33/33,
syntax 65/65, ast 8/8, semantic 6/6, stress 3/3 (dengan `index.rp`
dipindah ke set REPL), fmt 3/3.

## 6. Batas & known issues

- Fusi `binop + store` hanya untuk temp single-use; bila temp dipakai
  lagi, store tetap dipertahankan agar nilai tidak berubah.
- `IR_STRSLOT_*`, `IR_MEMBER_SET`, `IR_INDEX_SET`, dan `IR_INTERP` tidak
  ikut difusikan — semantik pointer/efek sampingnya beda.
- Fusi `lt` + `branch` **dibatalkan**: butuh codegen compare-and-branch
  dan semantik perbandingan non-numerik (string/object) yang belum
  dipetakan aman; risiko salah lompat lebih besar dari keuntungan satu
  instruksi.
- Skip ekstraksi embedded mengandalkan perbandingan isi arsip; bila
  arsip berubah (rebuild `modules`), ekstraksi tetap dijalankan.
- Angka startup tetap jauh di atas `node` (~30 ms untuk `node
  --version`), karena `loaderApply()` (gcinit + scan stdlib) selalu
  jalan, termasuk untuk `--version`.
- Belum ada pengukuran multi-thread/HTTP; semua angka single-thread.
