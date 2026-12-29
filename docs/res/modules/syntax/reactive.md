# Reactive

Package `rupa.reactive` menyediakan primitif reaktif sinkron untuk state
aplikasi. Referensi ini mencocokkan implementasi di
`modules/reactive/reactive.rp`.

```rupa
import signal, computed, effect, batch, scope, untrack, resource, onCleanup from rupa.reactive
```

## `signal(initial)`

Membuat sumber nilai reaktif. Mengembalikan handle:

| Method | Deskripsi |
|---|---|
| `get()` | Membaca nilai; mencatat dependency bila sedang di dalam `computed`/`effect` |
| `set(next)` | Mengubah nilai bila `next != nilai lama`, lalu memberi tahu subscriber |
| `update(fn)` | `set(fn(nilai lama))` |

Nilai awal boleh tipe apa pun. Perbandingan perubahan memakai `==` Rupa.

```rupa
count = signal(0)
count.set(2)
count.update((v) => v + 1)   // 3
```

## `computed(fn)`

Nilai turunan lazy. `computed` hanya menghitung saat `get()` dipanggil
dan cache-nya sudah `dirty`. Dependency lama dilepas sebelum menghitung
ulang, sehingga cabang yang tidak lagi dibaca tidak memicu perhitungan.

```rupa
doubled = computed(() => count.get() * 2)
println(doubled.get())
```

Object hasil mengembalikan `{ get() }`.

## `effect(fn)`

Menjalankan `fn` sekali saat dibuat, lalu menjalankannya ulang saat
signal/computed yang dibaca berubah. Mengembalikan `dispose()` untuk
melepas langganan.

```rupa
stop = effect(() => {
  println("count=%d", count.get())
})
stop()
```

- Effect yang dibuat di dalam effect/scope lain dimiliki oleh induknya.
- Saat effect induk berjalan ulang, semua effect anak dari run sebelumnya
  di-dispose lalu dibuat ulang.
- `dispose()` idempoten dan ikut membuang effect anak.
- `fn` tidak menerima argumen; gunakan `dispose()` manual atau `scope`
  untuk mengelompokkan.

## `onCleanup(fn)`

Mendaftarkan fungsi pembersihan (listener host, timer, request, ...) ke
owner aktif: effect atau scope. `fn` dipanggil saat effect pemilik
berjalan ulang atau owner di-dispose. Mengembalikan `fn`.

```rupa
effect(() => {
  handler = (e) => println(e.type)
  dom.on("@btn", "click", handler)
  onCleanup(() => dom.off("@btn", "click", handler))
})
```

`dom.bindValue` dan `dom.bindChecked` memakai mekanisme ini agar listener
form ikut dilepas saat scope/effect unmount.

## `batch(fn)`

Menunda flush effect sampai `fn` selesai dan mengembalikan hasil `fn`.
Batch bersarang didukung; flush hanya dilakukan saat kedalaman batch luar
kembali ke nol.

```rupa
batch(() => {
  count.set(1)
  count.set(2)
})
```

## `scope(fn)`

Menjalankan `fn` dan memiliki semua effect yang dibuat di dalamnya
(termasuk scope bersarang). Mengembalikan satu `dispose()` untuk
membersihkan semuanya.

```rupa
dispose = scope(() => {
  effect(() => println("a=%d", a.get()))
})
dispose()
```

## `untrack(fn)`

Menjalankan `fn` tanpa mencatat dependency ke tracker aktif, lalu
mengembalikan hasilnya. Berguna untuk membaca nilai di dalam effect tanpa
membuat effect ikut jalan ulang.

## `resource(load)`

Menjalankan `load` lewat `async` dan mengembalikan object:

| Field | Arti |
|---|---|
| `loading` | signal boolean; `true` selama pemuatan |
| `data` | signal hasil `handle.data` saat status `SUCCESS` |
| `error` | signal `handle.error` saat status bukan `SUCCESS` |
| `refetch()` | Jalankan ulang `load` dan perbarui signal |

Karena `async` di Rupa dievaluasi eager, `refetch()` selesai sebelum
kembali. Error interpreter di dalam `load` tidak ditangkap oleh `async`.

## Batas

- Flush sinkron di akhir `set`/`batch`; belum ada scheduler microtask.
- `onCleanup` hanya berjalan bila ada owner aktif (di dalam `effect` atau
  `scope`); di luar owner, `fn` dikembalikan tanpa didaftarkan.
- Belum ada deep equality khusus.
- Belum di-link ke WASM karena import package `rupa.*` masih lewat
  `IR_INTERP`; lihat [Reactive](../../syntax/reactive.md) untuk model
  eksekusinya.
