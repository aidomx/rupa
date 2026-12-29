# Expression Grammar

Grammar expression membentuk node expression dari kombinasi value dan operator.

## Binary expression

Source:

```rupa
1 + 2
```

AST:

```rupa
Program:
  Binary: +
    Left: Number: 1
    Right: Number: 2
```

## Mixed operations

Source:

```rupa
2 + 3 * 4
```

AST:

```rupa
Program:
  Binary: +
    Left: Number: 2
    Right: Binary: *
      Left: Number: 3
      Right: Number: 4
```

## Operator kata `and` / `or`

`and` dan `or` adalah bentuk kata dari `&&` dan `||`. Lexer memancarkan
token operator yang sama, jadi precedence dan short-circuit-nya identik.

Source:

```rupa
a == b and c == d
```

AST:

```rupa
Program:
  Binary: &&
    Left: Binary: ==
      Left: Identifier: a
      Right: Identifier: b
    Right: Binary: ==
      Left: Identifier: c
      Right: Identifier: d
```

Operator kata hanya berlaku di posisi infix. Di posisi value kata itu tetap
identifier, sehingga `obj.and` dan `{ and: 1 }` tetap sah.

## String expression

Source:

```rupa
"hello" + " " + "world"
```

AST:

```rupa
Program:
  Binary: +
    Left: Binary: +
      Left: String: hello
      Right: String: " "
    Right: String: world
```
