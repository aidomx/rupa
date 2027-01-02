# Map: Compiler & Backend C (`rupa file.rp -o binary`)

Peta alur dari file sumber sampai binary native. Fokus utama: bagaimana
`IR_INTERP` (trampoline AST) dijalankan oleh binary hasil compile.

## 1. Alur besar

```text
bin/rupa file.rp -o output
        │
        ▼
core/src/prompt/runner.c : run()
        │  lexer → parser → AST (Node)
        │  rewrite() → IRModule
        │
        ├─ tanpa -o ──► executeIRError(ir, ast, error)
        │
        └─ dengan -o ─► compileIR(ir, ast, sourcePath, output)
                              │
                              ▼
                  codegen/src/c.c
                              │
                              ├─ generateC()  → output.rupa.gen.c
                              │     ├─ collectModule()      kumpulkan temp + fungsi
                              │     ├─ emitHelpers()        helper runtime C
                              │     ├─ emitAstBuilder()     AST sumber → builder C
                              │     ├─ emitPrototypes()     prototipe rupa_fn_*
                              │     ├─ emitFunction()       tiap IRFunction → C
                              │     └─ main()               setup runtime + panggil main
                              │
                              └─ runCC() → cc … output.rupa.gen.c librupa.a libbade.a
                                             │
                                             ▼
                                          binary output
```

## 2. Titik keputusan penting

| Lokasi | Keputusan |
|---|---|
| `runner.c` | `-o` ada → jalur compile; tidak ada → jalur `executeIR`. |
| `parser/ast/parse_binary.c : parseBinary` | Literal array diikuti postfix (`[1,2,3].sort(...)`, `.length`, `[0]`) diparse sebagai `grammarParseArrayLiteral` lalu `chainPostfix`; tanpa ini postfix setelah literal gagal. |
| `parser/grammar/grammar_loop.c : buildCountExprLoop` | Shorthand `for <expr>`/`rev <expr>` (mis. `for len(arr)`) memakai counter internal unik (`__rupa_loop_N`) dan me-rename referensi `i` di body ke counter itu; scoped, nested shorthand aman. Identifier dan condition pembanding tetap jalur biasa. |
| `parser/grammar/grammar_loop.c` (audit 1 Jan 2027) | `while` dan `for <cond>` memakai jalur kondisi umum; `for/rev init; cond [; step]` memakai jalur semicolon; `for/rev` literal, `_`, `in`, dan pasangan `of` punya jalur sendiri sebelum keduanya. Tidak ada pemakai lain jalur lama; bentuk `for j = 0; j < m {` didokumentasikan di `docs/res/grammar/loop.md`. |
| `parser/grammar/grammar_block.c : grammarParseKeywordBody` | Body `:` bisa satu statement di baris yang sama, block `{...}`, atau block indentasi; indentasi diukur dari kolom token pertama header (setelah `NEWLINE`/`SEMICOLON`) dan statement body diambil selama kolomnya > kolom header. |
| `rewrite_stmt.c` + `rewrite_class.c` + `rewrite_module.c` | Class/struct/module lokal/closure/enum konstan di-lower ke IR murni; deklarasi struct tetap `IR_INTERP` agar analyzer mengenal layout untuk `sizeof(T)`; WASM meng-inline adapter `rupa.math` dari `modules/math/wasm.rp`; plain `await` diturunkan ke `IR_AWAIT`; package stdlib tanpa adapter, `await` beropsi loader/timeout, legacy `async expr`, destructure, `sizeof(handle)`, dan `new T(n)` tetap `IR_INTERP`. |
| `ir.c : irInterp()` | Payload node AST disimpan di `i->data.call.count` (node id). |
| `c.c : emitInstruction(IR_INTERP)` | Binary memanggil `interpretNode(g_rupa_ast, nodeId, env, error)`. |
| `c.c : emitAstBuilder()` | AST sumber ikut di-emit ke C karena binary tidak punya `Node` asli. |

## 3. `IR_INTERP` di backend C

IR murni (aritmetika, branch, call, memory) ditranslasikan langsung ke C.
Node yang belum punya representasi IR murni ditandai `IR_INTERP`:

