# Map: Import struct & enum (`import:struct` / `import:enum`)

Peta bagaimana deklarasi struct diimpor lintas file, dan bagaimana import
biasa menolak struct. Struct bukan nilai runtime: yang dipindahkan adalah
deklarasi type (layout field).

## 1. Alur besar

```text
source: `import:struct PersonType from ./a`
        │
        ▼
lexer: `import` KEYWORD + COLON + `struct` (LITERAL_ID) + nama + `from` + path
        │  (createTokenId juga bisa menggabung `import:struct` jadi satu token
        │   ber-safetyType "struct" — parser menerima dua bentuk)
        ▼
parser: grammarParseStructImport (grammar_module_import.c)
        │  AstMod.importStruct = true, entries = nama struct
        ▼
┌──────────────────────────────┬─────────────────────────────────────┐
│ jalur IR (`bin/rupa`)        │ jalur interpreter (`irexec`, module)│
│ rewrite_module.c             │ struct_import.c                     │
│  buildModuleDecl:            │  interpretStructImport              │
│  resolve path → parse AST    │  resolve path → parse AST           │
│  buildStructImport           │  register ke analyzer + env         │
│  (rewrite_class.c):          │  (semDeclare "struct")              │
│  classScanStruct + analyzer  │                                     │
│  DeclareStruct               │                                     │
│  (no op runtime)             │                                     │
└──────────────┬───────────────┴─────────────┬───────────────────────┘
               │                             │
               ▼                             ▼
     annotation `x: PersonType = ...` / class `: PersonType`
     dicek analyzer (type dikenal + layout field)
```

## 2. Titik keputusan

| Lokasi | Keputusan |
|---|---|
| `parser/grammar/grammar_module_import.c` | `grammarParseStructImport` — bentuk terpisah (`import : struct`) atau token tergabung; entry ident, koma, `as`; path lewat `grammarModuleDetectFrom`/`BuildPath` |
| `parser/grammar/grammar_module.c` | import:struct dicoba paling awal di cabang `import` |
| `parser/grammar/grammar_struct.c` | `pub Name { ... }` diterima sebagai struct (penanda export type) |
| `parser/grammar/grammar_module.c` (export) | `export pub Name { ... }` juga menghasilkan struct |
| `ir/rewrite_module.c` | `importStruct` → resolve+parse file, `buildStructImport`; gagal = fallback interpreter |
| `ir/rewrite_class.c` | `buildStructImport` mendaftarkan struct ke ClassInfo (classLookup) + `analyzerDeclareStruct` untuk `sizeof`/validasi annotation |
| `interpreter/modules/struct_import.c` | `interpretStructImport` (jalur runtime), `modSourceHasStruct` (deteksi struct untuk pesan error) |
| `interpreter/modules/dispatch.c` | import biasa yang entri-nya struct → `ImportError` menunjuk `import:struct`; `mod->importStruct` → `interpretStructImport` |
| `interpreter/modules/loader_path.c` | `modResolveFullPath` — resolusi path dipakai loader dan struct import |

## 3. Aturan

- Struct di file sumber tidak perlu `export`; `pub` hanya penanda.
- Semua struct top-level file sumber didaftarkan (agar field yang merujuk
  struct lain di file itu ikut valid).
- Nama yang bukan struct → `ImportError: ... is not a struct in ...`.
- Import biasa untuk struct → `ImportError: 'X' is a struct — import it
  with 'import:struct X from ...'` (dicek di jalur interpreter; IR
  mem-fallback ke interpreter untuk import yang entrinya struct).

## 4. Verifikasi

```bash
satria -w
bin/rupa test syntax && bin/rupa test ir && bin/rupa test irexec
```

Test: `tests/syntax/struct_import_types.rp` + `tests/syntax/import_struct.rp`.

## 5. Batas

- Hanya struct top-level file sumber; struct bersarang di dalam block/class
  tidak diimpor.
- Jalur IR memakai `moduleResolvePath` (path lokal `./`, `../`, absolut).
  Path `@`/dotted memakai fallback interpreter, jadi pengecekan annotation
  baru terjadi saat runtime.
- Struct hasil `import:struct` tidak bisa dipakai sebagai nilai runtime
  (`println(PersonType)` tetap `undefined`); ini type-only.


## 6. Enum — `import:enum EType from ./a`

Alurnya sejajar struct, tetapi enum adalah nilai runtime:

| Lokasi | Peran |
|---|---|
| `parser/grammar/grammar_module_import.c` | `grammarParseTypeImport` menangani `:struct` dan `:enum` (set `mod.importStruct` / `mod.importEnum`) |
| `parser/grammar/grammar_enum.c` | `pub enum`, `export pub enum`, member `public` (flag `annotation.isPublic`; member bare ber-`public` dibungkus Annotation(-1,-1)) |
| `interpreter/modules/enum_import.c` | `interpretEnumImport`: parse AST tanpa eksekusi, `interpretEnumImported` per enum, bind nama + alias; `modSourceHasEnum` untuk pesan error |
| `interpreter/modules/dispatch.c` | `mod.importEnum` → `interpretEnumImport`; import biasa entri enum → `ImportError` menunjuk `import:enum` |
| `interpreter/statement/struct.c` | `enumInterpret`: metadata `_decl`/`_pub`/`_imported` (model class); `enumMemberReadable` tolak private dari luar; `enumMemberPrintable` sembunyikan private dari print |
| `interpreter/expression/member.c`, `ir/execute_function.c` | panggil `enumMemberReadable` saat baca member |
| `interpreter/value/value.c`, `expression/binary.c` | `enumMemberPrintable` saat render/print |
| `ir/rewrite_module.c` | `mod.importEnum` → `return false` (trampoline interpreter; enum runtime) |
| `formatter/format_stmt.c` | cetak prefix `public ` untuk member enum |

Test: `tests/syntax/enum_import_types.rp` + `tests/syntax/import_enum.rp`.
