# Built-in Functions

Fungsi bawaan yang tersedia tanpa import.

## type(value)

Mengembalikan tipe data sebagai string.

```rupa
print(type(5))        // number
print(type(3.14))     // decimal
print(type("hello"))  // string
print(type(true))     // boolean
print(type(null))     // null
print(type([1,2]))    // array
print(type({a: 1}))   // object
print(type(fn() {}))  // function
```

| Tipe | Return |
|------|--------|
| `5` | `"number"` |
| `3.14` | `"decimal"` |
| `"hello"` | `"string"` |
| `true` | `"boolean"` |
| `null` | `"null"` |
| `[1,2]` | `"array"` |
| `{a: 1}` | `"object"` |
| `fn() {}` | `"function"` |

## len(value)

Mengembalikan panjang string, array, atau jumlah key object.

```rupa
print(len("hello"))     // 5
print(len([1, 2, 3]))   // 3
print(len({a: 1, b: 2})) // 2
```

## isNull(value)

Mengembalikan `true` jika value null.

```rupa
print(isNull(null))    // true
print(isNull(0))       // false
print(isNull(""))      // false
```

## toNumber(value)

Konversi value ke number.

```rupa
print(toNumber("42"))    // 42
print(toNumber("3.14"))  // 3
print(toNumber(true))    // 1
print(toNumber(null))    // 0
```

## toString(value)

Konversi value ke string.

```rupa
print(toString(42))     // "42"
print(toString(true))   // "true"
print(toString(null))   // "null"
```

## range(start, end)

Mengembalikan array bilangan bulat setengah-terbuka `[start, end)`:
`start` ikut, `end` tidak. Bentuk literal `[start..end]` adalah gula
sintaks untuk `range(start, end)` dengan AST yang sama, sehingga keduanya
berperilaku identik termasuk saat dirantai method array seperti `.sum()`.

Aturan ini sama dengan `for n` (0 sampai n-1) dan `range` di Python/JS.
`range(0, 10).sum()` dan `for 10: sum += i` sama-sama 45.

`start` dan `end` harus bilangan bulat; `start >= end` menghasilkan array
kosong `[]`. Argumen yang bukan dua bilangan bulat menghasilkan
`TypeError`.

```rupa
print(range(0, 11))         // [0, 1, 2, ..., 10]
print([0..11])              // [0, 1, 2, ..., 10]
print(range(0, 11).sum())   // 55
print([0..11].sum())        // 55
print(range(0, 10).sum())   // 45
print(range(5, 3))          // []
```

## sort(arr, order?)

Mengembalikan salinan array terurut tanpa mengubah array asli. `order`
opsional: `"asc"` (default bila tidak ada atau `null`) atau `"desc"`.
Nilai lain menghasilkan error `sort() order must be "asc" or "desc"`.
Bentuk method `arr.sort(order?)` dan `collections.sort(arr, order?)`
memakai implementasi yang sama.

```rupa
print(sort([3, 1, 2]))              // [1, 2, 3]
print(sort([3, 1, 2], "asc"))       // [1, 2, 3]
print(sort([3, 1, 2], "desc"))      // [3, 2, 1]
print([1, 2, 3].sort("desc"))       // [3, 2, 1]
```

## random()

Mengembalikan angka acak `decimal` di rentang `0 <= x < 1`. Sumber acaknya
`/dev/urandom` (fallback `rand()` bila tidak tersedia), cocok untuk ID,
nonce, atau token session. Tidak menerima argumen.

```rupa
x = random()
print(x >= 0 && x < 1)   // true
```

## fetch(url, config?)

Klien HTTP global tanpa import dengan bentuk dekat `fetch` JavaScript.
Mengembalikan async handle `{status, data, error}`: `await fetch(...)`
menghasilkan objek Response saat sukses, atau string pesan error saat gagal
(validasi, jaringan, timeout, redirect). Tanpa `await`, handle bisa diperiksa
lewat `p.status` (`SUCCESS`/`ERROR`), `p.data`, dan `p.error`.

