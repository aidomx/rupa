# Function Grammar

Function declaration dan function call menggunakan pola awal yang sama:
identifier diikuti parentheses. Parser membedakan declaration ketika bentuk
tersebut diikuti body block.

## Declaration

Source:

```rupa
add(x: number, y: number) {
    return x + y
}
```

AST:

```rupa
Program:
  Function:
    Name:
      Identifier: add
    Parameters:
      Annotation:
        Name: Identifier: x
        Type: Identifier: number
      Annotation:
        Name: Identifier: y
        Type: Identifier: number
    Body:
      Block:
        Return:
          Binary: +
            Identifier: x
            Identifier: y
```

## Call statement

```rupa
add(1, 2)
```

Jika pola identifier + arguments tidak membentuk declaration dengan body,
parser membuat `Call`:

```rupa
Program:
  Call:
    Callee:
      Identifier: add
    Arg 1:
      Number: 1
    Arg 2:
      Number: 2
```

## Anonymous function (arrow)

Source:

```rupa
double = (x) => x * 2
```

AST:

```rupa
Program:
  Assignment:
    Target: Identifier: double
    Value: Function:
      Name: (tidak ada, name = -1)
      Parameters:
        Identifier: x
      Body:
        Block:
          Return:
            Binary: *
              Left: Identifier: x
              Right: Number: 2
```

Arrow memakai node `Function` yang sama dengan deklarasi, tetapi
`function.name = -1` (tanpa binding). Body ekspresi dibungkus
`{ return <ekspresi> }` agar seragam dengan body blok.

## Function with object return

```rupa
makePoint(px, py) {
    return { x: px, y: py }
}
```

AST:

```rupa
Program:
  Function:
    Name:
      Identifier: makePoint
    Parameters:
      Identifier: px
      Identifier: py
    Body:
      Block:
        Return:
          Object:
            Entry 1:
              Key: Identifier: x
              Value: Identifier: px
            Entry 2:
              Key: Identifier: y
              Value: Identifier: py
```
