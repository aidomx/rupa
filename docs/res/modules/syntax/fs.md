# Fs

Modul `fs` menyediakan operasi filesystem: baca/tulis file, baris, direktori, path helper, copy/move. Level primitive dibawa dari modul native `fsbase`, level tinggi ditulis murni dengan bahasa Rupa.

```rupa
import fs from rupa
```

## Baca & tulis

```rupa
fs.write("data.txt", "hello\n")
text = fs.read("data.txt")
print(text)
// hello
```

`fs.read()` membaca seluruh isi file sebagai string. `fs.write()` menimpa isi file.

### Append

```rupa
fs.append("log.txt", "baris baru\n")
```

## Baris

```rupa
lines = fs.readLines("data.txt")
print(lines)
// ["hello", "world"]

fs.writeLines("out.txt", ["a", "b"])
// out.txt berisi "a\nb\n"
```

## Path helper

```rupa
print(fs.base("a/b/c.txt"))  // c.txt
print(fs.dir("a/b/c.txt"))   // a/b
print(fs.ext("a/b/c.txt"))   // txt
print(fs.join("a", "b.txt")) // a/b.txt
```

## Copy, move, remove

```rupa
fs.copy("a.txt", "b.txt")    // true jika sukses
fs.move("b.txt", "c.txt")    // copy + remove sumber
fs.remove("c.txt")           // true jika sukses
```

## Edit file

```rupa
fs.edit("src/main.rp", "oldText", "newText")
```

`fs.edit(path, from, to)` membaca file, mengganti semua kemunculan `from`
dengan `to`, lalu menulis kembali file. Return `true` bila file berubah dan
`false` bila tidak ada kemunculan (file tidak ditulis ulang).

## Direktori

```rupa
fs.mkdir("dist/styles")   // buat direktori beserta induknya; true jika sukses
print(fs.listdir("."))    // daftar isi direktori (sama dengan os.listdir)
```

`fs.mkdir(path)` bekerja seperti `mkdir -p`: induk yang belum ada ikut
dibuat, dan path yang sudah ada sebagai direktori dianggap berhasil
(idempoten, aman dipanggil ulang). Argumen bukan string → `TypeError`;
path yang tidak bisa dibuat → `IOError: cannot create directory`.

Biasa dipakai sebelum menulis hasil build:

```rupa
fs.mkdir("dist/styles")
fs.write("dist/styles/site.css", css)
```

## Info file

```rupa
print(fs.exists("a.txt"))  // true/false
print(fs.size("a.txt"))    // ukuran byte, -1 jika tidak ada
print(fs.isDir("."))       // true jika direktori
```

## File handle

Selain API berbasis path, `fs` bisa membuka file dan mengembalikan
**handle** untuk dibaca/ditulis bertahap. Handle adalah object bertag
`__file`; simpan dengan annotation [`FILE`](../../syntax/annotation.md#tipe-file)
supaya tidak tertukar dengan nilai lain.

```rupa
import fs from rupa

fh: FILE = fs.open("data.txt")        // mode "r"
println(fs.readLine(fh))             // baris pertama
fs.close(fh)
```

### `fs.open(path)` dan `fs.openMode(path, mode)`

Rupa belum punya parameter opsional, jadi mode eksplisit memakai nama
fungsi sendiri:

```rupa
out: FILE = fs.openMode("out.txt", "w")
fs.write(out, "hello\n")
fs.close(out)
```

Mode yang diterima: `r`, `w`, `a`, `r+`, `w+`, `a+`, ditambah varian `b`
(mis. `rb`, `w+b`). Mode tidak sah → `TypeError`; file gagal dibuka →
`IOError: cannot open file`.

### Method handle — `open(path).read()`

Handle file juga bisa dipanggil sebagai **method**, jadi potongan gaya
Python bisa ditulis langsung:

```rupa
import fs from rupa

text = fs.open("data.txt").read()     // seluruh isi file
println(text)

f: FILE = fs.openMode("out.txt", "w")
f.write("halo\n")
f.close()
```

Method yang tersedia sama dengan fungsi `fs.*` untuk handle:

| Method | Ekuivalen | Keterangan |
|---|---|---|
| `f.read()` | `fs.read(f)` | seluruh sisa file; `""` di EOF |
| `f.read(n)` | `fs.read(f, n)` | paling banyak `n` byte |
| `f.readLine()` / `f.readline()` | `fs.readLine(f)` | satu baris tanpa `\n`; `null` di EOF |
| `f.seek(n)` | `fs.seek(f, n)` | offset absolut; return posisi baru |
| `f.write(text)` | `fs.write(f, text)` | jumlah byte yang ditulis |
| `f.close()` | `fs.close(f)` | `true` |

Method ini juga bisa disimpan sebagai nilai: `baca = f.read; baca()`.
Handle tetap object bertag `__file`, jadi `FILE` dan `fs.read(f)` tetap
bekerja seperti sebelumnya.

### `fs.read(handle, count?)`

Membaca dari handle. Tanpa `count`, membaca **seluruh sisa file**.
Dengan `count`, membaca paling banyak `count` byte. Mengembalikan string;
di EOF hasilnya string kosong (`""`).

```rupa
chunk = fs.read(fh, 64)
```

### `fs.write(handle, text)`

Menulis ke handle yang bisa ditulis (`w`, `a`, `r+`, `w+`, `a+`) dan
mengembalikan jumlah byte yang ditulis. Sebagai ganti handle, argumen
pertama juga boleh path (menimpa file, mengembalikan `true`).

### `fs.readLine(handle)`

Membaca satu baris **tanpa** `\n` (mendukung CRLF). Mengembalikan `null`
di EOF.

```rupa
while true {
  line = fs.readLine(fh)
  if isNull(line) { break }
  println(line)
}
fs.close(fh)
```

### `fs.seek(handle, offset)`

Pindah ke offset absolut dari awal file; mengembalikan posisi baru.

### `fs.close(handle)`

Menutup handle dan mengembalikan `true`. Handle **wajib** ditutup —
belum ada finalizer otomatis saat proses keluar.

| Fungsi | Parameter | Return |
|---|---|---|
| `open(path)` | string | handle (mode `r`) |
| `openMode(path, mode)` | string, string | handle |
| `read(handle, count?)` | handle, number opsional | string |
| `write(handle, text)` | handle, string | number (byte tertulis) / `true` untuk path |
| `readLine(handle)` | handle | string / null |
| `seek(handle, offset)` | handle, number | number (posisi baru) |
| `close(handle)` | handle | `true` |

Method handle: `f.read()`, `f.read(n)`, `f.readLine()`, `f.seek(n)`,
`f.write(text)`, `f.close()`.