```text
IR_INTERP(result, node#id)
        │
        ▼
{ InterpreterResult r = interpretNode(g_rupa_ast, id, env, error);
  result = r.value;
  if (r.flow == FLOW_ERROR) return valueNull();
}
```

Node yang masuk jalur ini (lihat `rewrite_stmt.c` / `rewrite_expr.c`):

- `NODE_ASYNC` (legacy `async expr -> {...}`) dan `NODE_AWAIT` beropsi loader/timeout; plain `NODE_AWAIT` kini `IR_AWAIT`, `NODE_DESTRUCTURE`, `NODE_YIELD`
- `NODE_MARKER`
- `NODE_MOD` di luar subset: stdlib (`rupa.*`) tanpa adapter WASM, namespace, policy,
  wildcard member, re-export, import gagal/class di modul
- `sizeof`, `new T(n)`/`del`, method built-in non-class, class `@input`,
  enum dengan member `color`/non-literal
- node lain yang butuh evaluasi AST penuh

Class/struct (`rewrite_class.c`) dan import modul lokal (`rewrite_module.c`)
sudah di-lower ke IR murni (object, `IR_CALL`, `IR_MEMBER_GET/SET`,
`IRFunction` method ber-param `this`, modul di-inline ber-prefix), jadi tidak
masuk `IR_INTERP` selama fiturnya di dalam subset.

Import selective dapat disertai wildcard, misalnya
`import render, * from rupa.view`. `grammar_module_utils.c` memilih flat
import parser untuk daftar yang mengandung `*`; `format_space.c`
mengklasifikasikan `*` sebagai separator deklarasi sepanjang daftar import/
export agar formatter tidak menggabungkannya dengan `from` atau `as`.

`NODE_TRY` juga sudah di-lower (`rewrite_stmt.c : buildTry`) menjadi
`IR_TRY_START` / `IR_TRY_END` / `IR_TRY_CATCH` untuk semua backend.
Backend C memakai state `RupaTry` per fungsi (snapshot ukuran `Error` +
target blok catch, disimpan lokal di fungsi sehingga return tidak merusak
try pemanggil). Setelah setiap instruksi non-terminator, backend C memeriksa
pertambahan `Error` dan langsung `goto` blok catch (`switch` target), jadi
sisa body try tidak dijalankan. Pesan panggilan non-fungsi disamakan dengan
interpreter: `'%s' is not a function and cannot be called` (TypeError) dan
variabel tak terdefinisi `%s is not defined` (ReferenceError, dimunculkan di
dalam try atau fungsi non-`__program`; di `__program` di luar try tetap
mengikuti IR machine yang mengembalikan null tanpa error). Fungsi `: promise`
membungkus return/fallthrough menjadi handle SUCCESS dan error body menjadi
handle ERROR; `IR_AWAIT` membuka field data/error handle.

## 4. AST embedding (c.c)

`compileIR()` sekarang menerima `Node *ast` + `sourcePath`. `c.c`
menghasilkan fungsi `rupa_build_ast()` yang membangun ulang `Node` /
`AstNode` saat binary start:

```text
emitAstNode()  per node id:
  type/line/row
  union sesuai NodeType:
    assign, binary, call, block, function, asClass, asMod, …
  string      → gcstrdup()
  int[]       → gccalloc() + isi elemen
  linked list → gccalloc() + sambung .next / .childrens
  token       → NULL (tidak dibaca interpreter; line/row sudah ada)
```

Hasilnya disimpan di global `g_rupa_ast` dan dipakai semua
`IR_INTERP`.

## 5. Fungsi & env di binary

- `IR_STORE` ke slot `IR_VALUE_FUNCTION` → `rupa_bind_function(env,
  name, g_rupa_ast)`: membuat `RuntimeFunction` (closure AST) dan
  mengikatnya ke env. Ini membuat kode interpreted (class/import) bisa
  memanggil fungsi yang dideklarasikan di file yang di-compile.
- `rupa_call_value()` menangani:
  - `VALUE_NATIVE_FUNCTION` (stdlib/bade)
  - `VALUE_FUNCTION` (closure AST, termasuk fungsi hasil import)
- `rupa_call_named()` → native/closure, fallback `print`.

## 6. Setup `main()` binary hasil compile

