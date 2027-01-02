# Map: Runtime Value, Alokasi & GC

Peta alur nilai runtime dan kepemilikan memori: dari source sampai
`RuntimeValue` yang hidup selama program, plus dua sumber kebocoran yang
pernah menggigit (arena GC dan string escape). Berlaku untuk jalur
interpreter (stdin/REPL/`-e`), mesin IR, dan binary hasil `-o`.

## 1. Alur besar

```text
source .rp
   │
   ▼
lexer ── literals: escape diproses SEKALI di sini (internLiteral)
   │
   ▼
AST (gcmall arena; token, node, string literal)
   │
   ├─ interpreter (AST)                 interpreter/statement/statement.c
   │     interpretNode → RuntimeValue
   │
   ├─ IR (dipakai file mode)            ir/rewrite_*.c → ir/execute_function.c
   │     irCheckAt / irStore → RuntimeValue
   │
   └─ codegen C (`-o`)                  codegen/c.c (menerima IR yang sama)
         binary memakai runtime bade yang sama

RuntimeValue string  ── valueString() = SALINAN MENTAH (tanpa unescape)
   ▲
   └─ hanya literal source yang di-unescape (internLiteral /
      valueStringLiteral); fs.read/json.parse tidak boleh kehilangan `\`
```

## 2. Alokasi & collector

```text
gcmall / gccalloc / gcrealloc / gcarray
   │  daftar ke registry: items[], sizes[], elems[], types[], vheads[]
   ▼
collector konservatif (mark-sweep)  core/src/runtime/gc/gc.c
   ├─ roots: stack thread utama (c_stack_top), setjmp register window,
   │         segmen data Linux
   ├─ mark: angka di root yang menyerupai pointer dicek ke registry
   └─ sweep: gcfree blok yang tidak bertanda (backshift registry)
```

| Keputusan | Lokasi | Alasan |
|---|---|---|
| Collector otomatis saat alokasi (bukan manual `free` di Rupa) | `gc.c : gcmall/gccalloc` | Program Rupa tidak punya `free`; arena tumbuh tanpa batas sebelum ini. |
| Konservatif (scan stack/data) | `gc.c : mark roots` | Tidak ada metadata tipe per slot stack; konservatif cukup dan aman untuk interpreter. |
| `gcsuspend(delta)` untuk thread lain | `bade/src/thread.c` (+1 saat start, −1 saat selesai) | Stack thread lain tidak dipindai; collector harus berhenti selama thread aktif. |
| `RUPA_GC=0` mematikan collector | `gc.c : gcinit` | Debugging alokasi mentah / membandingkan perilaku tanpa sweep. |
| Array `RuntimeValue` sementara dialokasikan `gccalloc`, dibebaskan `gcfree` | `statement.c`, `call.c`, `execute_call.c` | Alokasi non-registry (`malloc`) tidak terlihat collector → bocor per statement. |
| Buffer kerja render native pakai `malloc/free`, hanya hasil akhir masuk arena | `bade/src/rpx.c` | Arena tidak mengembalikan memori selama proses hidup; render berulang menumpuk. |

## 3. Nilai string: mentah vs literal

| Kasus | Fungsi | Hasil |
|---|---|---|
| Nilai dari variabel/IO/JSON | `valueString()` | Salinan **mentah**: `\n` tetap dua karakter. |
| Literal di source (`"a\nb"`) | `internLiteral` / `valueStringLiteral` | Escape diproses sekali saat lexing. |
| Interpolasi `"x=${v}"` | `string_interp.c` → `literalStringValue` | Bagian literal tetap di-unescape, nilai sisipan tidak. |

Konsekuensi yang pernah jadi bug: `fs.read` + `json.parse` kehilangan
backslash karena `valueString` dulu meng-unescape. Sekarang `json.parse`
memakai `bade/src/json_parser.c` yang mendukung `\" \\ \/ \b \f \n \r \t
\uXXXX` (termasuk surrogate pair) dan menolak karakter kontrol mentah.

### 3.1 Kesetaraan numerik lintas tipe

`number` (int64) dan `decimal` (double) dibandingkan sebagai nilai numerik,
bukan tipe berbeda:

