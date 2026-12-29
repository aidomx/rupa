# Import

Import kode dari file lain ke dalam scope saat ini. Import statements harus berada di bagian atas file.

## Bentuk kanonik

Hanya ada **dua bentuk import** yang jadi standar bahasa, ditambah navigasi
pohon package:

### 1. Semua member — `import * as x from ./X`

Ambil semua yang ada di X, simpan sebagai namespace `x`:

```rupa
import * as x from ./X

x.create()
x.update()
```

Tanpa alias, seluruh member di-flatten ke scope saat ini:

```rupa
import * from ./X

create()
update()
```

### 2. Selective — `import x, y from ./X`

Ambil hanya `x` dan `y` dari X:

```rupa
import create, update from ./modules.a

create()
update()
```

Nama binding mengikuti nama member — `import info from ./os` memanggil
`info()` langsung di top-level.

#### Alias per-entry

Selective import boleh mengganti nama member dengan `as`, di posisi mana
pun dalam daftar — bukan hanya item terakhir:

```rupa
import renderHtml, renderAll, resources as res from rupa.view
import fs, strings as st from rupa

res.id.card            // resources lewat alias
st.charCount("é")      // strings lewat alias
```

Entri tanpa `as` tetap memakai nama aslinya, dan semuanya tetap satu
statement import. Alias hanya nama lokal — surface publik module tidak
berubah.

Selective import dapat digabung dengan wildcard tanpa alias untuk
mengimpor member tertentu sekaligus mem-flatten semua member publik:

```rupa
import render, * from rupa.view
```

`render` tetap tersedia lewat selective entry, sedangkan semua export
publik juga tersedia sebagai binding lokal. Bentuk ini dapat berulang nama
yang sama melalui wildcard dan selective entry.

> Prinsip desain: import dan export memakai bentuk yang **setara** —
> `*` (semua) dan selective (sebagian). Member chain (`x.y`), wildcard
> member (`x.*`), source alias (`from X as m`), dan bare import
> (`import X`) bukan bagian dari grammar.

## Visibility — default private

Isi module hanya bisa di-import bila ia bagian dari surface publik module:

- deklarasi `pub` (`pub hello = "hello"`, `pub add(a, b) { ... }`),
- atau member yang diekspor eksplisit oleh `export ...` file tersebut.

Deklarasi tanpa `pub` bersifat private: import selective/bare ke nama itu
menghasilkan `ImportError: '<nama>' is private and cannot be imported`,
dan akses lewat namespace menghasilkan `PrivateError`. File tanpa `pub`
dan tanpa `export` tidak mengekspor apa pun.

Pengecualian: file-file di dalam **satu package** (directory yang punya
`index.rp` di rantai ancestor) boleh saling memakai member private — batas
publik package adalah index-nya. Import dari luar package tetap hanya
melihat surface `pub`/export.

```rupa
// file term.rp
true_value: boolean = true        // private
pub hello = "hello"              // publik

// file main.rp
import hello from ./term
print(hello)                     // hello
// import true_value from ./term // ImportError — private
```

## Stdlib

```rupa
import os from rupa               // module os → os.info()
import db, math from rupa         // beberapa module sekaligus
import info from rupa.os          // selective: fungsi info dari module os
```

## Navigasi pohon package

Import dengan dotted path **bukan akses langsung ke file** — resolusinya
berurutan dengan urutan tetap:

1. **Z-self menang** — bila `pkg/y/z.rp` ada **dan punya statement export**
   (`export *`, `export x`, atau `namespace`), path adalah referensi langsung
   ke file leaf itu. Leaf polos tanpa export tidak dihitung.
