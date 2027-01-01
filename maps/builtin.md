# Map: Builtin & Module Bawaan

Peta alur pemanggilan fungsi bawaan global (`println`, `snprint`, `dupl`,
`compare`, …) dan modul native (`import os`, `import json`, …). Fokus:
satu implementasi harus berlaku sama di interpreter, mesin IR, dan
backend C `-o`.

## 1. Alur besar

```text
source: println("x", 1) / machine.size(p)
        │
        ▼
lexer → parser → NODE_CALL (atau NODE_PRINT untuk keyword `print`)
        │
        ├─ jalur interpreter
        │     interpretCall()            interpreter/function/call.c
        │        └─ interpretCallValue()
        │              └─ VALUE_NATIVE_FUNCTION → f->func(argc, argv, env, error)
        │
        ├─ jalur IR
        │     execute_call.c
        │        └─ VALUE_NATIVE_FUNCTION → f->func(...)
        │
        └─ jalur backend C `-o`
              c.c : rupa_call_named() → rupa_call_value()
                 └─ VALUE_NATIVE_FUNCTION → f->func(...)
```

Native function disimpan sebagai `VALUE_NATIVE_FUNCTION` di
`RuntimeEnv`. Karena ketiga mesin memakai tabel env yang sama
(`builtinsInit`), builtin baru otomatis tersedia di semua jalur tanpa
opcode/IR node baru.

## 2. Titik registrasi (sumber kebenaran)

| Lokasi | Isi |
|---|---|
| `bade/src/builtins.c : builtinsInit()` | `type`, `len`, `isNull`, `toNumber`, `toString`, `sort`, `range`, `fetch`, `input`, `ctrl`, `random`, `modhelp`, `builtinhelp`, `mktemp`; konstanta `SIGINT`/`SIGHUP`/`SIGTERM`/`SIGQUIT`; memanggil `printBuiltinsInit`, lalu `rupaMemoryInit` + `memoryInit`; konstanta `stdout/stderr`, `U_*`. |
| `bade/src/modhelp.c : builtinBuiltinhelp()` | `builtinhelp(NO_PRETTY?)` mencetak daftar fungsi builtin global yang diurutkan alfabetis, termasuk metadata arity registrasi; helper `writeBuiltinFunctionList()` mempertahankan bentuk JSON yang stabil. |
| `bade/src/mktemp.c : builtinMktemp()` | Pada POSIX, `mktemp(options?)` membuat file privat via `mkstemp` atau direktori via `mkdtemp`; `base` adalah prefix nama/path dan `repeat` menghasilkan beberapa path, dibatasi 1000. Platform lain melaporkan `UnsupportedError`. |
| `bade/src/fetch.c : builtinFetch()` | `fetch(url, config?)` global — async handle `{status,data,error}`; `await` membuka Response (`status`, `statusText`, `ok`, `url`, `redirected`, `headers`, `body`) atau string error. Config `method`/`headers`/`body`/`redirect`/`timeout`/`maxRedirects`/`insecure`; transport POSIX `fork`+`execvp("curl")` tanpa shell + temp `mkstemp`. Handle Response bertag `__fetch`, headers `__fetchHeaders`; method `text()`/`json()`/`get()`/`has()` di-bind receiver. |
| `bade/src/builtins.c : builtinRange()` | `range(start, end)` — array integer setengah-terbuka `[start, end)`; `[a..b]` di parser array di-lower ke `NODE_CALL range(a, b)` sehingga identik termasuk `.sum()` dan method array lain. |
| `bade/src/builtins.c : builtinLen()` | Hitung field object tanpa anchor implisit (key kosong), sejajar `json.keys`; `len({a:1,b:2})` = 2 dan `len({})` = 0. |
| `bade/src/collections.c : collectionsSort()` | `sort(arr, order?)` — satu implementasi untuk builtin global `sort`, method `arr.sort(...)` (lewat `arrayBuiltinCall` → modul `collections`), dan `collections.sort(...)`; `order` `"asc"` (default) / `"desc"`. |
| `bade/src/print_format.c : printBuiltinsInit()` | `println`, `printlog` (+ `_takeLogs` internal), `snprint`. |
| `bade/src/rupamemory.c : rupaMemoryInit()` | Operasi blok: `ccpy`, `cmove`, `cset`. |
| `bade/src/memory_builtin.c : memoryInit()` | `dupl`, `compare`; `mc`/`mcc`/`remc`; `del` via `memoryDelCall`. |
| `bade/src/memory_new.c : memoryNewCall()` | `new` (arg pertama nama tipe, bukan native function). |
| `core/src/compiler/interpreter/function/call.c` | `sizeof` di-intercept di `interpretCall`. |
| `core/src/compiler/interpreter/statement/statement.c` | `print` = `NODE_PRINT` (keyword statement). |
| `bade/src/test_helper.c : testHelperInit()` | `assert`, `assertEq`, `assertType`, `getFailures` — hanya `test exec`, REPL, serve. |
| `bade/src/stdlib.c : stdlibGetModule()` | Modul native via `import` (`os`, `io`, `json`, `thread`, `keyboard`, …). |
| `bade/src/keyboard.c : stdKeyboardInit()` | Modul `keyboard` (raw terminal): `key()` → kode byte/null, `readLine(prompt?)` → string/null (echo sendiri; Ctrl+C/EOF = `null`). |
| `bade/src/json.c : jsonStringify()` | `json.stringify(value, indent?)` — `indent` angka 1..10 untuk pretty print; 0/negatif/absen tetap kompak; array/object kosong tetap kompak; arity modul 2. |
| `bade/src/process.c : stdProcessInit()` | Modul `process`: `version`, `platform`, `arch`, `pid`, `args()`, `cwd()`, `env(name)`, `memoryUsage()`, `uptime()`, `exit(code)`. |
| `bade/src/perf.c : stdPerfInit()` | Modul `perf`: `now()` (ms desimal, `CLOCK_MONOTONIC`), `elapsed(t)`. |
| `bade/src/paint.c : stdPaintInit()` | Modul `paint`: raster 2D lewat library C++ `graphic` (`graphic.h`): `image`, `fill`, `pixel`, `line`, `rect`, `frame`, `circle`, `ring`, `savePng`, `saveBmp`, `save`, `free`. Handle `__paint`. |
| `bade/src/fsbase.c` + `modules/fs/` | Handle file (`__file`) + facade `open`/`openMode`/`close`/`seek`/`readLine`; `read`/`write` menerima path atau handle. Handle juga punya method (`f.read()`), lihat di bawah. |
| `modules/fs/fs.rp` | Facade `fs`: `listdir(path)` meneruskan `os.listdir`; `edit(path, from, to)` baca file, `strings.replaceAll`, tulis balik, return true bila berubah / false bila tidak. |
| `bade/src/string.c` (entry `charCount`) | `strings.charCount(s)` — jumlah karakter, bukan byte seperti `.length`. |
| `modules/` (loader paket) | `math`, `fs`, `sys`, `view`, `database`. |

