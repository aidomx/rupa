# Yield

## Apa yang bisa ditulis?

`yield value` di dalam function body mengumpulkan value ke array. Function
yang memakai `yield` mengembalikan array itu saat body selesai.

```rupa
squares(n) {
    for i < n {
        yield i * i
    }
}

for v in squares(4): print(v)
```

`yield` tanpa value menambahkan `null`:

```rupa
sample() {
    yield
    yield 1
}
```

## Kapan digunakan?

Gunakan `yield` saat function perlu menghasilkan banyak value dan pemanggil
ingin mengulanginya dengan `for ... in`. Semua value dikumpulkan dulu ke
array, bukan dihasilkan bertahap.

- Function tanpa `yield` tetap mengembalikan hasil biasa.
- `yield` boleh berada di dalam loop, `if`, `try`, atau block lain.
- `yield` milik function terdalam; function bersarang punya array sendiri.
- `yield` mengembalikan `null` sebagai nilai ekspresi.
- Jika function memakai `return value` eksplisit, nilai `return` itu yang
  dikembalikan dan hasil `yield` tidak dipakai.

## Apa hasilnya?

```rupa
squares(n) {
    for i < n {
        yield i * i
    }
}

print(squares(4))              // [0, 1, 4, 9]
print(squares(0))              // []
```
