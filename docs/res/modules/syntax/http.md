# HTTP Module

Modul HTTP menyediakan client dan server HTTP sederhana.

```rupa
import http from rupa
```

## `http.server(port, handler?)`

Memulai HTTP server pada port tertentu. Mengembalikan server handle.

### Tanpa handler (default response)

```rupa
import http from rupa

server = http.server(8080)
print("Server started on port 8080")
```

### Dengan handler

Handler menerima objek `req` (request) dan `res` (response):

```rupa
import http from rupa

handler(req, res) {
  res.body = "Hello " + req.path + "!"
  return res
}

server = http.server(8080, handler)
```

**Request object:**
- `req.method` — HTTP method (GET, POST, dll)
- `req.path` — URL path
- `req.headers` — raw headers string
- `req.body` — request body mentah
- `req.form` — object field form (`application/x-www-form-urlencoded`
  sudah di-decode: `+` → spasi, `%XX` → byte). Kosong bila body bukan
  form, mis. JSON. Tidak berlaku untuk multipart.
- `req.params` — parameter route `:nama` (object string; kosong bila tidak ada)

Handler boleh `return` string sebagai body selama `res.body` kosong, dan
expression statement terakhir juga dipakai — `render(...)` cukup ditulis
sebagai statement terakhir, tidak wajib `res.body =`/`return`.

**Response object:**
- `res.status` — status code (default: 200)
- `res.body` — response body — ditulis langsung, tidak perlu `return res`
- `res.setHeader(key, value)` — set response header
- `res.json(obj)` — serialize objek ke JSON

Respons dikirim otomatis setelah handler selesai, jadi tidak ada
`res.send()`. Handler boleh `return` string — string itu jadi body selama
`res.body` tidak diisi.

## `http.createServer()` — app + route

Gaya Node/Express di atas `http.server`: satu app dengan route table,
boleh blokir di `listen`.

```rupa
import http, spec from rupa

app = http.createServer()

app.get('/', _)                        # halaman otomatis: app/main.rp
app.get('/api', (req, res) => {         # handler eksplisit
  res.json({"ok": true})
})

app.listen(spec.settings.port,
           "Server run on http://{{spec.settings.host}}:{{spec.settings.port}}")
```

- **Method:** `app.get`, `app.post`, `app.put`, `app.patch`, `app.delete`,
  `app.head`, `app.options`. Path harus diawali `/`; slash penutup
  diabaikan (`/about/` = `/about`).
- **Route berparameter:** segmen `:nama` menangkap satu segmen path dan
  mengisinya ke `req.params.nama` (selalu string, belum di-decode):
  `app.get('/card/:id', (req, res) => { res.body = req.params.id })`.
  Beberapa param boleh dalam satu path (`/user/:name/post/:id`). Rute
  exact selalu menang atas pattern, lalu pattern dicoba sesuai urutan
  registrasi. Path yang hanya cocok dengan method lain tetap `405`.
- **Handler opsional:** `(req, res)`, `(req)`, atau `()` — param diisi
  sesuai jumlah yang dideklarasikan.
- **`_` (atau tanpa argumen ke-2):** rute halaman otomatis. File dicari
  relatif cwd: `/` → `app/main.rp`, `/about` → `app/about.rp` lalu
  `app/about/main.rp` lalu `app/about/index.rp`, `/a/b` → `app/a/b.rp`
  lalu `app/a/b/main.rp` lalu `app/a/b/index.rp`. Segmen `:param`
  dilewati saat mencari file, jadi `/card/:id` memakai `app/card.rp` lalu
  `app/card/main.rp`. Halaman dijalankan per request (simpan file = request
  berikutnya pakai versi baru) lalu `main` dipanggil.
- **Handler string — controller:** string merujuk file di `app/`.
  `app.get('/login', 'Login')` menjalankan `app/login.rp` (function
  `main`, atau `class main.construct`). `app.post('/login',
  'Login.handlerSubmit')` memanggil `handlerSubmit` pada object `main`
  atau fungsi top-level dengan nama itu. Nama modul memakai huruf pertama
  lowercase (`Login` → `app/login.rp`), dengan fallback `app/Login.rp`
  dan `app/login/main.rp`; path eksplisit (`'app/login.rp'`) juga
  diterima. Handler yang tidak ada di file → `500`.

  ```rupa
  // serve.rp
  app.get("/login", "Login")
  app.post("/login", "Login.handlerSubmit")
  ```

  ```rupa
  // app/login.rp
  pub class main {
    construct() {                 // GET /login
      return renderAll(resources.id.root, {
        content: resources.id.loginForm.html
      })
    }

    handlerSubmit() {             // POST /login
      result = renderAll(resources.id.loginResult, {
        name: req.form.name
      })
      return renderAll(resources.id.root, { content: result })
    }
  }
  ```
