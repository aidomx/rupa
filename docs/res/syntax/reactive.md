# Reactive

Primitif reaktif Rupa tersedia lewat package `rupa.reactive`:
`signal`, `computed`, `effect`, `batch`, `scope`, `untrack`, `resource`,
dan `onCleanup`. API ini sinkron dan berjalan di interpreter serta backend
native; link ke target WASM belum ada (lihat [Batas](#batas-saat-ini)).

```rupa
import signal, computed, effect, batch from rupa.reactive
```

Referensi fungsi lengkap ada di
[Modules — reactive](../modules/syntax/reactive.md).

## signal dan computed

`signal(awal)` mengembalikan handle `{ get(), set(v), update(fn) }`.
`computed(fn)` menghitung turunan secara lazy dan mencatat dependency
yang benar-benar dibaca pada evaluasi terakhir:

```rupa
count = signal(1)
doubled = computed(() => count.get() * 2)

println(doubled.get())   // 2
count.set(3)
println(doubled.get())   // 6
```

`set` dengan nilai yang sama (`==`) tidak memberi tahu subscriber.
Perbandingan memakai `==` bahasa Rupa, jadi object dibandingkan secara
struktural.

## effect dan pembersihan

`effect(fn)` langsung menjalankan `fn` sekali, mencatat signal/computed
yang dibaca, lalu menjalankannya ulang setiap dependency berubah.
Nilai kembaliannya adalah fungsi `dispose()`:

```rupa
state = { runs: 0 }
stop = effect(() => {
  state.runs = state.runs + 1
  count.get()
})

count.set(4)
stop()
count.set(5)    // effect tidak jalan lagi
```

Effect dapat bersarang. Effect induk memiliki effect anak yang dibuat di
dalamnya: saat induk dijalankan ulang, anak lama dibuang lebih dulu, dan
`dispose()` induk ikut mematikan seluruh anak.

`scope(fn)` mengumpulkan semua effect yang dibuat di dalam `fn` (termasuk
scope bersarang) dan mengembalikan satu fungsi `dispose()`.

`onCleanup(fn)` mendaftarkan pembersihan lain (mis. listener host) ke
owner aktif (effect atau scope), sehingga ikut berjalan saat re-run atau
`dispose()`. Binding form `dom.bindValue`/`dom.bindChecked` memakai ini
untuk melepas listener.

## batch dan untrack

`batch(fn)` menunda flush sampai blok selesai, sehingga beberapa `set`
hanya memicu satu kali run effect. Batch bersarang didukung; flush hanya
terjadi saat kedalaman kembali ke nol.

```rupa
batch(() => {
  count.set(1)
  count.set(2)
})              // effect yang membaca count hanya jalan sekali
```

`untrack(fn)` membaca signal di dalam `fn` tanpa mencatat dependency.
Gunakan ini untuk nilai yang tidak boleh memicu efek berjalan ulang.

## resource

`resource(load)` menjalankan `load` lewat `async` dan menyediakan
`{ loading, data, error, refetch() }`. Handle `loading`, `data`, dan
`error` adalah signal. Karena semantik `async` Rupa dievaluasi eager,
`refetch()` selesai sebelum kembali; `loading` bernilai `true` selama
pemuatan berlangsung.

## Penjadwalan

Perubahan diproses dua fase:

1. **invalidasi** — semua `computed` hilir ditandai `dirty` dan effect
   terdampak dimasukkan antrean;
2. **flush** — effect diantrean dijalankan sekali dengan nilai segar.

Flush berjalan sinkron di akhir `set`/`batch` (belum ada scheduler
microtask atau frame browser). Effect yang mengubah signal lain ikut
selesai dalam loop flush yang sama.

## Batas saat ini

- Hanya sinkron: belum ada penjadwalan microtask/frame.
- Belum ada deep equality khusus; `==` struktural dipakai untuk object.
- Cleanup dari nilai balik callback effect belum didukung (gunakan
  `dispose()` atau `scope()`).
- Package belum bisa di-link ke WASM karena import package `rupa.*` masih
  lewat `IR_INTERP`; saat ini dipakai di interpreter dan backend native.
