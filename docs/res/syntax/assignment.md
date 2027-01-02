# Assignment

## Apa yang bisa ditulis?

```rupa
x = 1
name = "rupa"
x = 1 + 2
```

Typed assignment:

```rupa
count: number = 2
```

Conditional assignment:

```rupa
result ?= valid -> "Sukses"
result ?= valid -> primary | fallback | "Unavailable"
```

Dua statement dalam satu baris — pemisah `;` atau `,` (sejak 2026-09-28):

```rupa
x = 1; y = 2
x = 1, y = 2
```

Alias handle memori — `borrow`:

```rupa
s1 = mc(64)
borrow s2 = s1      // alias eksplisit; s2 = s1 ditolak
```

Lihat [Memory](memory/index.md) untuk aturan handle.

Publikasi binding — `pub` (sejak 2026-09-28):

```rupa
pub x = 10      // public — ikut export surface module
y = 20          // private — tidak ikut export otomatis
```

Lihat [Export](export.md) untuk aturan export surface dan
[Function](function.md) untuk `pub` pada fungsi.

## Kapan digunakan?

Gunakan `=` untuk memberikan value biasa kepada target. Gunakan `:` setelah nama untuk type annotation. Gunakan `?=` ketika value dibentuk melalui expression conditional atau fallback.

## Apa hasilnya?

Target menerima expression di sebelah kanan. `?=` bukan bentuk lain dari `=`; ia membentuk conditional assignment dan dapat dikombinasikan dengan `->` dan `|`.

### Contoh execution

```rupa
x = 1
y = 2
print(x + y)
```

Output: `3`

```rupa
count: number = 42
print(count)
```

Output: `42`

```rupa
x = 1; y = 2
print(x + y)
```

Output: `3`

Catatan pemisah baris: `,`/`;` di AKHIR baris adalah terminator kosong,
bukan pemisah — `x = 1,` sama saja dengan `x = 1`. Statement ber-keyword
(`for`, `import`, `namespace`, ...) tidak dipecah oleh `,`/`;` karena
header grammar mereka sendiri mengonsumsi separator tersebut.

## Ekspresi multi-baris

Baris baru **setelah operator infix** (`+`, `-`, `*`, `/`, `%`, `|`, `&&`,
`||`, perbandingan, `=`, dan compound assignment) diperlakukan sebagai
lanjutan ekspresi, bukan akhir statement. Baris berikutnya harus diawali
value; `}`/`)` atau EOF membuat input dianggap tidak lengkap.

```rupa
total = 1 +
  2 +
  3
print(total)        // 6

pesan = "Halo, " +
  "Rupa!"
print(pesan)        // Halo, Rupa!
```

Operator di **awal** baris berikutnya bukan bentuk lanjutan yang sah —
letakkan operator di akhir baris sebelumnya.

## Literal multi-baris sebagai argumen

Object (`{...}`) dan array (`[...]`) boleh ditulis multi-baris dan
langsung menjadi argumen call, termasuk di dalam `return`, rantai call
bersarang, method call, dan body `:` satu baris:

```rupa
main() {
  renderPage("landing", {
    features: data.features,
    steps: data.steps
  })
}

build() {
  return renderPage("docs", {
    modules: data.modules
  })
}
```

Batas statement diperluas sampai delimiter (`(`, `[`, `{`) tertutup, jadi
properti di baris berikutnya tidak dibaca sebagai statement terpisah.
