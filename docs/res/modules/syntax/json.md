# JSON

Modul `json` menyediakan konversi antara nilai Rupa dan teks JSON.

```rupa
import json from rupa
```

## `json.parse(text)`

Mengubah teks JSON menjadi nilai Rupa. Nilai yang didukung meliputi `null`, boolean, number, decimal, string, array, dan object bersarang.

```rupa
data = json.parse("{\"name\":\"Rupa\",\"version\":1}")
print(data.name)
print(data.version)
```

JSON tidak valid menghasilkan error.

## `json.stringify(value, indent?)`

Mengubah nilai Rupa menjadi teks JSON.

```rupa
data = {
    name: "Rupa",
    active: true,
    tags: ["web", "cli"]
}

text = json.stringify(data)
print(text)
```

String akan di-escape sesuai format JSON. Array dan object dapat berisi nilai bersarang.

Argumen kedua `indent` (number) membuat JSON berformat rapi dengan spasi
sebanyak itu per level (maksimal 10). Tanpa `indent` atau `indent <= 0`,
hasilnya satu baris padat.

```rupa
print(json.stringify(data, 2))
// {
//   "name": "Rupa",
//   "active": true,
//   "tags": [
//     "web",
//     "cli"
//   ]
// }
```

## `json.get(object, path)`

Membaca field bersarang lewat path bertitik, misalnya `"user.name"`.
Mengembalikan `null` bila path tidak ditemukan.

```rupa
print(json.get({user: {name: "Rupa"}}, "user.name"))  // Rupa
```

## Ringkasan

| Fungsi | Parameter | Return |
|---|---|---|
| `parse(text)` | string JSON | nilai Rupa |
| `stringify(value, indent?)` | nilai Rupa, number opsional | string JSON |
| `get(object, path)` | object, path bertitik | nilai / `null` |
| `keys(object)` | object | array nama field |
| `values(object)` | object | array nilai field |
| `merge(a, b)` | dua object | object gabungan |
| `valid(text)` | string | boolean |