`builtinsInit` dipanggil di setiap entry: program interpreter
(`interpreter.c`), IR (`execute.c`), binary hasil `-o` (`c.c` main),
REPL, serve, dan test. Env module juga mendapat builtin
(`interpreter/modules/loader.c`) supaya `len`/`type` tersedia tanpa
import.

Modul `process` dan `perf` sengaja native (bukan `.rp`) karena butuh
`getpid`, `getcwd`, `/proc/self/statm`, `mallinfo2`, dan `clock_gettime`;
keduanya masuk lewat tabel `stdlibGetModule` sehingga tersedia identik
di interpreter, IR, dan binary. Handle `fs.open` mengikuti pola object
bertag (`__file`) seperti `__color`/`__spec`, bukan tipe nilai baru —
lihat `maps/annotation.md` untuk kontrak `FILE`.

Method handle file (`f.read()`, `f.readLine()`, `f.seek(n)`, `f.write(t)`,
`f.close()`) adalah alias `fsFileMethodFn()` di `fsbase.c` yang terikat
receiver. Tidak ada entry method yang disimpan di object handle (supaya
`print(f)` tetap `{}` dan `.json()` tidak berubah), jadi tiga jalur
eksekusi harus men-bind sendiri:

| Jalur | Lokasi |
|---|---|
| Interpreter, panggilan langsung (`f.read()`) | `bade/src/object.c : objectMemberCall()` — dispatch arg raw sebelum evaluasi. |
| Interpreter, nilai method (`g = f.read`) | `core/src/compiler/interpreter/expression/member.c` — `fsIsFileHandle()` + `valueNativeFunction` ber-`hasReceiver`. |
| IR (`rupa irexec`) | `core/src/compiler/ir/execute_function.c : IR_MEMBER_GET`. |
| Binary hasil codegen | `codegen/src/c.c : emitHelpers()` — helper inline `rupa_member_get`. |

