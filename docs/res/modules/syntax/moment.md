# Moment Module

Module `moment` menyediakan pustaka waktu yang ditulis dalam Rupa.
Module ini tinggal di `modules/moment` (dipindahkan dari `experiment/moment`).

```rupa
import Moment, ref, create, getTimeAgo from rupa.moment
```

## Class `Moment`

```rupa
m = new Moment({ datetime: 1600000000000, language: "en-US" })
println(m.timeAgo(""))            // waktu berlalu
println(m.delta("day"))           // selisih dalam hari
cd = m.countdown()                // { day, hour, minute, second, distance }
```

Argumen kedua konstruktor adalah `isDebug`:

```rupa
m = new Moment({ datetime: "12/7/2020, 16:11:00" }, true)
```

Karena Rupa belum punya parameter opsional, argumen opsional ditulis
eksplisit.

| Metode | Keterangan |
|---|---|
| `set(name, value)` | Mengatur properti (`datetime`, `language`, `locale`, `isDebug`, dll). |
| `get(name)` | Mengambil properti. |
| `timeAgo(prefix)` | `""`/`"timeAgo"` = waktu berlalu; `"birthday"` = umur. |
| `timeAgoWithSuffix(prefix, suffix)` | Seperti `timeAgo`, dengan label kustom `{ y, m, d, w, h, i, s, n }`. |
| `delta(kind)` | Selisih sekarang terhadap `datetime`; `""` = ms, atau `second/minute/hour/day/month/year`. |
| `countdown()` | Objek `{ day, hour, minute, second, distance }`. |
| `expired(period)` | `true` bila batas waktu periode sudah terlewati. |
| `schedule(period)` | `true` bila sekarang masuk jendela periode sebelum `datetime`. |
| `timeListAgo(name)` | Nilai milidetik unit (`second`, `minute`, `hour`, `day`, `week`, `month`, `year`, juga `"in <unit>"`). |

Format tanggal yang didukung: `M/D/YYYY, HH:MM:SS`, `YYYY-MM-DD HH:MM:SS`,
`YYYY-MM-DD`, dan timestamp milidetik. String tanggal dibaca sebagai waktu
lokal sistem. Tanggal tidak valid menghasilkan `null`.

## Helper

`ref`, `create`, `getMoment`, `getTimeAgo`, `getBirthday`, `getExpired`,
`getSchedule`, `getCountdown` menerima objek opsi `{ datetime, language,
locale }`.

```rupa
println(getTimeAgo({ datetime: 1600000000000, language: "en-US" }))
```

## Bahasa

Label bawaan `id-ID`; `en-US` didukung lewat opsi `language`.
