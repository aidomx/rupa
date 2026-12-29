# Array

## Apa yang bisa ditulis?

```rupa
[]
[1, 2, 3]
[1 + 2, 3 * 4]
[1, [2, 3], 4]
```

## Range array

Bentuk `[start..end]` membuat array bilangan bulat setengah-terbuka
`[start, end)`: `start` ikut, `end` tidak. Bentuk ini identik dengan
`range(start, end)` (builtin global), jadi keduanya menghasilkan array dan
method yang sama:

```rupa
print([0..3])              // [0, 1, 2]
print(range(0, 3))         // [0, 1, 2]
print([0..11].sum())       // 55
print(range(0, 11).sum())  // 55
print([0..5].length)       // 5
```

`start` dan `end` adalah ekspresi bilangan bulat; bila `start >= end`
hasilnya array kosong (`[]`). `range` menerima tepat dua argumen bilangan
bulat; argumen lain menghasilkan error `TypeError`. Range array bisa
langsung dipakai method array seperti `.map()`, `.filter()`, atau `.sum()`,
dan diiterasi dengan `for x in [0..4]`.

## Typed array

Array dapat diberi type annotation dengan menambahkan `[]` setelah type element:

```rupa
x: number[] = [1, 2, 3]
names: string[] = ["rupa", "language"]
empty: number[] = []
```

Array kosong boleh digunakan sebagai nilai awal typed array karena tidak memiliki element yang perlu diperiksa. Untuk array berisi, semua element harus sesuai dengan type yang dideklarasikan. Contoh berikut menghasilkan error:

```rupa
x: number[] = [1, "a"]
```

Array bertingkat dapat ditulis dengan beberapa `[]`:

```rupa
matrix: number[][] = [[1, 2], [3, 4]]
```

## Method array

Array punya method mutasi dasar (`push`, `pop`) dan method koleksi yang
mendelegasikan ke modul `collections`. Receiver otomatis menjadi argumen
pertama, jadi `arr.map(fn)` setara dengan `collections.map(arr, fn)`.
Method koleksi tidak mengubah array asli.

| Method              | Setara dengan                     |
| ------------------- | --------------------------------- |
| `arr.map(fn)`       | `collections.map(arr, fn)`        |
| `arr.filter(fn)`    | `collections.filter(arr, fn)`     |
| `arr.reduce(fn)`    | `collections.reduce(arr, fn)`     |
| `arr.reduce(fn, x)` | `collections.reduce(arr, fn, x)`  |
| `arr.find(fn)`      | `collections.find(arr, fn)`       |
| `arr.some(fn)`      | `collections.some(arr, fn)`       |
| `arr.every(fn)`     | `collections.every(arr, fn)`      |
| `arr.sum()`         | `collections.sum(arr)`            |
| `arr.unique()`      | `collections.unique(arr)`         |
| `arr.sort(order?)`  | `collections.sort(arr, order?)`   |
| `arr.chunk(size)`   | `collections.chunk(arr, size)`    |

```rupa
arr = [1, 2, 3, 4]

print(arr.map(x => x * 2))        // [2, 4, 6, 8]
print(arr.filter(x => x % 2 == 0)) // [2, 4]
print(arr.reduce((a, b) => a + b)) // 10
print(arr.map(x => x >= 2))       // [false, true, true, true]

// Chaining
print(arr.filter(x => x % 2 == 0).map(x => x * 10)) // [20, 40]

// Sort terarah: order opsional, default "asc".
print([3, 1, 2].sort())              // [1, 2, 3]
print([3, 1, 2].sort("asc"))         // [1, 2, 3]
print([3, 1, 2].sort("desc"))        // [3, 2, 1]
print(sort([3, 1, 2], "desc"))       // [3, 2, 1] (builtin global)
```

### push

Menambah element ke akhir array (in-place). Mengembalikan array itu sendiri.

```rupa
arr = [1, 2]
arr.push(3)
print(arr)
// [1, 2, 3]

arr.push(4, 5) // beberapa nilai sekaligus
```

### pop

Mengambil element terakhir (in-place). Mengembalikan element yang diambil, atau `null` untuk array kosong.

```rupa
arr = [1, 2, 3]
x = arr.pop()
print(x)
// 3
print(arr)
// [1, 2]
```

### length

Property (bukan method) jumlah element:

```rupa
print(arr.length)
```

## Kapan digunakan?

Gunakan array untuk menyimpan koleksi data urutan. Akses element menggunakan subscript notation `[index]`.

## Apa hasilnya?

Array dibuat dengan `[ ]` dan element dipisahkan koma. Index dimulai dari 0.

### Contoh execution

```rupa
arr = [1, 2, 3]
print(arr)
print(arr[0])
print(arr[2])
```

Output:
```
[1, 2, 3]
1
3
```

```rupa
nested = [1, [2, 3], 4]
print(nested)
print(nested[1])
```

Output:
```
[1, [2, 3], 4]
[2, 3]
```

```rupa
mixed = [1 + 2, 3 * 4, "hello"]
print(mixed)
```

Output:
```
[3, 12, hello]
```
