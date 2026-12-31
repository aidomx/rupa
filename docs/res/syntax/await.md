# Await

`await` membuka hasil fungsi `: promise` (atau handle `async`) menjadi
nilai datanya. Promise Rupa dievaluasi eager, jadi `await` tidak menunda
eksekusi — ia hanya mengambil `data` dari handle yang sudah final.

## Syntax

```rupa
await <expression>
(await <expression>){loader, timeout}
(await <expression>){loader() { ... }, timeout}
(await <expression>){loader(resolve, reject) { ... }, timeout}
```

`await` adalah prefix expression: operand-nya rantai postfix penuh
(member/call/subscript), berhenti di operator biner pertama.

- `await db.getUser()` berarti `await (db.getUser())`
- `await value != null` berarti `(await value) != null`
- `(await h).status` membaca field dari hasil await

Blok opsi `{loader, timeout}` opsional:

- `loader` — identifier fungsi yang sudah dideklarasikan, atau deklarasi
  inline `loader() { ... }`;
- `timeout` — angka literal atau identifier variabel angka.

Loader dipanggil dua kali: fase `AWAIT` sebelum ekspresi dievaluasi, lalu
`SUCCESS`/`ERROR` setelah selesai (atau timeout terlampaui). Di dalam
loader, `this` adalah handle fase tersebut.

Loader boleh mendeklarasikan dua parameter: `loader(resolve, reject) { ... }`.
Parameter pertama diikat ke fungsi `resolve(nilai)` (hasil menjadi SUCCESS),
parameter kedua ke `reject(error)` (hasil menjadi ERROR). Keduanya hanya
berpengaruh pada panggilan fase akhir; panggilan fase `AWAIT` mengabaikannya.
Bila loader tidak memanggil keduanya, hasil ditentukan otomatis dari handle
seperti biasa. Karena loader sudah bisa memilih hasil, tidak diperlukan
`then`/chaining.

## Contoh

Fungsi async dideklarasikan dengan return type `promise` atau keyword
`async` (gula yang sama):

```rupa
getData(): promise {
  return [1, 2, 3]
}

async getData() {
  return [1, 2, 3]
}

handle = getData()        # {status: SUCCESS, data: [...], error: undefined}
data = await getData()    # [1, 2, 3]
println(await getData())  # [1, 2, 3]
```

Dengan loader dan timeout:

```rupa
trace() {
  if this.status == AWAIT:
    print("loading...\n")
  else:
    print(this.status, this.data, "\n")
}

data = (await getData()){trace, 5000}

inline = (await getData()){loader() {
  print(this.status, "\n")
}, 5000}

// resolve/reject: loader memilih hasil akhir sendiri.
data = (await getData()){loader(resolve, reject) {
  if this.status == SUCCESS: resolve(this.data)
  if this.status == ERROR: reject(this.error)
}, 3000}
```

Bentuk lama (handle `async` eksplisit) tetap didukung:

```rupa
users = async dbtest.getUser()
handle = await users        # data-nya, bukan handle
raw = users                 # handle: users.status / users.data
```

## Method `.promise(handler, timeout?)`

`nilai.promise(handler, timeout?)` memanggil `handler` dengan `this` berisi
handle `{status, data, error}`. Nilai biasa (string, angka, array) dibungkus
handle `SUCCESS` lebih dulu. Parameter `resolve`/`reject` pada handler memilih
hasil akhir. Timeout (ms) opsional membatasi lama pemanggilan handler; bila
terlampaui hasilnya `"Request timed out"`.

```rupa
res.promise((resolve, reject) => {
  if this.status == SUCCESS: resolve(this.data)
}, 5000)
```

Method ini didukung di interpreter (dan backend C lewat trampoline
interpreter); backend WASM belum.

## Penjelasan

`await <expr>` mengevaluasi `<expr>` lalu:

- jika hasilnya handle `{status, data, error}` → mengembalikan `data`
  (atau `error` bila status `ERROR`);
- jika hasilnya nilai biasa → mengembalikan nilai itu apa adanya.

Handle tetap bisa dibaca tanpa `await` lewat call fungsi `: promise`
(`p = getData()`, lalu `p.status`, `p.data`, `p.error`).

Error runtime di dalam fungsi promise (mis. `ReferenceError`) ditangkap
menjadi `status: ERROR` dengan pesan di `error`; program lanjut dan
daemon error tidak dicetak sebagai fatal.

Timeout pada `(await ...){loader, timeout}` mengukur durasi evaluasi
request. Request blocking (loop, I/O) bisa melewati batas dan menghasilkan
`ERROR` berisi `"Request timed out"`. Belum ada scheduler atau konkurensi:
seluruh promise tetap dievaluasi eager.
