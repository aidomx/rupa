# Namespace

Namespace membungkus sekumpulan export ke dalam satu object bernama — entry
point package. Ada dua bentuk: **block** (`namespace db { ... }`) dan
**file-level** (`namespace user`, tanpa `{ }`, sejak 2026-09-28).

## Apa yang bisa ditulis?

### Bentuk block — `namespace name { ... }`

Mengelompokkan export statements ke dalam satu object:

```rupa
namespace db {
  export driver from ./driver
  export dsn from ./dsn
}
```

Isi body hanya boleh berisi `export` statements. Nama binding di dalam block
tidak boleh duplikat — `Duplicate export 'x' in namespace 'db'` bila sama.

### Bentuk file-level — `namespace name` (sejak 2026-09-28)

Satu baris di top-level file. **Seluruh export surface file** dibungkus dalam
object bernama namespace itu:

```rupa
// file a.rp
namespace user
pub x = 10
y = 20                        // private — tidak ikut surface
add(x, y) { return x + y }    // private — tidak ikut surface
```

```rupa
// file b.rp
export * from ./a
```

```rupa
// file c.rp
import user from ./b
print(user.x)         // 10
print(user.y)         // ❌ PrivateError: 'y' is private and cannot be accessed from outside
print(user.add(1,2))  // ❌ PrivateError: 'add' is private and cannot be called from outside
```

### Kombinasi dengan `pub`

`namespace` + `pub` adalah model default-private:

```rupa
// file auth.rp
namespace auth
pub login(user, pass) { return "ok" }
hashPassword(p) { return "..." }   // otomatis private
```

Deklarasi biasa (tanpa `pub`) tidak terekspos; hanya member `pub` yang keluar.
Akses member private dari luar selalu `PrivateError` — bukan `undefined`.

Tanpa `pub` sama sekali, seluruh binding file mengikuti perilaku export
biasa (lihat [Export](export.md)).

## Kapan digunakan?

Gunakan namespace ketika satu package punya satu nama akses utama —
`user.x`, `auth.login` — tanpa menulis statement export per member. Bentuk
block untuk merangkai file lain; bentuk file-level untuk package yang
seluruh isinya hidup di satu file.

## Apa hasilnya?

Nama namespace menjadi satu binding object di sisi consumer:

```rupa
ns.ns    → namespace bertingkat
ns.props → property/function langsung pada namespace
```

### Contoh execution

```rupa
// file mathx.rp
namespace mathx
pub pi = 314
pub double(n) { return n * 2 }
secret() { return 1 }
```

```rupa
import mathx from ./mathx
print(mathx.pi)
print(mathx.double(21))
```

Output:

```rupa
314
42
```

```rupa
print(mathx.secret())
```

Output:

```rupa
❌ PrivateError: 'secret' is private and cannot be called from outside
```

## Aturan

| Syntax | Keterangan |
|--------|------------|
| `namespace db { export x from ./x }` | Namespace `db` dari export di dalam body |
| `namespace user` | **File-level** — seluruh export surface file dibungkus `user` |
| `pub x = 10` / `pub f() {}` | Member publik; file dengan `pub` hanya menerbitkan member `pub` |

## Error Cases

- **Duplikat di block**: `Duplicate export 'x' in namespace 'db'` — dua
  statement export menghasilkan nama binding sama dalam satu block.
- **Akses member private**: membaca → `PrivateError: '<name>' is private and
  cannot be accessed from outside`; memanggil → `PrivateError: '<name>' is
  private and cannot be called from outside`.
- **Import member private**: `import x from ./mod` saat `x` non-pub →
  `ImportError: 'x' is private and cannot be imported from './mod'`.
- **Module tanpa export**: file dengan `namespace` tetap dihitung punya
  export — file polos tanpa namespace/export memicu ImportError saat
  di-import.

## Terkait

- [Export](export.md) — bentuk export kanonik + policy private
- [Import](import.md) — bentuk import + navigasi pohon package
- [Function](function.md) — `pub` pada deklarasi fungsi
- [Assignment](assignment.md) — `pub` pada assignment
