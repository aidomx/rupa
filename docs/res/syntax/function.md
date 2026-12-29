# Function

## Apa yang bisa ditulis?

```rupa
add(x: number, y: number) {
    return x + y
}
```

Pemanggilan:

```rupa
add(1, 2)
```

Function tanpa parameter:

```rupa
greet() {
    print("Hello!")
}
greet()
```

Function dengan object return:

```rupa
makePoint(px, py) {
    return { x: px, y: py }
}
p = makePoint(10, 20)
print(p.x)
```

Return-type annotation (sejak 2026-09-18):

```rupa
sum(a, b): number {
    return a + b
}

log(): void {
    print("logged")
}
```

Fungsi `void` tidak mengembalikan nilai — `return` dengan nilai di dalamnya
adalah error. `return` tanpa nilai (bare return) sah pada fungsi apa pun.

Fungsi async memakai `: promise` atau keyword `async` (keduanya setara):

```rupa
getData(): promise {
    return []
}

async getData() {
    return []
}

println(await getData())
```

Call-nya menghasilkan handle `{status, data, error}`; `await` mengembalikan
data. Lihat [async.md](async.md) dan [await.md](await.md).

## Visibility — `pub` (sejak 2026-09-28)

`pub` menandai deklarasi sebagai **publik**; tanpa `pub` fungsi bersifat
**private** (default):

```rupa
pub hello() {
    return "hi"
}

secret() {       // private — tidak ikut export otomatis
    return 1
}
```

Aturan visibility pada module:

- File yang punya minimal satu `pub` → hanya member `pub` yang diterbitkan
  ke consumer. Member private diakses dari luar menghasilkan
  `PrivateError: '<name>' is private and cannot be accessed from outside`.
- File tanpa `pub` sama sekali → perilaku lama (semua binding ikut export
  sesuai bentuk `export` yang ditulis).
- Policy export (`-> { name: private }`) tetap berlaku seperti biasa —
  `pub` hanya mengganti kebutuhan menulis `export` manual per member.

```rupa
// file lib.rp
pub add(a, b) { return a + b }
internal() { return 99 }
```

```rupa
// file main.rp
import add, internal from ./lib
print(add(1, 2))    // 3
import internal from ./lib
// ❌ ImportError: 'internal' is private and cannot be imported from './lib'
```

`pub` juga berlaku untuk assignment (`pub x = 10`) — lihat
[Assignment](assignment.md) dan [Export](export.md).

## Kapan digunakan?

## Anonymous function (arrow)

Fungsi tanpa nama ditulis dengan `=>`. Cocok untuk callback pendek:

```rupa
double = (x) => x * 2
print(double(5)) // 10

add = (a, b) => a + b
print(add(2, 3)) // 5
```

Body boleh berupa blok bila butuh beberapa statement:

```rupa
base = 10
withBase = (x) => {
    return base + x
}
```

Tanpa parameter / satu parameter:

```rupa
answer = () => 42
inc = x => x + 1
```

Parameter boleh beranotasi seperti fungsi biasa (`(x: number) => ...`).
Arrow dapat langsung dipakai sebagai argumen fungsi atau method:

```rupa
import collections from rupa
result = collections.map([1, 2, 3], (x) => x * 2)
```

Gunakan declaration ketika ingin memberi nama pada logic yang dapat dipanggil kembali. Gunakan parameter annotation ketika parameter memiliki type yang diharapkan.

## Apa hasilnya?

Declaration memiliki nama, parameter, dan body. Identifier yang diikuti argument tetapi tidak membentuk declaration digunakan sebagai call.

### Contoh execution

```rupa
add(x: number, y: number) {
    return x + y
}

result = add(1, 2)
print(result)
```

Output: `3`

```rupa
double(n) {
    return n * 2
}

val = double(5)
print(val)
```

Output: `10`

```rupa
makePoint(px, py) {
    return { x: px, y: py }
}

p = makePoint(10, 20)
print(p.x, p.y)
```

Output: `10 20`