2. **Tree navigation** — bila tidak, `pkg/y/index.rp` wajib ada: masuk cabang
   `y`, ambil member `z` dari export index cabangnya ("apakah ada sub module
   yang di-export?").
3. **Tidak keduanya** → `ImportError` — tidak ada fallback diam-diam.

```rupa
rpx_engine/
├── index.rp            export view from ./view
└── view/
    ├── index.rp        export resources from ./resources -> { load: private }
    └── resources.rp    leaf — tanpa export → hanya via index cabang
```

Semua bentuk ini sah dan setara menavigasi pohon yang sama:

```rupa
import v from ./rpx_engine                      // root → v.view.resources
import view from ./rpx_engine.view              // masuk sub-package sebagai root
import resources from ./rpx_engine.view.resources  // redirect ke view/index.rp

print(v.view.resources.id)      // ✅
print(view.resources.id)        // ✅ sama pohonnya
print(resources.id)             // ✅ member dari index cabang
```

Dotted path yang melompati pohon ditolak:

```rupa
import z from ./rpx_engine.z    // ❌ ImportError — tidak ada cabang z
```

Leaf yang mengekspor dirinya terjangkau langsung:

```rupa
// view/tools.rp — punya `export *`
import tools from ./rpx_engine.view.tools   // ✅ Z-self: akses langsung
```

Catatan:

- **Module dieksekusi sekali** per run, berapa kali pun di-import atau
  di-export ulang antar index.
- **Binding import tidak bocor** — `import fs, os from rupa` di dalam leaf
  adalah konsumsi internal: `fs`/`os` tidak muncul di object yang dilihat
  consumer. Yang terekspos hanya yang didefinisikan file tersebut.
- **Member private ditolak** — sejak mode `pub` (2026-09-28), membaca atau
  memanggil member non-pub dari luar menghasilkan `PrivateError`, bukan
  `undefined`. Lihat [Export](export.md#visibility--pub).

```rupa
// view/resources.rp
import fs, os from rupa         // konsumsi internal
const id = "res"
```

```rupa
import resources from ./rpx_engine.view.resources
print(resources.fs)             // undefined — fs bukan milik resources
print(resources.id)             // "res"
```

## Import struct — `import:struct`

Struct adalah deklarasi type, bukan nilai runtime. Untuk memakainya dari
file lain, impor type-nya dengan bentuk khusus:

```rupa
// struct_source.rp
pub PersonType {
    name: string
    age: number
}

// main.rp
import:struct PersonType from ./struct_source

people: PersonType = {name: "Ana", age: 30}
```

Aturan:

- Struct di file sumber tidak perlu `export`; `pub` di depan struct hanya
  penanda. Semua struct top-level file sumber ikut dikenal supaya field
  yang merujuk struct lain di file itu juga valid.
- `import:struct PType from ./a` bisa memuat beberapa nama
  (`import:struct A, B from ./a`) dan alias `as`.
- Nama yang bukan struct di file sumber = `ImportError`.
- **Import biasa dilarang untuk struct.** `import PersonType from ./a`
  menghasilkan `ImportError` yang menunjuk ke `import:struct`:

  ```text
  'PersonType' is a struct — import it with `import:struct PersonType from ./a`
  ```

## Import enum — `import:enum`

Enum adalah nilai runtime sekaligus deklarasi type. Impor enum dari file
lain memakai bentuk khusus:

```rupa
// address.rp
pub enum Address {
  public COUNTRY = "Indonesia"   // publik — boleh diakses pengimpor
  CITY = "secret"                // default private
}

// main.rp
import:enum Address from ./address
print(Address.COUNTRY)           // Indonesia
```

Aturan:

- `import:enum A, B from ./a` bisa banyak nama dan alias `as`
  (`import:enum Address as Addr from ./a`).
- Member enum default private. `public` di depan member membuatnya bisa
  diakses dari file pengimpor; akses member private = `PrivateError`.
- `println(Address)` hanya menampilkan member public.
- Nama yang bukan enum di file sumber = `ImportError`.
- Import biasa dilarang untuk enum: `import Address from ./address`
  menghasilkan `ImportError` yang menunjuk ke `import:enum`.

## Ringkasan

| Syntax | Hasil |
|--------|-------|
| `import * as x from ./X` | **Kanonik** — semua member X sebagai namespace `x` |
| `import * from ./X` | Semua member X di-flatten ke scope |
| `import x, y from ./X` | **Kanonik** — selective: hanya `x` dan `y` |
| `import x, y as z from ./X` | Selective dengan alias per-entry (posisi bebas) |
| `import X from rupa` | Module X dari stdlib |
| `import X, Y from rupa` | Beberapa module stdlib |
| `import X from rupa.Y` | Selective dari module Y |
| `import X from ./pkg.a.b` | Navigasi pohon package — member `b` dari index cabang `a` |
| `import:struct T from ./a` | Impor deklarasi struct `T` (type), bukan nilai |
| `import:enum E from ./a` | Impor deklarasi enum `E` (nilai + type); member private tidak bocor |
