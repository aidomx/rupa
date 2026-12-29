# Spec — konfigurasi proyek

Konfigurasi proyek `spec` (nama lama `.spec` tetap didukung) mengikuti
`rupa go` — data proyek, target compile, server dev, sampai kredensial
database.

## Apa yang bisa ditulis?

```sh
rupa spec web        # generate spec.example target web
rupa spec android    # target lain: android, software, ios
rupa spec -e         # enkripsi spec.example -> spec (default sha512)
rupa spec -e sha256  # dengan algo lain
rupa spec -d         # decrypt spec kembali ke spec.example
```

Nama utama adalah `spec` dan `spec.example` (terlihat, tanpa titik di
depan). Nama lama `.spec` / `.spec.example` tetap didukung agar proyek
lama tidak perlu dimigrasi. Bila keduanya ada, `rupa go` memakai `spec`
lebih dulu; `rupa spec -e` membaca `spec.example` lebih dulu dan menulis
nama pasangan yang sama (sumber visible → `spec`, sumber lama →
`.spec`), begitu juga `rupa spec -d`.

## Kapan digunakan?

Saat proyek class dibuat dan dijalankan lewat `rupa go`. `spec.example`
adalah templat plaintext untuk diisi nilai asli; `spec` adalah
konfigurasi yang dibaca `rupa go` saat eksekusi (fallback `.spec`).

## Apa hasilnya?

`rupa spec web` menghasilkan `spec.example` dengan format map/current:

```rupa
root: .
name: your app name
author: -
version: "1.0"

target: web
wasm: false
arch: unknown
debug: true
release: false
domain: example.com
settings: {
  host: "127.0.0.1",
  port: 8000,
  protocol: "http",
  dbhost: "127.0.0.1",
  dbport: 5432,
  dbname: "app",
  dbuser: "-",
  dbpass: "-",
  secretKey: "-"
}

view.engine: rpx
build: "{root}/dist"

hot.reload: true
hot.list: [
  "app",
  "serve.rp"
]

alias_paths: {
  "@app": "{root}/app"
}
```

`wasm: true` mengaktifkan pipeline web client WebAssembly (`rupa go
dev/build` menghasilkan `dist/app.wasm` + bridge + `index.html` +
`manifest.json`). Format lama `settings:` berbentuk daftar (`- host: ...`)
tetap diterima parser, jadi `.spec` lama tidak perlu diubah.

Isi nilai asli di file itu, lalu `rupa spec -e` mengenkripsinya menjadi
`spec` — password diminta dua kali (hidden, tidak muncul di layar):

```rupa
rupa-spec-enc: sha512
check: <16 hex digest plaintext>
<hex payload>
```

Format `spec` sama dengan `spec.example` (parser yang sama), jadi
mengenkripsi tidak mengubah arti konfigurasi — `rupa go` yang menemukan
header `rupa-spec-enc:` akan meminta password dulu, dan **berhenti bila
password salah** (tidak jalan dengan nilai default).

### settings: database dan server

Kredensial database (`dbhost/dbport/dbname/dbuser/dbpass`), `secretKey`
(kunci rahasia aplikasi, mis. untuk modul `session`), dan server
(`host/port/protocol`, daftar `vps`) hidup di section `settings:`.
Inilah alasan utama enkripsi: file `spec` yang mengandung kredensial asli
tidak boleh terbaca sembarangan — kasus yang sama dengan `.env` yang
tidak sengaja ter-upload.

`settings.secretKey` diekspos ke user code sebagai
`spec.settings.secretKey` (string, atau `null` bila kosong/`-`). Contoh:

```rupa
import spec from rupa
import session from rupa

token = session.createSession("alice", 3600) // key dari spec
```

Enkripsi `spec` melindungi nilai di disk, bukan saat runtime: kode
Rupa tetap bisa membaca `spec.settings.secretKey`. Jangan cetak nilainya
ke log atau respons.

### hot.* — hot reload `rupa go dev`

```rupa
hot.reload: true            # default true
hot.list: [
  "app",                    # direktori → dipantau rekursif untuk *.rp/*.rpx
  "serve.rp"                # file → dipantau langsung
]
```

`hot.reload: false` mematikan polling. `hot.list` berisi path relatif
`root:`; direktori dipindai rekursif dan hanya file `.rp`/`.rpx` yang dihitung,
file eksplisit dipantau langsung. Kosong/tidak diisi = default:
`serve.rp` + entry `app/main.rp`. Path yang tidak ditemukan diabaikan
tanpa menggagalkan `rupa go dev`.

Perubahan pada file ter-watch mengeksekusi ulang `serve.rp`. Pada gaya
`http.createServer()`, server lama dihentikan (thread di-join, port
dilepas) lalu server baru bind lagi — respons yang sedang berjalan tidak
terputus. Reload yang gagal menampilkan error; server menunggu perubahan
berikutnya.

### view.engine — engine view `res/`

```rupa
view.engine: markdown   # default "rpx"
```

