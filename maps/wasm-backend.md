# wasm-backend

Alur compile Rupa ke WebAssembly biner (Track B) dan bootstrap C + clang
(Track A). Status: **subset inti sudah jalan di kedua backend** — nilai
null/number/decimal/boolean/string, array/object dasar, variabel,
aritmetika `+ - * / %` unary `-`, format string `print`, binding loop
`for`/`rev` lewat probe/unbind, `IR_MARK_PUB`/`IR_CAST`, enum konstan
(di-lower ke object + member IR murni), top-level global yang dibaca/
ditulis dari fungsi, serta closure tanpa/dengan capture lewat `IR_INTERP` +
indirect call (environment bersama untuk capture lokal). Verifikasi
diferensial memakai `wasmtime` (Node WASI tetap tersedia). Track B juga
sudah mengimplementasi **host ABI DOM + platform** (`rupa_host`) dengan
import kondisional; bridge generated (`runtime/web/host.js.template`) dan
contoh counter `experiment/webwasm` (lihat `maps/host-abi.md`,
`maps/web-build.md`). Class/struct/module lokal juga sudah didukung lewat
lowering ke IR murni (`rewrite_class.c`, `rewrite_module.c`); variabel
string bertipe (`IR_STRSLOT_GET`/`SET`) dan stream `print(stdout, ...)`
sudah jalan di kedua track. `netFetch` callback + `netAbort` tersedia di
Track B. `sizeof(Type)` kini di-lower menjadi konstanta angka saat rewrite
(scalar/struct/class/`T[]`); `sizeof(handle)`, `new T(n)`, dan `del` kini
didukung kedua track (Track A dan Track B) lewat opcode
`IR_MEM_NEW`/`IR_MEM_SIZE`/`IR_FREE` (`tests/wasm/memory.rp`). Track B
memakai nilai `TAG_PTR` (payload alamat header blok 32 byte di linear
memory), tabel field struct 32 byte/entri di data segment, view
`new T(src, n)`, dan `del` menandai blok `freed` (bump heap tanpa
free-list). Promise `: promise`/`async` + plain `await` sudah didukung
kedua track (`IR_AWAIT`); await beropsi loader/timeout dan legacy
`async expr` tetap fallback `IR_INTERP`. GC mark-sweep, opsi
method/header/body fetch, reactive runtime, descriptor template `.rpx`, dan
event payload belum ada. Track B kini memiliki source-to-source `.rpx`
renderer subset di `wasm_rpx.c` untuk project web.

## Diagram alur

```text
rupa <file.rp> --target wasm32 -o out.wasm [-O..]
  atau --backend=wasm / --no-cc (alias Track B tanpa C compiler)
  -> lexer + parser -> AST
  -> rewrite AST -> IR (rewrite.c)
  -> compileIRWithBackend(..., BACKEND_WASM | BACKEND_WASM_C)
       -> backend.c dispatch
       -> Track B (wasm_codegen.c + wasm_runtime_*.c + wasm_emit.c + wasm_frames.c + wasm_backend.c):
            encoder LEB128 + helper runtime WASM (nilai sel 16 byte,
            shadow stack, bump heap, format engine, DOM/platform host) +
            codegen IR subset
            import: 2 WASI (program murni) atau 2 WASI + helper rupa_host yang dipakai (maks 33)
                    (bila program memakai builtin host DOM/platform/network)
            export: _start, rupa_start, rupa_alloc, rupa_free, rupa_gc,
                    rupa_dispatch, memory
       -> Track A (wasm_c_backend.c):
            C standalone + runtime kecil -> clang --target=wasm32-wasi -> out.wasm
       -> tulis out.wasm
  -> host (wasmtime / Node WASI / browser bridge) memanggil _start atau rupa_start
```

## Status implementasi

### Ringkasan

| Bagian | Track A (`--target wasm32-c`) | Track B (`--target wasm32`) |
|---|---|---|
| Encoder module WASM | lewat `clang` (wasi-libc) | encoder LEB128 + section sendiri |
| Nilai null/number/decimal/boolean/string | ya | ya |
| Variabel + `const` guard | ya | ya |
| Aritmetika `+ - * / %`, unary `-` | ya | ya |
| Perbandingan, logika, branch, loop, fungsi, rekursi | ya | ya |
| `print`/`println` multi-arg + format string | ya | ya |
| `check` tipe number/decimal/boolean/string | ya | ya |
| `IR_TRY_START`/`IR_TRY_END`/`IR_TRY_CATCH` | ya (error flag + handler CFG, max depth 16) | ya (error flag + handler CFG, try bersarang belum) |
| Promise `: promise`/`async` + `IR_AWAIT` | ya (`rt_promise_obj`/`rt_await`) | ya (`H_PROMISE`/`H_AWAIT`, handle object status/data/error) |
| Array/object/member/index/alloc dasar | ya | ya |
| `PROBE_ABSENT`/`UNBIND` (binding loop implisit) | ya | ya |
| `IR_MARK_PUB` (metadata) / `IR_CAST` (salin nilai) | ya | ya |
| Enum konstan (lowering object + member + binding) | ya | ya |
| Top-level global lintas fungsi | ya (`static Val gv_N`) | ya (sel global data) |
| `IR_INTERP` closure (tanpa/dengan capture) + indirect call | ya (`T_FN`, dispatch `cl_N`, env `Val *`) | ya (`TAG_FN`, tabel funcref + `call_indirect`, env sel 16 byte) |
| Host ABI DOM/platform/network (`rupa_host`) | tidak | ya (hanya helper yang dipakai, maks 31 import termasuk `net_fetch`/`net_abort` + 91 helper + bridge) |
| `random()`/`nowMs()`/timer/microtask/storage/nav/log/netFetch/netAbort | tidak | ya (helper host Track B + export `rupa_resume`) |
| Stream `print(stdout, ...)`/`print(stderr, ...)` | ya | ya |
| `IR_STRSLOT_GET`/`IR_STRSLOT_SET` variabel string bertipe | ya | ya |
| Class/struct/module local (lowering IR murni) | ya (`rewrite_class.c`, `rewrite_module.c`) | ya (sama) |
| `sizeof(Type)` scalar/struct/`T[]` (konstanta saat rewrite) | ya | ya |
| `sizeof(handle)` / `new T(n)` / `del` (blok memori bertipe, field struct, view) | ya (`IR_MEM_NEW`/`IR_MEM_SIZE`/`IR_FREE`, runtime blok `T_PTR` bump + free list) | ya (`IR_MEM_NEW`/`IR_MEM_SIZE`/`IR_FREE`, blok `TAG_PTR` 32 byte, tabel field struct di data segment, view, `del` via flag `freed`) |
| `IR_INTERP` `new String()` string slot/stdlib module tanpa shim/namespace/policy, enum `color`/non-literal | tidak | tidak |
| `REALLOC`/`FREE` | `IR_FREE` ya (melalui `del`); `IR_REALLOC` tidak | `IR_FREE` ya (melalui `del`, tandai `freed`); `IR_REALLOC` tidak |
| GC mark-sweep | belum (runtime C kecil) | belum (bump heap) |
| Reactive / promise `await` beropsi loader/timeout + legacy `async expr` | belum | belum |
| `.rpx` source-to-source renderer untuk `res/view` | tidak | subset; dipanggil eksplisit |

