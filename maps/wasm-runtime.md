# wasm-runtime

Alur nilai dan memori runtime WASM: linear memory, sel nilai, shadow
stack, bump heap, objek/array/string/closure. Status: subset inti jalan;
GC mark-sweep nyata belum ada.

## Diagram alur

```text
rupa <file.rp> --target wasm32 -o app.wasm
  -> wasm_backend.c (rakit module)
       memory 16 halaman (1 MiB), global g_sp/g_heap/g_env
       data segment: konstanta (offset 1024+) + sel global modul
       import wasi fd_write / proc_exit
       code:
         __program/_start
           -> compileIRWasm -> wasm_codegen.c
                frame lokal di shadow stack (g_sp)
                nilai = sel 16 byte {tag,len,payload}
                helper runtime (wasm_runtime_*.c)
         export: _start, rupa_start, rupa_alloc, rupa_free, rupa_gc
  -> host memanggil _start/rupa_start

nilai (16 byte):
  +0 tag i32 | +4 len i32 | +8 payload i64
  null=0 num=1(i64) bool=2(i64) str=3(ptr+len) arr=4 obj=5 dec=6 fn=7
  ptr=8 (TAG_PTR, payload alamat header blok memori 32 byte)

blok memori (TAG_PTR, header 32 byte):
  +0 kind (0 num,1 dec,2 bool,3 str,4 struct) | +4 elemSize | +8 count
  +12 typeId | +16 isView | +20 freed | +24 data | +28 pad
  data elemen dialokasikan terpisah (zeroed); view struct count=1;
  tabel field struct 32 byte/entri di data segment:
  typeId@0 namePtr@4 nameLen@8 offset@12 kind@16 size@20 fieldTypeId@24

alokasi:
  bump heap g_heap (256 KiB+) -> alloc(16) -> ptr sel / data
  `del` menandai blok freed/count=0/data=0 (free-list + GC belum)
```

## Tabel titik keputusan

| Lokasi | Keputusan |
|---|---|
| `wasm_backend.c` | layout linear memory, section data/memory/export, `compileIRWasm` |
| `wasm_backend_internal.h` | kontrak `TAG_*`, `WBuf`, `RtLayout`, `FrameMap`, `GlobalVar` |
| `wasm_frames.c`, `wasm_codegen.c` | frame lokal di shadow stack (`g_sp`), area presence per nama, closure/env `g_env`, deteksi stream `print`, `IR_STRSLOT_*` |
| `wasm_runtime_core.c` | helper nilai/aritmetika/print (`H_WRITE` global fd 5)/alloc bump heap |
| `wasm_runtime_dom.c` | helper DOM dasar + lanjutan (17 helper, node handle integer) |
| `wasm_runtime_host.c` | helper platform + network (13 helper, termasuk `net_fetch`/`net_abort`) |
| `wasm_frames.c` | konstanta di data segment, sel global modul, frame map + presence |
| `wasm_runtime_core.c` | helper nilai/aritmetika/print/alloc (`alloc` bump heap) |
| `wasm_runtime_format.c` | helper decimal + format string |
| `wasm_runtime_data.c` | object/array/member/index/render + index/field `TAG_PTR` (layout string) |
| `wasm_runtime_memory.c` | blok memori `TAG_PTR`: `H_MEM_NEW`/`H_MEM_SIZE`/`H_MEM_FREE`/`H_FIELD_FIND`/`H_MEM_VIEW` |
| `wasm_c_backend.c` | Track A: `struct Val`, runtime C standalone, closure `T_FN` |
| `ir/rewrite_stmt.c` | enum konstan di-lower ke object + member IR murni |

## Tabel file terkait