Handle `fetch` (`__fetch` Response, `__fetchHeaders`) mengikuti pola yang
sama untuk `res.text()`, `res.json()`, `res.headers.get(name)`, dan
`res.headers.has(name)`. Header disimpan lowercase dan
`fetchHeadersLookup()` dipanggil sebagai fallback di
`valueObjectGet()` (`core/src/compiler/interpreter/value/value.c`) supaya
lookup tetap case-insensitive walau rewrite IR mengoptimalkan
`headers.get("Content-Type")` menjadi `IR_MEMBER_GET` field access.

`fs.read(handle)` tanpa `count` membaca **seluruh sisa file** (bukan 8192
byte lagi); `fs.read(handle, n)` tetap membaca paling banyak `n` byte.

### Render object: data saja

Class belum punya policy visibilitas, jadi method tersimpan sebagai entry
fungsi di instance dan tidak bisa dibedakan lewat `pub`. Render object
karena itu melewati entry `VALUE_FUNCTION`/`VALUE_NATIVE_FUNCTION`:
instance `People` dengan method `construct`/`greet` dicetak `{}`, lalu
`{name: Ana}` setelah field diisi. Titik render yang ikut aturan ini:

| Jalur | Lokasi |
|---|---|
| `print`/`println`/`snprint` (buffer) | `valuePrintTo` di `core/src/compiler/interpreter/value/value.c` |
| putchar langsung | `valuePrint` di file yang sama |
| Konversi ke teks (`+ ""`, interpolasi `{x}`) | `valueToString` di `core/src/compiler/interpreter/expression/binary.c` |
| Binary Track A WASM | `rt_text_buf` di `codegen/src/wasm/wasm_c_backend.c` |

Metadata internal (`__*`, `_class`, `_created`, `_imports`, `_private`)
tetap disembunyikan seperti sebelumnya.

`VALUE_NULL` dirender sebagai `null` di `print`/`println`/`snprint`
(interpreter dan WASM), sejajar interpolasi string dan `toString(null)`.

## 3. Native function vs special form

| Bentuk | Jenis | Alasan |
|---|---|---|
| `len(x)`, `dupl("x")`, `println(...)` | native function biasa | Cukup pointer fungsi di env; variadic karena arity tidak ditegakkan native call. |
| `print(...)` | keyword statement (`NODE_PRINT`) | Punya node sendiri agar bisa dipakai tanpa daftar argumen khusus; dirender `print_format.c`. |
| `sizeof(T)` | intercept di `interpretCall` | Argumen adalah **nama tipe**, tidak dievaluasi. |
| `new T(...)` | intercept (`memoryNewCall`) | Argumen pertama nama tipe; alokasi type-driven. |
| `del(x)` | intercept (`memoryDelCall`) | Butuh guard double-free/view handle. |

Special form yang belum punya IR murni tetap aman lewat trampoline
`IR_INTERP` (lihat `maps/compiler.md`).

## 4. Menambah builtin baru

1. Implementasi `InterpreterResult f(int argc, RuntimeValue *argv,
   RuntimeEnv *env, Error *error)` di unit bade yang sesuai.
2. Daftarkan dengan `semSet(env, "nama", valueNativeFunction("nama", f,
   paramCount))` di `builtinsInit` atau init khusus; `paramCount` hanya
   metadata, bukan penegak arity.
3. Bila init baru: deklarasikan di `include/modules/rupa_modules.h` dan
   panggil dari `builtinsInit`.
4. Jangan menambah cabang khusus di IR/codegen selama cukup jadi native
   function.
5. Test: `tests/syntax/` (smoke), `tests/execution/` (semantik/assert),
   `tests/codegen/` (diferensial interpreter vs binary `-o`).
6. Dokumentasi: `rupadocs/syntax/builtins.md` + `CHANGELOG.md`.

## 5. File terkait