### Opcode IR

Didukung di kedua backend:

- `IR_NOP`, `IR_CONST` (null/number/decimal/boolean/string),
  `IR_LOAD`, `IR_STORE` (slot fungsi diabaikan; lock `const` dijaga)
- `IR_STRSLOT_GET`/`IR_STRSLOT_SET` (variabel string bertipe; set
  menulis melalui atau me-rebind sel nilai bila write gagal)
- `IR_ADD`, `IR_SUB`, `IR_MUL`, `IR_DIV`, `IR_MOD`, `IR_NEG`
  (modulo decimal/mixed memakai `fmod`, selaras interpreter/IR fold)
- `IR_EQ`, `IR_NE`, `IR_LT`, `IR_LE`, `IR_GT`, `IR_GE`
- `IR_NOT`, `IR_AND`, `IR_OR`
- `IR_MEMBER_GET`, `IR_MEMBER_SET`, `IR_INDEX_GET`, `IR_INDEX_SET`
- `IR_ALLOC` untuk tipe array/object
- `IR_CALL` (builtin `print`/`println` + fungsi modul + builtin host
  Track B), `IR_RETURN`, `IR_JUMP`, `IR_BRANCH`
- `IR_CHECK` untuk `number` (menerima number/decimal), `decimal`,
  `boolean`, `string`
- `IR_PROBE_ABSENT`, `IR_UNBIND` (loop `for`/`rev` yang membuat binding
  implisit)
- `IR_MARK_PUB` (no-op metadata export surface di standalone WASM)
- `IR_CAST` (salin nilai ke result; belum ada konversi tipe)
- Track A saja: `IR_TRY_START`/`IR_TRY_END`/`IR_TRY_CATCH`; status error runtime
  dipropagasikan melalui `rt_error`, handler lokal menyimpan indeks blok catch,
  dan error yang tertangkap di-bind sebagai string lalu di-clear. Maksimum
  nesting 16, setara batas `IR_TRY_DEPTH_MAX` interpreter.
- `IR_INTERP` untuk closure (tanpa/dengan capture): node arrow/anon yang
  di-lower menjadi fungsi `__closure_<id>` menghasilkan nilai closure;
  `IR_CALL` ke callee non-fungsi melakukan indirect call (aritmetika dicek).
  Capture lokal memakai environment bersama fungsi induk (mutasi outer
  terlihat oleh closure; assignment di body closure tetap binding lokal
  per call seperti interpreter); capture top-level memakai sel global.
- Pemanggilan closure lewat nilai (27 Des 2026): `obj.fn(...)` di target
  WASM di-lower `rewrite_expr.c` menjadi `IR_MEMBER_GET` + `IR_CALL`
  (callee temp). Track B memakai `emitClosureCall` untuk callee tanpa nama;
  Track A memakai nama `?` lalu `rt_call_fn`. Slot callee berbentuk
  capture/param ikut dikumpulkan `collectFrameFunc` sehingga punya sel
  frame. `emitClosureCall` membaca indeks tabel + environment callee ke
  lokal `baseLocal+4/+5` sebelum `g_env` ditimpa, lalu argumen dievaluasi
  dengan environment pemanggil.
- Capture vs global dengan nama sama: `fnCaptureIsGlobal` memeriksa
  `closureParentBindsLocal` (param atau `IR_STORE` di fungsi induk). Bila
  induk punya binding lokal, capture dibaca dari environment walau ada sel
  global bernama sama. Induk `__program` tetap dianggap global.
- Marker uji: `wasm: track-a-only` dan `wasm: track-b-only`
  (`core/src/prompt/test_wasm.c`) melewati salah satu track.
- `IR_ALLOC` object + `IR_MEMBER_SET` hasil lowering `NODE_ENUM_DECL`
  oleh `core/src/compiler/ir/rewrite_stmt.c`: nama enum di-bind ke object
  berisi member (marker `__enum`), tiap nama member juga di-bind sebagai
  global/local. Counter: member auto `next++`; explicit number
  `next = nilai + 1`; explicit non-number `next = 0`.
- Variabel top-level modul yang dipakai fungsi lain: dibaca dari sel
  global modul. Assignment di dalam fungsi tetap membentuk binding lokal
  (baca sebelum assignment fallback ke global), selaras interpreter.
- `sizeof(TypeName)`: rewrite membaca nama tipe dari argumen AST
  (identifier/literal, `T[]` bentuk `NODE_SUBSCRIPT` kosong, atau
  `NODE_ARRAY_TYPE`) lalu memanggil `rupaMemorySizeOf`; bila dikenal,
  hasilnya langsung menjadi `IR_CONST` angka (tanpa `IR_INTERP`). Layout
  struct/class dihitung dengan padding C-style yang sama dengan
  interpreter (bukan ukuran sel 16 byte WASM), sehingga hasilnya identik
  dengan `rupa <file.rp>`. `sizeof(handle)` (variabel pointer) dan aritas
  selain 1 tetap lewat `IR_INTERP` dan ditolak jelas di WASM.

Class/struct/module lokal di-lower ke IR murni di `rewrite_class.c` /
`rewrite_module.c` (berlaku untuk semua backend IR, tidak hanya WASM):

- Class: method menjadi `IRFunction` dengan parameter tersembunyi `this`
  (indeks 0), instance = object IR, `this.field` / `this.set({...})` /
  `this.get("...")` / `new Class(args)` / `extends` + `super.m()` +
  `@created`. Field yang hanya disebut di body ikut dipre-scan agar
  object IR punya slot bidang sejak alokasi. `@input` / `construct(input)`
  dan construct dengan >1 parameter user tetap fallback `IR_INTERP`.
- Struct: deklarasi = metadata field; object literal bertipe memakai
  `IR_CHECK` `object`; `new T()` tanpa argumen = object default
  (number 0, boolean false, string "", nested struct, array kosong).
  `new T(n)` untuk tipe scalar/struct terdaftar (1–2 argumen) di-lower ke
  `IR_MEM_NEW` di WASM; `sizeof(identifier)` ke `IR_MEM_SIZE`, `del(x)` ke
  `IR_FREE` (kedua track WASM). `sizeof(TypeName)` tetap konstanta saat
  rewrite.
- Module lokal (`import ... from ./file`): file di-parse saat compile,
  body di-inline sekali di scope ber-prefix (nama slot/fungsi internal
  `__mN_*`), export `pub` / `export *` / `export a, b` didukung;
  import fungsi memakai wrapper, import nilai menyalin slot. Stdlib
  `rupa.math` memakai `modules/math/wasm.rp`; package stdlib tanpa adapter,
  policy, class/struct top-level di modul fallback `IR_INTERP`.

Belum didukung (ditolak dengan error jelas):