| Operand | Aturan `==` / `!=` | Lokasi |
|---|---|---|
| number vs number | int64 exact | `valueEquals` (`value.c`), `rupa_cmp_num` (`codegen/c.c`), payload `I64Eq` Track B |
| decimal vs decimal | f64 exact (`NaN != NaN`) | `valueEquals`, `rt_eq` Track A, `buildEq` Track B |
| number vs decimal | hanya sama bila double adalah integer dalam range int64 yang sama; bandingkan int64, bukan cast `(double)number` | `numericEquals` (`value.c`), `constantNumericEquals` (`rewrite_builder.c`), `rt_num_eq` Track A, `emitCrossNumericEq` Track B |

Batas `d < 2^63` dan `d >= -2^63` mencegah integer besar di luar presisi
double (`2^53+1` vs `2^53.0`) atau di batas int64 salah sama. Equality tidak
mengalokasikan blok GC — hanya membaca `RuntimeValue` — jadi aman saat
collector berjalan di proses yang sama; array/object struktural menelusuri
elemen dengan aturan yang sama.

## 4. Tabel file terkait

| File | Peran |
|---|---|
| `core/src/runtime/gc/gc.c`, `include/runtime/gc/gc.h` | Registry + collector mark-sweep konservatif, `gcsuspend`, `RUPA_GC`. |
| `bade/src/thread.c` | Menjaga collector tidak berjalan saat thread lain aktif. |
| `core/src/compiler/interpreter/value/value.c` | `valueString` (salinan mentah), konversi nilai. |
| `core/src/compiler/interpreter/expression/literal.c` | `internLiteral`, `literalStringValue`, `valueStringLiteral`. |
| `core/src/compiler/interpreter/expression/string_interp.c` | Interpolasi string tanpa hack kutip. |
| `bade/src/json_parser.c` | Escape JSON lengkap + validasi kontrol. |
| `bade/src/rpx.c` | Render engine native; buffer antara `malloc/free`. |
| `core/src/compiler/interpreter/statement/statement.c`, `function/call.c`, `ir/execute_call.c` | Tempat array `RuntimeValue` sementara wajib lewat GC. |

## 5. Build & verifikasi

```bash
satria -w -j4

# suite utama
./bin/rupa test syntax && ./bin/rupa test exec && ./bin/rupa test codegen

# stress memori: render berulang, pantau RSS (dulu ~749 MB @ n=2000)
/usr/bin/time -v ./bin/rupa experiment/bench_render.rp 2000 2>&1 | grep Maximum
# sekarang ~17 MB

# matikan collector untuk membandingkan
RUPA_GC=0 ./bin/rupa experiment/bench_render.rp 200

# string mentah vs literal
./bin/rupa -e 'println("%s", "a\nb")'          # newline
./bin/rupa -e 'println("%s", fs.read("/tmp/x"))' # backslash utuh (butuh import fs)
```

## 5.1 Kontrak handle memori (`new T`, `mc`, `mcc`, `remc`, `dupl`, `new String`)

Keputusan: alias handle wajib **eksplisit dengan `borrow`**. Assignment
biasa dari handle yang sudah ada ditolak dengan `MemoryError`.

- `s1 = mc(64); s2 = s1` ditolak (`MemoryError: cannot borrow memory handle into 's2'; use 'borrow'`).
- `borrow s2 = s1` mengikat alias ke handle yang sama; mutasi lewat satu
  nama terlihat lewat nama lain selama blok hidup.
- Alokasi baru boleh langsung ditugaskan tanpa borrow: `s2 = mc(64)`,
  `s2 = new Number(2)`, `s2 = dupl("teks")`, dan hasil call lain (RHS
  `NODE_CALL`) dianggap membawa handle baru/pemilik.
- Registry GC adalah penjaga kepemilikan. `del(a)` / `remc(a, ...)`
  menandai blok lama dibebaskan/diganti; akses berikutnya lewat alias lama
  ditolak dengan error runtime, bukan membaca pointer dangling. Tidak ada
  double-free karena `del` memeriksa registry.
- `new String()` adalah handle string first-class dan ikut aturan borrow:
  `s2 = s1` ditolak; `borrow s2 = s1` membagi slot yang sama (write-through
  dan read-through terlihat di kedua nama). Assignment string literal atau
  `dupl(...)` ke slot tetap menulis isi slot.
