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
rupa spec -e --no-passwd --secret='kunci-lokal'
rupa spec -d --secret='kunci-lokal'
```

Nama utama adalah `spec` dan `spec.example` (terlihat, tanpa titik di
depan). Nama lama `.spec` / `.spec.example` tetap didukung agar proyek
lama tidak perlu dimigrasi. Bila keduanya ada, `rupa go` memakai `spec`
lebih dulu; `rupa spec -e` membaca `spec.example` lebih dulu dan menulis
nama pasangan yang sama (sumber visible → `spec`, sumber lama →
`.spec`), begitu juga `rupa spec -d`.

## Kapan digunakan?

Saat proyek class dibuat dan dijalankan lewat `rupa go`. `spec.example`
adalah data plaintext lokal; jangan bagikan atau commit file itu. `spec`
adalah konfigurasi terenkripsi yang dibaca `rupa go` saat eksekusi
(fallback `.spec`) dan yang dibagikan ke repo.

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

Isi nilai asli di `spec.example`, lalu enkripsi lokal:

```rupa
rupa spec -e --no-passwd --secret='kunci-lokal'
```

Opsi `--secret` menambahkan kunci yang tidak disimpan dalam file;
`rupa spec -d --secret=...` memerlukan kunci itu untuk menulis kembali
`spec.example`. `rupa go` juga memerlukannya lewat environment
`RUPA_SPEC_SECRET`, dan berhenti dengan error jika belum tersedia atau
kuncinya salah. Opsi `rupa go dev/build --secret=...` dapat dipakai untuk
override satu kali; opsi ini juga menerima bentuk `--secret VALUE`.
Sebaiknya gunakan environment karena argumen command line dapat terlihat
di daftar proses. Jangan commit nilai kunci; simpan sebagai GitHub Actions
secret `RUPA_SPEC_SECRET` untuk workflow build. Enkripsi berbasis password
tetap didukung.

### settings: database dan server

Kredensial database (`dbhost/dbport/dbname/dbuser/dbpass`), `secretKey`
(kunci rahasia aplikasi, mis. untuk modul `session`), dan server
(`host/port/protocol`, daftar `vps`) hidup di section `settings:`.
Inilah alasan utama enkripsi: file `spec` yang mengandung kredensial asli
tidak boleh terbaca sembarangan — kasus yang sama dengan `.env` yang
tidak sengaja ter-upload.

`settings.secretKey` diekspos ke user code sebagai
`spec.settings.secretKey` (string, atau `null` bila kosong/`-`).

Metadata aplikasi juga dapat dibaca dari `spec.meta`, atau diletakkan di
`settings` bila ingin dikelola bersama konfigurasi:

```rupa
meta: {
  googleVerify: {
    name: "google-site-verification",
    content: "token"
  }
}
```

Nilainya tersedia sebagai `spec.meta.googleVerify.name/content`, atau
`spec.settings.googleVerify.name/content` bila ditaruh di `settings`.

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
build: { dest: "{root}/dist", base: "/rupa/" }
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
print(spec.build.base)    // prefix 404, mis. "/rupa/" atau "/"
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
rupa go build --secret="$RUPA_SPEC_SECRET" # override kunci untuk sekali jalan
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
