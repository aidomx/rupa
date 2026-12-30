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
