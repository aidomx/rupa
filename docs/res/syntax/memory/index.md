# Memory

## Apa yang bisa ditulis?

```rupa
buf = mc(64)                # malloc: 64 byte mentah (tidak di-zero)
arr = mcc(4, sizeof(number)) # calloc: 4 elemen number, zeroed
big = remc(arr, 8 * sizeof(number)) # realloc ke 8 elemen (byte)
```

## Kapan digunakan?

Tiga builtin alokasi C-style, global tanpa import:

| Builtin              | Padanan  | Semantik                                              |
| -------------------- | -------- | ----------------------------------------------------- |
| `mc(n)`              | malloc   | `n` byte, tidak di-zero; elemen 1 byte (indeks per byte) |
| `mcc(count, size)`   | calloc   | `count` elemen sebesar `size` byte, zeroed            |
| `remc(ptr, n)`       | realloc  | ubah ukuran handle ke `n` byte; isi terkopi           |

Ukuran selalu dalam **byte**. Untuk blok bertipe, pakai `new T()` (mis.
`new Number(4)`, `new People()`) yang menghitung `sizeof(T)` otomatis dan
mencatat tipe elemen. Realloc `remc` mempertahankan metadata elemen bila
ukuran baru masih kelipatan ukuran elemen lama, jadi hasil `mcc`/`new T`
tetap bisa diindeks `x[i]`.

`remc` selalu memindahkan blok: handle lama menjadi dangling dan akses
berikutnya = MemoryError. `del(x)` melepas handle; view ke dalam struct
tidak boleh di-`remc`/`del` — lepas owner-nya.

## Handle, alias, dan `borrow`

Keluarga handle `new T(...)`, `mc`, `mcc`, `remc`, `dupl`, dan
`new String()` tidak boleh dipinjam implisit lewat assignment:

```rupa
s1 = mc(64)
s2 = s1             # MemoryError: butuh 'borrow'
borrow s2 = s1      # sah: alias eksplisit ke blok yang sama
```

- `s2 = s1` untuk handle mentah ditolak dengan `MemoryError`.
- `borrow s2 = s1` mengikat alias ke handle yang sama; perubahan lewat
  satu nama terlihat lewat nama lain.
- `new String()` ikut aturan ini: `s2 = s1` ditolak, `borrow s2 = s1`
  membagi slot string yang sama.
- Alokasi baru tetap boleh langsung: `s2 = mc(64)`, `s2 = new Number(2)`,
  `s2 = dupl("teks")`.
- Salinan independen untuk string: `dupl(s1)`; untuk blok mentah: alokasi
  baru (`new T` / `mc`) lalu salin.

## Handle, alias, dan `borrow`

Keluarga handle `new T(...)`, `mc`, `mcc`, `remc`, `dupl`, dan
`new String()` tidak boleh dipinjam implisit lewat assignment:

```rupa
s1 = mc(64)
s2 = s1             # MemoryError: butuh 'borrow'
borrow s2 = s1      # sah: alias eksplisit ke blok yang sama
```

- `s2 = s1` untuk handle mentah ditolak dengan `MemoryError`.
- `borrow s2 = s1` mengikat alias ke handle yang sama; perubahan lewat
  satu nama terlihat lewat nama lain.
- `new String()` ikut aturan ini: `s2 = s1` ditolak, `borrow s2 = s1`
  membagi slot string yang sama.
- Alokasi baru tetap boleh langsung: `s2 = mc(64)`, `s2 = new Number(2)`,
  `s2 = dupl("teks")`.
- Salinan independen untuk string: `dupl(s1)`; untuk blok mentah: alokasi
  baru (`new T` / `mc`) lalu salin.

## Apa hasilnya?

```rupa
arr = mcc(4, sizeof(number))
arr[0] = 42
print(arr[0])               # 42
print(sizeof(arr))          # 32 (4 x 8 byte)

grown = remc(arr, 8 * sizeof(number))
print(grown[0])             # 42 — isi terkopi
grown[7] = 99

data: People = new People()
data.name = dupl("rudi")
print(data.name)            # rudi

del(grown, data)
```

## Menulis teks ke buffer

Gunakan `snprint(dest, size, fmt, ...)` — paritas `snprintf`: hasil selalu
NUL-terminated bila `size > 0`, return jumlah karakter tanpa NUL, dan
`size` tidak boleh melebihi ukuran blok (`RangeError`).

```rupa
buf = mc(64)
n = snprint(buf, 64, "%s=%d", "x", 5)   # "x=5", n == 3
compare(buf, "x=5")                       # 0

del(buf)
```

Referensi lengkap bentuk alokasi (scalar, blok, struct, blok ops,
`dupl`/`compare`, `snprint`): [`builtins.md`](../builtins.md). Gramatika parser:
[`grammar/memory.md`](../../grammar/memory.md).
