# Class

## Apa yang bisa ditulis?

Class dideklarasikan dengan penanda `: Type` yang merujuk struct yang
sudah ada. Keyword `class` **opsional** — kedua bentuk berikut sama:

```rupa
MonsterType {}

Monster: MonsterType {
    construct() {
        this.set(null)
    }
}

class Monster: MonsterType {
    construct() {
        this.set(null)
    }
}
```

Prefix `pub` membuat class menjadi bagian export surface module (default
private), dan boleh digabung dengan keyword `class`:

```rupa
pub class Greeter: void {
    hello() {
        return "hi"
    }
}
```

## Visibilitas member

Field dan method class **private secara default**. Tandai `public` agar bisa
dipakai dari luar body class:

```rupa
class People {
    public name: string      // field public
    secret: string           // field private (implisit)

    public greet() {         // method public
        return "hi " + this.name
    }

    hide() {                 // method private
        return this.secret
    }
}

p = new People()
p.name = "Ana"   // boleh
print(p.greet()) // boleh
print(p.secret)  // PrivateError
p.hide()         // PrivateError
p.nope           // ReferenceError: not a member
```

Di dalam body class (lewat `this`, atau dari method lain di class yang sama)
semua member boleh dipakai, dan `this.x = 1` boleh membuat field baru.
`get`, `set`, dan `construct` selalu boleh (accessor runtime + lifecycle),
termasuk `super.construct()` di class turunan. `println(obj)` hanya
menampilkan field `public`.

## Kapan digunakan?

Gunakan class ketika struct butuh **perilaku** (method), bukan hanya data.
Struct = data, class = presentation di atas struct. Deklarasi `main extends
Monster {}` juga membentuk class — `extends` otomatis menandai class tanpa
perlu anotasi tambahan.

## Apa hasilnya?

`Name: Type {}` (atau `class Name: Type {}`) menghasilkan deklarasi class:
nama class, type yang dirujuk, dan body berisi method. Di AST dikenali
sebagai node `Class` (terpisah dari `Struct`), dan formatter
mempertahankan anotasi `: Type` serta prefix `pub`/`class` saat round-trip
(`rupa fmt`).

### Catatan status

Fitur dalam pengembangan. Yang sudah aktif:

- Parsing `Name: Type {}` → node Class (interpreter + IR).
- Registrasi type + layout field sejajar struct.
- Method di body dikenali sebagai function declaration.
- `construct()` dijalankan otomatis saat deklarasi untuk class biasa.
  `construct()` opsional dan nama itu tetap (bebas dipakai atau tidak).
- `class main` didukung sebagai entry point, setara `main()` function.
  Untuk class bernama `main`, auto-construct saat deklarasi dilewati;
  runner yang memanggil `construct()` — page runner per request (dengan
  `this` = instance dan `req`/`res` opsional), script runner sekali di
  akhir program.

Yang belum aktif: closure penuh di method, `protected`, dan `@input`.
Nama constructor ditetapkan `construct()`.

Entry point: `main` boleh function atau class. Pada `rupa go`, halaman
`app/main.rp` boleh berisi `main()` atau `class main { construct() }`;
keduanya dipanggil per request dan return string-nya menjadi body halaman.