`rpx` (default) memindai template `.rpx` di `res/`. `markdown` menambah
pemindaian `*.md` di `res/`: dokumen dirender modul markdown dan tersedia
lewat `resources.pages` / `resources.page()` (lihat
[Modules — View](../modules/syntax/view.md#engine-markdown--viewengine)).
Nilai lain diperlakukan seperti default; mengubahnya butuh restart
`rupa go dev`.

### build — emisi statis `rupa go build`

```rupa
build: "{root}/dist"   # default
```

Folder tujuan emisi statis. `rupa go build` menjalankan `serve.rp` tanpa
membuka listener, lalu meng-crawl route app-nya — `build.rp` tidak
diperlukan. `{root}` diganti akar project; path relatif lain dihitung
dari akar project juga.

Bentuk map dipakai bila situs dilayani di subpath (mis. GitHub Pages
project site) dan `404.html` butuh base absolut:

```rupa
build: { dest: "{root}/dist", base: "/rupadocs/" }
```

`base` juga dibaca dari env `DOCS_BASE` bila tidak ditulis di `spec`.

### alias_paths — alias import per-project

```rupa
alias_paths: {
  "@app": "{root}/app",
  "@lib": "lib"
}
```

Key wajib berawalan `@`; `{root}` diganti akar project, nilai relatif lain
dihitung dari akar project, dan nilai absolut dipakai apa adanya. Target
harus direktori — target yang tidak ada dilewati dengan peringatan.

```rupa
import h1_6 from @app.lib.headings   // <root>/app/lib/headings.rp
```

Pencocokan berbatas segmen dan alias terpanjang menang: `@app` cocok
untuk `@app.main`/`@app/main` tetapi tidak untuk `@apple`; bila ada
`@app` dan `@app.x`, path `@app.x.*` memakai `@app.x`. Tanpa alias
terdaftar, `@path` kembali ke perilaku lama (relatif cwd), jadi
`rupa file.rp` di luar `rupa go` tetap jalan.

### Bentuk nilai

Parser `spec` (dan `.spec` lama) menerima `key: value` datar, key bertitik
(`hot.reload`), dan nilai list/map — inline maupun multiline:

```rupa
settings: { host: "127.0.0.1", port: 8000 }
settings: {
  host: "127.0.0.1",
  port: 8000
}
```

Komentar `#` diabaikan, termasuk di dalam list/map; `#` di dalam tanda
kutip tetap bagian nilai.

### Kebijakan upload

- `spec.example` (atau `.spec.example` lama) — plaintext, aman di-upload.
- `spec` (atau `.spec` lama) — boleh di-upload mau bentuk encrypted atau
  tidak, terserah Anda; mau aman ya encrypted sebelum upload.

### `root:` — basis project

`root:` menentukan basis pencarian entry, `serve.rp`, dan folder `res/`
(view engine). Nilai relatif di-resolve terhadap folder `spec`:

```rupa
root: .      # folder spec = akar project (default)
root: ..     # project di folder induk
root: src    # subfolder
```

Di user code, root aktif terekspose lewat modul `spec`:

```rupa
import spec from rupa
print(spec.root)          // path absolut root project saat rupa go
print(spec.view.engine)   // "rpx" / "markdown"
print(spec.viewEngine)    // bentuk datar, nilai yang sama
print(spec.build.dest)    // folder tujuan emisi statis (absolut)
print(spec.build.base)    // prefix 404, mis. "/rupadocs/" atau "/"
print(spec.settings.host) // dari spec.settings.host
// spec.settings.secretKey -> string, atau null bila tidak diisi
```

Di luar `rupa go`, `spec.root` bernilai `null`. `print(spec)` ditolak
penuh (tag provenance `__spec`), tapi akses field seperti `spec.root`
boleh — akses boleh, tampilkan tidak.

### Mode dev / build (rupa go)

```sh
rupa go dev     # debug=true, release=false; cari serve.rp,
                # tanpa itu server default dari spec.settings:
                # "/" → app/main.rp (atau main.rp), path lain → app/<path>.rp,
                # fallback file statis, parse ulang tiap request (hot reload)
rupa go build   # debug=false, release=true; emisi statis dari serve.rp
```

`rupa go build` menjalankan `serve.rp` dalam mode build: `app.listen`
tidak membuka port, lalu route app di-crawl dari `/` dan ditulis ke
`build` (default `{root}/dist`). HTML menjadi `<path>/index.html`, aset
(`<link>`/`<script>`/`<img>`) ikut ditulis, dan `app.notFound(...)`
menjadi `404.html`. URL absolut same-origin diubah menjadi relatif agar
hasilnya portabel di akar domain maupun subpath.

`build.rp` tetap didukung sebagai escape hatch untuk emisi custom; ia
hanya dipakai bila `serve.rp` bukan app-style (`http.createServer`).
Tanpa `build.rp` maupun serve.rp app, halaman server default di-crawl
seperti `rupa go dev`: `/` dari entry `app/main.rp` (atau `main.rp`),
path lain dari `app/<path>.rp`, plus fallback aset statis di akar
project.

Target tidak perlu ditulis — dibaca dari `target:` di `spec`
(`rupa go web dev` juga masih diterima).

### Catatan

- Password tidak disimpan di mana pun; lupa password = `spec` harus
  di-generate ulang dari `spec.example`.
- `rupa spec -d` menulis `spec.example` (atau `.spec.example` bila
  sumbernya `.spec`), kecuali file itu sudah ada — hasilnya ke
  `spec.example.out` / `.spec.example.out` agar tidak menimpa diam-diam.
- Enkripsi berbasis hash (key = H(password)); cukup untuk menyembunyikan
  konfigurasi dari pembacaan kasual, bukan penyimpanan jangka panjang
  materi yang sangat sensitif.
