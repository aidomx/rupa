# Await Grammar

`await` adalah prefix expression yang membuka handle promise menjadi nilai
data. Promise dievaluasi eager, jadi `await` tidak memblokir: handle sudah
final saat dibaca.

## Syntax

```
await <expression>
(await <expression>){loader, timeout}
(await <expression>){loader(resolve, reject) { ... }, timeout}
```

`await` mengikat ke seluruh rantai postfix (member/call/subscript) dan
berhenti di operator binary pertama:

- `await db.getUser()` berarti `await (db.getUser())`
- `await value != null` berarti `(await value) != null`
- `await users.data` berarti `await (users.data)`

Blok opsi hanya valid setelah bentuk ber-kurung `(await ...)`:

```
(await getData()){loader, 5000}
(await getData()){loader() { ... }, 5000}
(await getData()){loader(resolve, reject) { ... }, 5000}
```

## Source

```rupa
getData(): promise {
  return []
}

data = (await getData()){trace, 5000}
```

AST:

```rupa
Assignment:
  Target:
    Identifier: data
  Value:
    Await:
      Expression:
        Call:
          Callee:
            Identifier: getData
      Loader:
        Identifier: trace
      Timeout:
        Number: 5000
```

Loader inline membuat node `FunctionDecl` di slot Loader; timeout boleh
node `Number` atau `Identifier`.

## Await structure

```rupa
Await
├── Expression   (ekspresi yang menghasilkan promise/handle)
├── Loader       (-1 tanpa opsi; Identifier atau FunctionDecl inline)
└── Timeout      (-1, Number, atau Identifier)
```

## How it works

1. Timeout (jika ada) dievaluasi menjadi milidetik.
2. Loader (jika ada) dipanggil dengan `this = {status: AWAIT, data: null,
   error: null}`. Loader inline dideklarasikan lebih dulu di env saat itu.
3. `<expression>` dievaluasi; waktu evaluasi diukur.
4. Jika melewati timeout → handle `ERROR` (`"Request timed out"`).
   Jika hasilnya handle → status/data/error dibaca. Jika hasilnya nilai
   biasa → dibungkus handle `SUCCESS`.
5. Loader dipanggil lagi dengan handle final (`SUCCESS`/`ERROR`).
6. `await` mengembalikan `data` untuk `SUCCESS`, `error` untuk `ERROR`, atau
   nilai aslinya jika bukan handle.

### Loader dengan resolve/reject

Dua parameter pertama loader diikat ke fungsi callback (posisional):
parameter 1 = `resolve(nilai)`, parameter 2 = `reject(error)`. Keduanya
hanya berlaku pada panggilan fase akhir; panggilan fase `AWAIT`
mengabaikannya. Bila loader memanggil `resolve`, hasil `await` menjadi
nilai itu (SUCCESS); bila memanggil `reject`, hasilnya menjadi nilai itu
(ERROR). Tanpa panggilan keduanya, hasil diturunkan dari handle seperti
biasa. Karena itu `then`/chaining tidak diperlukan.

Call fungsi `: promise` tanpa `await` tetap memberi handle mentah
(`{status, data, error}`) — berguna untuk membaca status.
