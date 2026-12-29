# Session Module

Module `session` menyediakan session stateless berbasis signed cookie.
Ditulis dalam Rupa dan tinggal di `modules/session`.

```rupa
import session from rupa
import createSession, readSession from rupa.session
```

Format token: `<base64(user|exp|nonce)>.<hmac-sha256(key, base64)>`.
Data session ada di cookie (client-side), ditandatangani dengan HMAC-SHA256
agar tidak bisa diubah. Token tidak disimpan di server, jadi logout hanya
menghapus cookie; token lama tetap valid sampai `expires`.

## Key dari `spec`

`createSession` dan `readSession` mengambil key dari
`spec.settings.secretKey`:

```rupa
// spec (enkripsi dengan `rupa spec -e` agar tidak terbaca di disk)
settings: {
  secretKey: "ganti-dengan-secret-acak-panjang"
}
```

```rupa
token = session.createSession("alice", 3600)
if isNull(token) {
  // key kosong / user tidak valid
}
active = session.readSession(token)
```

`secretKey()` mengembalikan `null` bila `spec` (atau `.spec` lama) tidak ada atau
`secretKey` kosong/`-`. Di luar `rupa go`, fungsi berbasis spec akan
mengembalikan `null`.

Untuk test atau pemakaian di luar `rupa go`, pakai fungsi dengan key
eksplisit:

```rupa
token = session.createSessionWithKey("alice", key, 3600)
active = session.readSessionWithKey(token, key)
```

## Fungsi

### session.sessionCookieName()
Nama cookie default: `"rupa_sid"`.

### session.secretKey()
Mengembalikan `spec.settings.secretKey`, atau `null` bila tidak diisi.

### session.createSession(user, ttlSeconds)
Membuat token bertanda tangan dengan key dari `spec.settings.secretKey`
(fallback `.spec`).
Mengembalikan `null` bila key kosong atau `user` kosong/mengandung `|`.

### session.readSession(token)
Memverifikasi tanda tangan dan masa berlaku token dengan key dari `spec`
(fallback `.spec`).
Mengembalikan `{ user, expires }` atau `null`.

### session.createSessionWithKey(user, key, ttlSeconds)
Sama seperti `createSession`, tetapi key diberikan eksplisit.

### session.readSessionWithKey(token, key)
Sama seperti `readSession`, tetapi key diberikan eksplisit.

### session.cookieValue(headers, name)
Mengambil nilai cookie `name` dari string header HTTP. `null` bila tidak ada.

### session.setCookieHeader(name, value, maxAgeSeconds)
Membuat header `Set-Cookie` dengan `Path=/; HttpOnly; SameSite=Lax` dan `Max-Age`.

### session.clearCookieHeader(name)
Membuat header `Set-Cookie` untuk menghapus cookie (`Max-Age=0`).

## Catatan

- Enkripsi `spec` melindungi key di disk, bukan saat runtime. Jangan
  pernah cetak atau kirim `spec.settings.secretKey` ke respons/log.
- Di HTTP module, panggil `res.json()` dulu sebelum `res.setHeader("Set-Cookie", ...)`
  karena `res.json()` menimpa header yang sudah di-set.
- Gunakan HTTPS di produksi dan `secretKey` acak yang panjang.