```text
int main(int argc, char **argv)
gcinit(100)
stdlibLoaderInit()                 muat modul dari ~/.rupa (arsip disk/embedded)
g_rupa_ast = rupa_build_ast()
setSourceFilePath(sourcePath)      resolusi import relatif
semCreateEnv(NULL)
stdlibInit(env) + builtinsInit(env)
runnerSetProgramArgs(argv+1, argc-1)  RUPA_ARGC / RUPA_ARGS
runnerBindArgs(env)
g_event_loop = eventLoopCreate()   async/await
rupa_fn___program(env, error, 0, NULL)   entry NODE_PROGRAM
drain event loop (maks 1000)
printErrors bila ada
gcclean()
```

Entry program adalah IRFunction `__program` (bukan `main`) agar user
`main` tidak bertabrakan sebagai simbol C. Auto-main dari rewrite yang
memanggil `main(argc, args)` dengan `RUPA_ARGC`/`RUPA_ARGS`.

## 7. `runCC()` & link

- Root project di-resolve dari `/proc/self/exe` (`bin/rupa` → root).
- Include: `-I<root>/include`, `-I<root>`.
- Link: `librupa.a` + `libbade.a` dalam `--start-group … --end-group`
  (saling referensi), lalu `-lm -lpthread -lssl -lcrypto`.
- `CC` / `RUPA_LIB` bisa menimpa default.

## 8. File terkait

| File | Peran |
|---|---|
| `core/src/prompt/runner.c` | Entry `rupa file -o`, panggil `compileIR`. |
| `core/src/compiler/parser/grammar/grammar_block.c` | Body keyword: block `{...}` dan block indentasi setelah `:`. |
| `core/src/compiler/ir/rewrite*.c` | AST → IR; penentu `IR_INTERP`. |
| `core/src/compiler/ir/execute*.c` | Mesin IR (referensi semantik yang ditiru backend C). |
| `codegen/src/c.c` | Backend C + AST embedding + `runCC`. |
| `include/compiler/codegen/c.h` | Kontrak `compileIR(ir, ast, sourcePath, output)`. |
| `core/src/prompt/test_codegen.c` | Regression `rupa test codegen`. |
| `tests/codegen/interp_class.rp` | Contoh regresi `IR_INTERP` (struct/class). |

## 9. Build & verifikasi

```bash
# build (jangan tanpa -j4: satria memakai semua core)
satria -w -j4

# compile kasus IR_INTERP
./bin/rupa tests/syntax/class_input.rp -o shared/ci
./shared/ci

# regresi backend C (output binary == interpreter)
./bin/rupa test codegen

# regresi syntax/runtime
./bin/rupa test syntax
```

## 10. Batas yang masih ada

- `IR_INTERP` mengeksekusi AST lewat interpreter, bukan native penuh;
  performa node class/mod/async mengikuti interpreter.
- Import modul lokal tetap membaca file saat runtime (path sumber
  di-embed via `setSourceFilePath`); modul stdlib/native sudah tersedia
  dari arsip modul di `~/.rupa` (fallback embedded) + `libbade`.
- Konstruksi yang belum punya jalur IR murni otomatis aman selama
  masuk `IR_INTERP`; opcode IR lain yang belum didukung tetap gagal
  dengan pesan `rupa: compile: ...` (lihat `fail()` di `c.c`).

## Catatan: body colon-form pada loop (sys_fs_db, 31 Des 2026)
- Gejala: `while` dengan `if cond:` di dalamnya menelan statement sesudah body
  (`k = k + 1`), sehingga loop tidak pernah maju. Ditemukan di `dsn.rp`.
- Akar: `colonHeaderIndent` (grammar_block.c) mundur dari `:` sampai `NEWLINE`/`SEMICOLON`.
  Di dalam block `{ ... }` NEWLINE bisa tidak ada, sehingga header yang dipakai adalah
  kolom `while`, bukan `if`. Semua statement yang lebih dalam dari `while` lalu dianggap body.
- Perbaikan: header = token di baris sumber yang sama dengan `:`; mundur berhenti di
  `{`, `NEWLINE`, `SEMICOLON`, atau ketika baris berganti. Diuji dengan dsn.rp asli dan
  seluruh kategori test.
- Test regresi: `tests/execution/colon_while_header.rp`.