| File | Peran |
|---|---|
| `bade/src/builtins.c` | Registrasi builtin core + konstanta, memanggil init lain. |
| `bade/src/modhelp.c` | `modhelp()` untuk introspeksi modul dan `builtinhelp()` untuk daftar builtin global. |
| `bade/src/mktemp.c` | Builtin `mktemp()` untuk pembuatan file/direktori sementara secara aman. |
| `bade/src/json.c` | Modul native `json`: parse/stringify/valid/keys/values/get/merge; `stringify(value, indent?)` pretty print bila indent 1..10. |
| `modules/fs/fs.rp` | Facade `rupa.fs`: `open`/file handle, `listdir`, `edit`, helper path. |
| `bade/src/print_format.c` | Mesin render `print` + `println` + `snprint`; spec printf termasuk `%s` (render Rupa + isi handle string `dupl`/`new String()`), `%b` (boolean truthy -> `true`/`false`), dan `%p` (alamat pointer, null/bukan ptr = `(nil)`). |
| `bade/src/rupamemory.c` | `sizeof`, view type check (anotasi `T[]` memasang tipe elemen pada handle mentah `mc/mcc/remc`), `ccpy/cmove/cset`. |
| `bade/src/memory_builtin.c` | `dupl`, `compare`, `mc/mcc/remc`, `del`. |
| `bade/src/fetch.c` | Global `fetch` + Response/headers handle dan transport curl POSIX; fallback error di non-POSIX/WASM. |
| `bade/src/memory_new.c` | `new T()`. |
| `core/src/compiler/interpreter/function/call.c` | Resolusi callee + `sizeof` + pemanggilan native; `arrayBuiltinCall` mendelegasikan method array (`map/filter/sort/...`) ke modul `collections`. |
| `core/src/compiler/parser/ast/parse_binary.c` | `LBLOCK` + postfix: literal array boleh langsung `.member`/`(...)`/`[index]` lewat `chainPostfix` (mis. `[1,2,3].sort("desc")`, `[0..11].sum()`). |
| `core/src/compiler/parser/grammar/array/array.c` | `[a..b]` dideteksi dari dua token `DOT` top-level lalu di-lower menjadi call `range(a, b)`; `[a..b, c]` ditolak. |
| `core/src/compiler/lexer/processor/construct/literal.c` | `processNumber()` hanya memakai `.` sebagai desimal bila diikuti digit, sehingga `0..11` menghasilkan `NUMBER DOT DOT NUMBER`. |
| `core/src/compiler/ir/execute_call.c` | Pemanggilan native di mesin IR. |
| `codegen/src/c.c` | `rupa_call_named` / `rupa_call_value` di binary. |
| `bade/src/stdlib.c` | Modul native lewat `stdlibGetModule`. |
| `rupadocs/syntax/builtins.md` | Daftar publik + guard/return. |
| `todos/28_11_2026_builtin_module.md` | Inventaris + status per builtin. |

## 6. Build & verifikasi

```bash
satria -w -j4

# interpreter
./bin/rupa exec tests/execution/snprint.rp

# binary -o (harus sama dengan interpreter)
./bin/rupa tests/codegen/println.rp -o /tmp/println && /tmp/println

# suite
./bin/rupa test syntax
./bin/rupa test exec
./bin/rupa test codegen
./bin/rupa test ir
```

Cek cepat builtin baru: panggil dari file bebas, dari dalam fungsi,
dan dari binary `-o`; pastikan error guard menghasilkan `TypeError` /
`MemoryError` / `RangeError`, bukan crash.

## 7. Legacy yang sudah dipensiunkan

Dihapus 2026-11-28 dari `rupaMemoryInit()` (tidak ada alias):

| Nama lama | Pengganti |
|---|---|
| `pincmp(a, b, n)` | `compare(a, b, n)` |
| `dupin(str)` | `dupl(str)` |
| `maxdupin(str, n)` | `dupl(str, n)` |

`pin/elpin/repin/repins/unpin` sudah lebih dulu dihapus; memanggil nama
legacy menghasilkan `TypeError` (bukan fallback diam-diam).

## 8. Batas yang masih ada

- `builtinsInit` mendaftarkan builtin juga di env module, jadi nama
  builtin tidak bisa dipakai sebagai export module dengan nama sama
  tanpa shadowing eksplisit.
- Module native dimuat lewat `stdlibGetModule` (bade), sedangkan paket
  `modules/` lewat loader paket — dua jalur berbeda, jangan menambah
  `semSet` global untuk nama modul.
- Constraint memori pada builtin buffer (`snprint`, `remc`, `del`) hanya
  mengenali handle milik registry GC; pointer C mentah ditolak.
- Handle `fs.open` belum punya finalizer: wajib `close`, dan `FILE`
  (ketat) hanya menerima handle dari `fs.open`/`openMode`.
- `strings.charCount` berbeda dari `.length` (byte); pemakaian lama yang
  mengandalkan `.length` untuk teks multibyte tidak otomatis berubah.
