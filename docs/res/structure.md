# Project Structure

Repo `rupa` adalah **workspace satria** dengan proyek build utama:
`core` (compiler + CLI), `bade` (runtime native C), `modules` (modul yang
ditulis dengan Rupa, dikemas sebagai arsip), dan `codegen` (backend native
+ WASM). Dokumentasi tinggal di `docs/` dan dibangun dengan Rupa sendiri.
`rupamod/` adalah registry module di repo yang sama; isinya tidak ikut build
binary.

```rupa
rupa/
├── WsBuildfile                  # konfigurasi workspace satria
├── bin/                         # hasil build: rupa, bade
├── build/                       # objek antara (.o)
├── lib/                         # hasil library: librupa.a/.so, libbade.a/.so
│
├── include/                     # header publik compiler
│   ├── rupa.h                   # #include <rupa.h> (embedding)
│   ├── intl.h                   # hub include
│   ├── cstd.h                   # header C standar terpusat
│   ├── forward.h                # forward declaration
│   ├── core/                    # enum, konstanta, macro, limit, manifest
│   ├── compiler/
│   │   ├── lexer/               # DataToken, LexerState
│   │   ├── parser/              # AST, node, token, grammar
│   │   ├── interpreter/         # RuntimeValue, env, error, debug
│   │   ├── ir/                  # IRModule, rewrite, execute
│   │   ├── codegen/             # backend C
│   │   └── semantic/            # symbol, analyzer, event loop
│   ├── modules/                 # header modul native + rupa_modules.h
│   ├── runtime/                 # gc, context, io
│   ├── prompt/                  # runner, test, go, page, serve, spec, profile
│   ├── formatter/, editor/, repl/, state/, caches/, debug/, platform/, utils/
│
├── core/                        # compiler + CLI (binary `rupa`)
│   ├── include/rupa.h           # header entry untuk consumer
│   └── src/
│       ├── main.c               # entry CLI
│       ├── bootstrap/loader.c   # pemuatan file & modul
│       ├── compiler/
│       │   ├── lexer/           # tokenizer
│       │   ├── parser/          # ast/, grammar/, node/, token/
│       │   ├── interpreter/     # AST interpreter (expression, statement, function)
│       │   ├── ir/              # rewrite AST→IR + mesin eksekusi
│       │   ├── codegen/c.c      # emisi source C (`rupa <file> -o <bin>`)
│       │   └── semantic/        # symbol table + analyzer (tipe, annotation)
│       ├── formatter/           # rupa fmt
│       ├── prompt/              # CLI: runner, test, go (dev/build), page,
│       │                        #      serve, spec, profile
│       ├── repl/, editor/, runtime/, state/, caches/, debug/, utils/
│       └── docs/                # dokumen internal (pin-family, tree_export)
│
├── bade/                        # runtime native C (library `bade`)
│   ├── include/bade.h
│   ├── manager/                 # embedding & manajemen arsip modul
│   └── src/                     # os, io, json, math, string, html, http,
│                                # fsbase, process, perf, rpx, spec, crypto,
│                                # datetime, net, regex, thread, collections, ...
│
├── modules/                     # modul yang ditulis dengan Rupa, ikut binary
│   ├── fs/, sys/, math/, database/, markdown/, view/
│   ├── README.md, LICENSE
│   └── (dikemas ke ~/.rupa/rupa_modules.tar saat build)
│
├── rupamod/                     # registry module, tidak ikut binary
│   └── phpmyadmin/, pq-client/, ...  (boleh bertambah tanpa rebuild)
│
├── docs/                        # situs dokumentasi
│   ├── spec                     # root, view.engine, build, hot.list (legacy: .spec)
│   ├── serve.rp                 # dev server + route (`rupa go dev`)
│   ├── app/main.rp              # data + alur halaman (tanpa markup)
│   ├── res/                     # *.md (dokumen) + components/*.rpx
│   ├── styles/global.css
│   └── dist/                    # hasil build (gitignored)
│
├── tests/
│   ├── syntax/                  # lexer/parser/AST dasar
│   ├── ast/                     # struktur AST
│   ├── ir/                      # hasil rewrite AST→IR
│   ├── irexec/                  # eksekusi IR
│   ├── execution/               # perilaku runtime + REPL
│   ├── semantics/               # validasi tipe & annotation
│   ├── stress/                  # beban loop/GC
│   ├── formatter/               # round-trip `rupa fmt`
│   ├── codegen/                 # backend C
│   └── modules/                 # modul native & package
│
├── examples/                    # calculator, classweb, search, web
├── design/                      # dokumen desain compiler
├── maps/                        # peta alur kerja (compiler, CLI, memori, ...)
├── .github/workflows/           # CI build, test, docs
└── .satria/                     # cache build satria
```

