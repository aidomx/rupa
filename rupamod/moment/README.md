# Moment (Rupa)

`moment` adalah pustaka waktu yang ditulis ulang dengan bahasa **Rupa**.
Pustaka ini mengubah tanggal/waktu menjadi label waktu berlalu (mis.
`5 jam yang lalu`), umur (`35 tahun`), hitung mundur, status kedaluwarsa, dan
jadwal — tanpa JavaScript, Node.js, npm, maupun bundler.

- Bahasa: Rupa (`.rp`)
- Label bahasa: `id-ID` (bawaan) dan `en-US`
- Format tanggal utama: `M/D/YYYY, HH:MM:SS` (contoh `8/18/1991, 05:30:30`),
  juga `YYYY-MM-DD HH:MM:SS`, `YYYY-MM-DD`, dan timestamp milidetik.

## Struktur

```
index.rp                  pintu masuk package (export class + helper)
src/memories.rp          class Moment
src/helpers.rp            ref/create/getTimeAgo/getBirthday/getExpired/getSchedule/getCountdown
src/dateParser.rp         parser tanggal lokal -> epoch milidetik
src/defaultFormater.rp    formatter timestamp numerik -> string tanggal
src/util.rp               floorDiv, parseZoneOffset
src/languages/            pesan id_ID, en_US, messages, deteksi bahasa
tests/*.rp                test Rupa (rupa exec)
```

## Import

Modul ini tinggal di `rupamod/moment` dan dikemas ke arsip modul Rupa.

```rupa
import Moment, ref, getTimeAgo, getBirthday, getExpired, getSchedule, getCountdown from rupa.moment
```

Atau ambil namespace package:

```rupa
import * as moment from rupa.moment
println(moment.getTimeAgo({ datetime: 1600000000000, language: "id-ID" }))
```

## Mulai cepat (class `Moment`)

```rupa
import Moment from ./moment

moment = new Moment()
moment.set("isDebug", false)
moment.set("datetime", "8/18/1991, 05:30:30")
moment.set("language", "id-ID") // atau "en-US"
moment.set("locale", { timeZone: "Asia/Jakarta", hour12: false })

println("Umur: " + moment.timeAgo("birthday"))   // 35 tahun
println("Sudah " + toString(moment.delta("month")) + " bulan berlalu")
```

Konstruktor juga menerima opsi:

```rupa
moment = new Moment({ datetime: "12/7/2020, 16:11:00", language: "en-US" })
println(moment.timeAgo("timeAgo")) // 6 year ago
```

Argumen kedua konstruktor adalah `isDebug`:

```rupa
moment = new Moment({ datetime: "12/7/2020, 16:11:00" }, true)
```

Karena Rupa belum memiliki parameter opsional, argumen yang biasanya opsional
disediakan eksplisit:

- `timeAgo("")` atau `timeAgo("timeAgo")` untuk waktu berlalu,
  `timeAgo("birthday")` untuk umur.
- `delta("")` untuk selisih milidetik mentah,
  `delta("second"|"minute"|"hour"|"day"|"month"|"year")` untuk satuan tertentu.
- `timeAgoWithSuffix(prefix, suffix)` untuk label kustom per komponen.

## Tanggal yang didukung

String tanggal dibaca sebagai **waktu lokal sistem** (zona waktu diambil dari
`datetime.format(..., "%z")`). Contoh format:

```rupa
"8/18/1991, 05:30:30"
"12/7/2020, 16:11:00"
"2020-09-13 19:26:40"
"2020-09-13"
```

Selain string, properti `datetime` boleh berupa timestamp epoch milidetik
(`number`), misalnya `datetime.nowMs()`. Tanggal tidak valid akan menghasilkan
`null` pada operasi yang membaca waktu.

## API class `Moment`

| Metode | Keterangan |
|---|---|
| `set(name, value)` | Mengatur properti (`datetime`, `language`, `locale`, `isDebug`, dll). Mengembalikan `value`. |
| `get(name)` | Mengambil properti. |
| `timeAgo(prefix)` | `""`/`"timeAgo"` = waktu berlalu; `"birthday"` = umur. |
| `timeAgoWithSuffix(prefix, suffix)` | Seperti `timeAgo`, dengan objek kunci `y,m,d,w,h,i,s,n` untuk label kustom. |
| `delta(kind)` | Selisih sekarang terhadap `datetime`; `""` = ms, atau unit `second/minute/hour/day/month/year`. |
| `countdown()` | Objek `{ day, hour, minute, second, distance }`. `distance` negatif bila sudah lewat. |
| `expired(period)` | `true` bila batas waktu periode sudah terlewati. `period` boleh satu unit, daftar dipisah `|`, atau array. |
| `schedule(period)` | `true` bila sekarang sudah masuk jendela periode sebelum/sesudah `datetime`. Untuk daftar `|`, unit terakhir yang dipakai. |
| `timeListAgo(name)` | Nilai milidetik unit (`second`, `minute`, `hour`, `day`, `week`, `month`, `year`, juga bentuk `"in <unit>"`). |

Contoh:

```rupa
moment.set("datetime", "2/4/2021, 22:29:00")

println(toString(moment.expired("in day")))                 // true/false
println(toString(moment.expired("year|month|day|hour|minute|second")))
println(toString(moment.schedule("year|month|day|hour|minute|second")))

cd = moment.countdown()
println(toString(cd.day) + " hari " + toString(cd.hour) + " jam")
```

Label kustom:

```rupa
moment.set("language", "id-ID")
println(moment.timeAgoWithSuffix("timeAgo", { h: "jam berlalu" }))
// 5 jam berlalu
```

## Helper cepat

```rupa
import datetime from rupa
import ref, create, getMoment, getTimeAgo, getBirthday, getExpired, getSchedule, getCountdown from ./moment

opts = { datetime: "12/7/2020, 16:11:00", language: "id-ID" }

println(getTimeAgo(opts))          // 6 tahun yang lalu
println(getBirthday(opts))         // 6 tahun
println(getMoment(opts, "timeAgo"))
println(toString(getExpired(opts)))
println(toString(getSchedule(opts)))

cd = getCountdown({ datetime: datetime.nowMs() + 60000, language: "id-ID" })
println(toString(cd.second))

m1 = ref({ datetime: "12/7/2020, 16:11:00" }, false)
m2 = create({ datetime: "12/7/2020, 16:11:00", language: "en-US" })
```

> `getMoment(options, prefix)` memerlukan argumen `prefix`; gunakan `""`
> atau `"timeAgo"` untuk perilaku bawaan.

## Test

Jalankan dari direktori ini (memakai binary Rupa dari repo induk):

```sh
../../bin/rupa exec tests/dateParser.rp
../../bin/rupa exec tests/languages.rp
../../bin/rupa exec tests/moment.rp
../../bin/rupa exec tests/countdown.rp
../../bin/rupa exec tests/expired.rp
../../bin/rupa exec tests/schedule.rp
../../bin/rupa exec tests/helpers.rp
```

Atau satu perintah:

```sh
for f in tests/*.rp; do ../../bin/rupa exec "$f" || exit 1; done
```

## Catatan perubahan

Versi ini menggantikan implementasi JavaScript lama. Seluruh logika, parser
tanggal, label bahasa, test, dan dokumentasi kini berada dalam file Rupa.
`LICENSE` tetap dipertahankan.