- `IR_REALLOC`
- `new String()`, method built-in non-class (mis. `arr.push`),
  destructuring dengan rest/`const`/`pub`, `yield`, await beropsi
  loader/timeout, legacy `async expr`, module stdlib/policy, atau enum
  dengan member bertipe `color`/nilai non-literal yang sengaja fallback
  (Track B juga belum mendukung try bersarang)
- `IR_ALLOC` untuk tipe selain array/object

### Runtime Track B

- Model nilai: sel 16 byte di linear memory `{tag i32, len i32,
  payload i64}`; tag 0=null, 1=number (i64), 2=boolean (i64 0/1),
  3=string (ptr + panjang), 4=array, 5=object, 6=decimal (bit f64 di
  payload), 7=closure (`((envPtr << 32) | tableIndex)`), 8=pointer blok
  memori (`TAG_PTR`, payload alamat header 32 byte di linear memory).
  Konversi NUM→f64 memakai `f64.convert_i64_s`, DEC→f64 memakai
  `f64.reinterpret_i64`.
- Closure: `IR_INTERP` menulis `TAG_FN` dengan payload
  `(envPtr << 32) | tableIndex`; `IR_CALL` dinamis memakai `call_indirect`
  lewat tabel funcref (`table` section) dan tipe user per jumlah argumen.
  Environment bersama fungsi induk dialokasikan di heap; pemanggilan
  memasang global `g_env` dari payload lalu memulihkannya setelah call
  (aux local per frame). Arity/tipe salah menjadi trap.
- Frame fungsi: shadow stack (`global g_sp`, mulai 64 KiB); sel lokal,
  temp, param, lock `const`, dan area presence per nama (`PresVar`,
  `presBase`) ada di frame. `IR_PROBE_ABSENT` membaca presence,
  store/result bernama menandai present, `IR_UNBIND` kondisional
  membersihkan sel/lock/presence.
- Heap dinamis: bump heap (`global g_heap`, mulai 256 KiB); memory awal
  16 halaman (1 MiB), bisa `memory.grow`. Blok memori `new T(n)` memakai
  header 32 byte `{kind@0, elemSize@4, count@8, typeId@12, isView@16,
  freed@20, data@24}`; `kind` 0=number, 1=decimal, 2=boolean, 3=string,
  4=struct. Data elemen dialokasikan terpisah dan di-nol-kan. `del`
  menandai `freed`, `count=0`, `data=0` (belum ada free-list). View
  `new T(src, n)` menyalin byte sepanjang blok lama/baru yang terkecil
  dan mewarisi `typeId` bila blok baru tidak menyetelnya; field struct
  bertipe struct dibaca sebagai view (`H_MEM_VIEW`) dengan `count=1`.
- Konstanta: sel statis di data segment (mulai offset 1024).
- Global modul: top-level variable yang direferensikan fungsi lain
  mendapat sel 16 byte di data segment (nol = tag null) dan tidak
  di-frame lokal; variabel loop (`probe`/`unbind`) dikecualikan. Fungsi
  non-entry memakai sel lokal + presence: baca fallback ke sel global
  selama lokal belum present, store selalu ke sel lokal lalu menandai
  present. `__program` menulis langsung ke sel global.
- Helper (91 fungsi, indeks `gWasmImportBase+0..90`):
  - 36 inti+format: `truthy`, `eq` (termasuk equality struktural
    array/object), `cmp`, `alloc`, `text`, `add`, `write`, `die`, `putval`,
    `print`, `sub`, `mul`, `neg`, `not`, `setbool`, `arr_new`, `obj_new`,
    `memeq`, `obj_find`, `obj_get`, `obj_set`, `index_get`, `index_set`,
    `member_get`, `member_set`, `render`, `copy`, `setstr`, `numres`,
    `div`, `mod`, `dectext`, `fmtstr`, `fmtint`, `fmtflt`, `totext`.
    `H_WRITE` memakai global 5 (`g_fd`, default 1) untuk target
    `print(stdout/stderr, ...)`.
  - 7 DOM dasar (`wasm_runtime_dom.c`): `dom_query`, `dom_create`,
    `dom_text`, `dom_set_text`, `dom_set_attr` (null memanggil
    `dom_remove_attr`), `dom_append`, `dom_on` (simpan sel handler ke
    tabel heap; host memanggil `rupa_dispatch(id)`).
  - 10 DOM lanjutan: `dom_set_prop`, `dom_get_value`, `dom_insert_before`, `dom_remove`,
    `dom_move`, `dom_off`, `dom_focus`, `dom_scroll_into_view`,
    `dom_batch_begin`, `dom_batch_end`. (Total DOM 16.)
  - 11 platform (`wasm_runtime_host.c`): `log_write`, `storage_get`,
    `storage_set`, `nav_push`, `nav_replace`, `nav_current`, `now_ms`,
    `random`, `timer_set`, `timer_clear`, `queue_microtask`.
  - 2 network (`wasm_runtime_host.c`): `net_fetch` (hasil id request),
    `net_abort` (batalkan request). Total platform+network 13.
  - 25 helper lain: konversi `toNumber`/`toString` (2), metode
    string/array `H_STR_*`/`H_ARR_*` (9), error/try-state
    `err_set`/`err_take` (2), `await`/`promise` (2), audio (3),
    `dom_checked`/`dom_toggle_class` (2), serta blok memori (5:
    `mem_new`, `mem_size`, `mem_free`, `field_find`, `mem_view`).
    Helper memori dan tabel field bervolume 32 byte/entri (field
    `typeId@0, namePtr@4, nameLen@8, offset@12, kind@16, size@20,
    fieldTypeId@24, pad@28`) berada di `wasm_runtime_memory.c` dan
    didaftarkan di function section (`TY_SIX_I32_VOID`,
    `TY_TWO_I32_VOID`, `TY_ONE_I32_VOID`, `TY_THREE_I32_RET`,
    `TY_FOUR_I32_VOID`).
- Tipe tetap module: 13 (`TY_FIXED_COUNT`), termasuk
  `TY_SIX_I32_VOID` untuk helper format `(dst, arg, spec, flags,
  width, prec) -> ()` dan `TY_VOID_RET_F64` untuk `()->f64`
  (`env_now_ms`/`env_random`).
- Host builtin (Track B, tabel `hostBuiltins` di `wasm_codegen.c`):
  `domQuery`, `domCreate`, `domText`, `domSetText`, `domSetAttr`,
  `domAppend`, `domOn`, `domSetProp`, `domInsertBefore`, `domRemove`,
  `domMove`, `domOff`, `domFocus`, `domScrollIntoView`, `domBatchBegin`,
  `domBatchEnd`, `logWrite`, `storageGet`, `storageSet`, `navPush`,
  `navReplace`, `navCurrent`, `nowMs`, `random`, `timerSet`, `timerClear`,
  `queueMicrotask`, `netFetch`, `netAbort`. `toString` adalah helper
  `H_TOTEXT` internal. Node DOM adalah handle integer (TAG_NUM); handler
  adalah closure tanpa argumen. String hasil `storageGet`/`navCurrent`
  memakai buffer 4096 byte; modulo `-1` menjadi null. `netFetch`
  mengembalikan id request (number) dan handler `(status, body)` dipanggil
  lewat `rupa_resume`; `netAbort(id)` membatalkan request.
