# Loop

## Apa yang bisa ditulis?

```rupa
i = 10
for i: print(i)
```

With condition:

```rupa
for i < 10: print(i)
```

With block:

```rupa
for i < 10 {
    print(i)
}
```

Block indentasi setelah `:` juga berlaku:

```rupa
for i < 10:
    print(i)
    print(i * 2)
```

Reverse loop:

```rupa
rev i > 0 {
    print(i)
}
```

Header panjang — init;condition atau init;condition;step (gaya C-style):

```rupa
for i = 0; i < 10 {
    print(i)
}
```

Segmen ketiga = step tiap iterasi. Step GANTI tambahan bawaan (+1 pada
`for`, -1 pada `rev`), jadi `i += 2` melompat 2, bukan 3:

```rupa
for i = 0; i < 5; i += 2 {
    print(i)    // 0, 2, 4
}
```

`;` penutup di akhir segmen step boleh ditulis (`i += 2; {`).

Counter loop adalah variable biasa. Loop menambah 1 (atau mengurangi 1
pada `rev`) dari nilai counter saat itu, jadi body boleh mengubah counter
dan perubahannya ikut dihitung:

```rupa
for i = 0; i < 5 {
    i += 2
    print(i)    // 2, lalu 5
}
print(i)        // 6
```

Mundur:

```rupa
rev i = 10; i > 0 {
    print(i)
}
```

Shorthand jumlah — `for 3` dan `rev 3` memakai counter `i` tanpa
menulis init/condition. Ekspresi bound juga diterima: `for len(arr)`
setara `for i = 0; i < len(arr)`, dan `rev len(arr)` setara
`rev i = len(arr); i > 0`. Counter shorthand bersifat scoped: `i` di
body adalah counter internal loop itu, sehingga nested shorthand tidak
saling menimpa dan `i` milik luar tidak berubah. Bentuk blok dan `:`
sama-sama berlaku:

```rupa
for 3: print(i)    // 0, 1, 2
rev 3 {            // 3, 2, 1
    print(i)
}

arr = [1, 2, 3]
for len(arr): print(i)   // 0, 1, 2

for len([1, 2]):
    println(i)
    for len([3, 4]):
        println(i)
// 0, 0, 1, 1, 0, 1
```

Arah loop tidak bisa diubah: `for` selalu maju, `rev` selalu mundur.
`for` hanya menerima condition `<` atau `<=`. `rev` hanya menerima `>`
atau `>=`. Operator yang berlawanan arah adalah `SyntaxError`, bukan
loop yang dibalik diam-diam:

```rupa
for i = 0; i > 5 { }     // ❌ SyntaxError: 'for' counts up: use '<' or '<='
rev i = 5; i <= 0 { }    // ❌ SyntaxError: 'rev' counts down: use '>' or '>='
```

While loop:

```rupa
x = 0
while x < 10 {
    print(x)
    x++
}
```

Bentuk block indentasi:

```rupa
x = 0
while x < 10:
    print(x)
    x++
```

Infinite loop — `for _` dan `rev _` berjalan tanpa kondisi sampai
`break`, `return`, atau batas iterasi runtime. Keduanya satu paket:
apa yang didukung untuk `for _` juga didukung untuk `rev _`. Bentuk
blok dan `:` satu baris sama-sama berlaku:

```rupa
for _ {
    if selesai: break
}

j = 10
rev _ {
    j -= 1
    if j == 0: break
}
```

`_` adalah wildcard, bukan variable loop, jadi tidak ada binding yang
dibuat atau dilepas. Karena tanpa kondisi, arah `rev` diatur oleh
counter manual: turunkan nilainya dan `break` saat sudah mencapai 0.

Iterasi elemen array (`for in`):

```rupa
chars = [
    { name: "wizard" },
    { name: "goblin" }
]
for c in chars: print(c.name)
```

Bentuk blok juga berlaku:

```rupa
for c in chars {
    print(c.name)
}
```

For-of berpasangan mengisi indeks dan elemen sekaligus; `rev ... of`
membaca dari elemen terakhir:

```rupa
for k, v of chars {
    print(k, v.name)
}

rev k, v of chars: print(k, v.name)
```

`k` adalah binding indeks (0..length-1) dan `v` binding elemen. Keduanya
mengikuti aturan binding loop: yang belum ada dilepas setelah loop, yang
sudah ada tetap hidup dengan nilai iterasi terakhir.

## Kapan digunakan?

Gunakan `for` untuk iterasi maju, `rev` untuk iterasi mundur, dan `while` untuk iterasi berdasarkan condition.

## Apa hasilnya?

Loop menjalankan body berulang kali sampai condition tidak terpenuhi. Gunakan `break` untuk keluar dan `continue` untuk skip iterasi.

### Contoh execution

```rupa
for i < 5 {
    print(i)
}
```

Output:
```
0
1
2
3
4
```

```rupa
for i = 0; i < 5 {
    print(i)
}
```

Output:
```
0
1
2
3
4
```

Mundur — `rev` dengan init, condition menurun:

```rupa
rev i = 3; i > 0 {
    print(i)
}
```

Output:
```
3
2
1
```

```rupa
x = 0
while x < 5 {
    print(x)
    x++
}
```

## `for in` — iterasi array

`for <nama> in <array>` mengisi `<nama>` dengan elemen array satu per
satu. `for <indeks>, <nilai> of <array>` dan `rev <indeks>, <nilai> of
<array>` mengisi dua binding sekaligus (indeks + elemen; `rev` mundur dari
elemen terakhir). Iterable dievaluasi **sekali** saat loop mulai. `break`
dan `continue` bekerja seperti loop lain. Iterable non-array = `TypeError`.

Binding mengikuti aturan yang sama dengan loop range: bila binding belum
ada sebelum loop, ia dilepas setelah loop; bila sudah ada, ia tetap hidup
dengan nilai iterasi terakhir.

## Binding variabel loop (sejak 2026-09-28)

Bila variabel loop **belum ada** sebelum loop, ia adalah milik loop —
dilepas setelah loop selesai:

```rupa
for i < 10 {}
print(i)        // ❌ ReferenceError: i is not defined
```

Bila variabel **sudah dideklarasikan** (termasuk lewat `for i = 0; …`),
ia tetap hidup setelah loop dengan nilai akhirnya = nilai pertama yang gagal
kondisi (mis. `for i = 0; i < 10` → 10):

```rupa
i = 0
for i < 10 {}
print(i)        // 10
```

Aturan yang sama berlaku untuk `rev`. Body tetap bisa memakai variabel loop
selama loop berjalan.

Output:
```
0
1
2
3
4
```

```rupa
for i < 10 {
    if i == 3: continue
    if i == 7: break
    print(i)
}
```

Output:
```
0
1
2
4
5
6
```
