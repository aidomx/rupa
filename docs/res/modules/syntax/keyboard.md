# Keyboard

Modul `keyboard` membaca tombol dan baris dari terminal dalam raw mode.

```rupa
import keyboard from rupa
// atau selective:
import key, readLine from rupa.keyboard
```

## Fungsi

### `keyboard.key()`

Menunggu satu tombol dan mengembalikan kode byte tombol tersebut (mis.
Ctrl+C = `3`), atau `null` saat EOF / stdin bukan terminal. Raw mode
mematikan `ISIG`, jadi Ctrl+C terbaca sebagai byte, bukan `SIGINT`.

```rupa
k = keyboard.key()
```

### `keyboard.readLine(prompt?)`

Membaca satu baris dengan echo sendiri. `prompt` opsional dicetak lebih
dulu. Enter menyelesaikan baris, Backspace menghapus karakter terakhir,
dan Ctrl+C / EOF mengembalikan `null`. Mengembalikan string baris tanpa
newline.

```rupa
line = keyboard.readLine("First number: ")
if line == null: println("dibatalkan")
```

## Ringkasan

| Fungsi | Parameter | Return |
|---|---|---|
| `key()` | — | number/null |
| `readLine(prompt?)` | string opsional | string/null |

Global bawaan yang sering dipakai bersama modul ini: `ctrl(ch)` (kode
kontrol ASCII, `ctrl('C') == 3`), konstanta sinyal `SIGINT`/`SIGHUP`/
`SIGTERM`/`SIGQUIT`, dan `input(prompt?)`.
