# Process

Modul `process` menyediakan informasi tentang proses Rupa yang sedang
berjalan: versi runtime, platform, argumen program, direktori kerja,
environment, dan pemakaian memori. Modul ini native (C), jadi tersedia
identik di interpreter, mesin IR, dan binary hasil `-o`.

```rupa
import process from rupa
```

## Properti

| Properti | Tipe | Contoh | Keterangan |
|---|---|---|---|
| `process.version` | string | `"1.0"` | Versi Rupa (`RUPA_VERSION`). |
| `process.platform` | string | `linux`, `darwin`, `windows` | Platform build. |
| `process.arch` | string | `x64`, `arm64`, `x86`, `arm` | Arsitektur CPU. |
| `process.pid` | number | `25514` | PID proses saat ini. |

```rupa
println("rupa %s di %s/%s (pid %d)",
  process.version, process.platform, process.arch, process.pid)
// rupa 1.0 di linux/arm64 (pid 25514)
```

## `process.args()`

Mengembalikan argumen program sebagai **array string** — sama persis
dengan `RUPA_ARGS`. Argumen diambil dari token setelah `-`, setelah
`-e --`, atau setelah nama file. Rincian pemetaan token ada di
`maps/cli.md` pada repo utama.

```bash
./bin/rupa app.rp 2000 -3
```

```rupa
args = process.args()
println(len(args))   // 2
println(args[0])     // 2000
println(args[1])     // -3
println(type(args[0])) // string
```

Karena selalu string, konversi sendiri bila butuh angka:

```rupa
n = toNumber(process.args()[0])
```

Tanpa argumen program, hasilnya array kosong. Untuk `-e <code>` tidak
ada mekanisme argumen program; gunakan `-e --` atau file.

## `process.cwd()`

Direktori kerja proses saat ini.

```rupa
println(process.cwd())
// /home/user/project
```

Gagal membaca direktori (mis. sudah dihapus) menghasilkan error
`process.cwd() failed`.

## `process.env(name)`

Nilai environment variable, atau `null` bila tidak ada.

```rupa
println(process.env("HOME"))
// /home/user

println(process.env("TIDAK_ADA"))
// undefined (nilai null)
```

Nama wajib string; selain itu error
`process.env() expects a string name`.

## `process.memoryUsage()`

Object berisi pemakaian memori dalam **byte**:

| Field | Sumber | Keterangan |
|---|---|---|
| `rss` | `/proc/self/statm` (Linux) | Resident set size. |
| `heapUsed` | `mallinfo2().uordblks` (glibc) | Heap yang sedang dipakai. |
| `heapTotal` | sama dengan `heapUsed` | Belum ada reservasi terpisah. |
| `external` | `0` | Belum ada akuntansi buffer native. |

```rupa
m = process.memoryUsage()
println("%.1f MB", m.heapUsed / 1048576.0)
```

Catatan: `heapUsed` mengukur heap **malloc**, bukan arena GC Rupa;
angka ini informatif dan tidak sebanding langsung dengan `heapUsed`
Node/V8.

## `process.uptime()`

Detik sejak proses mulai, memakai `CLOCK_MONOTONIC` (tidak terpengaruh
perubahan jam sistem). Hasilnya `decimal`.

```rupa
start = process.uptime()
// ... pekerjaan ...
println("berjalan %.2f detik", process.uptime() - start)
```

Untuk mengukur durasi pendek, pakai [`perf`](perf.md) (presisi
milidetik desimal).

## `process.exit(code)`

Flush `stdout`/`stderr` lalu keluar dengan kode tertentu. Default `0`.

```rupa
if gagal:
  println("Render tidak bersih")
  process.exit(1)
```

## Ringkasan

| Anggota | Parameter | Return |
|---|---|---|
| `version` | – | string |
| `platform` | – | string |
| `arch` | – | string |
| `pid` | – | number |
| `args()` | – | array string |
| `cwd()` | – | string |
| `env(name)` | string | string / null |
| `memoryUsage()` | – | object `{rss, heapUsed, heapTotal, external}` |
| `uptime()` | – | decimal (detik) |
| `exit(code)` | number | – (menghentikan proses) |

## Contoh: header laporan

```rupa
import process from rupa

args = process.args()
n = 2000
if len(args) >= 1 {
  n = toNumber(args[0])
}

println("rupa     : v" + process.version + "  n=" + toString(n))
println("platform : " + process.platform + "/" + process.arch)
println("cwd      : " + process.cwd())
```

Dipakai `experiment/bench_render.rp` supaya header-nya setara dengan
`experiment/node_bench.js` (lihat `maps/bench.md`).