- Import: program WASI murni hanya
  `wasi_snapshot_preview1.fd_write` + `proc_exit` (2 import). Bila program
  memanggil builtin host (`irCollectHostImports`), hanya import `rupa_host`
  yang dipakai yang ditambahkan (maks 31: 18 DOM + 11 platform + 2 network). Helper host
  yang tak terpakai saat import nonaktif memakai body `unreachable` agar
  module tetap valid.
- Format string `print`: `%s/%d/%i/%u/%x/%X/%o/%f/%F/%e/%E/%g/%G/%c/%%`
  dengan flag `- + 0 spasi #`, width, precision. `%s` merender semua
  tipe dengan mode print (width/precision diabaikan seperti interpreter
  dan Track A); arg berlebih dipisah spasi; arg kurang menjadi `null`;
  `%` diikuti spec tak dikenal dicetak literal; float menangani NaN/Inf
  dan pembulatan half-even. `print(stdout, ...)`/`print(stderr, ...)`
  memilih stream host (global `g_fd` = 1/2) bila nama stream tidak
  pernah di-store di fungsi tersebut.
- Export: `memory`, `_start`, `rupa_start`, `rupa_alloc`, `rupa_free`,
  `rupa_gc`, `rupa_dispatch`, `rupa_resume`.

### Runtime Track A

- C standalone dengan `Val {tag, num, str, ptr, double dec}`; tag
  null/number/boolean/string/array/object/decimal (`T_DEC=6`),
  `rt_numres` semantik number/decimal, `fmod` untuk modulo.
- Helper: `truthy`, `add`/`sub`/`mul`/`div`/`mod`, `neg`, `eq`/`cmp`,
  `check`, `store`, `unbind`, `text`,
  `render`, `arr_new`/`obj_new`/`member_*`/`index_*`, `print` dengan
  format `%s/%d/%i/%u/%x/%X/%o/%f/%F/%e/%E/%g/%G/%c/%%` (flag/width/
  presisi ala printf lewat `snprintf`) dan target stream `stdout`/`stderr`.
- Closure: tag `T_FN=7` dengan ID fungsi (`Val.num`) dan environment
  (`Val.ptr`); setiap fungsi non-entry mendapat wrapper
  `cl_N(int argc, Val *argv, void *env)` dan dispatcher
  `rt_call_fn(Val fn, int argc, Val *argv)` berbasis switch. `IR_INTERP`
  menulis `v_fn(index, env)`; capture lokal memakai `Val *__own_env`
  bersama fungsi induk, closure menerimanya lewat parameter `__env`.
- Top-level global yang dipakai fungsi lain menjadi `static Val gv_N`
  di awal file C; entry memakainya langsung, fungsi non-entry membaca
  `(pres_N ? lokal : gv_N)` dan store tetap ke lokal. Variabel loop
  dikecualikan.
- Error/try Track A: `rt_fail` mengisi status global (tidak exit langsung).
  Setelah setiap instruksi IR, generated C memeriksa status: handler lokal
  mengalihkan CFG ke catch; tanpa handler, fungsi mengembalikan status ke
  pemanggil, sedangkan entry mencetak error dan keluar nonzero. `IR_TRY_CATCH`
  mengikat pesan ke string dan membersihkan status. Error TypeError yang
  tertangkap menghasilkan `Error` sesuai nilai catch interpreter; error yang
  tidak tertangkap tetap mempertahankan pesan diagnostik.
- Tanpa librupa; link memakai `clang --target=wasm32-wasi` + wasi-libc;
  Zig dapat dipakai melalui `RUPA_WASM_CC="zig cc"`.
- Belum ada builtin host DOM/platform (`domQuery` dsb khusus Track B).

### Uji yang ada

| File | Isi |
|---|---|
| `tests/wasm/hello.rp` | print/println konstanta |
| `tests/wasm/arith.rp` | variabel, fungsi, rekursi, if/else, loop, logika, concat, perbandingan, const |
| `tests/wasm/format.rp` | arith + format string `print` |
| `tests/wasm/format_ext.rp` | format flags/width/precision, `%c`, `%x/%o`, pecahan, arg lebih/kurang |
| `tests/wasm/decimal.rp` | decimal, `/`, `%`, divisi nol, konversi teks/format |
| `tests/wasm/decimal_equality.rp` | kesetaraan numerik number/decimal lintas tipe exact, integer besar, structural array/object |
| `tests/wasm/loop_binding.rp` | binding implisit `for`/`rev`, probe/unbind, shadowing |
| `tests/wasm/array_object.rp` | array/object, index/member, length, equality struktural, render |
| `tests/wasm/global_pub.rp` | top-level global lintas fungsi, shadow lokal, `pub`/`IR_MARK_PUB`, `const` global |
| `tests/wasm/stream.rp` | `print(stdout, ...)`/`println(stdout, ...)` + format, target stream |
| `tests/wasm/string_slot.rp` | variabel string bertipe (`IR_STRSLOT_GET`/`SET`), baca/tulis/konkatenasi |
| `tests/wasm/enum.rp` | enum konstan: auto-increment, explicit number, reset ke 0 setelah string, akses `Direction.X` + binding member langsung |
| `tests/wasm/closure.rp` | closure tanpa capture, indirect call, closure sebagai argumen |
| `tests/wasm/closure_capture.rp` | closure capture top-level/lokal, environment bersama, mutasi outer, assignment lokal per call |
| `tests/wasm/member_call.rp` | pemanggilan closure lewat member (`obj.fn()`), variabel, dan capture param; Track A + B |
| `tests/wasm/reactive.rp` | adapter `rupa.reactive` di WASM: signal/computed/effect/batch/untrack/resource (Track B-only) |
| `tests/wasm/class.rp` | class: field, construct, this/set/get, method, new, extends/super, `@created` |
| `tests/wasm/struct.rp` | struct: deklarasi, object literal bertipe, `new T()` default + nested |
| `tests/wasm/sizeof.rp` | `sizeof(Type)` scalar/struct/nested/`T[]` sebagai konstanta saat rewrite |
| `tests/wasm/memory.rp` | `new T(n)` scalar/struct, `sizeof(handle)`, index/field, view `new T(src, n)`, `del` (Track A + Track B) |
| `tests/wasm/module.rp` + `tests/wasm/modules/` | import lokal, alias, nested import, global modul, modul sekali |
| `tests/wasm/stdlib.rp` | `import math from rupa`, adapter `rupa.math`, diferensial Track A/B |
| `tests/wasm/try.rp` | `try/catch` untuk fungsi tak dikenal; kedua track, dibandingkan dengan interpreter |
| `tests/wasm/async_await.rp` | `: promise`/`async` + plain `await`, handle `{status,data,error}`, diferensial Track A/B |
| `tests/wasm/unsupported.rp` | `new String()` string slot (di luar subset) -> harus gagal dengan error jelas, tanpa file output |
| `tests/wasm/run_wasm.mjs` | runner Node WASI |
| `tests/wasm/host/dom_platform.rp` | program builtin host DOM/platform (untuk mock host) |
| `tests/wasm/host/run_host.mjs` | uji host ABI Track B dengan mock `rupa_host` + WASI di Node (`host ABI OK (21 call, 64 write)`) |
| `tests/wasm/host/bridge_platform.rp` | program builtin host untuk uji bridge generated (termasuk `netAbort`) |
| `tests/wasm/host/run_bridge.mjs` | uji `runtime/web/host.js.template` dengan fake DOM/localStorage/history/timer/microtask/click/fetch/abort |
| `tests/wasm/host/bench_boundary.mjs` | benchmark boundary 100k `domSetText` vs loop kosong (~66-142 ns/call) |
| `tests/wasm/host/bench_update.mjs` | benchmark 10k baris create+update (50k call host, ~12–15 ms mock Node) |
| `tests/wasm/host/check_budget.mjs` | cek budget contoh web: bridge/app gzip, manifest, 0 JS, CSP |

