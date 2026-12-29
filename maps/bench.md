# Map: Bench View Engine (Rupa vs Node)

Peta alur benchmark view engine yang dipakai untuk membandingkan Rupa
dengan baseline Node.js pada pekerjaan yang sama: parse template `.rpx`,
render dokumen, escape HTML, dan cache. Tujuannya bukan angka absolut,
melainkan **paritas output** — hash HTML kedua runtime harus identik
sebelum angka waktu boleh dibandingkan.

## 1. Alur besar

```text
experiment/bench_render.rp                 experiment/node_bench.js
   ├─ import fs, strings, crypto,             ├─ fs/path/crypto (Node API)
   │   process, perf from rupa                ├─ performance.now()
   ├─ import renderHtml, renderAll,           ├─ parser .rpx idiomatik
   │   resources from rupa.view               │   (satu pass, parts + join,
   ├─ n, template dari process.args()         │    scope prototype chain)
   ├─ data slot yang sama                     ├─ data slot yang sama
   ├─ renderHtml(tpl, slots) → HTML           ├─ renderHtml(tpl, slots)
   ├─ crypto.sha256(html)[0..16]              ├─ createHash('sha256')
   ├─ strings.charCount(tpl/HTML)             ├─ String.length (karakter)
   ├─ perf.now() + best-of-5 + median         ├─ performance.now() + best-of-5
   └─ format output (header/stage/heap)       └─ format output yang sama
                    │                                   │
                    └──────────► diff baris-per-baris ◄─┘
                                   (sha + bytes harus sama)
```

Stage yang diukur (label di output):

| Label | Yang diukur |
|---|---|
| `parse-only` | parse template tanpa cache (`parseFresh` / parser Node), tanpa render |
| `render-only` | `renderAll(els[0])` atas elemen terluar — pipeline modul Rupa (parse + render per elemen) |
| `renderHtml` | parse ulang + render penuh setiap panggilan (jalur native `rupa.rpx`) |
| `renderHtml-cache` | parse sekali, render berulang kali |
| `full rate` | `n × 1000 / renderHtml_best` (render/detik) |
| `heap` | `process.memoryUsage().heapUsed` sebelum vs sesudah (MB) |

## 2. Aturan paritas

| Aspek | Aturan | Alasan |
|---|---|---|
| Template & data | Kedua sisi memakai file `.rpx` dan slot yang sama; default `examples/web/res/pages/landing.rpx` | Perbandingan harus pekerjaan identik. |
| Escape | `{{path}}` escape otomatis, `{{{path}}}` raw, `\{{` literal | Parser Node harus meniru semua direktif engine. |
| Direktif | `repeat`, `if`/`if="!path"`, scope item + `@index/@first/@last`, parent scope | Kalau tidak, output berbeda dan hash tidak cocok. |
| Ukuran | Rupa memakai `strings.charCount()`, Node memakai `.length` | `.length` Rupa = byte; Node = karakter, jadi tidak sebanding untuk teks UTF-8. |
| Waktu | `perf.now()` (monotonic, ms desimal) vs `performance.now()` | `datetime.nowMs()` tidak cukup presisi. |
| Heap | `process.memoryUsage().heapUsed` di kedua sisi | Kolom informatif; definisi heap beda, tidak untuk klaim "lebih hemat". |
| Statistik | best-of-5 + median, bukan satu run | GC/n kecil membuat satu run tidak stabil. |

## 3. Titik keputusan

| Lokasi | Keputusan |
|---|---|
| `experiment/bench_render.rp` | Ambil `n`/template dari `process.args()`, jalankan stage, cetak format baku. |
| `experiment/node_bench.js` | Parser `.rpx` + semantik render yang setara; CLI `[n] [template] --dump`. |
| `modules/view/render.rp` | Wrapper tipis → `rupa.rpx` native (`render`, `renderAll`, `renderDocument`, `renderHtml`). |
| `bade/src/rpx.c` | Implementasi native: buffer kerja `malloc/free`, hasil akhir string GC. |
| `modules/view/resources.rp` | `scanHtml` + `matchClose` depth-aware (elemen bersarang tidak terpotong). |
| `bade/src/perf.c` | `perf.now()` / `perf.elapsed()` untuk pengukuran. |
| `bade/src/process.c` | `args()`, `cwd()`, `version`, `memoryUsage()`. |
| `bade/src/string.c` | `strings.charCount()` (menghitung karakter, bukan byte). |

## 4. Snapshot hasil (2026-12-12, n=2000, landing.rpx)

Mesin-spesifik; jangan dipakai sebagai klaim universal.

`parse-only` kini mengukur parse **tanpa cache** (`parseFresh`) agar
setara parser Node yang juga mem-parse ulang tiap panggilan; angka lama
9.87 µs berasal dari cache hit dan tidak sebanding. `parseFresh`
memadatkan entri/key/string kecil tiap elemen ke satu blok GC, sehingga
biaya alokasi turun ~3x.

| Stage | Rupa | Node |
|---|---|---|
| `parse-only` | 68 µs/render | 219 µs/render |
| `render-only` | 25 µs/render | 457 µs/render |
| `renderHtml` | 124 µs/render | 941 µs/render |
| `renderHtml-cache` | 37 µs/render | 438 µs/render |
| `full rate` | 8 059 render/s | 1 062 render/s |

`renderHtml-api` (jalur publik `rupa.view`, Rupa-only): 42 µs/render.
Sort `measure()` juga diperbaiki (`rev` dengan kondisi gabungan tidak
menjalankan body), jadi angka best-of-5 di atas benar-benar minimum.

Heap: Rupa `28.8 → 24.9 MB`, Node `6.0 → 9.7 MB` (estimasi titik
terendah setelah beberapa putaran `parseFresh`, lihat `forceGc` di
bench). Paritas output: sha256 `2a8324d0cefb7c3f`, `braces: clean`, bytes
`2998 -> 4989` di kedua sisi.

## 5. Build & verifikasi

```bash
satria -w -j4

# Rupa
./bin/rupa experiment/bench_render.rp            # n=2000
./bin/rupa experiment/bench_render.rp 200        # n=200
./bin/rupa experiment/bench_render.rp 200 /path/tpl.rpx

# Node
node experiment/node_bench.js
node experiment/node_bench.js 2000 --dump

# Bandingkan header (template/bytes/sha/braces), bukan hanya waktu
diff <(./bin/rupa experiment/bench_render.rp 200 | head -5) \
     <(node experiment/node_bench.js 200 | head -5)
```

Bench keluar dengan status `1` bila masih ada `{{` tersisa di HTML —
artinya parser/render tidak bersih dan angka tidak boleh dibandingkan.

## 6. Batas yang masih ada

- Angka bergantung mesin, build, dan beban; hanya bermakna sebagai
  perbandingan relatif pada mesin yang sama.
- `n` kecil tidak stabil karena GC; gunakan best-of-5/median dan n besar.
- `heapUsed` Rupa (mallinfo2) vs Node (V8 heap) tidak sekelas; jangan
  menyimpulkan efisiensi memori dari kolom ini.
- `render-only` memakai pipeline modul Rupa (parse `scanHtml` + render
  per elemen), sedangkan `renderHtml` jalur native — keduanya bukan
  pekerjaan yang identik, jadi jangan dibandingkan satu sama lain.
- Benchmark single-thread; tidak mengukur konkurensi/HTTP.