| File | Peran |
|---|---|
| `codegen/src/wasm/wasm_backend.c` | perakitan module + entry `compileIRWasm` |
| `codegen/src/wasm/wasm_backend_internal.h` | konstanta tag/helper/tipe, prototipe internal |
| `codegen/src/wasm/wasm_emit.c` | `WBuf` + encoder instruksi WASM |
| `codegen/src/wasm/wasm_frames.c` | frame map, presence, konstanta, global modul |
| `codegen/src/wasm/wasm_runtime_core.c` | helper inti (nilai, aritmetika, print, alloc) |
| `codegen/src/wasm/wasm_runtime_format.c` | helper decimal + format |
| `codegen/src/wasm/wasm_runtime_data.c` | helper object/array/member/index/render + `TAG_PTR` |
| `codegen/src/wasm/wasm_runtime_memory.c` | helper blok memori Track B (alokasi/view/field/`del`) |
| `codegen/src/wasm/wasm_codegen.c` | codegen IR + closure/environment |
| `codegen/src/wasm/wasm_c_backend.c` | Track A C standalone |
| `include/runtime/wasm/host.h` | kontrak import/export host |
| `design/wasm.md` | keputusan arsitektur + ABI |
| `tests/wasm/` | uji diferensial interpreter vs Track B vs Track A |

## Perintah verifikasi

```sh
satria -w -j4 --dev
./bin/rupa test wasm                # 31/31 (30 differential + expect-fail)
node tests/wasm/host/run_host.mjs   # host ABI OK (22 call, 72 write)
node tests/wasm/host/run_bridge.mjs
node tests/wasm/host/bench_boundary.mjs
node tests/wasm/host/bench_update.mjs
```

## Batas dan known issues

- Belum ada GC mark-sweep/free-list: heap Track B hanya bump allocator;
  `rupa_free`/`rupa_gc` stub. Shadow stack + frame per fungsi sudah ada;
  closure capture memakai environment di heap.
- `IR_REALLOC` belum didukung dan ditolak jelas; `IR_FREE` (`del`) didukung
  kedua track (Track B menandai header blok `freed` tanpa free-list).
  `IR_STRSLOT_GET`/`IR_STRSLOT_SET` (variabel string bertipe) sudah
  didukung kedua track; `IR_STRSLOT_SET` menulis melalui atau me-rebind
  sel nilai bila write gagal (`tests/wasm/string_slot.rp`). Stream
  `print(stdout, ...)`/`print(stderr, ...)` memakai `g_fd` global 5
  (`tests/wasm/stream.rp`).
- String/object/array belum punya intern/hash index; operasi pertumbuhan
  dinamis dasar lewat helper. Host ABI menambah import `rupa_host` hanya
  untuk helper yang dipakai (maksimum 31; total maksimum 33 dengan 2 WASI);
  helper 91. `len(array)` membaca panjang aktual di header (`+0`), bukan
  kapasitas (`+4`), sehingga append berulang benar.
- Track A memakai runtime C standalone (belum memakai librupa/GC native),
  sudah mendukung stream print + string slot.
- Angka ukuran/startup (19 Des 2026, wasmtime 51.0.2, proses penuh):
  Track B `hello.wasm` 10.8 KB (4.0 KB gzip), median 59 ms; Track A
  150 KB (59 KB gzip), median 59 ms; interpreter median 193 ms.
- Biaya boundary host (20 Des 2026, Node 24 mock no-op): 100.000
  `domSetText` di atas loop kosong ~66-142 ns/panggilan
  (`tests/wasm/host/bench_boundary.mjs`); 10.000 baris create+update
  (50.000 call host) ~12–15 ms total (`bench_update.mjs`). Belum termasuk
  DOM/browser nyata. Contoh `experiment/webwasm`: `app.wasm` 13901 B /
  ~5.2 KB gzip, bridge 17397 B / ~4.9 KB gzip; contoh
  `examples/web-reactive/todo`: `app.wasm` 29099 B / ~9.1 KB gzip,
  bridge 17607 B / ~4.9 KB gzip; `rupa test wasm` 19/19.