## Architecture Overview

```
┌────────────────────────────────────────────────────────┐
│                          CLI                            │
│  core/src/main.c → prompt/runner.c → prompt/prompt.c    │
│  (rupa <file>, rupa -, -e, go dev/build, test, fmt, …)  │
└───────────────┬─────────────────────────┬──────────────┘
                │                         │
                ▼                         ▼
     ┌────────────────────┐    ┌──────────────────────┐
     │  rupa go (project) │    │   Eksekusi program   │
     │  spec → config,    │    │  (file / stdin /     │
     │  serve.rp,         │    │   halaman app/)      │
     │  build, page       │    └──────────┬───────────┘
     └────────────────────┘               │
                                          ▼
                              ┌──────────────────────┐
                              │  Lexer / Tokenizer   │
                              └──────────┬───────────┘
                                          ▼
                              ┌──────────────────────┐
                              │   Parser → AST       │
                              │  parser/ + grammar/  │
                              └──────────┬───────────┘
                      ┌───────────────────┼───────────────────┐
                      ▼                   ▼                   ▼
            ┌──────────────────┐ ┌────────────────┐ ┌────────────────┐
            │ AST interpreter  │ │   IR pipeline  │ │  Codegen C     │
            │ interpreter/     │ │ rewrite → exec │ │ codegen/c.c →  │
            │ (class main, fs) │ │ (jalur default)│ │ cc → binary    │
            └────────┬─────────┘ └───────┬────────┘ └───────┬────────┘
                     └───────────────┬───┴──────────────────┘
                                     ▼
                     ┌────────────────────────────────┐
                     │      Runtime & stdlib          │
                     │  bade/ (C): os, io, json, http,│
                     │  fsbase, rpx, spec, process…   │
                     │  modules/ (Rupa): fs, sys,     │
                     │  math, database, markdown, view│
                     └────────────────────────────────┘
```

## Key Directories

| Directory        | Purpose                                                       |
| ---------------- | ------------------------------------------------------------- |
| `include/`       | Header publik compiler; `intl.h` adalah hub include           |
| `core/src/`      | Implementasi compiler, CLI, formatter, REPL, editor           |
| `core/src/compiler/` | Lexer → parser → interpreter / IR / codegen C             |
| `core/src/prompt/`   | Perintah CLI: runner, test, `go` (dev/build), page, serve, spec, profile |
| `bade/src/`      | Modul native C yang diekspos sebagai `import … from rupa`     |
| `bade/manager/`  | Embedding arsip modul + manajer package                       |
| `modules/`       | Modul level tinggi yang ditulis dengan Rupa; ikut arsip binary |
| `rupamod/`       | Registry module; tidak ikut arsip binary                      |
| `~/.rupa/`       | `rupa_modules.tar` — arsip modul tunggal, di-embed saat build |
| `docs/`          | Dokumentasi, dibangun dengan `rupa go build`                  |
| `tests/`         | Suite tes per tahap pipeline (`rupa test <kategori>`)         |
| `examples/`      | Proyek contoh: calculator, classweb, search, web               |
| `design/`        | Dokumen desain compiler                                       |
| `maps/`          | Peta alur kerja & titik keputusan                             |
| `bin/`, `lib/`   | Artifact build (`rupa`, `bade`, `librupa`, `libbade`)         |

## Build & verifikasi

`WsBuildfile` mendefinisikan workspace: `modules` dikemas jadi arsip,
lalu `bade` meng-embed arsip itu (`bade.embedded.modules`), dan `core`
di-link dengan `bade` lewat library.

```sh
satria            # build penuh: bin/rupa, bin/bade, lib/, ~/.rupa/rupa_modules.tar
satria -w -j4     # incremental (dipakai saat development)

./bin/rupa test           # suite syntax
./bin/rupa test exec      # suite execution
./bin/rupa test repl      # suite REPL (state lintas baris)
./bin/rupa -lt            # daftar file test semua kategori
```

Dokumentasi:

```sh
cd docs
../bin/rupa go dev        # preview http://127.0.0.1:5173
../bin/rupa go build      # emisi statis ke docs/dist/
```

> `View` memakai template `.rpx` di `res/`. Dengan `view.engine: markdown`
> di `spec` (legacy `.spec`), `res/**/*.md` juga dirender menjadi halaman — lihat
> [Modules — View](modules/syntax/view.md).
