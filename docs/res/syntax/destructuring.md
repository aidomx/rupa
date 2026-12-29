# Destructuring

## Apa yang bisa ditulis?

Membongkar isi array atau object ke beberapa variable dalam satu statement:

```rupa
[a, b] = [1, 2]
{name, age} = {name: "Budi", age: 17}
```

Rename key object ke variable lain dengan `key: variable`:

```rupa
{x: p, y: q} = {x: 10, y: 20}
```

Ambil sisa item array atau field object dengan `...rest` (harus di akhir
pola):

```rupa
[first, ...rest] = [1, 2, 3, 4]
{nama, ...sisa} = {nama: "Ani", kota: "Bandung", umur: 20}
```

Boleh diberi `const` (`const [a, b] = [1, 2]`) dan `pub`
(`pub [a, b] = [1, 2]`).

## Kapan digunakan?

Gunakan destructuring saat nilai berbentuk array atau object perlu dipecah
menjadi beberapa variable. Pola array mencocokkan posisi; pola object
mencocokkan nama key.

- Nilai di sebelah kanan dievaluasi sekali.
- Item array atau key object yang tidak ada di-bind sebagai `null`.
- Pola `[a, b] = expr` hanya menerima array. Pola `{a, b} = expr` hanya
  menerima object. Nilai lain menghasilkan error runtime.
- Pola hanya bersarang satu tingkat (tidak ada pola di dalam pola).
- `...rest` harus menjadi entry terakhir.

## Apa hasilnya?

```rupa
[a, b] = [1, 2]
println(a + b)                 // 3

{name, age} = {name: "Budi", age: 17}
println(name + " " + age)      // Budi 17

{x: p, y: q} = {x: 10, y: 20}
println(p + q)                 // 30

[first, ...rest] = [1, 2, 3]
println(first)                 // 1
println(rest.length)           // 2
```
