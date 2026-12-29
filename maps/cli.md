# Map: CLI, stdin `-`, `-e`, dan `RUPA_ARGS`

Peta alur argumen command line: bagaimana `bin/rupa` memilih mode,
memisahkan argumen program dari opsi, lalu mengeksposnya sebagai
`RUPA_ARGS`/`RUPA_ARGC` dan `process.args()`. Peta ini menjelaskan juga
mengapa perilaku exit code berbeda antara file mode dan stdin.

## 1. Alur besar

```text
main(argc, argv)
   │
   ▼
loader(length, args)                    core/src/bootstrap/loader.c
   ├─ loaderParse  → Loader { cmd, token, args, exec_code, exec_stdin }
   │     ├─ "-"            → CMD_EXEC, exec_stdin = true, sisa token = args program
   │     ├─ "-e --"        → CMD_EXEC, exec_stdin = true, sisa token = args program
   │     ├─ "-e <code>"    → CMD_EXEC, exec_code = <code>
   │     ├─ "tests/…" / "x.rp" → CMD_FILE
   │     ├─ "test|fmt|profile|module|list|help|version"
   │     └─ opsi tak dikenal → usage error (exit 1)
   │
   ├─ loaderApply()  (init GC, stdlib, dst.)
   └─ loaderRun()
        ├─ CMD_EXEC + exec_stdin → runnerSetProgramArgs(args) → executeStdin()
        │       └─ baca stdin sampai EOF → execute(code) → processInput
        │             └─ generateAst → interpreter()  (jalur AST)
        ├─ CMD_EXEC + exec_code  → execute(code)  (jalur AST)
        └─ CMD_FILE              → run(paths, n)  (jalur IR + pipeline cache)
```

## 2. Aturan parsing argumen

| Token | Arti | Contoh |
|---|---|---|
| `-` | Program dibaca dari stdin; token setelahnya = argumen program | `rupa - <<'RP' … RP`, `rupa - 2000 -3` |
| `-e <code>` | Kode inline; argumen berikutnya bukan argumen program | `rupa -e 'println(1)'` |
| `-e --` | Program dari stdin, sama seperti `-` | `rupa -e -- 5` |
| `--` (file mode) | Terminator opsi; sisa token = argumen program | `rupa app.rp -- -n 3` |
| `-3`, `-0.5` | Angka negatif tetap argumen program, bukan opsi | `rupa app.rp -3` |
| `--flag` | Opsi tak dikenal di file mode (kecuali setelah `--`) | `rupa app.rp --flag` → error |
| `--target wasm32\|wasm32-c` | Pilih backend WASM (Track B/A); wajib `-o` | `rupa app.rp --target wasm32 -o out.wasm` |
| `--backend=wasm` / `--backend wasm` | Alias target WASM; `wasm-c` untuk Track A | `rupa app.rp --backend=wasm -o out.wasm` |
| `--no-cc` | Paksa Track B tanpa C compiler; ditolak untuk `wasm32-c` | `rupa app.rp --no-cc -o out.wasm` |

Detail penting:

- Argumen program **tidak** ikut dianggap nama file: `runner.c` memisahkan
  path vs argumen setelah `--`, dan `runnerLooksNumericArg` khusus
  mengizinkan token numerik negatif.
- `-e <code>` sengaja tidak menerima argumen program; pakai `-e --`
  (dulu sisa token dibuang diam-diam).
- `rupa 2000` bukan argumen program: tidak ada file bernama `2000` →
  `Cannot read file …/2000` (lihat batas di bagian 6).

## 3. Binding `RUPA_ARGS`

```text
loaderSetSlice(args, count)
   └─ runnerSetProgramArgs(args, count)          runner.c: static g_program_*
         │
         ├─ IR     : runnerBindArgs(env)          ir/execute.c
         │            semSet RUPA_ARGC, RUPA_ARGS
         ├─ interp : runnerBindArgs(env)          interpreter.c
         │            (stdin `-`, REPL, `-e`)
         └─ codegen: argumen binary hasil `-o`
                      (compile: runnerSetProgramArgs(…, 0) — bukan milik proses ini)
```

`process.args()` (`bade/src/process.c`) membaca daftar yang sama,
sehingga `RUPA_ARGS` dan `process.args()` konsisten.

## 4. Titik keputusan

| Lokasi | Keputusan |
|---|---|
| `core/src/bootstrap/loader.c : loaderParse` | `-`, `-e`, `-e --`, file, subcommand; posisi slice argumen program. |
| `core/src/bootstrap/loader.c : loaderRun` | Dispatch `executeStdin` / `execute` / `run`. |
| `core/src/prompt/runner.c : run` | Pisahkan path vs argumen program; `--`; angka negatif; `runnerSetProgramArgs`. |
| `core/src/prompt/runner.c : runnerLooksNumericArg` | Token `-3`/`-0.5` = argumen, bukan opsi. |
| `core/src/prompt/runner.c : runnerSetProgramArgs / runnerProgramArg*` | Satu sumber daftar argumen (`g_program_argc`). |
| `core/src/compiler/interpreter/interpreter.c : runnerBindArgs` | Binding `RUPA_ARGC`/`RUPA_ARGS` di jalur AST. |
| `core/src/compiler/ir/execute.c : runnerBindArgs` | Binding yang sama di jalur IR. |
| `bade/src/process.c : stdProcessInit` | `process.args()`, `cwd()`, `env()`, `memoryUsage()`, `exit()`. |

## 5. Exit code per jalur

| Situasi | Jalur | Exit |
|---|---|---|
| Syntax/parse error | file / stdin | `1` |
| Error runtime/tipe | file (IR halt) | `1` |
| Error runtime/tipe | stdin `-`, `-e`, REPL (interpreter lanjut) | `0` ← todo |
| `--flag` tanpa `--` | file | `1` |
| `unknown option` setelah `-e --` | stdin exec | dianggap argumen program |

Perbedaan ini nyata dan sering mengejutkan: skrip yang sama bisa
"sukses" (exit 0) lewat `rupa -` tapi gagal (exit 1) lewat `rupa file.rp`.

## 6. Build & verifikasi

```bash
satria -w -j4

# stdin + argumen program (angka negatif, number-only)
./bin/rupa - 2000 -3 <<'RP'
import process from rupa
println("argc=%d", len(process.args()))
println(process.args())
RP

# -e -- menerima argumen
./bin/rupa -e -- 5 <<'RP'
import process from rupa
println(process.args()[0])   # 5
RP

# file + terminator --
./bin/rupa /tmp/args.rp -- -n 3

# suite
./bin/rupa test syntax && ./bin/rupa test exec && ./bin/rupa test codegen
```

## 7. Batas yang masih ada

- Error runtime di jalur interpreter tidak memengaruhi exit code; belum
  ada `--strict`.
- Tidak ada parameter opsional di Rupa, sehingga `fs.open` dipisah dari
  `fs.openMode` (lihat `maps/annotation.md`).
- `rupa <angka>` diperlakukan sebagai nama file; pesan errornya belum
  ramah ("Cannot read file …/2000").
- Opsi `--flag` hanya dikenali setelah `--` (atau tidak sama sekali);
  parser CLI belum generik.
- Argumen program hanya tersedia lewat `-`, `-e --`, dan file mode —
  `-e <code>` tidak punya mekanisme argumen.
