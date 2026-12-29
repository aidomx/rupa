# Perf

Modul `perf` menyediakan pengukuran waktu resolusi tinggi untuk
benchmark: `perf.now()` dan `perf.elapsed(t)`. Modul ini native (C) dan
memakai `CLOCK_MONOTONIC`, sehingga tidak terpengaruh perubahan jam
sistem.

```rupa
import perf from rupa
```

## `perf.now()`

Milidetik (`decimal`) sejak titik acuan monotonic. Nilainya besar dan
tidak bermakna sendiri — selalu pakai selisih.

```rupa
start = perf.now()
// ... pekerjaan ...
println("selesai dalam %.2f ms", perf.now() - start)
```

## `perf.elapsed(t)`

Selisih milidetik sejak `t` (hasil `perf.now()` sebelumnya).

```rupa
start = perf.now()
work()
println("%.3f ms", perf.elapsed(start))
```

Argumen wajib number/decimal; selain itu error
`perf.elapsed() expects a perf.now() value`.

## Kenapa tidak pakai datetime?

| | `perf.now()` | `datetime.nowMs()` |
|---|---|---|
| Clock | `CLOCK_MONOTONIC` | `REALTIME` |
| Presisi | milidetik desimal | milidetik bulat |
| Aman untuk benchmark | ya (tidak lompat saat jam diubah) | tidak |

Untuk render di bawah 1 ms, selisih `datetime.nowMs()` sering `0`.

## Contoh: best-of-5 dan median

Pola yang dipakai `experiment/bench_render.rp`:

```rupa
import perf from rupa

times = []
i = 0
while i < 5 {
  start = perf.now()
  renderHtml(tpl, slots)
  times.push(perf.now() - start)
  i = i + 1
}

best = times[0]
j = 1
while j < len(times) {
  if times[j] < best { best = times[j] }
  j = j + 1
}

println("best %.2f ms", best)
```

Best-of-5 dipakai karena satu run bisa terpengaruh GC atau beban mesin;
median/best lebih stabil daripada rata-rata satu kali jalan.

## Ringkasan

| Fungsi | Parameter | Return |
|---|---|---|
| `now()` | – | decimal (milidetik, monotonic) |
| `elapsed(t)` | decimal/number dari `now()` | decimal (milidetik) |

## Batas

- Tidak ada timer/interval — hanya pembacaan waktu.
- Resolusi bergantung platform (umumnya mikrodetik atau lebih baik).
- Untuk durasi panjang, `process.uptime()` (detik) lebih mudah dibaca.
