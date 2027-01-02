# Memory Grammar

Grammar memory membentuk node call untuk alokasi dan pelepasan memori:
`new T(...)`, `mc/mcc/remc(...)`, dan `del(...)`.

Ciri khas grammar ini: **argumen pertama `new` adalah nama tipe, bukan
ekspresi** — parser menyimpannya mentah (identifier) dan runtime yang
membaca namanya. `new`, `mc`, `mcc`, `remc`, dan `del` bukan keyword;
semuanya callee biasa sehingga memakai grammar call yang sama dengan
fungsi lain.

## new T() — alokasi type-driven

Source:

```rupa
x = new Number()
arr = new Number(4)
q = new Number(arr, 8)
```

AST:

```rupa
Program:
  Assignment:
    Target:
      Identifier: x
    Value:
      Call:
        Callee:
          Identifier: new
        Arg 1:
          Identifier: Number
  Assignment:
    Target:
      Identifier: arr
    Value:
      Call:
        Callee:
          Identifier: new
        Arg 1:
          Identifier: Number
        Arg 2:
          Number: 4
  Assignment:
    Target:
      Identifier: q
    Value:
      Call:
        Callee:
          Identifier: new
        Arg 1:
          Identifier: Number
        Arg 2:
          Literal ID: arr
        Arg 3:
          Number: 8
```

Arg 1 selalu nama tipe (`Identifier` / `Literal ID`): `Number`,
`String`, `Boolean`, `Decimal`, `Ptr` untuk scalar (kapital), atau nama
struct untuk bentuk `new People()`. Arg 2..N adalah angka: `[n]` untuk
n elemen, `[src, n]` untuk realloc ke n elemen.

Alokasi byte C-style memakai call biasa (bukan `new`):

```rupa
buf = mc(64)
arr = mcc(4, sizeof(number))
grown = remc(arr, 8 * sizeof(number))
```

AST-nya `Call` dengan callee `Identifier: mc` / `mcc` / `remc`, argumen
dievaluasi seperti fungsi biasa (`sizeof(number)` adalah call).

## del — free

Source:

```rupa
del(x)
del(a, b)
del([a, b])
```

AST:

```rupa
Program:
  Call:
    Callee:
      Identifier: del
    Arg 1:
      Literal ID: x
  Call:
    Callee:
      Identifier: del
    Arg 1:
      Literal ID: a
    Arg 2:
      Literal ID: b
  Call:
    Callee:
      Identifier: del
    Arg 1:
      ArrayLiteral:
        Literal ID: a
        Literal ID: b
```

Arity bebas — satu handle, variadic, atau array berisi handle
(`ArrayLiteral`). Statement-style: dipanggil tanpa assignment.

## Anotasi tipe pada handle

Anotasi tidak mengubah alokasi (ukuran selalu eksplisit di argumen);
ia hanya memeriksa kecocokan tipe handle saat assignment:

```rupa
p: number = new Number()
list: number[] = new Number(8)
```

`new Number(8)` tetap 8 elemen; `Number` adalah tipe elemen, dan
`number[]` mencocokkan elemen `number`. Handle hasil `mc/mcc/remc`
awalnya tidak membawa tipe elemen. Anotasi `T[]` memasang tipe itu
pada handle mentah, sehingga indeks memakai ukuran elemen `T`:

```rupa
nums: number[] = mc(4 * sizeof(number))
nums[0] = 11

Point { x: number y: number }
points: Point[] = mc(2 * sizeof(Point))
points[0].x = 5
```

Tanpa anotasi `T[]`, handle `mc` tetap blok byte dan cocok untuk `ptr`.

## Akses isi handle

Isi handle diakses dengan grammar subscript dan member yang sama dengan
tipe lain — tidak ada operator dereferensi khusus:

Source:

```rupa
p[0] = 42
v = p[0]
data.age = 30
```

AST:

```rupa
Program:
  MemberAssign:
    Target:
      Subscript:
        Base:
          Identifier: p
        Index:
          Number: 0
    Value:
      Number: 42
  Assignment:
    Target:
      Identifier: v
    Value:
      Subscript:
        Base:
          Identifier: p
        Index:
          Number: 0
  MemberAssign:
    Target:
      Member:
        Object:
          Identifier: data
        Member:
          Identifier: age
    Value:
      Number: 30
```

## Ringkasan grammar

| Bentuk | Node | Keterangan |
|--------|------|------------|
| `borrow x = y` | Assignment (`isBorrow`) | Alias handle eksplisit; `x = y` tanpa borrow ditolak untuk handle |
| `new T(...)` | Call (callee `new`) | Arg 1 = nama tipe, tidak dievaluasi |
| `del(...)` | Call (callee `del`) | Handle / variadic / `ArrayLiteral` |
| `mc(n)` / `mcc(c, s)` / `remc(p, n)` | Call | Fungsi native biasa, argumen dievaluasi |
| `p: T = new T()` | Assignment + Type | Anotasi memeriksa tipe handle |
| `x[i]` pada handle | Subscript | Bounds check saat eksekusi |
| `obj.field` pada handle | Member / MemberAssign | Offset layout struct |
