# Try / Catch

## Apa yang bisa ditulis?

```rupa
try {
  // kode yang mungkin gagal
} catch(error) {
  // tangani error
}
```

`catch` boleh tanpa parameter (`catch { ... }`) bila detail error tidak
dipakai.

## Kapan digunakan?

Gunakan `try`/`catch` untuk menangkap error runtime: variable atau
fungsi yang tidak ada, tipe yang tidak cocok, error module, dan error
lain yang dilaporkan sebagai error runtime.

- Statement di dalam `try` berhenti pada error pertama.
- Variabel di `catch(error)` berisi object error, bukan string.
- Error yang tertangkap tidak dilaporkan lagi di akhir program.
- Setelah `catch`, program lanjut ke statement berikutnya.

## Field object error

| Field | Tipe | Arti |
|-------|------|------|
| `message` | string | Pesan error |
| `code` | string | Kode jenis error, mis. `TypeError`, `ReferenceError` |
| `name` | string | Nama error (sama dengan `code`) |
| `line` | number | Baris error |
| `row` | number | Kolom error |
| `column` | number | Alias `row` |
| `file` | string/null | Path file sumber bila diketahui |

## Apa hasilnya?

```rupa
try {
  foo()
} catch(err) {
  print("caught: " + err.message)
  print("baris: ", err.line)
}
print("after")
```

Output:

```
caught: 'foo' is not a function and cannot be called
baris: 2
after
```

Tanpa error, handler `catch` tidak dijalankan.

Catatan: backend WASM masih mengikat variable catch ke string pesan saja;
field `line`, `code`, dan seterusnya baru tersedia di interpreter, mesin IR,
dan backend C.
