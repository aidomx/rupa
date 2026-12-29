# Literal Grammar

Grammar literal membentuk node literal dari nilai konstan.

## Number

Source:

```rupa
42
```

AST:

```rupa
Program:
  Number: 42
```

## Decimal

Source:

```rupa
3.14
```

AST:

```rupa
Program:
  Decimal: 3.14
```

## String

Source:

```rupa
"hello"
```

AST:

```rupa
Program:
  String: hello
```

## Boolean

Source:

```rupa
true
```

AST:

```rupa
Program:
  Boolean: true
```

## Null

Source:

```rupa
null
```

AST:

```rupa
Program:
  Nullable: null
```
