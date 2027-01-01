# Map: Deklarasi Bertipe & Annotation (`x: T = v`, `FILE`)

Peta alur anotasi tipe: kapan nilai divalidasi, kapan type mengikat
nama, dan bagaimana tiga mesin eksekusi (interpreter, IR, binary) harus
berperilaku sama. Contoh kasus yang memicu peta ini: `FILE` yang semula
longgar lalu dijadikan ketat.

## 1. Bentuk AST & mesin eksekusi

```text
x: T = v   ──parse──►  NODE_ASSIGN   { assign.type = id T }
x: T       ──parse──►  NODE_ANNOTATION { annotation.value = -1 }
x ?= v     ──parse──►  NODE_CONDITIONAL_ASSIGN

                        ┌──────────────────────────────────────────┐
                        │ 1. interpreter (stdin -, REPL, -e)       │
                        │    statement.c                           │
                        │      semDeclare(k, T)  ← SEBELUM validasi │
                        │      validateAnnotation(T-ast, value)    │
                        │      reassignment: semType →             │
                        │        validateDeclaredType →            │
                        │        validateTypeName                  │
                        │    gagal = FLOW_ERROR (blok lanjut)      │
                        ├──────────────────────────────────────────┤
                        │ 2. IR (file mode, dipakai `-o` juga)     │
                        │    rewrite_stmt.c buildAssign/           │
                        │      buildAnnotation                     │
                        │      irCheckAt(value, T, nodeId)         │
                        │    execute_function.c IR_CHECK           │
                        │      analyzerCheckType /                 │
                        │      memoryHandleTypeCheck               │
                        │    gagal = machineHalt → exit 1          │
                        └──────────────────────────────────────────┘
```

Aturan yang berlaku di semua jalur:

1. **Type mengikat lebih dulu.** `semDeclare(k, T)` dipanggil sebelum
   validasi nilai (`NODE_ASSIGN` dan `NODE_ANNOTATION`), sehingga
   deklarasi yang gagal tetap meninggalkan kontrak: assignment
   berikutnya dicek terhadap `T`, bukan menjadi deklarasi implisit baru.
2. **Kontrak permanen.** Reassignment tanpa anotasi memakai type binding
   (`semType` di interpreter, `scopeTypeOf` di IR), bukan hanya site
   anotasi.
3. **Error harus punya pesan.** `matchesNode` mencatat
   `ERR_TYPE_MISMATCH` (expected/got) untuk scalar; sebelumnya ia hanya
   mengembalikan `false`, sehingga deklarasi salah ditolak **diam-diam**
   di jalur interpreter (nilai tidak tersimpan, stderr kosong, exit 0).
4. **Dedupe berdasarkan pertumbuhan.** `validateTypeName` menambah pesan
   bila `error->size` tidak bertambah selama `matchesTypeName`. Aturan
   lama `error->size == 0` menelan semua mismatch setelah error pertama.

## 2. Titik keputusan