- **`app.listen(port, log?)`** memblokir seperti Node: bind dulu (error
  bind langsung muncul, termasuk port terpakai), cetak `log` bila diisi
  (string atau fungsi), lalu loop sampai proses berhenti. Karena itu
  baris setelah `listen` tidak akan jalan.
- **`http.createServer(listener)`** — listener menangani semua request
  yang tidak cocok dengan route.
- Route tidak ada → `404`; path ada tapi method lain → `405`.
- Body default app = `text/html; charset=utf-8`.

### `app.static(prefix, dir)` — file statis

Melayani file di bawah `dir` pada URL `prefix`. Dicoba setelah route tidak
cocok; pencarian rekursif ke subfolder, `..`/backslash ditolak, `Content-Type`
ditentukan dari ekstensi (html, css, js, json, svg, png, jpg, gif, ico, webp, woff,
woff2, txt). Prefix tanpa trailing slash (`/assets/` = `/assets`). Maksimal
8 mount per app; tidak ada direktori listing.

```rupa
app.static("/assets", "public")
// /assets/style.css → public/style.css
// /assets/img/logo.png → public/img/logo.png
```

### `app.notFound(handler)` — 404 kustom

Handler `(req, res)` dipanggil untuk path yang tidak cocok dengan route
maupun mount statis. Status awal tetap `404`; handler boleh mengisi
`res.body`, `res.status`, atau `return` string. `app.notFound(null)`
mengembalikan 404 bawaan.

```rupa
notFoundPage(req, res) {
  res.body = "<h1>Tidak ditemukan: " + req.path + "</h1>"
}

app.notFound(notFoundPage)
```

### Halaman: `app/main.rp`

```rupa
// app/main.rp
import resources as r, render from rupa.view

main() {
  render(r.id.card, "Hello " + req.path)
}
```

`main` tidak perlu di-import dari `serve.rp` — server memanggilnya per
request. Param `req, res` opsional: `main()`, `main(req)`, atau
`main(req, res)` semuanya sah; tanpa param, `req` dan `res` tetap
tersedia sebagai binding halaman. Body halaman diambil dari `res.body`,
dari string yang di-`return`, atau dari expression statement terakhir
(`render(...)`). Jadi kode di atas sah walau `main` tidak menulis
`res.body =` dan tidak bentrok dengan `main(): void` (yang hanya
melarang `return <nilai>`).

`app/main.rp` juga boleh berisi `class main` dengan `construct()`.
Runner memanggil `construct()` per request; `this` = instance dan
`req`/`res` tersedia seperti pada function main. Return string dari
`construct()` menjadi body halaman.

`main()` tetap jalan otomatis untuk eksekusi file biasa
(`rupa app/main.rp`) selama parameternya kosong.

### Form: `app.post("/")` + `req.form`

Daftarkan method POST ke halaman yang sama, lalu bedakan lewat
`req.method`. `req.form` sudah berisi field urlencoded yang di-decode:

```rupa
// serve.rp
app.get("/")
app.post("/")   // POST ke "/" juga menjalankan app/main.rp
```

```rupa
// app/main.rp
@unsafe:html   // render() di bawah menyuntik HTML dari renderHtml()
import resources as r, render, renderHtml from rupa.view

FormData {
  name: string
  message: string
}

pub class main: FormData {
  construct() {
    if req.method == "POST" {
      this.set({ name: req.form.name, message: req.form.message })
      return render(r.id.root, renderHtml("<p>Halo {{name}}</p>", {
        name: this.get("name")
      }))
    }
    // HTML statis lewat renderHtml (jalur template), bukan string di render().
    return render(r.id.root, renderHtml("<form method=\"POST\"><input name=\"name\"></form>", {}))
  }
}
```

`req.form` kosong pada GET (tidak ada body). Body JSON tetap di
`req.body` mentah; `req.form` hanya mengurai
`application/x-www-form-urlencoded`, bukan `multipart/form-data`.