`config` opsional berupa object:

| Field | Default | Keterangan |
|-------|---------|------------|
| `method` | `"GET"`, atau `"POST"` bila `body` diisi | Method HTTP; huruf kecil dinormalisasi ke besar, divalidasi sebagai token HTTP. |
| `headers` | `{}` | Object header request; nama harus token valid, nilai scalar tanpa CR/LF. |
| `body` | — | String/scalar. Tanpa `method` eksplisit, method menjadi `POST`; tanpa `Content-Type` eksplisit, ditambahkan `text/plain;charset=UTF-8`. |
| `redirect` | `"follow"` | `"follow"`, `"manual"`, atau `"error"`. |
| `timeout` | `30000` (ms) | Bilangan non-negatif; `0` berarti tanpa batas waktu. |
| `maxRedirects` | `10` | Bilangan non-negatif; batas redirect saat `follow`. |
| `insecure` | `false` | Lewati verifikasi sertifikat TLS (gunakan hati-hati). |

Objek Response memiliki field `status` (number), `statusText` (string),
`ok` (`true` untuk status 200–299), `url` (URL final setelah redirect),
`redirected` (boolean), `headers` (object), dan `body` (string). Method:

- `res.text()` — kembalikan `body` sebagai string.
- `res.json()` — parse `body` sebagai JSON. Body bukan JSON melempar error
  yang bisa ditangkap `try`/`catch`.
- `res.headers.get(name)` — nilai header atau `null`; nama tidak peka huruf
  besar/kecil.
- `res.headers.has(name)` — `true` bila header ada; nama tidak peka huruf
  besar/kecil.

Status non-2xx bukan error jaringan: hasilnya tetap Response dengan `ok`
`false`. Error jaringan (koneksi gagal, timeout, redirect error, validasi
config) menjadi string setelah `await`.

```rupa
res = await fetch("https://api.example.com/todos/1", {
  headers: {"Accept": "application/json"},
  timeout: 5000
})
if res.ok {
  data = res.json()
  print(data.title)
} else {
  print("HTTP", res.status, res.statusText)
}

post = await fetch("https://api.example.com/posts", {
  method: "POST",
  headers: {"Content-Type": "application/x-www-form-urlencoded"},
  body: "title=foo&body=bar"
})
print(post.status, post.headers.get("Content-Type"))
```

Implementasi POSIX memakai executable `curl` di `PATH` (tanpa shell) dan
file sementara di `TMPDIR`/`/tmp`. Target WASM belum mendukung global
`fetch`; di sana baru tersedia `netFetch(url, fn)` callback GET sederhana.

## builtinhelp(NO_PRETTY?)

Mencetak daftar fungsi builtin global dalam JSON dengan urutan nama
alfabetis, lalu mengembalikan `null`. Setiap item memuat nama fungsi dan
`params` (arity metadata saat registrasi; fungsi variadic dapat bernilai 0).
Argumen truthy memilih output satu baris. Bentuk khusus bahasa seperti
`print`, `sizeof`, `new`, dan `del` bukan fungsi builtin dan tidak dicantumkan.

```rupa
builtinhelp()
builtinhelp(NO_PRETTY)
```

## mktemp(options?)

Pada platform POSIX, membuat file sementara dengan nama unik, lalu
mengembalikan path-nya. Tanpa opsi, file dibuat di `TMPDIR` (atau `/tmp`)
dengan izin privat `0600`. Opsi:

- `dir: true` membuat direktori privat (`0700`) alih-alih file.
- `base: path` memakai `path` sebagai prefix; nama acak ditambahkan setelah
  tanda `-` (atau langsung setelah `/` bila prefix berakhir dengan `/`).
  Parent path harus sudah ada.
- `repeat: n` membuat 1–1000 file/direktori; jika `n > 1`, hasilnya array
  path. Dengan `n` default atau `1`, hasilnya satu path string.