| Lokasi | Keputusan |
|---|---|
| `core/src/compiler/semantic/analyzer.c : isScalarType` | Nama tipe dianggap scalar (termasuk `FILE`) — menentukan jalur cek scalar vs struct. |
| `analyzer.c : matchesScalar` | Cocokkan nilai dengan scalar/`FILE` (dipakai IR `analyzerCheckType`). |
| `analyzer.c : analyzerCheckStruct` | Object divalidasi terhadap layout struct/class terdaftar. |
| `core/src/compiler/interpreter/annotation/annotation.c : matchesScalar` | Cermin aturan scalar untuk jalur interpreter; wajib sinkron dengan analyzer. Nama tipe tak dikenal ditolak; hanya `unknown` dan pseudo-type `Event`/`HTMLElement`/`Input`/`promise` yang longgar. |
| `annotation.c : matchesNode` | Scalar vs `NODE_ARRAY_TYPE` (rekursif per elemen); mencatat error scalar. |
| `annotation.c : validateTypeName` | Entry untuk kontrak permanen + dedupe by growth. |
| `annotation.c : bindMissingParams` | Parameter tanpa argumen diikat `null` (opsional); anotasi yang diberikan divalidasi via `bindTypedParam`; nama tipe tak dikenal tetap ditolak meski argumen hilang. |
| `ir/execute_function.c : execFunction prologue + IR_CHECK` | Parameter IR yang tidak diberi argumen diikat `null` (shadow variabel luar); `IR_CHECK` param dilewati bila `paramIndex >= argc` dan tipe dikenal. Codegen C memakai guard `argc > p` + binding `null` di prologue. |
| `annotation.c : validateDeclaredType` | Reassignment: `semType` + `VALUE_PTR` → `memoryHandleTypeCheck`; anotasi `T[]` pada handle `mc/mcc/remc` memasang tipe elemen ke registry. |
| `interpreter/statement/statement.c : NODE_ASSIGN / NODE_ANNOTATION` | Urutan `semDeclare` → check → `semSet`. |
| `core/src/compiler/ir/rewrite_builder.c : irCheckTypedParam` / `rewrite_expr.c` | Pseudo-type `Event`/`HTMLElement` tetap dicatat di `scopeTypeOf`; member `e.type`/`e.id`/`e.value`/`e.checked` diturunkan ke builtin host `event*` saat stdlib WASM aktif. |
| `core/src/compiler/ir/rewrite_stmt.c : buildAssign / buildAnnotation` | Emit `irCheckAt` + `scopeSetType`. |
| `core/src/compiler/ir/execute_function.c : IR_CHECK` | Eksekusi check; gagal = halt, error sudah tercatat. |
| `bade/src/fsbase.c : fsOpen` | Satu-satunya produsen nilai sah untuk `FILE`. |

## 3. Kontrak `FILE` (ketat)

```text
fs.open(path) / fs.openMode(path, mode)
   └─ object bertag "__file" berisi pointer FILE* (number ≠ 0)
         │
         ▼
   f: FILE = <handle>     ✅  lolos
   f: FILE = "isi/path"   ❌  TypeError expected 'FILE', got 'string'
   f: FILE = 1            ❌  TypeError expected 'FILE', got 'number'
   f: FILE                ✅  deklarasi kosong, boleh diisi handle nanti
   f = fs.open(path)      ✅  reassignment ke handle sah
```

Tidak ada konversi implisit: path dan isi file bukan `FILE`. Semantik ini
diputuskan pemilik proyek (bukan "longgar sementara").

## 4. Perilaku error & exit code

| Jalur | Setelah mismatch | Exit |
|---|---|---|
| File / IR / binary | `machineHalt` pada `IR_CHECK`; statement berikutnya tidak jalan | `1` |
| stdin `rupa -`, `-e`, REPL (interpreter) | `FLOW_ERROR`; blok tetap lanjut, nilai tidak tersimpan | `0` (todo `--strict`) |

Contoh `ws: FILE = fs.read("/tmp/wb"); ws = 1; println(ws)`:

```text
<input>:2:20: TypeError: Type mismatch: expected 'FILE', got 'string'
<input>:3:50: TypeError: Type mismatch: expected 'FILE', got 'number'
undefined
```

## 5. File terkait

| File | Peran |
|---|---|
| `core/src/compiler/semantic/analyzer.c` | Registry struct/class + semua cek tipe sisi IR. |
| `core/src/compiler/interpreter/annotation/annotation.c` | Cek tipe sisi interpreter + kontrak permanen. |
| `core/src/compiler/interpreter/statement/statement.c` | Eksekusi `NODE_ASSIGN`, `NODE_ANNOTATION`, `NODE_CONDITIONAL_ASSIGN`. |
| `include/compiler/interpreter/annotation.h` | API `validateAnnotation`, `validateDeclaredType`, `validateTypeName`. |
| `core/src/compiler/ir/rewrite_stmt.c` | Bangun `IR_CHECK` + catat type scope. |
| `core/src/compiler/ir/execute_function.c` | Eksekusi `IR_CHECK`. |
| `core/src/compiler/interpreter/error/create.c` | `addRuntimeError`, `printErrors`, lokasi error. |
| `bade/src/fsbase.c`, `modules/fs/fs.rp` | Handle `FILE` + facade Rupa. |
| `problems/4_12_2026.md`, `todos/4_12_2026.md` | Catatan akar masalah & todo dokumentasi. |

## 6. Build & verifikasi

