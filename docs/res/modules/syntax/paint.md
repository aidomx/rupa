# Paint Module

Modul `paint` menggambar raster 2D (RGBA) dan menyimpan hasilnya ke PNG
atau BMP. Implementasi gambar ada di library C++ `multimedia`
(`multimedia/src/graphic/graphic.cpp`), lalu dibungkus modul native `paint`
(`bade/src/paint.c`) lewat C ABI `graphic.h`. Rupa hanya menjadi scripting
layer.

```rupa
import paint from rupa
```

Modul ini tersedia di interpreter, IR, dan binary hasil `rupa <file> -o`.
PNG ditulis tanpa dependensi eksternal (stored deflate + CRC32); BMP
memakai format 24-bit.

## Gambar

```rupa
img = paint.image(320, 240)
println(img.width, img.height)
```

`paint.image(width, height)` membuat gambar transparan (RGBA) dan
mengembalikan object **handle** dengan field `width` dan `height` serta
tag internal `__paint`. Ukuran harus `> 0` dan `<= 100000` per sisi; total
piksel dibatasi 64 juta. Ukuran tidak sah menghasilkan `RangeError`, dan
kegagalan alokasi menghasilkan `PaintError`.

## Menggambar

Semua fungsi menggambar mengembalikan `true`. Koordinat di luar gambar
diabaikan dengan aman. Piksel ditimpa langsung (tanpa blending).

| Fungsi | Parameter | Keterangan |
|---|---|---|
| `fill(img, color)` | image, warna | Isi seluruh gambar dengan warna. |
| `pixel(img, x, y, color)` | image, x, y, warna | Warnai satu piksel. |
| `line(img, x0, y0, x1, y1, color)` | image, 4 koordinat, warna | Garis lurus. |
| `rect(img, x, y, w, h, color)` | image, posisi, ukuran, warna | Persegi panjang terisi. |
| `frame(img, x, y, w, h, color)` | image, posisi, ukuran, warna | Garis tepi persegi panjang (outline). |
| `circle(img, cx, cy, r, color)` | image, pusat, radius, warna | Lingkaran terisi. |
| `ring(img, cx, cy, r, color)` | image, pusat, radius, warna | Lingkaran garis tepi (outline). |

Radius negatif menghasilkan `RangeError`.

### Warna

Warna berupa string hex:

| Bentuk | Arti |
|---|---|
| `"#rgb"` | RGB singkat (mis. `"#f0a"` = `"#ff00aa"`), alpha 255. |
| `"#rrggbb"` | RGB, alpha 255. |
| `"#rrggbbaa"` | RGBA dengan alpha eksplisit. |

String lain (bukan `#` atau panjang/hex salah) menghasilkan `TypeError`.

## Menyimpan

| Fungsi | Keterangan |
|---|---|
| `savePng(img, path)` | Tulis PNG RGBA 8-bit. |
| `saveBmp(img, path)` | Tulis BMP 24-bit. |
| `save(img, path)` | Pilih format dari ekstensi: `.bmp` (tidak peka huruf besar/kecil) ke BMP, selain itu PNG. |

Kegagalan menulis file menghasilkan `IOError`. Buat folder tujuan lebih
dulu dengan `fs.mkdir` bila perlu.

## Membebaskan handle

```rupa
img = paint.image(64, 48)
paint.fill(img, "#112233")
paint.savePng(img, "gambar.png")
paint.free(img)
```

Handle gambar **wajib** dibebaskan dengan `paint.free(img)`; belum ada
finalizer otomatis saat proses keluar. `paint.free` mengembalikan `true`
dan mengosongkan tag `__paint`, sehingga pemakaian handle setelah
dibebaskan atau pemanggilan `free` kedua menghasilkan `TypeError` (tidak
terjadi double free).

## Contoh lengkap

```rupa
import paint from rupa

img = paint.image(320, 240)
paint.fill(img, "#ffffff")
paint.frame(img, 10, 10, 300, 220, "#0f172a")
paint.rect(img, 30, 30, 120, 80, "#e11d48")
paint.circle(img, 220, 120, 50, "#2563eb")
paint.line(img, 30, 200, 290, 200, "#16a34a")
paint.savePng(img, "keluaran.png")
paint.free(img)
```