- Salinan independen memakai `dupl()` (string) atau alokasi baru (`new T` /
  `mc`). Tidak ada deep-copy implisit untuk blok mentah.
- Handle tidak boleh ditimpa nilai non-handle (`s1 = mc(64); s1 = "Alice"`):
  ditolak dengan `MemoryError: cannot overwrite memory handle 's1' with a
  non-handle value`. Write-through slot string (`new String()`) tetap sah
  karena menulis isi slot, bukan mengganti binding.
- Implementasi: AST `assign.isBorrow`, parser keyword `borrow`, interpreter
  `NODE_ASSIGN`/`NODE_ANNOTATION`, IR `store.isBorrow/rejectAlias`, mesin IR,
  backend C (`rupa_store`/`rupa_storec`), WASM Track B dan `wasm32-c`.
  RHS yang bisa membawa handle dicek dari tipe AST (`Identifier`, `Literal
  ID`, `Member`, `Subscript`); slot string yang di-borrow di-trampoline ke
  interpreter agar memakai handle mentah.

Test regresi: `tests/execution/string_handle_alias.rp`,
`tests/execution/memory_string_slot.rp`, `tests/execution/memory_*.rp`.

### 5.1.1 Alur keputusan assignment handle

```text
NODE_ASSIGN (statement.c)
  ├─ RHS handle
  │    ├─ borrow                          → alias ke handle yang sama
  │    ├─ identifier/member/subscript     → rejectImplicitBorrow
  │    └─ RHS NODE_CALL (new/mc/dupl/...) → alokasi baru, boleh
  └─ RHS non-handle
       ├─ oldBinding PTR + slot string bisa ditulis → memoryStringSlotWrite
       │                                              (write-through, handle tetap)
       ├─ oldBinding PTR + selain itu               → rejectHandleOverwrite
       │                                              (MemoryError)
       └─ biasa                                     → semSet / store

IR store (execute_function.c)
  ├─ nilai non-PTR + old binding PTR → MemoryError overwrite handle
  └─ rejectAlias + nilai PTR         → MemoryError borrow
```

| Titik keputusan | Lokasi | Keputusan |
|---|---|---|
| Cek borrow implisit | `statement.c:53 rejectImplicitBorrow` (dipanggil di `:226`, `:459`) | Handle dari identifier/member/subscript tanpa `borrow` ditolak; RHS `NODE_CALL` lolos. |
| Cek overwrite non-handle | `statement.c:67 rejectHandleOverwrite` (dipanggil di `:304`) | Binding lama `VALUE_PTR` tidak boleh diganti nilai non-handle. Pesan tanpa saran `del()`. |
| Write-through slot string | `statement.c:282` → `bade/src/memory_member.c : memoryStringSlotWrite` | Dijalankan sebelum guard overwrite; hanya berhasil bila handle lama punya slot string bertipe. |
| Guard store IR | `core/src/compiler/ir/execute_function.c:151` | Nilai non-`VALUE_PTR` ke binding lama `VALUE_PTR` = `MemoryError`, sebelum tulis. |
| `del(...)` | `bade/src/memory_builtin.c:91 delHandle` | Hanya `gcfree(ptr)`; tidak menghapus binding karena menerima value, bukan referensi variabel. |
| Backend C native | `codegen/src/c.c:1069 rupa_store`, `:1076 rupa_storec` | Baru punya guard borrow implisit; guard overwrite non-handle belum ada. |
| Backend WASM | `codegen/src/wasm/wasm_codegen.c:1104`, `wasm_c_backend.c:400 rt_store` | Baru punya guard borrow implisit; guard overwrite non-handle belum ada. |

## 5.2 Analisis kasus: handle ditimpa nilai non-handle

Gejala awal: `s1 = mc(64)` lalu `s1 = "Alice"` membuat handle lama hilang
diam-diam. Di C, rebind serupa membuat `free()` menerima pointer literal:
compiler hanya memberi warning compile-time (`-Wfree-nonheap-object`), lalu
runtime abort (`free(): invalid pointer`). Keputusan Rupa: **tolak tegas**
dengan `MemoryError`, bukan warning, agar kontrak kepemilikan tidak dilanggar.

