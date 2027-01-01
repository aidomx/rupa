# Print

## Apa yang bisa ditulis?

Mencetak teks, variabel, atau hasil ekspresi ke terminal.

```rupa
print('hello world');
```

## Dengan multiple arguments (dipisahkan koma):

```rupa
name = 'rupa';
x = 1;
y = 2;

print(name);
print(name + ' language');
print('x =', x);
print('result:', x + y, true);
```

## Function call dan array:

```rupa
add(x, y) {
    return x + y
}

print(add(1, 2), [3, 4])
```

## Interpolasi string

print() mendukung interpolasi di dalam string literal. Ada dua bentuk:

### `{expression}` — Interpolasi ekspresi

Kurung tunggal menerima nama variabel maupun ekspresi penuh (binary,
member access, function call):

```rupa
x = 10;
print('x = {x}');        // output: x = 10
print('{x + 5}\n');      // output: 15 + newline
print('{user.name}');    // output: nilai field name
print('{add(1, 2)}');    // output: 3
```

### `{{expression}}` — Bentuk lama (tetap didukung)

Double curly braces mengevaluasi ekspresi yang sama; tidak ada perbedaan
hasil dengan `{expression}`. Bentuk ini dipertahankan untuk kompatibilitas:

```rupa
print('{{x + y}}\n'); // output: hasil penjumlahan + newline
```

### Kurung kurawal literal

Escape `\{` dan `\}` untuk menulis kurung kurawal sebagai teks biasa,
bukan interpolasi:

```rupa
print('contoh \{x + 1\}\n'); // output: contoh {x + 1}
```

### Perbandingan

| Syntax     | Keterangan                              | Contoh               |
| ---------- | --------------------------------------- | -------------------- |
| `{expr}`   | Ekspresi penuh / variable lookup        | `"{x + y}"` → `30`   |
| `{{expr}}` | Bentuk lama, hasil sama dengan `{expr}` | `"{{x + y}}"` → `30` |
| `\{` `\}`  | Kurung kurawal literal                  | `"\{x\}"` → `{x}`    |

### AST Representation

String interpolation direpresentasikan sebagai node `StringInterp` di AST:

```rupa
Program:
  Print:
    StringInterp:
      String: "Hello "
      Call:
        Callee: Identifier: add
        Arg 1: Number: 1
        Arg 2: Number: 2
      String: "\n"
```

Node `StringInterp` berisi array parts yang berselang-seling antara `String` (literal) dan expression nodes.

---

## Format printf-style

Argumen pertama berupa string format, sisa argumen menjadi nilai konversinya:

```rupa
print('%s\n', 'hello');          // output: hello
print('%d + %d = %d\n', 1, 2, 3); // output: 1 + 2 = 3
print('hex=%x\n', 255);          // output: hex=ff

p = mc(16)
print('alamat=%p\n', p);         // output: alamat=0x...
del(p)
```

Konversi yang didukung:

| Spec                        | Keterangan                                            | Contoh                    |
| --------------------------- | ----------------------------------------------------- | ------------------------- |
| `%s`                        | Semua tipe, di-stringify sejajar multi-arg; handle string (`dupl`, `new String()`) dicetak isinya | `print('%s', [1, 2])`     |
| `%b` | Boolean: nilai truthy dicetak `true`, lainnya `false` | `print('%b', true)` → `true` |
| `%d` `%i`                   | Bilangan bulat                                        | `print('%d', 42)` → `42`  |
| `%u`                        | Unsigned                                              |                           |
| `%x` `%X`                   | Heksadesimal (huruf kecil / besar)                    | `print('%x', 255)` → `ff` |
| `%o`                        | Oktal                                                 |                           |
| `%f` `%F` `%e` `%E` `%g` `%G` | Floating point                                      | `print('%f', 2.5)`        |
| `%c`                        | Karakter (number = kode, string = karakter pertama)   | `print('%c', 65)` → `A`   |
| `%p`                        | Alamat pointer (`0x...`); null/bukan pointer → `(nil)` | `print('%p', p)`          |
| `%%`                        | Literal `%`                                           | `print('50%%')` → `50%`   |

Nilai `null` dicetak sebagai `null`.

Flags `-` (rata kiri), `+` (tanda), `0` (padding nol), width, dan precision didukung:

```rupa
print('[%5d]\n', 42);       // [   42]
print('[%-5d]\n', 42);      // [42   ]
print('[%.2f]\n', 3.14159); // [3.14]
```

String tanpa konversi valid dicetak apa adanya — `print('50%')` aman tanpa format. Argumen yang lebih banyak dari konversi tetap dicetak, dipisahkan spasi.

---

## Stream target

Argumen pertama `stdout` atau `stderr` menentukan stream tujuan; sisa argumen mengikuti format (pola 1, 2, atau 3):

```rupa
print(stderr, 'gagal: %s\n', 'koneksi'); // ke stderr
print(stderr, 'err\n');                  // ke stderr
print(stdout, 'ok\n');                   // ke stdout (eksplisit)
```

`stdout` dan `stderr` adalah binding global berisi handle stream. Tanpa argumen stream, output selalu ditulis ke stdout.

---

## println(...) — newline otomatis

`println()` adalah function bawaan (bukan keyword) dengan argumen yang
sama persis dengan `print`, lalu menambahkan **tepat satu** newline di
akhir output:

```rupa
println('hello')                    // hello\n
println('x =', 1)                  // x = 1\n
println('%d + %d = %d', 1, 2, 3)   // 1 + 2 = 3\n
println(stderr, 'gagal')           // gagal\n ke stderr
println(U_RED, 'warn')             // warn + reset ANSI + \n
println()                          // hanya newline
```

| Aspek | Perilaku |
|-------|----------|
| Argumen | sama dengan `print`: multi-arg, printf-style, stream target, color |
| Newline | selalu satu `\n`, juga saat tanpa argumen |
| Stream | mengikuti stream target (`stderr` di-flush langsung) |
| Color | reset ANSI ditulis sebelum newline |
| Return | `null` |

Newline manual tetap dihitung: `println('hi\n')` menghasilkan **dua**
newline. Untuk format yang sudah berakhir `\n`, pakai `print`.

Nilai kembaliannya `null` sehingga bisa dipakai sebagai expression:

```rupa
x = println('v')   // mencetak v\n, x == null
```

---

## Kapan digunakan?

Gunakan print() untuk menampilkan output ke terminal.

· Multiple arguments dipisahkan koma.
· Interpolasi memudahkan penyisipan ekspresi di dalam teks.
· Gunakan `{x}` atau `{x + y}` untuk menyisipkan nilai; `{{...}}` tetap didukung.
· Gunakan format printf-style (`%s`, `%d`, ...) saat perlu alignment, padding, atau format angka.
· Gunakan `stderr` untuk pesan error dan `stdout` untuk output normal.

---

## Apa hasilnya?

· print() tidak menambahkan newline otomatis. Gunakan \n untuk menambahkan newline secara eksplisit, atau println() untuk newline otomatis.
· Multiple arguments dicetak berurutan dipisahkan satu spasi.
· Tipe data ditampilkan sesuai representasinya (string, angka, boolean, array, objek, dll.).
· Ekspresi dalam `{ }` atau `{{ }}` dievaluasi dan hasilnya dikonversi ke string.
· Konversi format tanpa argumen dicetak apa adanya; string tanpa konversi valid tidak diubah.
· Stream target (`stderr`) ditulis dan di-flush langsung; output program lain tetap ke stdout.

```rupa
print('hello'); // output: hello (tanpa newline)
print('hello\n'); // output: hello (dengan newline)
print('{x}'); // output: nilai x
print('{{x + y}}\n'); // output: hasil penjumlahan x+y + newline
print('%s = %d\n', 'x', 5); // output: x = 5
print(stderr, 'gagal\n'); // ke stderr
```

---

## Contoh lengkap

```rupa
name = 'rupa';
x = 1;
y = 2;
obj = { key: 'value' };

print('hello world\n');
print(name + '\n');
print('x =', x, '\n');
print('{x}\n');
print('{{x + y}}\n');
print('%s: %d\n', name, x);
print('hex=%x char=%c\n', 255, 65);
print(stderr, '%s=%d\n', 'exit', 1);
```

Output (stdout):

```
hello world
rupa
x = 1
1
3
rupa: 1
hex=ff char=A
```

Output (stderr):

```
exit=1
```

Arguments dicetak berurutan dipisahkan satu spasi. Tipe data ditampilkan sesuai representasinya. Stream target mengarahkan output ke stderr atau stdout.