```bash
satria -w -j4
./bin/rupa test syntax && ./bin/rupa test exec && ./bin/rupa test codegen

# handle sah
printf 'import fs from rupa\nfh: FILE = fs.open("/tmp/h.txt")\nprintln(fs.readLine(fh))\nfs.close(fh)\n' > /tmp/ok.rp
./bin/rupa /tmp/ok.rp        # line1, exit 0

# reassignment ditolak (file mode: berhenti, exit 1)
printf 'import fs from rupa\nfh: FILE = fs.open("/tmp/h.txt")\nfh = 1\nprintln("setelah")\n' > /tmp/bad.rp
./bin/rupa /tmp/bad.rp; echo $?   # TypeError, exit 1

# jalur interpreter: error dilaporkan, eksekusi lanjut
printf 'import fs from rupa\nws: FILE = fs.read("/tmp/wb")\nws = 1\nprintln(ws)\n' | ./bin/rupa -
```

## 7. Batas yang masih ada

- Jalur interpreter (`-`, REPL, `-e`) belum mengubah exit code saat ada
  error tipe; file mode sudah `1`. Perlu `--strict` atau propagasi status.
- `FILE` belum punya finalizer: handle wajib ditutup pemanggil.
- Parameter function kini opsional (lihat butir terakhir); `fs.open` /
  `fs.openMode` tetap API terpisah.
- Temuan verifikasi C backend: `emitInstruction(IR_CHECK)` meneruskan
  `funcName` NULL lewat `cstr()` sebagai string kosong `""`, sehingga
  `rupa_check` masuk jalur `analyzerCheckReturnType` (yang meloloskan
  `null`). Kini `cstrOpt()` menulis `NULL`; cek parameter tipe di binary
  C memakai `analyzerCheckType` dan `null` eksplisit ditolak benar.
- Tipe scalar lain tetap mengikuti aturan lama di jalur interpreter
  (lanjut tanpa exit non-zero) — perubahan di peta ini berlaku umum,
  bukan hanya `FILE`.
- Nama tipe tak dikenal kini ditolak di kedua jalur (`x: undefined =
  true`, `f(a: any)` -> expected '<nama>', got 'unknown struct type').
  `unknown` sengaja menerima semua nilai; pseudo-type `Event`/`HTMLElement`/`Input`
  dan `promise` tetap longgar untuk parameter handler/construct/async.
- Parameter bersifat opsional: argumen yang tidak diberikan diikat ke
  `null` tanpa validasi nilai (`f(a: number); f()` sah, `a = null`).
  Argumen yang diberikan tetap divalidasi, termasuk `null` eksplisit
  (`f(null)` -> expected 'number', got 'null'). Nama tipe tak dikenal
  tetap ditolak meski argumen tidak diberikan.
- **`tests/codegen/memory_typed_mc.rp` (25 Des 2026)** — gagal di jalur
  IR, bukan di interpreter AST. Rantai penyebab:
  1. `irTypeCheckName` memetakan `Person[]` menjadi `object[]`. Saat
     runtime, `memoryHandleTypeCheck` mencoba `memoryAdoptArrayType`
     dengan elemen `object`; elemen itu bukan scalar/struct terdaftar,
     jadi adopsi gagal -> `TypeError: expected 'object[]', got 'untyped
     handle ...'`. Handle mc/mcc kehilangan ukuran elemen struct.
  2. Perbaikan: bentuk array tidak lagi dipetakan (nama struct tetap
     `Person[]`), jadi adopsi memakai `sizeof(Person)` = 16. Pemetaan
     nama struct tunggal ke `object` dipertahankan karena backend WASM
     hanya mengenal tag objek, dan `analyzerFindStruct` tidak boleh
     dipakai di codegen: pipeline cache melewati `buildClassScan`, jadi
     registry analyzer bisa kosong saat codegen (struct.rp Track B gagal
     bila codegen bergantung pada analyzer).
  3. Setelah adopsi berhasil, lowering `arr[i].f = v` melakukan index_get
     (view) + member_set + index_set. Tulis balik elemen struct 16 byte
     belum didukung (`element type not writable via indexing`).
     `memoryPtrAccess` (bade/src/memory_index.c) kini menyalin byte dari
     handle/view bertipe sama: view di-resolve ke `owner + offset`,
     panjang = `analyzerStructSizeOf`, `memmove` (boleh overlap). View
     dangling jatuh ke jalur error lama.
