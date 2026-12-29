# Database

Modul `database` adalah penyedia koneksi ke driver database: `nosql`, `mariadb`, `mysql`, `psql`, `sqlite`. Ditulis murni dengan bahasa Rupa.

```rupa
import db from rupa
```

## Registry driver

```rupa
print(db.driver.list())            // ["nosql", "mariadb", "mysql", "psql", "sqlite"]
print(db.driver.has("sqlite"))     // true
print(db.driver.get("psql"))       // spec driver: port default, kebutuhan auth
```

## DSN

Bentuk umum DSN:

```
scheme://[user[:pass]@]host[:port]/database
```

Contoh:

```
mariadb://admin:secret@db.local:3307/shop
psql://user:pass@localhost/app
nosql://cluster.local:9200/cache
sqlite://data/app.db
sqlite:///absolute/path/file.db
```

Parser DSN tersedia jika ingin mengurai manual:

```rupa
u = db.dsn.parse("mariadb://admin:secret@db.local:3307/shop")
print(u.host)   // db.local
print(u.port)   // 3307
print(u.user)   // admin
print(u.path)   // /shop
```

## Membuka koneksi

```rupa
c = db.open("mariadb://admin:secret@db.local/shop")
if c.ok:
    print(c.driver)     // mariadb
    print(c.host)       // db.local
    print(c.port)       // 3306 (default dari spec driver)
    print(c.database)   // shop
    print(c.status)     // ready
else:
    print(c.error)
```

Khusus `sqlite`, authority + path adalah lokasi file:

```rupa
c = db.open("sqlite://data/app.db")
print(c.database)  // data/app.db
```

## exec, query, ping

Driver `sqlite`, `psql`, `mariadb`, dan `mysql` benar-benar melakukan I/O.
Object koneksi memiliki tiga method:

```rupa
c = db.open("sqlite://data/app.db")

c.exec("CREATE TABLE IF NOT EXISTS todos (id INTEGER PRIMARY KEY, name TEXT)")

// Parameter `?` di-bind dari array — jangan menyusun SQL dari input user.
c.exec("INSERT INTO todos (name) VALUES (?)", ["beli susu"])

r = c.query("SELECT id, name FROM todos WHERE id > ?", [0])
if r.ok:
    for row in r.rows:
        print(row.id, row.name)
else:
    print(r.error)
```

| Method | Hasil |
| ------ | ----- |
| `c.exec(sql, params?)` | `{ ok, changes, lastId, error }` |
| `c.query(sql, params?)` | `{ ok, rows, error }` — tiap row object dengan nama kolom |
| `c.ping()` | `{ ok, error }` — cek file bisa dibuka dan `SELECT 1` jalan |

`exec`/`query`/`ping` tidak pernah melempar exception: kegagalan SQL
dilaporkan sebagai `ok: false` + `error`, sedangkan nilai `NULL` menjadi
`null` dan `INTEGER`/`REAL` menjadi number. Koneksi dipakai ulang lewat
pool kecil, jadi aman dipakai dari halaman dev server yang dijalankan
ulang tiap request. Direktori induk (`data/`) dibuat otomatis untuk SQLite.

## PostgreSQL, MariaDB, MySQL

Tiga driver ini memakai libpq dan MariaDB Connector/C. Bentuk pemakaian
sama; hanya penanda parameter yang berbeda:

```rupa
// PostgreSQL: $1, $2, ...
p = db.open("psql://user:pass@localhost/app")
r = p.query("SELECT id, name FROM todos WHERE id > $1", [0])

// MariaDB dan MySQL: ?
m = db.open("mariadb://admin:secret@db.local/shop")
m.exec("INSERT INTO todos (name) VALUES (?)", ["beli susu"])

x = db.open("mysql://admin:secret@db.local/shop") // driver yang sama
```

Koneksi jaringan dibuka saat method pertama dipanggil, bukan saat
`db.open`. Jadi `ok: true` hanya berarti DSN valid; kegagalan koneksi
muncul sebagai `ok: false` + `error` pada `exec`, `query`, atau `ping`.
Timeout koneksi 5 detik.

`exec` pada driver jaringan menjalankan satu statement. Untuk beberapa
statement, panggil `exec` beberapa kali. `lastId` hanya diisi oleh
MariaDB/MySQL; PostgreSQL mengembalikan `0` karena libpq tidak memberi
nomor baris terakhir.

## Validasi

`db.open()` memvalidasi DSN terhadap spec driver dan mengembalikan object dengan `ok: false` beserta `error` bila tidak valid — tidak pernah melempar exception:

```rupa
print(db.open("oracle://x/y").error)
// unknown driver: oracle

print(db.open("mariadb://admin@db.local/shop").error)
// user and password are required
```

## Status

Driver `sqlite`, `psql`, `mariadb`, dan `mysql` sudah melakukan I/O nyata.
Driver `nosql` masih berupa validasi DSN: `ok: true`/`ready` berarti
parameter koneksi lengkap, dan object belum punya method `exec`/`query`/
`ping`.
