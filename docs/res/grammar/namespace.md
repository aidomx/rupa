# Namespace (Grammar)

## NODE_MOD — NamespaceDecl

Namespace adalah satu dari tiga `mod.type` pada node `NODE_MOD` (bersama
`ImportDecl` dan `ExportDecl`):

```rupa
namespace db {
  export driver from ./driver
}
```

```
Program:
  Namespace Declaration:
    Name: db
    Body:
      Block:
        Export Declaration:
          entries:
            driver
          from: ./driver
```

### Struct — `AstMod` (NamespaceDecl)

| Field | Isi | Contoh |
|-------|-----|--------|
| `mod.type` | `NamespaceDecl` | — |
| `source` | nama namespace (menjadi nama binding) | `"db"`, `"user"` |
| `body` | id node `NODE_BLOCK` berisi `ExportDecl` bersarang | block grammar |
| `bare` | **file-level**: `namespace user` tanpa `{ }` → `true`; block → `false` | — |
| `entries` / `policies` | NULL / 0 untuk namespace | — |

### Dua bentuk

| Bentuk | Source | body | bare |
|--------|--------|------|------|
| `namespace db { export ... }` | `"db"` | NODE_BLOCK id | `false` |
| `namespace user` (file-level) | `"user"` | `-1` | `true` |

### Grammar

`grammarParseNamespace` (`src/compiler/parser/grammar/grammar_module_export.c`):

1. Token `namespace` (KEYWORD) + identifier/literal-id nama.
2. Token MENTAH setelah nama dicek SEBELUM skip whitespace:
   `NEWLINE` / `ENDOF` / `SEMICOLON` → bentuk **bare** (`createModNamespaceBare`).
   Deteksi dari token mentah penting — skip whitespace melompati NEWLINE dan
   bentuk bare tidak akan pernah tercapai bila ada statement menyusul.
3. Selain itu wajib `LBRACE` → body di-parse `grammarParseKeywordBody`
   (statement di dalamnya = `export ...` biasa) → `createModNamespace`.

### Runtime

**Block** (`interpretModNamespace` di dispatch.c): setiap `ExportDecl` di body
dievaluasi via `computeExportBindings`, hasilnya di-merge (dedupe, duplikat =
`ExportError`), lalu di-bind sekali di bawah nama namespace:

```rupa
env["db"] = { driver: <module object>, ... }
```

**File-level** (loader.c): setelah module dieksekusi dan export surface
dihitung (`buildWholeEnvValue` / `modBuildExportEntries`), hasilnya dibungkus
satu object:

```rupa
mod_result = { user: <surface file> }
```

 sehingga `import user from ./a` menemukan `user` sebagai satu binding dan
`user.x` adalah member access biasa.

### Interaksi dengan `pub`

Export surface file dengan minimal satu binding `pub` hanya memuat member
`pub` (flag `isPub` di binding, di-set `semMarkPub` / opcode `IR_MARK_PUB`).
Member private diterbitkan sebagai `null` + metadata `_private` — akses luar
ditolak `PrivateError` di `IR_MEMBER_GET` (jalur IR) dan `interpretMember`
(jalur interpreter), import selektif ditolak `ImportError` di
`interpretModImport`. Detail lihat [Function (Grammar)](function.md).

### Tabel pemetaan (oracle round-trip)

| Sintaks | mod.type | source | body | bare |
|---|---|---|---|---|
| `namespace db { export d from ./d }` | NamespaceDecl | `"db"` | NODE_BLOCK | false |
| `namespace user` | NamespaceDecl | `"user"` | -1 | true |

## Terkait

- [Import (Grammar)](import.md) — NODE_MOD, `AstMod`/`AstModEntry` lengkap
- [Export (Grammar)](export.md) — ExportDecl & policy
- [Namespace (Syntax)](../syntax/namespace.md) — cara pakai + contoh execution
