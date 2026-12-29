# HTML Module

Helper minimal untuk menyisipkan teks ke markup dengan aman.

```rupa
import html from rupa
```

## `html.escape(text)`

Meng-escape lima karakter berbahaya agar teks tampil apa adanya dan tidak
merusak struktur HTML:

| Karakter | Menjadi  |
| -------- | -------- |
| `&`      | `&amp;`  |
| `<`      | `&lt;`   |
| `>`      | `&gt;`   |
| `"`      | `&quot;` |
| `'`      | `&#39;`  |

```rupa
import html from rupa

judul = "<Rupa & \"teman\"'>"
print(html.escape(judul))
// &lt;Rupa &amp; &quot;teman&quot;&#39;&gt;

kotak = "<article>" + html.escape(judul) + "</article>"
```

| Aspek    | Perilaku                                  |
| -------- | ----------------------------------------- |
| Argumen  | satu string                               |
| Return   | string baru (argumen tidak diubah)        |
| Non-string | `TypeError`                             |
| Lainnya  | tidak ada unescape / sanitizer tag        |

Modul ini hanya meng-escape teks. Tag HTML yang dibangun sendiri tetap
ditulis sebagai markup biasa; jangan pernah memasukkan input pengguna tanpa
`html.escape()`.