Pembuatan memakai operasi sistem atomik (`mkstemp`/`mkdtemp`). Jika salah
satu pembuatan dalam `repeat` gagal, item yang sempat dibuat dibersihkan dan
fungsi melempar error. Pada platform non-POSIX fungsi melempar
`UnsupportedError`.

```rupa
file = mktemp()
directory = mktemp({dir: true})
files = mktemp({repeat: 6})
named = mktemp({base: "/tmp/experiment"})
```

## modhelp(module?, NO_PRETTY?)

Introspeksi modul stdlib bawaan dan cetak hasilnya sebagai JSON. Tanpa
argumen, yang dicetak adalah daftar nama modul. Return `null`.

```rupa
modhelp()                    // {"modules": ["collections", ...]}
modhelp("http")              // JSON pretty: functions + constants
modhelp("http", NO_PRETTY)  // JSON satu baris
```

Bentuk info satu modul:

```json
{
  "module": "http",
  "exports": 14,
  "functions": [
    {"name": "createServer", "params": 0},
    {"name": "get", "params": 1}
  ],
  "constants": [
    {"name": "METHODS", "type": "array", "size": 9},
    {"name": "STATUS_CODES", "type": "object", "size": 63},
    {"name": "maxHeaderSize", "type": "number", "value": 8192}
  ]
}
```

`params` adalah arity registrasi native/runtime function. Konstanta
menyertakan `type`; `size` untuk array/object, `length` untuk string,
dan `value` untuk number/boolean. Nama modul tak dikenal = `ModuleError`.
`NO_PRETTY` adalah konstanta global `true`; argumen truthy apa pun juga
berarti mode satu baris.

## println(...)

Seperti `print`, tetapi selalu menambahkan tepat satu newline di akhir.
Argumen mengikuti semua pola `print`: multi-arg, printf-style, stream
target, dan color. Return `null`.

```rupa
println("hello")                    // hello\n
println("a", 1, true)               // a 1 true\n
println("%d + %d = %d", 1, 2, 3)    // 1 + 2 = 3\n
println(stderr, "gagal")            // gagal\n ke stderr
println()                           // hanya newline
```

