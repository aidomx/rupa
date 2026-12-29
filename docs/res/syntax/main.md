# Main Entry Point

## Apa yang bisa ditulis?

```rupa
main() {
    print("Hello from Rupa!")
}
```

## Kapan digunakan?

`main` adalah entry point program. Fungsi global `main` **tanpa parameter**
atau dengan **dua parameter** (`main(argc, args)`) dijalankan otomatis — tanpa
perlu dipanggil. Call implisitnya di-emit di akhir blok program, jadi seluruh
isi program (free variable, helper, stdlib) terjangkau seperti call biasa.

Aturan auto-run:

- `main()` → dipanggil tanpa argumen.
- `main(argc, args)` → dipanggil dengan jumlah argumen program dan array-nya
  (sama dengan `RUPA_ARGC` / `RUPA_ARGS`).
- Bila top-level sudah memanggil `main()` secara eksplisit, tidak ada call
  tambahan — main jalan tepat sekali.
- Bentuk parameter lain bukan entry point otomatis; ia hanya fungsi biasa.

### `main` sebagai class

Entry point juga boleh berupa class bernama `main`:

```rupa
pub class main: void {
  construct() {
    print("Hello from class main")
  }
}
```

Runner memanggil `construct()` sebagai entry — setara `main()` function.
Pada halaman `rupa go`, `construct()` dipanggil per request dan nilai
string yang di-`return` menjadi body halaman; pada script, dipanggil
sekali di akhir program. Pilih salah satu bentuk, jangan mendeklarasikan
function dan class `main` sekaligus.

## Argumen program

```bash
rupa app.rp x y
```

Argumen setelah nama file tersedia sebagai binding global:

| Binding | Isi |
|---|---|
| `RUPA_ARGC` | jumlah argumen (`2` pada contoh) |
| `RUPA_ARGS` | array string argumen (`["x", "y"]`) |

```rupa
print(RUPA_ARGC)
for i = 0; i < RUPA_ARGC {
  print(RUPA_ARGS[i])
}

main(argc, args) {
  for i = 0; i < argc {
    print(args[i])
  }
}
```

Kedua bentuk menghasilkan output yang sama. Binding ini juga tersedia di
binary hasil `rupa app.rp -o app` — binary menerima argumennya sendiri saat
dijalankan.

## Apa hasilnya?

`main` dieksekusi sebagai bagian akhir eksekusi program. Karena di-emit
sebagai call biasa di blok program (bukan frame terpisah), definisi fungsi,
variable top-level, dan import semuanya sudah tersedia saat body `main` jalan.

### Contoh execution

```rupa
helper(n: number): number {
  return n * 2
}

main() {
  print(helper(21))
}
```

Output:

```
42
```