Alur analisis saat muncul gejala serupa:

1. Tentukan bentuk RHS. Identifier/member/subscript = pinjam handle (butuh
   `borrow`); `NODE_CALL` = alokasi baru (boleh); non-handle = kandidat
   overwrite.
2. Cek binding lama lewat `semGet` sebelum store. Bila `VALUE_PTR` dan RHS
   non-handle, cek dulu apakah handle punya slot string (`memoryStringSlotWrite`).
   Berhasil = write-through; gagal = `rejectHandleOverwrite`.
3. Ulangi pemeriksaan yang sama di jalur IR (`execute_function.c`). Jalur C/WASM
   belum punya guard overwrite; jangan menganggap paritas sudah lengkap.
4. Untuk pesan error, jangan sarankan `del()`: `del(s1)` hanya membebaskan blok,
   binding `s1` tetap `VALUE_PTR` (dangling) dan `s1 = "Alice"` tetap ditolak.
   Rekomendasi `use del() first` sudah dihapus 2 Jan 2027.
5. Ingat pengecualian: `s1 = dupl("Alice")` lolos tanpa `del()` karena RHS call
   dianggap alokasi baru; handle lama diganti handle baru.

| File | Peran |
|---|---|
| `core/src/compiler/interpreter/statement/statement.c` | Urutan guard `NODE_ASSIGN`: borrow implisit → write-through slot → overwrite non-handle → store biasa. |
| `core/src/compiler/ir/execute_function.c` | Guard runtime store IR untuk overwrite handle dan alias implisit. |
| `bade/src/memory_member.c` | `memoryStringSlotWrite`/`Read`: write-through dan read-through slot string. |
| `bade/src/memory_builtin.c` | `delHandle` (hanya `gcfree`), `builtinDupl` (alokasi baru), `builtinCompare`. |
| `codegen/src/c.c` | `rupa_store`/`rupa_storec`; guard borrow ada, guard overwrite belum. `IR_STRSLOT_*` belum didukung. |
| `codegen/src/wasm/wasm_codegen.c`, `codegen/src/wasm/wasm_c_backend.c` | `rt_store`; guard borrow ada, guard overwrite belum. |
| `tests/execution/string_handle_alias.rp` | Regresi borrow, alias, dan penolakan `buf = "x"` pada handle. |
| `experiment/rebind.c` | Reproduksi C pembanding (warning `free` pada literal); bukan bagian build/test. |

Verifikasi yang dipakai:

```bash
satria -w -j4

bin/rupa - <<'RP'
s1 = mc(64)
s1 = "Alice"      # MemoryError di baris ini
println(s1)       # <ptr> — handle lama tetap utuh
del(s1)           # ok
RP

# fokus regresi (ID saat analisis 2 Jan 2027)
./bin/rupa test exec 11,30,31,32,50
```

Batas yang masih ada pada kasus ini:

- Guard overwrite non-handle hanya ada di interpreter dan mesin IR.
- `del(s1)` tidak melepas binding; untuk memakai nama itu sebagai non-handle,
  pakai variabel baru. Rebind setelah `del()` tetap ditolak.
- `s1 = dupl("Alice")` menimpa binding handle lama dengan handle baru tanpa
  `del()`; blok lama tidak dibebaskan manual (menunggu GC bila tidak ada root).
- Backend C native belum mendukung `IR_STRSLOT_GET`/`IR_STRSLOT_SET`, sehingga
  program dengan string slot masih gagal di backend ini.

## 6. Batas yang masih ada

- Collector konservatif: integer yang kebetulan menyerupai pointer dapat
  menahan blok (retensi palsu), dan tidak ada kompaksi.
- Arena tetap tidak mengembalikan memori ke OS; collector hanya
  membebaskan blok yang tidak bertanda.
- `s[i]` mengembalikan `null` dan `.length` menghitung byte — lihat
  `maps/bench.md` (`strings.charCount` dipakai karena Node menghitung
  karakter).
- Error runtime di jalur interpreter tidak mengubah exit code (lihat
  `maps/cli.md`).
