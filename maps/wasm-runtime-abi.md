# ABI runtime wasm (bahasa)

Kontrak internal antara codegen wasm dan helper runtime bahasa. Berbeda dari
`maps/host-abi.md` (import ke host/browser/WASI). Setiap entri di sini punya ID
di `codegen/src/wasm/wasm_backend_internal.h` dan body di `wasm_runtime_*.c`.

## Layout nilai

Sel 16 byte: `tag i32 @0`, `len i32 @4`, `payload i64 @8`. Pointer ke payload
string/array/object ada di 32 bit rendah payload.

## Error-state Track B (dasar `try`/`catch`)

- **Global `g_err`** (indeks 6, i32, awal 0): `0` = tidak ada error, selain itu
  pointer ke **cell pesan persisten** (16 byte, `H_ALLOC`).
- **`H_ERR_SET(msg)`** — `(i32)->()`: salin sel `msg` ke cell baru, simpan
  pointer-nya di `g_err`. Sel asal boleh hilang setelah pemanggilan.
- **`H_ERR_TAKE(dst)`** — `(i32)->()`: bila `g_err != 0`, salin pesan ke `dst`
  lalu kosongkan `g_err`; bila tidak, `dst = null`.

Codegen Track B memakai state ini untuk menangkap error: statement yang gagal
memanggil `H_ERR_SET` lalu keluar ke blok `try` terdekat; `catch(err)` memanggil
`H_ERR_TAKE` ke variabel `err` dan menjalankan handler. Error yang sudah
ditangkap tidak dilaporkan ulang di akhir program (lihat
`rupadocs/res/syntax/try.md`).

## Error-state Track A

`wasm_c_backend.c` menyimpan error pertama di `rt_error`, `rt_error_code`, dan
`rt_error_message`. `IR_TRY_CATCH` mengikat isi `rt_error_message` ke variabel
catch (bukan teks generik `"Error"`), lalu membersihkan state; error tak
tertangkap dicetak sebagai `kode: pesan`. Pemanggilan nilai bernama yang bukan
fungsi menyimpan pesan `'<nama>' is not a function and cannot be called`;
pemanggilan identifier sebagai fungsi tanpa binding juga menghasilkan
`'<nama>' is not a function and cannot be called`.

Executor IR mempertahankan `ErrorInfo` saat melompat ke catch agar
`IR_TRY_CATCH` bisa mengikat detailnya; error tertangkap baru dihapus setelah
pesan disalin.

## Batas dan catatan

- Cell pesan Track B tidak dibebaskan. Tunggu GC mark-sweep (todo Fase 5).
- Track B masih memakai satu slot global `g_err`; error bersarang butuh tumpukan.
