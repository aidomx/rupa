# If

## Apa yang bisa ditulis?

```rupa
if x > 0: print(true)
```

Dengan block dan branch:

```rupa
if x > 0 {
    print("positive")
} else if x == 0 {
    print("zero")
} else {
    print("negative")
}
```

Bentuk `:` juga bisa memakai block indentasi di baris berikutnya:

```rupa
if x > 0:
    print("positive")
    print("masih positive")
else:
    print("negative")
```

## Kapan digunakan?

Gunakan `if` untuk menjalankan body berdasarkan condition. Gunakan `else if` (dua kata) untuk condition lanjutan dan `else` untuk kondisi selain branch sebelumnya.

## Apa hasilnya?

Hanya body dari branch yang sesuai condition yang dipilih. Body dapat berupa satu statement setelah `:`, block `{ ... }`, atau block indentasi setelah `:`.

### Contoh execution

```rupa
x = 10

if x > 0 {
    print("positive")
} else if x == 0 {
    print("zero")
} else {
    print("negative")
}
```

Output: `positive`

```rupa
status = 404

case status {
    200: print("success")
    404: print("not found")
    500: print("server error")
    default: print("unknown")
}
```

Output: `not found`
