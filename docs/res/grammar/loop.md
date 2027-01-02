# Loop Grammar

Grammar loop membentuk node loop dari kind, condition, dan body.

## For loop

Source:

```rupa
for i < 10 {
    print(i)
}
```

AST:

```rupa
Program:
  Loop: for
    Condition: Binary: <
      Left: Identifier: i
      Right: Number: 10
    Body: Block
      Print:
        Identifier: i
```

## Rev loop

Source:

```rupa
rev i > 0 {
    print(i)
}
```

AST:

```rupa
Program:
  Loop: rev
    Condition: Binary: >
      Left: Identifier: i
      Right: Number: 0
    Body: Block
      Print:
        Identifier: i
```

## Infinite loop

Source:

```rupa
for _ {
    print("x")
}
```

AST:

```rupa
Program:
  Loop: for
    Body: Block
      Print:
        String: "x"
```

`for _` dan `rev _` tidak punya Condition (`condition = -1`); wildcard
`_` bukan variable. Bentuk `:` dan blok sama-sama diterima. `rev _`
tetap loop tanpa kondisi; arah mundur ditulis manual lewat counter
(mis. `j -= 1` lalu `break` saat `j == 0`).

## Shorthand jumlah

`for 3` / `rev 3` dan ekspresi bound seperti `for len(arr)` membentuk
node loop biasa dengan init + condition yang sudah diisi (bukan kind
baru). Counter memakai nama internal unik dan referensi `i` di body
di-rename ke nama itu, sehingga shorthand bersifat scoped dan nested
shorthand tidak saling menimpa:

```rupa
for 3: print(i)
rev 3: print(i)
```

AST `for 3: print(i)` (nama counter internal dapat berbeda per loop):

```rupa
Program:
  Loop: for
    Assignment:
      Target:
        Identifier: __rupa_loop_0
      Value:
        Number: 0
    Binary: <
      Left:
        Identifier: __rupa_loop_0
      Right:
        Number: 3
    Block:
      Print:
        Literal ID: __rupa_loop_0
```

`rev 3` identik dengan kind `rev`, init `counter = 3`, dan condition
`counter > 0`. `for len(arr)` identik dengan init `counter = 0` dan
condition `counter < len(arr)`; `rev len(arr)` dengan init
`counter = len(arr)` dan condition `counter > 0`. Bentuk `{ ... }`
maupun `:` sama-sama berlaku.

## For dengan init dan kondisi

Header `for` menerima bentuk `init; cond` (tanpa wajib kurung):

```rupa
for j = 0; j < m {
    print(j)
}
```

Increment bawaan +1 untuk `for` dan -1 untuk `rev`. Segmen ketiga
opsional (`init; cond; step`) mengganti increment bawaan; semicolon
penutup gaya C (`for j = 0; j < m; {`) diabaikan. Bentuk ini diparse
lewat jalur semicolon (`grammar_loop.c`), sedangkan `while` dan `for`
tanpa init memakai jalur kondisi biasa.

## While loop

Source:

```rupa
while x < 10 {
    print(x)
    x++
}
```

AST:

```rupa
Program:
  Loop: while
    Condition: Binary: <
      Left: Identifier: x
      Right: Number: 10
    Body: Block
      Print:
        Identifier: x
      Update: postfix ++
        Identifier: x
```

## For-in loop

Source:

```rupa
for c in chars {
    print(c.name)
}
```

AST:

```rupa
Program:
  Loop: forin (binding c)
    Condition: Identifier: chars
    Body: Block
      Print:
        Member:
          Identifier: c
          Identifier: name
```

`iterName` menyimpan binding (`c`), sedangkan `condition` menyimpan
ekspresi iterable.

For-of berpasangan (`for k, v of chars` / `rev k, v of chars`) memakai
`kind` `forin` / `forinrev`:

```rupa
Program:
  Loop: forin (index k, binding v)
    Condition: Identifier: chars
    Body: Block
      Print:
        Identifier: k
        Identifier: v
```

`iterIndexName` menyimpan binding indeks (`k`), `iterName` menyimpan
binding nilai (`v`), dan `condition` tetap ekspresi iterable.

## Loop with break/continue

Source:

```rupa
for i < 10 {
    if i == 3: continue
    if i == 7: break
    print(i)
}
```

AST:

```rupa
Program:
  Loop: for
    Condition: Binary: <
      Left: Identifier: i
      Right: Number: 10
    Body: Block
      If:
        Condition: Binary: ==
          Left: Identifier: i
          Right: Number: 3
        Body: Continue
      If:
        Condition: Binary: ==
          Left: Identifier: i
          Right: Number: 7
        Body: Break
      Print:
        Identifier: i
```