## Titik keputusan

| Lokasi | Keputusan |
|---|---|
| `core/src/prompt/runner.c` | `--target wasm32` memilih `BACKEND_WASM`; `--target wasm32-c` memilih `BACKEND_WASM_C`; target lain ditolak |
| `codegen/src/backend.c` | dispatch `BackendKind` ke C atau WASM |
| `wasm_backend_internal.h`, `wasm_emit.c` | kontrak internal, tipe nilai 16 byte `{tag,len,payload}` + encoder WBuf/instruksi, konstanta 91 helper/13 tipe |
| `Satriafile` (proyek `codegen/`, `cdeps = {bade, core, codegen}`) | Codegen adalah proyek library C sendiri, sejajar `multimedia` (bukan bagian `core`), berisi dispatch + backend C native + backend WASM (`src/wasm/`). Core memanggilnya lewat header global `include/compiler/codegen/`. Dependensi melingkar ditulis sebagai satu grup `cdeps`. Diuji: grup 3 anggota dan grup 9 anggota siklik (keduanya link dan jalan). Urutan anggota memengaruhi link static: dari 6 urutan grup 3 anggota, hanya yang menaruh `core` sebelum `codegen` yang berhasil. Jangan ubah urutan tanpa tes ulang. |
| `codegen/src/c.c` (`runCC`) | Program hasil codegen ditautkan dengan `libcodegen.a` di dalam `--start-group` bersama `librupa.a`, `libbade.a`, dan `libmultimedia.a`, karena runtime core memanggil backend codegen. Tanpa ini `rupa test codegen` gagal 22/22. |
| `wasm_runtime_core.c`, `wasm_runtime_format.c`, `wasm_runtime_data.c` | helper runtime inti + format string (`H_FMTSTR/H_FMTINT/H_FMTFLT`) + object/array/member/index/render + `TAG_PTR` index/field; `H_WRITE` global fd |
| `wasm_runtime_memory.c` | helper blok memori Track B `H_MEM_NEW`/`H_MEM_SIZE`/`H_MEM_FREE`/`H_FIELD_FIND`/`H_MEM_VIEW` (header 32 byte, view, tabel field) |
| `wasm_runtime_dom.c` | helper DOM dasar + lanjutan (16 helper); node handle integer, handler table heap, konversi teks lewat `H_TEXT` |
| `wasm_runtime_host.c` | helper platform log/storage/nav/now/random/timer/microtask (11) + network `net_fetch`/`net_abort` (2) |
| `wasm_frames.c`, `wasm_codegen.c` | frame map + presence binding per nama; probe/unbind loop; `hostBuiltins` (termasuk `netAbort`); deteksi stream `print` via `fnAssignsName`; `IR_STRSLOT_*` |
| `wasm_backend.c` | import/export module: 2 import WASI + helper `rupa_host` yang dipakai (maks 31), peta `gWasmImportMap`, helper host `unreachable` bila nonaktif, export `rupa_dispatch`/`rupa_resume`; custom section `name` untuk fungsi user + wrapper |
| `wasm_frames.c`, `wasm_backend.c` | teks literal di-unescape lewat `valueStringLiteral`; output lewat WASI `fd_write` |
| `wasm_frames.c`, `wasm_codegen.c` | top-level global direferensikan fungsi -> sel data modul; fungsi baca fallback via presence, store tetap lokal; `IR_MARK_PUB` no-op, `IR_CAST` salin nilai |
| `wasm_c_backend.c` | C standalone dengan runtime kecil yang sama (decimal/array/object/format/stream print/strslot) + `clang`; global lintas fungsi -> `static Val gv_N`; tanpa host builtin |
| `ir/rewrite_builder.c`, `ir/execute_machine.c` | modulo decimal/mixed memakai `fmod` agar sama dengan backend |
| `ir/rewrite_stmt.c` | `buildEnumDecl`: lowering enum konstan ke `IR_ALLOC` object + `IR_MEMBER_SET` + binding; fallback `IR_INTERP` bila member `color`/nilai non-literal/bukan block; memanggil `rewrite_class.c` / `rewrite_module.c` |
| `ir/rewrite_class.c` | lowering class/struct ke IR murni: method ber-param tersembunyi `this`, instance object, `new`, `this.set/get`, `extends` + `super` + `@created`, default field struct |
| `ir/rewrite_module.c` | import lokal di-inline saat compile: resolve path, parse modul, scope ber-prefix, export `pub`/`export *`/`export a, b`, wrapper fungsi, salin nilai, cache sekali eksekusi |
| `runtime/web/host.js.template` | bridge generated: WASI shim + binding `rupa_host` DOM/platform + `rupa_dispatch` + boot/reload polling |

## File terkait

| File | Peran |
|---|---|
| `include/compiler/codegen/backend.h` | enum `BackendKind`, entry dispatch |
| `include/compiler/codegen/wasm.h` | entry `compileIRWasm` |
| `include/runtime/wasm/host.h` | kontrak import/export host ABI |
| `codegen/src/backend.c` | dispatch backend |
| `codegen/src/wasm/wasm_backend.c` | Track B entry: perakitan module WASM + `compileIRWasm` |
| `codegen/src/wasm/wasm_backend_internal.h` | kontrak internal Track B |
| `codegen/src/wasm/wasm_emit.c` | WBuf + encoder instruksi |
| `codegen/src/wasm/wasm_runtime_core.c` | helper runtime inti |
| `codegen/src/wasm/wasm_runtime_format.c` | helper decimal + format |
| `codegen/src/wasm/wasm_runtime_data.c` | helper object/array/member/index/render |
| `codegen/src/wasm/wasm_runtime_dom.c` | helper DOM host |
| `codegen/src/wasm/wasm_rpx.c` | ekspansi `res/view/**/*.rpx` menjadi fungsi Rupa pemanggil builtin DOM; bukan descriptor |
| `tests/wasm/host/run_rpx_codegen.mjs` | build project web sementara, jalankan renderer/event WASM di DOM palsu, cek penolakan raw HTML |
| `codegen/src/wasm/wasm_runtime_host.c` | helper platform host |
| `codegen/src/wasm/wasm_frames.c` | konstanta, frame map, global modul |
| `codegen/src/wasm/wasm_codegen.c` | codegen IR + closure/environment + `hostBuiltins` |
| `codegen/src/wasm/wasm_c_backend.c` | Track A: C standalone + clang wasm32-wasi |
| `runtime/web/host.js.template` | bridge host generated (binding WASI + DOM/platform) |
| `tests/wasm/` | uji output WASM vs interpreter |
| `tests/wasm/host/` | uji host ABI + bridge dengan mock Node |
| `experiment/webwasm/` | contoh counter web WASM (Track B + bridge) |
| `design/wasm.md` | keputusan arsitektur + ABI |

