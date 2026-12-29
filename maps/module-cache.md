# Module cache dan registry tipe

## Domain flow

```
program baru (file, halaman, tes)
  -> analyzerReset()          (registry struct/class -> NULL)
  -> eventRegistryReset()     (marker @event:target)
  -> moduleCacheReset()       (cache modul proses-wide)
  -> parse + interpret
       -> import modul -> body modul jalan SEKALI -> class/struct
          terdaftar lewat analyzerDeclareClassExt/analyzerDeclareStruct
       -> `new T()` -> analyzerIsClass/analyzerStructSizeOf
```

## Kontrak

- Satu program baru wajib memulai dengan cache modul kosong. Body modul
  adalah satu-satunya tempat class/struct modul didaftarkan ke analyzer,
  jadi import yang dilayani dari cache tidak mendaftarkan apa pun.
- Bila registry tipe direset tanpa cache modul, `new T()` untuk tipe dari
  modul gagal: `unknown type 'T' in new T()`
  (`bade/src/memory_new.c`; class instantiation di
  `core/src/compiler/interpreter/function/call.c`).
- Registry tipe dan cache modul tidak boleh dipisah resetnya.

## Titik keputusan

| Lokasi | Keputusan |
| --- | --- |
| `core/src/prompt/runner.c:561,868` | program CLI baru: reset penuh |
| `core/src/prompt/test_exec.c` | satu file tes = satu program: analyzer, event marker, dan cache modul direset SEBELUM parse |
| `core/src/prompt/page.c` | render halaman: reset penuh (sejak 28-12-2026) |
| `core/src/prompt/serve.c` | entry `serve.rp`: reset penuh (sudah sejak awal) |
| `core/src/prompt/go.c`, `test_ir.c`, `test_repl.c` | reset kategori masing-masing |

## Temuan 28-12-2026

`rupa test exec` gagal di `tests/execution/moment.rp` hanya bila file
sebelumnya (`chess_rules.rp`) sudah meng-import `rupa.moment` lewat
`examples/chess/engine/chess.rp`. Cache modul membuat body `rupa.moment`
tidak jalan lagi, sedangkan registry analyzer baru saja direset, sehingga
class `Moment` tidak terdaftar. Perbaikan: reset cache modul di
`test_exec.c` dan `page.c`.

Berkas tes tunggal (`rupa test exec 32`) lulus karena tidak ada import
sebelumnya di proses yang sama. Detail: `problems/28_12_2026.md`.

## Related tests

- `rupa test exec` (57/57)
- `bin/rupa test exec 7,32` — pasangan pemicu bug
