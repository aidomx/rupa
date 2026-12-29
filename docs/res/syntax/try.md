# Try / Catch

## Apa yang bisa ditulis?

```rupa
try {
  // kode yang mungkin gagal
} catch(error) {
  // tangani error
}
```

`catch` boleh tanpa parameter (`catch { ... }`) bila pesan error tidak dipakai.

## Kapan digunakan?

Gunakan `try`/`catch` untuk menangkap error runtime: variable atau
fungsi yang tidak ada, tipe yang tidak cocok, error module, dan error
lain yang dilaporkan sebagai error runtime.

- Statement di dalam `try` berhenti pada error pertama.
- Pesan error di-bind ke variable di `catch(error)` sebagai string.
- Error yang tertangkap tidak dilaporkan lagi di akhir program.
- Setelah `catch`, program lanjut ke statement berikutnya.

## Apa hasilnya?

```rupa
try {
  foo()
} catch(err) {
  print("caught: " + err)
}
print("after")
```

Output:

```
caught: 'foo' is not a function and cannot be called
after
```

Tanpa error, handler `catch` tidak dijalankan.
