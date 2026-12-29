# Map: Visibility member class (`public` / default private)

Peta bagaimana akses member class diperiksa di semua jalur eksekusi, dan
dari mana metadata visibilitas instance berasal.

## 1. Alur besar

```text
source: `public greet() { ... }` / `secret: string`
        │
        ▼
parser: grammar_function.c / grammar_annotation.c
        │  modifier kontekstual `public`/`private` (bukan token keyword;
        │  identifier `public` di modul lain tetap sah)
        │  → AstFunctionDecl.isPublic / AstAnnotation.isPublic
        ▼
┌──────────────────────────┬────────────────────────────────────────┐
│ jalur IR (`bin/rupa`)    │ jalur interpreter (`irexec`, module)   │
│ rewrite_class.c          │ struct.c : classBuildInstance          │
│  ClassField.isPublic     │  declSet `_decl` = semua member        │
│  ClassMethod.isPublic    │  pubSet  `_pub`  = member public       │
│  classEmitNewObject      │  metadata jadi entry instance          │
│   → `_class`, `_decl`,   │                                        │
│     `_pub`               │                                        │
└─────────────┬────────────┴───────────────┬────────────────────────┘
              │                            │
              ▼                            ▼
   execute_function.c              member.c / call.c
   IR_MEMBER_GET / IR_MEMBER_SET    interpretMember / interpretCall
              │                            │
              └────────────┬───────────────┘
                           ▼
              class_visibility.c (aturan tunggal)
              classMemberReadable / classMemberWritable
```

## 2. Aturan akses

| Kondisi | Hasil |
|---|---|
| nama berawalan `_` (`_class`, `_decl`, `_pub`, ...) | selalu boleh (metadata internal) |
| `get` / `set` / `construct` | selalu boleh (accessor runtime + lifecycle) |
| member ada di `_pub` | boleh dari mana saja |
| body class yang sama aktif (`classScopeEnter`, `ownerClass`) | boleh, termasuk buat field baru `this.x = 1` |
| member ada di `_decl` tapi tidak di `_pub` | `PrivateError` |
| nama tidak ada di `_decl` / instance | `ReferenceError: 'x' is not a member of class 'Y'` |

Tulis (`obj.name = v`) memakai tabel yang sama; bedanya nama tak terdeklarasi
langsung ditolak, bukan dibiarkan dibuat.

## 3. Titik keputusan (lokasi → keputusan)

| Lokasi | Keputusan |
|---|---|
| `parser/grammar/grammar_function.c` | `public`/`private` hanya modifier bila diikuti deklarasi fungsi; `a++` agar token tidak melompat |
| `parser/grammar/grammar_annotation.c` | modifier yang sama untuk field `public nama: Type` |
| `interpreter/statement/struct.c` | `classMarkName(&set, ...)` **wajib pointer**: object kosong mendapat anchor, jadi mark hilang bila lewat salinan |
| `interpreter/statement/class_visibility.c` | scope class aktif + cek `_decl`/`_pub`; metadata & accessor dikecualikan |
| `ir/rewrite_class.c` | scan field/method mencatat `isPublic`; `classEmitNewObject` meng-emit `_decl`/`_pub` untuk seluruh rantai parent |
| `ir/execute_function.c` | `IR_MEMBER_GET`/`IR_MEMBER_SET` memanggil helper yang sama; instance tanpa member = error eksplisit |
| `interpreter/value/value.c`, `expression/binary.c` | render melewati key `_*`; instance class hanya menampilkan member public, method tampil `nama: <function>`. Object biasa/module menampilkan semua member |

## 4. Catatan penting

- Kontrak struct (`Name: T`) menambahkan field sebagai **private** default.
  Untuk diekspos, tulis deklarasi `public nama: Type` di body class.
- Class yang di-import dari module dijalankan lewat interpreter, jadi metadata
  dibuat `classBuildInstance`; modul stdlib di-embed ke binary — perubahan
  method menjadi `public` di `modules/` perlu `satria -w` ulang.
- `extends`: `_pub` induk ikut di-merge; member private induk tidak.
  `super.construct()` boleh karena `construct` dikecualikan sebagai lifecycle.

## 5. Verifikasi

```bash
satria -w
bin/rupa test syntax && bin/rupa test ir && bin/rupa test irexec
bin/rupa test exec && bin/rupa test wasm
```

Terakhir dijalankan 29-12-2026: syntax 71, ir 71, irexec 71, exec 57,
wasm 29 — semua lulus.

## 6. Batas

- `protected` belum ada (design/class.md §2.4).
- Nama member private induk tidak terlihat dari anak (sesuai design §2.3).