## Build dan verifikasi

Proyek `codegen/` dibangun sebagai `lib/libcodegen.a` (library C, sejajar `multimedia`), berisi dispatch, backend C native, dan backend WASM. Build bersih: 0 warning.

```sh
satria -w -j4
# differential semua file uji: interpreter vs Track B vs Track A
WASMTIME=${WASMTIME:-wasmtime}
for f in tests/wasm/hello.rp tests/wasm/arith.rp tests/wasm/format.rp \
         tests/wasm/format_ext.rp tests/wasm/decimal.rp \
         tests/wasm/loop_binding.rp tests/wasm/array_object.rp \
         tests/wasm/global_pub.rp tests/wasm/stream.rp \
         tests/wasm/string_slot.rp tests/wasm/enum.rp \
         tests/wasm/closure.rp tests/wasm/closure_capture.rp \
         tests/wasm/class.rp tests/wasm/struct.rp tests/wasm/sizeof.rp \
         tests/wasm/module.rp; do
  ./bin/rupa "$f" > /tmp/i.out
  ./bin/rupa "$f" --target wasm32 -o /tmp/b.wasm
  ./bin/rupa "$f" --target wasm32-c -o /tmp/a.wasm
  wasm-validate /tmp/b.wasm
  wasm-validate /tmp/a.wasm
  "$WASMTIME" run /tmp/b.wasm > /tmp/b.out
  "$WASMTIME" run /tmp/a.wasm > /tmp/a.out
  diff -u /tmp/i.out /tmp/b.out && diff -u /tmp/i.out /tmp/a.out
done
# runner Node WASI tetap alternatif: node tests/wasm/run_wasm.mjs /tmp/b.wasm
# host ABI + bridge Track B (mock host/fake DOM di Node)
node tests/wasm/host/run_host.mjs
node tests/wasm/host/run_bridge.mjs
node tests/wasm/host/run_rpx_codegen.mjs
node tests/wasm/host/bench_boundary.mjs
node tests/wasm/host/bench_update.mjs
# error jelas untuk fitur di luar subset
./bin/rupa tests/wasm/unsupported.rp --target wasm32 -o /tmp/u.wasm
./bin/rupa tests/wasm/unsupported.rp --target wasm32-c -o /tmp/u.wasm
# contoh web + budget
(cd experiment/webwasm && ../../bin/rupa go build --audit-js)
node tests/wasm/host/check_budget.mjs
```

File di luar subset harus gagal dengan pesan `wasm backend: opcode ...`
atau `wasm-c backend: ...` dan tidak menulis file output.

## Batas dan known issues

- `IR_INTERP` mendukung closure tanpa/dengan capture (`tests/wasm/closure.rp`,
  `tests/wasm/closure_capture.rp`). Class/struct/module lokal di-lower ke
  IR murni (`tests/wasm/class.rp`, `tests/wasm/struct.rp`, `tests/wasm/module.rp`).
  `sizeof(handle)`/`new T(n)`/`del` didukung kedua track (`tests/wasm/memory.rp`),
  termasuk view `new T(src, n)` dan field struct; marker `track-a-only`
  sudah tidak dipakai di uji memori.
  Fitur di luar subset (await beropsi loader/timeout, legacy `async expr`,
  stdlib module tanpa adapter, namespace/policy, enum `color`/non-literal,
  `new String()` mis. `tests/wasm/unsupported.rp`) dan `IR_REALLOC` tetap
  fallback `IR_INTERP` dan ditolak jelas. `sizeof(Type)` sudah di-lower
  menjadi konstanta saat rewrite (`tests/wasm/sizeof.rp`).
  Promise `: promise`/`async` + plain `await` sudah didukung kedua track
  (`tests/wasm/async_await.rp`; Track B memakai `H_PROMISE`/`H_AWAIT`).
  `IR_STRSLOT_GET`/`SET` sudah didukung kedua track (`tests/wasm/string_slot.rp`).
  `IR_CAST` baru menyalin nilai (belum ada konversi tipe); `IR_MARK_PUB`
  hanya no-op karena standalone WASM belum mengekspor binding per nama.
- Belum ada GC nyata (bump heap belum dibebaskan; `rupa_free`/`rupa_gc`
  stub), reactive/template `.rpx`, opsi await loader/timeout, opsi
  method/header/body fetch, atau event payload; `netFetch` callback +
  `netAbort` sudah ada di Track B. Shadow stack + frame per fungsi sudah ada di Track B.
  Host DOM/platform Track B diuji via mock Node
  (`tests/wasm/host/`) dan counter di Firefox ESR headless + Chrome 159;
  Safari belum diuji.
- Host builtin hanya Track B; Track A belum memetakan `domQuery` dsb.
  Import `rupa_host` (hanya helper yang dipakai; maksimum 31, total maksimum
  32 dengan 2 WASI) ditambahkan bila program memanggil builtin host;
  program WASI murni tetap 2 import dan
  valid di wasmtime. String hasil storage/nav dibatasi 4096 byte (dipotong).
- Top-level global yang namanya juga dipakai sebagai binding loop di
  `__program` dikecualikan dari sel global (tetap lokal frame); variabel
  top-level normal sudah terbaca dari fungsi. Assignment di fungsi
  membuat binding lokal dan tidak mengubah global, seperti interpreter.
- `print` format: `%s` sengaja mengabaikan width/precision agar sama
  dengan interpreter/Track A; `%c` memakai width. `%#`/spasi dan
  decimal-ke-`%c`/`%u`/`%x` didukung Track A/B tetapi belum di parser
  format interpreter.
- Track A memakai C standalone (belum memakai `codegen/c.c` + librupa);
  butuh `clang` + `lld-19` (`wasm-ld-19`) + `libclang-rt-19-dev-wasm32` +
  `wasi-libc`; kalau gagal, compiler mencetak error jelas.
- Module sudah WASI (`fd_write`/`proc_exit`), tetapi belum memakai WASI
  args/env/fs.

## Rencana berikutnya

1. Sisa `IR_INTERP`: `new String()` string slot, enum `color`/non-literal,
   module stdlib/namespace/policy, destructure dengan rest, await beropsi
   loader/timeout, legacy `async expr`.
2. GC mark-sweep non-moving + `rupa_free`/`rupa_gc` nyata, `IR_REALLOC`.
3. Reactive/`modules` di WASM, template `.rpx`, event payload, opsi
   fetch method/header/body, hydration/router client.