Catatan: string literal Rupa melakukan interpolasi `{...}`, jadi template
`{{name}}` untuk `renderHtml` harus dirakit dari potongan brace
(`o = "{"`, `c = "}"`) atau di-escape (`\{\{name\}\}`) — menulis
`"<p>Halo {{name}}</p>"` langsung akan dievaluasi sebagai ekspresi.

### Konstanta ala Node

```rupa
http.METHODS            // ["GET", "HEAD", "POST", ...]
http.STATUS_CODES       // {"200": "OK", "404": "Not Found", ...}
http.maxHeaderSize      // batas header request (8192)
http.validateHeaderName("X-Server")   // true/false
http.validateHeaderValue("X-Server", "rupa")  // false bila ada CR/LF
```

`res.setHeader` memakai validasi yang sama: nama header tidak valid atau
nilai berisi CR/LF ditolak dengan error.

### Contoh handler lengkap

```rupa
import http from rupa

handler(req, res) {
  res.setHeader("X-Server", "rupa")

  if req.path == "/api/data":
    res.json({ status: "ok", data: [1, 2, 3] })
  else:
    res.body = "Welcome to Rupa HTTP Server!"

  return res
}

server = http.server(8080, handler)
```

## `http.stop(handle)`

Menghentikan server yang sedang berjalan.

```rupa
http.stop(server)
print("Server stopped")
```

## `fetch(url, config?)` — global (tanpa import)

Klien HTTP global ala `fetch` JavaScript. Berbeda dari `http.get`/`http.post`
yang mengembalikan string body, `fetch` mengembalikan async handle sehingga
dipakai dengan `await` dan menghasilkan objek Response (atau string error).

```rupa
res = await fetch("https://api.example.com/data", {
  headers: {"Accept": "application/json"},
  timeout: 5000
})
if res.ok {
  data = res.json()
  print(data)
} else {
  print("HTTP", res.status, res.statusText)
}
```

Config opsional: `method`, `headers`, `body`, `redirect`
(`"follow"`/`"manual"`/`"error"`), `timeout` (ms, `0` tanpa batas),
`maxRedirects`, dan `insecure`. Bila `body` diisi tanpa `method`, method
menjadi `POST`; body teks tanpa `Content-Type` memakai
`text/plain;charset=UTF-8`.

Response memiliki field `status`, `statusText`, `ok`, `url`, `redirected`,
`headers`, dan `body`, serta method `text()`, `json()`,
`headers.get(name)`, dan `headers.has(name)`. Lookup header tidak peka
huruf besar/kecil. Status non-2xx tetap Response dengan `ok = false`; error
jaringan/validasi/timeout menjadi string setelah `await`. Detail lengkap
ada di [builtins](../../syntax/builtins.md#fetchurl-config).

Global `fetch` membutuhkan executable `curl` di `PATH` dan belum tersedia
di target WASM (gunakan `netFetch` di host WASM).

## `http.request(method, url, data?)`

Melakukan HTTP request. Method: `"GET"`, `"POST"`, `"PUT"`, `"DELETE"`.

```rupa
import http from rupa

// GET request
response = http.request("GET", "https://api.example.com/data")
print(response)

// POST request
response = http.request("POST", "https://api.example.com/data", "name=Rupa")
print(response)
```

## `http.get(url)`

Shortcut untuk GET request.

```rupa
response = http.get("https://api.example.com/data")
print(response)
```

## `http.post(url, data)`

Shortcut untuk POST request.

```rupa
response = http.post("https://api.example.com/data", "name=Rupa")
print(response)
```

## Contoh: HTTP Server Sederhana

```rupa
import http from rupa
import thread from rupa

// Start server
server = http.server(8080)
print("Server running on http://localhost:8080")

// Keep server running
thread.sleep(5000)

// Stop server
http.stop(server)
print("Server stopped")
```

## Contoh: HTTP Client

```rupa
import http from rupa

// Fetch data from API
response = http.get("https://jsonplaceholder.typicode.com/todos/1")
print(response)

// Send data
response = http.post("https://jsonplaceholder.typicode.com/posts", "title=foo&body=bar&userId=1")
print(response)
```

## Catatan

- Server berjalan di background thread
- Client `http.*` menggunakan `curl` atau `wget`; global `fetch` membutuhkan `curl` (harus terinstall)
- Response `http.*` berupa string (body response); `fetch` mengembalikan objek Response lewat `await`
- Timeout default: 30 detik