Newline manual tetap dihitung: `println("hi\n")` = dua newline. Detail
pola format, stream, dan color ada di [print](print.md#println--newline-otomatis).

## printlog(...)

Kirim log ke console browser seperti `console.log()`. Di server, log
tidak ditulis ke stdout; ia masuk antrean `rupa.dom` lalu dikirim ke
browser sebagai script `log` (`console.log`). Argumen mengikuti pola
`println` (multi-arg dan printf-style), tanpa newline. Return `null`.

```rupa
printlog("hello")                 // console.log("hello")
printlog("a", 1, true)            // console.log("a 1 true")
printlog("%d + %d = %d", 1, 2, 3) // console.log("1 + 2 = 3")
printlog()                        // console.log("")
```

Pada handler event, log dikirim lewat `dom.responseJson()` berjalan
tanpa reload. Pada render dokumen penuh, `renderDocument` menyisipkan
tag `<script>console.log(...)</script>` dari antrean (bila aplikasi
belum memanggil `dom.renderScripts()` sendiri).

## sizeof(TypeName)

Ukuran representasi tipe dalam byte. Argumennya **nama tipe**, bukan value
— menerima scalar, struct terdaftar, dan bentuk array `T[]`.

```rupa
Point { x: number, y: number }

print(sizeof(number))   // 8
print(sizeof(decimal))  // 8
print(sizeof(boolean))  // 1
print(sizeof(string))   // 8  (char*)
print(sizeof(ptr))      // 8  (void*)
print(sizeof(Point))    // 16 (jumlah field scalar)
print(sizeof(number[])) // 16 (representasi array: items + length)
```

| Tipe | Ukuran |
|------|--------|
| `number` | 8 |
| `decimal` | 8 |
| `boolean` | 1 |
| `string` | 8 |
| `ptr` | 8 |
| `Struct` | jumlah ukuran field (rekursif untuk struct bertingkat) |
| `T[]` | representasi array (16) |

> `number` = 8 byte (64-bit, sejak 2026-09-18); sebelumnya 4.

## mc / mcc / remc — alokasi C-style (byte)

Tiga builtin global tanpa import dengan tanggung jawab masing-masing:

| Builtin | Padanan C | Ukuran | Zeroed |
|---------|-----------|--------|--------|
| `mc(n)` | `malloc(n)` | `n` byte | tidak |
| `mcc(count, size)` | `calloc(count, size)` | `count × size` byte | ya |
| `remc(ptr, n)` | `realloc(ptr, n)` | `n` byte | byte baru tidak dijamin |

```rupa
buf = mc(64)                  // 64 byte; buf[i] = byte ke-i
arr = mcc(4, sizeof(number))  // 4 elemen number, zeroed
arr[2] = 7

grown = remc(arr, 8 * sizeof(number)) // 8 elemen; isi terkopi
grown[7] = 99

print(sizeof(grown))          // 64
del(grown)                    // free
```

`mc` mendaftarkan elemen 1 byte, jadi `buf[i]` mengakses byte. Untuk
blok ber-elemen lebih besar gunakan `mcc` atau `new T(n)`.

`remc` mempertahankan ukuran & tipe elemen bila ukuran baru masih
kelipatan ukuran elemen lama, sehingga hasil `mcc`/`new T` tetap bisa
diindeks `x[i]`. Realloc selalu memindahkan blok — handle lama menjadi
dangling dan akses berikutnya = `MemoryError`; view handle ditolak.

## snprint — format ke buffer (paritas `snprintf`)

`snprint(dest, size, fmt, ...)` menulis hasil format ke blok GC `dest`.
Global, tanpa import. Semantik mengikuti `snprintf` C: `size` termasuk
slot NUL, return = jumlah karakter yang **seharusnya** ditulis (tanpa
NUL), dan hasil selalu NUL-terminated bila `size > 0`.

```rupa
buf = mc(64)
n = snprint(buf, 64, "%s=%d", "x", 5)
print(n)                 // 3
print(compare(buf, "x=5")) // 0 — NUL-terminated

// truncation: size 5 -> 4 karakter + NUL, return tetap 5
n = snprint(buf, 5, "hello")
print(n)                 // 5
print(compare(buf, "hell")) // 0

// mode hitung panjang: tidak menulis apa pun
print(snprint(null, 0, "%d", 42)) // 2

del(buf)
```

| Aspek | Perilaku |
|-------|----------|
| Signature | `snprint(dest, size, fmt, ...)` |
| `dest` | handle GC (`mc`/`mcc`/`new T`); view handle ditolak |
| `size` | number ≥ 0, termasuk slot NUL, sama seperti C |
| Return | jumlah karakter tanpa NUL; bisa > `size - 1` saat terpotong |
| Terminasi | bila `size > 0`, `dest[min(needed, size-1)] = '\0'` |
| Truncation | hanya `min(needed, size-1)` byte disalin; sisanya utuh |
| `%%` | jadi `%` — `snprint(buf, 64, "100%%")` → `"100%"` |
| `%s` | semua tipe Rupa dirender (`[1, 2]`, `true`, ...), bukan alamat; handle string (`dupl`, `new String()`) dicetak isinya |
| `%b` | boolean: nilai truthy dicetak `true`, lainnya `false` |
| `%p` | alamat pointer (`0x...`); null/bukan pointer → `(nil)` (printf C) |
| Arg berlebih | dirender dengan pemisah spasi, sama dengan `print` |
| Newline | tidak ditambahkan otomatis |
| Interpolasi | tidak ada pass render-time (beda dengan `print`) |

Catatan interpolasi: parser sudah mengubah **literal** string berisi
`{ ... }` / `{{ ... }}` menjadi node string-interpolation, jadi ekspresi
di dalamnya dievaluasi **sebelum** argumen sampai ke `snprint`:
`snprint(buf, 64, "{x}")` membutuhkan `x` dan menulis nilai `x`, bukan
teks `{x}`. Yang tidak dilakukan `snprint` adalah pass interpolasi
render-time milik `print`; string yang berasal dari variabel/konkatenasi
ditulis apa adanya:

```rupa
s = "{" + "x" + "}"
snprint(buf, 64, s)      // menulis "{x}" (3 karakter)
```

**Guard** — semua validasi terjadi sebelum `dest` disentuh:

| Kasus | Error |
|-------|-------|
| `argc < 3`, `dest` bukan ptr GC, `dest` null + `size > 0` | `TypeError` |
| `size` bukan number / negatif, `fmt` bukan string | `TypeError` |
| `dest` view handle ke dalam struct | `MemoryError` — pakai blok owner |
| `size > sizeof(dest)` | `RangeError` — mencegah overflow blok |

## new/del — alokasi type-driven (GC-tracked)

Untuk blok bertipe, `new T()` tetap tersedia: ukuran otomatis
`sizeof(T)`, `n` = jumlah **elemen**, hasil zeroed, dan tipe elemen
tercatat di registry. Global — tanpa import.

```rupa
x = new Number()        // 1 elemen (zeroed)
x[0] = 42               // scalar = buffer 1 elemen; index 0
print(x[0])             // 42

arr = new Number(4)     // 4 elemen
arr[2] = 7

big = new Number(100 * 100)        // n bisa ekspresi apa pun
bigger = new Number(big, 200 * 100) // realloc — handle lama dangling

del(x)                  // free — statement-style, tanpa assignment
del(a, b)               // variadic
del([a, b])             // dari array
```

| Bentuk | Semantik |
|--------|----------|
| `new T()` | 1 elemen, zeroed |
| `new T(n)` | n elemen, zeroed |
| `new T(src, n)` | realloc ke n elemen — handle lama dangling |
| `del(x, ...)` / `del([x, y])` | free variadic / dari array |

**Kapitalisasi**: `new Number()`, bukan `new number()` — `new number()`
bentrok dengan penanda tipe `x: number`. Bentuk kapital berlaku untuk
scalar (`Number/String/Boolean/Decimal/Ptr`); struct pakai nama aslinya
(`new People()`).

**Member access struct** — field scalar (`number/decimal/boolean`) baca-
tulis native via layout offset; field tak dikenal ditolak:

```rupa
data: People = new People()
data.age = 30
data.score = 3.14
data.active = true
print(data.age)          // 30
data.ghost = 1          // TypeError: unknown field
```

**Nested struct & array of struct** — field struct bertingkat diakses
sebagai view handle ke posisi field-nya (kepemilikan tetap di blok
owner), jadi rantai member bekerja penuh. Elemen array-of-struct juga
view — akses field per elemen:

```rupa
Inner { x: number }
Outer {
    inner: Inner
    y: number
}

o: Outer = new Outer()
o.inner.x = 42
print(o.inner.x)         // 42

Point {
    x: number
    y: number
}
arr: Point = new Point(4)
arr[0].x = 5
print(arr[1].x)          // 0 — elemen lain tak tersentuh
```

Layout struct mengikuti C: field diselaskan pada alignment-nya
(`sizeof(Mixed)` dengan `boolean` + `number` = 16), total size kelipatan
alignment terbesar. `del` pada view handle ditolak — hapus blok ownernya.

**String slot first-class** — field/variable `string` pada handle
string (`new String()`) atau field struct benar-benar menyimpan teks:
assignment menulis ke slot (write-through), pembacaan membaca slot
(read-through):

```rupa
name: string = new String()     // slot string, kosong
name = "rudi"                   // tulis ke slot (gcstrdup internal)
name = dupl("rudi", 3)          // tulis ptr hasil dupl ke slot
print(name)                     // read-through → "rudi"
type(name)                      // "string" — handle ter-transparansi penuh
```

RHS **string atau ptr hasil dupl** → tulis ke slot; RHS **ptr lain** →
rebind handle biasa. `compare(name, "rudi")` membaca slot.

**Akses isi** — scalar = buffer 1 elemen; `x[0]` baca/tulis dengan
bounds check dari registry (ukuran blok tersimpan per alokasi):

```rupa
p = new Number(3)
p[3] = 1          // RangeError: out of bounds
q = new Number(p, 8)
q[7] = p[0]       // realloc selalu pindah — handle p dangling setelahnya
```

**Kontrak type permanen** — `x = new Number()` mencatat declared type
`number` di binding, sehingga `x = "str"` ditolak TypeError sepanjang
umur variable.

**Guard** — `del` pada pointer bukan milik GC / double-free →
`MemoryError` + eksekusi berhenti. `sizeof(p)` pada handle
mengembalikan ukuran blok terdaftar (24 untuk `new Number(3)`).

**realloc C-style** — untuk handle apa pun gunakan `remc(ptr, n)`
(ukuran byte); isi terkopi dan metadata elemen dipertahankan bila
kelipatan. Handle lama dangling setelah call — aksesnya terdeteksi
guard; view handle ditolak (realloc ownernya):

```rupa
arr = mcc(4, sizeof(number))
arr[0] = 11
grown = remc(arr, 8 * sizeof(number))    // grow 4 -> 8, isi terkopi
grown[7] = 22
print(grown[0], " ", grown[7])           // 11 22
```

## pin family — DIHAPUS (legacy)

`pin`, `elpin`, `repin`, `repins`, dan `unpin` sudah dihapus dari
runtime — memanggilnya → `TypeError`.

Penggantinya di halaman ini: [`mc/mcc/remc`](#mc--mcc--remc--alokasi-c-style-byte)
dan [`new/del`](#new-del--alokasi-type-driven-gc-tracked) — alokasi
dengan view check otomatis dari registry (tanpa `sizeof` di setiap site).

## Operasi blok & string — di atas handle GC

Operasi blok bekerja pada handle GC yang sudah ada (posisi tulis
wajib ptr milik GC; posisi baca menerima ptr GC **atau** string biasa).
`dupl` mengalokasikan blok string baru yang terdaftar di GC.

```rupa
p = mcc(8, sizeof(number))      // 8 elemen number, zeroed
cset(p, 0, 64)                  // memset — clear buffer
q = ccpy(p, "rupa", 5)          // memcpy — string sebagai sumber baca
q == p                          // true — return dest

cmove(p, src, 16)               // memmove — aman overlap
compare(p, other, 16)           // memcmp — < 0 / 0 / > 0

s = dupl("hello")               // strdup ke blok string GC-tracked
t = dupl("hello world", 5)      // strndup — maksimal 5 char
compare(s, "hello")             // 0 jika sama — dua arity
```

| Fungsi | Padanan C | Return |
|--------|-----------|--------|
| `ccpy(dest, src, n)` | memcpy | `dest` (chainable) |
| `cmove(dest, src, n)` | memmove (aman overlap) | `dest` (chainable) |
| `cset(ptr, value, n)` | memset | `ptr` (chainable) |
| `dupl(str)` / `dupl(str, n)` | strdup / strndup | ptr (GC-tracked) |
| `compare(a, b)` / `compare(a, b, n)` | memcmp | number (< 0 / 0 / > 0) |

**Guard** — menulis ke pointer yang bukan milik GC → `MemoryError`
(dan menghentikan eksekusi). `compare` boleh membandingkan dua string
biasa karena read-only.

Catatan: `sizeof` menerima nama tipe — dan sejak registry v2 juga
*handle* (`sizeof(p)` → ukuran blok terdaftar).