Selesai (21 Des 2026): Track A menyusul builtin `len`/`isNull`/`toNumber`/
`toString` (`rt_len`/`rt_isnull`/`rt_tonumber`/`rt_tostring` di
`wasm_c_backend.c`) sehingga `rupa test wasm` 19/19; `testWasm` sekarang
mengembalikan exit code nonzero bila ada FAIL/wasmtime hilang.
Selesai (20 Des 2026): stream `print(stdout, ...)`/`print(stderr, ...)`
kedua track; `IR_STRSLOT_GET`/`SET` (variabel string bertipe) kedua track
+ perbaikan rebind `IR_STRSLOT_SET` di interpreter; `netAbort`/
`net_fetch` id request + `rupa_request` map/AbortController di bridge;
reactive nested effect disposal + diamond test; benchmark boundary 100k
dan update 10k baris (`bench_boundary.mjs`, `bench_update.mjs`, 50k call
host ~12–15 ms mock Node); CI `.github/workflows/wasm.yml` + budget
`check_budget.mjs`; `rupa test wasm` 19/19 (18 differential + expect-fail);
contoh `experiment/webwasm` app 13901 B / ~5.2 KB gzip, bridge 17397 B /
~4.9 KB gzip (9 capability: 2 WASI + 7 helper terpakai). Keamanan: CSP meta di `index.html`, audit capability import
WASM (`goWasmCollectImports` + allowlist; manifest `capabilities`), sanitasi
batas DOM di bridge + uji `tests/wasm/host/run_security.mjs`
(lihat `maps/web-build.md`).
Selesai sebelumnya (20 Des 2026): CLI `--no-cc` dan `--backend=wasm`; `rupa test wasm`
(differential Track B/A vs interpreter lewat wasmtime, 17 file hijau);
event delegation root di bridge (satu listener per jenis event); boundary
benchmark `tests/wasm/host/bench_boundary.mjs` (~66-142 ns/panggilan di
Node mock).

Selesai (20 Des 2026): class/struct/module lokal lewat lowering IR murni
(`rewrite_class.c`, `rewrite_module.c`) untuk kedua backend; uji differential
baru `tests/wasm/class.rp`, `struct.rp`, `module.rp`; `unsupported.rp` pindah
ke `sizeof`.

Selesai (30 Des 2026): blok memori `new T(n)` (scalar/struct), `sizeof(handle)`,
dan `del` didukung Track A dan Track B WASM lewat opcode `IR_MEM_NEW`/
`IR_MEM_SIZE`/`IR_FREE`. Track A memakai blok `T_PTR` C-style (bump +
free list, tabel layout struct di C hasil generate); Track B memakai
nilai `TAG_PTR` dengan header blok 32 byte di linear memory, tabel field
struct 32 byte/entri di data segment, helper `H_MEM_NEW`/`H_MEM_SIZE`/
`H_MEM_FREE`/`H_FIELD_FIND`/`H_MEM_VIEW`, serta field struct sebagai
view. Lowering hanya aktif untuk target WASM (`rewriteWasmStdlibEnabled`);
backend C native dan mesin IR tetap memakai trampolin `IR_INTERP`. Uji
differential `tests/wasm/memory.rp` kini berjalan di kedua track tanpa
marker `wasm: track-a-only`; `tests/wasm/unsupported.rp` memakai
`new String()` string slot (expect-fail kedua track). `rupa test wasm`
**31/31 hijau**, `rupa test exec` **58/58**, syntax 75, ast 8, ir 75,
irexec 75, codegen 28. `tests/wasm/decimal_equality.rp` memastikan
`==`/`!=` number-decimal exact di Track A/B; jalur interpreter/IR/backend C
memakai aturan yang sama.

Selesai (26 Des 2026): `try`/`catch` di-lower ke `IR_TRY_*` di
`rewrite_stmt.c` dan didukung ketiga jalur eksekusi: mesin IR
(`tryStack`/`frameTryRecover` di `execute_function.c`), backend C native
(`RupaTry` lokal per fungsi + dispatch error setelah tiap instruksi,
pesan TypeError/ReferenceError selaras interpreter, lihat `maps/compiler.md`),
dan kedua track WASM. Plain `await` kini diturunkan ke `IR_AWAIT` dan fungsi
`: promise`/`async` membungkus hasil ke handle `{status,data,error}` di
backend C native, Track A (`rt_promise_obj`/`rt_await`), Track B
(`H_PROMISE`/`H_AWAIT`). `tests/wasm/async_await.rp` menjadi differential
hijau, dan `tests/wasm/unsupported.rp` kembali ke `new T(n)` yang tetap
`IR_INTERP`; `rupa test wasm` **25/25 hijau** (24 differential + 1
expect-fail) dan `rupa test codegen` **22/22 hijau**.

Selesai (25 Des 2026): `sizeof(TypeName)` di-lower menjadi konstanta
`IR_CONST` saat rewrite untuk scalar, struct/class terdaftar, nested
struct, dan `T[]`; layout didaftarkan ke analyzer di `buildClassScan`
dan memakai padding C-style yang sama dengan interpreter. `sizeof(handle)`
tetap fallback `IR_INTERP`. Uji differential baru `tests/wasm/sizeof.rp`;
`tests/wasm/unsupported.rp` pindah ke `try`/`catch`.

### Analisis subset IR tersisa (25 Des 2026)

Catatan analisis per fitur yang masih `IR_INTERP` / belum didukung di
backend WASM:

| Fitur | Titik fallback / alasan | Dampak ke WASM | Keputusan |
|---|---|---|---|
| `sizeof(Type)` | `rewrite_expr.c` NODE_CALL `sizeof` sebelumnya trampolin; ukuran layout ada di `analyzerStructSizeOf`/`rupaMemorySizeOf`. | Bisa dihitung saat rewrite karena deklarasi struct/class sudah dipindai `buildClassScan`. | **Didukung**: konstanta `IR_CONST`; layout C-style disamakan dengan interpreter, bukan ukuran sel 16 byte WASM. |
| `sizeof(handle)` | Ukuran blok dibaca dari registry GC native (`gcsize`). | WASM tidak punya registry GC native; handle diwakili nilai tag/pointer blok. | Didukung kedua track (`IR_MEM_SIZE`: Track A membaca `elemSize*count` blok `T_PTR`; Track B `H_MEM_SIZE` membaca header blok `TAG_PTR`). |
| `new T(n)`, `del` | `new` nama tipe + alokasi blok C-style (`gcarray`) dan `del` membebaskan blok; butuh model pointer/ukuran elemen + `IR_FREE` nyata di runtime WASM. | Runtime WASM Track A/B punya bump heap; Track B belum punya free-list. | Didukung kedua track (`IR_MEM_NEW`/`IR_FREE`, `T_PTR`/`TAG_PTR` + view + field struct). `del` Track A membebaskan data, Track B menandai `freed` dan mengosongkan `data`/`count`. |
| `IR_REALLOC`/`IR_FREE` | `IR_FREE` di-emit dari `del`; `IR_REALLOC` belum di-emit lowering saat ini. | Butuh free-list/allocator blok dan pemeriksaan ownership. | Kedua track mendukung `IR_FREE`; `IR_REALLOC` masih ditolak. |
| `try`/`catch` | `rewrite_stmt.c` menghasilkan `IR_TRY_*`; kedua track memakai error-state dan catch handler. | Track A memakai error flag + handler CFG; Track B memakai `g_err` + `H_ERR_SET`/`H_ERR_TAKE`. | Didukung di kedua track; `unsupported.rp` kini memakai `new String()` string slot sebagai expect-fail. |
| Destructuring, `yield` | Trampolin `IR_INTERP`; binding per-entry/rest dan array generator perlu runtime penuh. | Belum ada lowering IR murni. | Belum. |
| Async/await, promise | Plain `NODE_AWAIT` -> `IR_AWAIT`; fungsi `: promise`/`async` dibungkus handle di backend. `await` beropsi loader/timeout + legacy `async expr` tetap `IR_INTERP`. | Handle `{status,data,error}` native di kedua track; belum ada coroutine/event loop untuk opsi. | Didukung untuk `: promise`/`async` + plain `await` (`tests/wasm/async_await.rp`); opsi tetap belum. |
| Enum `color`/non-literal | `buildEnumDecl` hanya menurunkan member literal/angka; sisanya trampolin. | Butuh lowering nilai non-literal/color. | Belum. |
| Stdlib module `rupa.*` (non-host), namespace/policy | `buildModuleDecl` memakai adapter `wasm.rp` bila tersedia; selain itu trampolin. | Package membutuhkan lowering murni; `rupa.math` punya adapter di kedua track. | Sebagian: `tests/wasm/stdlib.rp`; package tanpa adapter belum didukung. |

Temuan kecil yang dicatat: `analyzerReset()` dipanggil runner sebelum
rewrite, jadi registrasi layout di `buildClassScan` tidak bocor lintas
file; saat eksekusi IR di native, `registerStructLayouts` mendaftarkan
ulang deklarasi yang sama tanpa efek samping. `sizeof(Type[])` memakai
ukuran `struct RuntimeArray` (16 byte di host ini), sehingga nilainya
konstan lintas target dan bukan ukuran array dinamis di WASM.
Selesai (19 Des 2026): Track B host ABI DOM + platform
(`domQuery`..`domBatchEnd`, `logWrite`, `storageGet/Set`, `navPush/Replace/
Current`, `nowMs`, `random`, `timerSet/Clear`, `queueMicrotask`) lewat
import `rupa_host` kondisional (saat itu 2 import untuk WASI murni, 30
untuk program host; kini hanya helper yang dipakai, maks 31 `rupa_host` + 2 WASI), `wasm_runtime_host.c`,
helper 63/tipe 13 (kini 91 helper), bridge
`runtime/web/host.js.template` lengkap, uji mock `tests/wasm/host/`
(`run_host.mjs` 21 call/54 write saat itu; kini 21 call/64 write,
`run_bridge.mjs` lulus), contoh counter
`experiment/webwasm` (saat itu `app.wasm` 14168 B, bridge 11438 B /
3201 B gzip; kini 13901 B dan 17397 B / ~4.9 KB gzip),
dan differential interpreter vs Track A vs Track B hijau untuk semua
`tests/wasm/*.rp`.
Sebelumnya (19 Des 2026): dokumentasi fase 0–1 — `rupadocs/res/guide/zero-js.md`,
`rupadocs/res/guide/webassembly.md`, `maps/wasm-runtime.md`; browser minimum
(Chrome/Edge 89+, Firefox 89+, Safari 15+); angka ukuran/startup di
`design/wasm.md` dan `maps/wasm-runtime.md` (Track B hello 10.8 KB /
4.0 KB gzip, median mulai 59 ms wasmtime). Sebelumnya: closure dengan
capture via `IR_INTERP` di Track A (`T_FN` + environment `Val *`) dan
Track B (`TAG_FN` payload env + `g_env`), selaras interpreter untuk
capture top-level/lokal, mutasi outer, dan assignment lokal per call
(`tests/wasm/closure_capture.rp`); `tests/wasm/unsupported.rp` menguji
class/struct yang tetap ditolak. Sebelumnya: closure tanpa capture +
indirect call (`tests/wasm/closure.rp`). Sebelumnya (18 Des 2026):
lowering enum konstan ke IR murni (`buildEnumDecl`, `tests/wasm/enum.rp`);
verifikasi differential dengan wasmtime 51.0.2; `IR_CAST`/`IR_MARK_PUB`
dan top-level global (`tests/wasm/global_pub.rp`).

Selesai (25 Des 2026): Track A `wasm_c_backend.c` menurunkan `IR_TRY_START`/
`IR_TRY_END`/`IR_TRY_CATCH` ke error-state eksplisit (`rt_error`) dan stack
handler CFG per fungsi (maksimum 16). Error dari fungsi anak dipropagasikan
sebagai status sampai frame pemanggil menemukan handler; catch mengambil pesan
sebagai string dan membersihkan error. Tidak memakai `setjmp`/`longjmp`, sehingga
bisa dikompilasi oleh Zig 0.17.1 untuk `wasm32-wasi`. Track B belum didukung.
Verifikasi manual: Zig 0.17.1 → WASM → Node WASI untuk error type-check, nested
catch, rethrow dari catch ke outer catch, catch tanpa binding, return normal,
dan error tak tertangkap.
\n\n## Catatan 31 Des 2026: segmen client
- `client_segment.c` memecah file dengan marker `@on<event>` menjadi segmen handler.
- `goWasmEmit` mengompilasi segmen secara inkremental; segmen yang gagal dilewati dengan
  diagnostik `path:baris`. Satu wasm per halaman.
- Track B mendukung reactive (`tests/wasm/reactive.rp`). Track A belum mendukung
  `arrPush` pada reactive.\n
## Langkah 1 design/clientssr.md (status 1 Jan 2027)

- Tipe `Event` dan `HTMLElement` dikenal sebagai pseudo-type pada parameter.
- `rupa_dispatch(handler_id, event_handle)` meneruskan sel event (`TAG_NUM`
  berisi handle) ke closure berparameter satu; closure nol parameter tetap
  dipanggil dengan tipe `userTypes[0]`. Aritas closure disimpan di field `len`
  sel `TAG_FN`.
- Member `e.type`/`e.id`/`e.value`/`e.checked` diturunkan ke builtin host
  `eventType`/`eventId`/`eventValue`/`eventChecked` (helper H_EVENT_* offset
  91..94) yang memanggil import `rupa_host.event_*`.
- Import baru: `event_type`, `event_id`, `event_value`, `event_checked`.
- `rt_len` untuk `T_OBJ` melewati entry anchor berkey kosong, sehingga `len(object)` sejalan dengan interpreter.
- Render print (interpreter, Track A `rt_text_buf`, Track B `H_RENDER`) mencetak `null` sebagai `null`, bukan `undefined`.
