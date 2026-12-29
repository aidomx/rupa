# Array Grammar

Grammar array membentuk node array dari element yang dipisahkan koma.

## Empty array

Source:

```rupa
[]
```

AST:

```rupa
Program:
  ArrayLiteral: (empty)
```

## Simple array

Source:

```rupa
[1, 2, 3]
```

AST:

```rupa
Program:
  ArrayLiteral:
    Number: 1
    Number: 2
    Number: 3
```

## Array with expressions

Source:

```rupa
[1 + 2, 3 * 4]
```

AST:

```rupa
Program:
  ArrayLiteral:
    Binary: +
      Left: Number: 1
      Right: Number: 2
    Binary: *
      Left: Number: 3
      Right: Number: 4
```

## Nested array

Source:

```rupa
[1, [2, 3], 4]
```

AST:

```rupa
Program:
  ArrayLiteral:
    Number: 1
    ArrayLiteral:
      Number: 2
      Number: 3
    Number: 4
```


## Array type

Type array menggunakan `[]` sebagai postfix dari type element.

Source:

```rupa
x: number[] = [1, 2, 3]
empty: number[] = []
```

AST:

```rupa
Program:
  Annotation:
    Name:
      Identifier: x
    Type:
      ArrayType:
        Identifier: number
    Value:
      ArrayLiteral:
        Number: 1
        Number: 2
        Number: 3

  Annotation:
    Name:
      Identifier: empty
    Type:
      ArrayType:
        Identifier: number
    Value:
      ArrayLiteral: (empty)
```

Nested array menggunakan `ArrayType` secara rekursif:

```rupa
x: number[][] = [[1, 2], [3, 4]]
```

AST type:

```rupa
ArrayType:
  ArrayType:
    Identifier: number
```

Type array membatasi type setiap element.

```rupa
x: number[] = [1, "a"]
```

`"a"` tidak sesuai dengan `number`, sehingga assignment ditolak oleh type checking.


## Range array

Source:

```rupa
[0..3]
```

AST (gula sintaks untuk call `range(0, 3)`):

```rupa
Program:
  Call:
    Callee: Identifier: range
    Args:
      Number: 0
      Number: 3
```

`[a..b]` dan `range(a, b)` sama-sama menghasilkan array integer
setengah-terbuka `[a, b)` (nilai `b` tidak ikut); karena AST-nya berupa call
biasa, postfix method seperti `[0..11].sum()` berjalan lewat jalur method
array yang sama.
