# Annotation

## Apa yang bisa ditulis?

```rupa
name: string
age: number
price: decimal
values: number[]
```

Dengan value:

```rupa
x: number = 1
name: string = "Rupa"
values: number[] = [1, 2, 3]
empty: number[] = []
```

## Daftar type yang didukung

| Type | Nilai yang diterima |
|---|---|
| `number` | number (integer) atau decimal |
| `decimal` | decimal (bilangan pecahan) |
| `string` | string |
| `boolean` | boolean (`true`/`false`) |
| `array` | array apa pun; isi elemen tidak dicek |
| `object` | object apa pun |
| `null` | hanya `null` |
| `function` | function atau native function |
| `ptr` | pointer atau `null` |
| `unknown` | nilai apa pun, termasuk `null`; kontrak longgar |
| `FILE` | handle file dari `fs.open`/`fs.openMode` (lihat di bawah) |
| Nama struct/class | object yang sesuai layout field-nya (lihat [Struct](struct.md) dan [Class](class.md)) |
| `T[]`, `T[][]`, ... | array dengan elemen bertipe `T`; divalidasi rekursif |
| `void` | **hanya return-type** (`foo(): void`); bukan type variable/parameter |
| `promise` | return-type fungsi async / `: promise` |
| `Event`, `Input` | pseudo-type untuk parameter handler event dan `construct(input: Input)`; bentuk nilainya tidak dicek ketat |

Array kosong (`[]`) selalu lolos untuk type `T[]` karena tidak punya elemen.

Nama type lain tidak dikenali dan menghasilkan `TypeError`. Ini termasuk
`any`, `float`, dan `undefined`: pakai `unknown` untuk nilai bebas,
`decimal` untuk bilangan pecahan, dan `null` untuk nilai kosong.

## Kapan digunakan?

Gunakan annotation untuk mendeklarasikan variable dengan type tertentu. Type annotation bersifat opsional.

Annotation juga dipakai pada parameter function dan return-type function
(lihat [Function](function.md) dan bagian parameter di bawah).

## Apa hasilnya?

Annotation membuat binding dengan type information. Jika tidak ada value, hanya type yang dideklarasikan.

### Contoh execution

```rupa
count: number = 42
print(count)
```

Output: `42`

```rupa
name: string = "hello"
print(name)
```

Output: `hello`

```rupa
active: boolean = true
print(active)
```

Output: `true`

```rupa
pi: decimal = 3.14
print(pi)
```

Output: `3.14`

### Type annotation without value

```rupa
x: number
y: string
```

Ini hanya mendeklarasikan type tanpa value.

## Type annotation pada parameter function

Parameter function dapat ditulis dengan annotation `nama: Type`:

```rupa
add(x: number, y: number) {
    return x + y
}
println(add(1, 2)) // 3
```

Setiap pemanggilan memvalidasi argumen terhadap type parameter:

```rupa
add(1, "dua") // TypeError: expected 'number', got 'string'
```

Parameter bersifat opsional: argumen yang tidak diberikan diikat ke
`null`, sehingga function tetap dapat dipanggil tanpa argumen:

```rupa
greet(name: string) {
    println(isNull(name) ? "tanpa nama" : name)
}
greet()          // tanpa nama — name = null
greet("Rupa")    // Rupa
```

Argumen yang diberikan tetap divalidasi terhadap anotasi, termasuk `null`
esplisit:

```rupa
add(1, null) // TypeError: expected 'number', got 'null'
```

Nama type parameter yang tidak dikenali (mis. `fn(cond: any)`) menghasilkan
`TypeError`, termasuk saat parameter tidak diberi argumen. Gunakan
`unknown` bila parameter memang menerima nilai apa pun:

```rupa
fn(cond: unknown) {
    println(cond ? true : false)
}
```

Pseudo-type `Event` dan `Input` tetap longgar untuk parameter handler dan
`construct(input: Input)`.


### Array type annotation

Gunakan `[]` setelah type untuk menyatakan array dengan element bertype tersebut.

```rupa
numbers: number[] = [1, 2, 3]
names: string[] = ["Rupa", "C"]
empty: number[] = []
```

Nested array menggunakan lebih dari satu `[]`:

```rupa
matrix: number[][] = [[1, 2], [3, 4]]
```

Array kosong tetap dapat diberi tipe; karena tidak memiliki element, validasi element tidak menghasilkan error:

```rupa
empty: number[] = []
```

Element yang tidak sesuai type akan menghasilkan error:

```rupa
numbers: number[] = [1, "a"] // error
```

Array juga bisa dibuat dari alokasi mentah `mc`/`mcc`. Anotasi `T[]`
memasang tipe elemen ke handle, jadi akses indeks memakai ukuran `T`:

```rupa
nums: number[] = mc(4 * sizeof(number))
nums[0] = 42

Point { x: number y: number }
points: Point[] = mc(2 * sizeof(Point))
points[0].x = 7
```

## Kontrak type bersifat permanen

Setelah name dideklarasikan dengan type, **semua** assignment berikutnya
— dengan atau tanpa annotation — divalidasi terhadap type itu:

```rupa
x: number = 1
x = 2        // ok
x = "dua"    // TypeError: expected 'number', got 'string'
```

Deklarasi tanpa value juga mengikat type, jadi nilainya bisa diisi
kemudian:

```rupa
x: number
x = 2        // ok
```

Bila deklarasi awal gagal, type tetap tercatat dan assignment
berikutnya tetap dicek — tidak berubah menjadi variable tanpa type.

Pada file (`rupa file.rp`), pelanggaran type menghentikan program dengan
exit code `1`. Pada stdin (`rupa -`), `-e`, dan REPL, error dilaporkan ke
stderr tetapi eksekusi lanjut.

## Tipe FILE

`FILE` adalah type untuk **handle file** dari [`fs.open`](../modules/syntax/fs.md)
/ `fs.openMode`, bukan untuk path atau isi file. Kontraknya ketat:

```rupa
import fs from rupa

fh: FILE = fs.open("data.txt")     // ok
println(fs.readLine(fh))
fs.close(fh)
```

Nilai yang sah hanya handle (object bertag `__file` berisi pointer bukan
0). Nilai lain ditolak:

```rupa
ws: FILE = fs.read("data.txt")  // TypeError: expected 'FILE', got 'string'
ws: FILE = 1                    // TypeError: expected 'FILE', got 'number'
```

Reassignment juga mengikuti kontrak yang sama; nilai lama
dipertahankan bila nilai baru bukan handle:

```rupa
fh: FILE = fs.open("a.txt")
fh = 1                          // TypeError — fh tetap handle
fh = fs.open("b.txt")           // ok
```

Deklarasi tanpa value tetap boleh, lalu diisi handle:

```rupa
fh: FILE
fh = fs.open("a.txt")
```

Ringkas: `FILE` = handle yang wajib ditutup; path tetap string biasa.
