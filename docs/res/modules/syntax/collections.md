# Collections

Modul bawaan (native) untuk operasi array. Import dengan:

```rupa
import collections from rupa
```

Sejak 2026-11-27 modul ini diimplementasikan di `bade/src/collections.c`
(native), bukan lagi skrip Rupa di `modules/collections`. Callback boleh
fungsi bernama, anonymous arrow, atau native function.

## Fungsi

| Fungsi                      | Hasil                                                       |
| --------------------------- | ----------------------------------------------------------- |
| `map(arr, fn)`              | array baru berisi `fn(elemen)`                              |
| `filter(arr, fn)`           | array elemen yang `fn(elemen)` truthy                       |
| `reduce(arr, fn, initial)`  | akumulasi `fn(acc, elemen)` mulai dari `initial`            |
| `find(arr, fn)`             | elemen pertama yang truthy, atau `null`                     |
| `some(arr, fn)`             | `true` bila ada elemen yang truthy                          |
| `every(arr, fn)`            | `true` bila semua elemen truthy                             |
| `sum(arr)`                  | jumlah elemen number/decimal                                |
| `unique(arr)`               | array tanpa duplikat (urutan kemunculan pertama)            |
| `sort(arr, order?)`         | salinan terurut; `order` `"asc"` (default) atau `"desc"`      |
| `chunk(arr, size)`          | array berisi potongan array sepanjang `size`                |

## Contoh

```rupa
import collections from rupa

double = collections.map([1, 2, 3], (x) => x * 2)
print(double) // [2, 4, 6]

even = collections.filter([1, 2, 3, 4], (x) => x % 2 == 0)
print(even) // [2, 4]

total = collections.reduce([1, 2, 3], (a, b) => a + b, 0)
print(total) // 6

print(collections.sort([3, 1, 2]))              // [1, 2, 3]
print(collections.sort([3, 1, 2], "desc"))      // [3, 2, 1]
```

`sort` juga tersedia sebagai builtin global `sort(arr, order?)` dan method
`arr.sort(order?)`. `order` wajib `"asc"` atau `"desc"`; nilai lain atau
tipe bukan string menghasilkan error. Sort tidak mengubah array asli.

Callback satu baris boleh memakai arrow; body blok juga didukung:

```rupa
mapped = collections.map([1, 2], (x) => {
    return x + 1
})
```

Callback fungsi bernama tetap valid:

```rupa
addOne(x) { return x + 1 }
print(collections.map([1, 2], addOne)) // [2, 3]
```

## Bentuk method array

Semua fungsi di atas juga tersedia sebagai method pada array. Receiver
menjadi argumen pertama, jadi kedua bentuk ini identik dan memakai
implementasi native yang sama:

```rupa
arr = [1, 2, 3]

print(collections.map(arr, x => x * 2)) // [2, 4, 6]
print(arr.map(x => x * 2))              // [2, 4, 6]

print(arr.reduce((a, b) => a + b))      // 6
print(arr.filter(x => x > 1).sum())     // 5
print([3, 1, 2].sort("desc"))           // [3, 2, 1]
print(sort([3, 1, 2], "desc"))          // [3, 2, 1]
```

Lihat [Array → Method array](../../syntax/array.md) untuk daftar lengkap.
