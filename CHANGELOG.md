# Changelog

Format mengikuti [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased] — 2026-12-02

### Added
- **`bade cache` / `rupa cache` untuk membersihkan cache modul** —
  `bade cache` menampilkan status `~/.rupa/extracted` dan arsip aktif;
  `bade cache --clean` hanya menghapus cache turunan `~/.rupa/extracted`
  sehingga arsip dan paket hasil `bade add` tetap aman; `bade cache --clean
  --all` ikut menghapus semua `~/.rupa/rupa_modules<ext>` dan arsip embedded
  dipulihkan otomatis saat `rupa` dijalankan. Penghapusan pohon memakai
  `lstat()` sehingga symlink tidak pernah diikuti keluar `~/.rupa`. `rupa
  cache` tidak mem-bootstrap arsip lebih dulu, jadi status/clean melihat cache
  apa adanya.
- **Blok memori `new T(n)` di backend WASM Track A dan Track B** —
  `new T(n)` untuk tipe scalar/struct terdaftar (1–2 argumen, termasuk view
  `new T(src, n)`), `sizeof(handle)`, index/field struct, dan `del(x)` kini
  di-lower ke opcode IR `IR_MEM_NEW`/`IR_MEM_SIZE`/`IR_FREE` dan berjalan di
  kedua track WASM. Track A (`--target wasm32-c`) memakai blok `T_PTR`
  C-style (bump + free list, tabel layout struct di C hasil generate);
  Track B (`--target wasm32`) memakai nilai `TAG_PTR` dengan header blok 32
  byte di linear memory, tabel field struct 32 byte/entri di data segment,
  view `new T(src, n)`, field struct sebagai view, dan helper `H_MEM_NEW`/
  `H_MEM_SIZE`/`H_MEM_FREE`/`H_FIELD_FIND`/`H_MEM_VIEW` (`del` menandai
  `freed`/`count=0`/`data=0`; free-list belum). Lowering hanya aktif untuk
  target WASM; backend C native dan mesin IR tetap memakai trampolin
  `IR_INTERP`. `tests/wasm/memory.rp` sekarang berjalan diferensial di kedua
  track tanpa marker `wasm: track-a-only`; `tests/wasm/unsupported.rp`
  memakai `new String()` string slot sebagai expect-fail kedua track.
- **Perbaikan `push` array di interpreter** — `push` tidak lagi
  `gcrealloc` buffer bersama; slot kosong cadangan ditandai sentinel sehingga
  alias array tidak ikut rusak/segfault.
- **Impor struct: `import:struct AType from ./a`** — bentuk khusus untuk
  mengambil deklarasi struct (type) dari file lain, bisa banyak nama, opsional alias
  per-entry (`import:struct A, B as C from ./a`). Struct di file sumber tidak
  perlu `export`; `pub Name { ... }` dan `export pub Name { ... }` kini
  diterima sebagai deklarasi struct. Import biasa yang mencoba mengambil
  struct ditolak dengan `ImportError` yang menunjuk ke `import:struct`.
  Type hasil impor dipakai annotation (`x: PersonType = ...`) dan kontrak
  class (`class X: PersonType`), di jalur IR maupun interpreter.
- **Impor enum: `import:enum EType from ./a`** — impor deklarasi enum
  (nilai runtime + type) dari file lain, dengan banyak nama dan alias
  `as`. `pub enum Name { ... }` diterima; member enum kini punya
  visibility: default private, `public` untuk member yang boleh diakses
  pengimpor. `println(enum)` hanya menampilkan member public. Import biasa
  untuk enum ditolak dengan `ImportError` yang menunjuk ke `import:enum`.
- **Visibility member class: default private, `public` untuk member terbuka** —
  keyword `public` pada field dan method class (`public area() {}`,
  `public name: string`); `pub` tetap khusus export module. Akses dari luar body
  class ke member private = `PrivateError`, nama tak terdeklarasi =
  `ReferenceError` ("not a member"). Berlaku di jalur IR (`bin/rupa file.rp`),
  interpreter (`irexec`), backend WASM, dan class yang di-import dari module.
  Metadata instance `_decl`/`_pub` dibangun di `classEmitNewObject` (IR) dan
  `classBuildInstance` (interpreter); `class_visibility.c` memusatkan aturan
  baca/tulis. Render `println(obj)` hanya menampilkan field public dan
  menyembunyikan key `_*`. `println` menampilkan member public: method tercetak
  `<function>`, jadi `println(math)` dan `println(Person)` tetap berisi info
  member. `super.construct()` tetap sah (lifecycle). Migrasi
  test/class contoh dan `modules/moment` ikut disertakan.
- **Perbaikan metadata class di interpreter** — `classMarkName` memakai
  `RuntimeValue` by value sehingga object kosong kehilangan anchor dan semua
  mark `_decl`/`_pub` hilang; sekarang menerima pointer. Akibatnya class hasil
  import module kembali menegakkan visibility.
- **Driver native PostgreSQL, MariaDB, dan MySQL untuk `db.open`** —
  `bade/src/database.c` memakai libpq dan MariaDB Connector/C dengan pola
  yang sama seperti `sqlite.c`: `exec`, `query`, `ping`, binding parameter,
  pool koneksi, dan timeout 5 detik. `db.open("psql://…")`,
  `db.open("mariadb://…")`, dan `db.open("mysql://…")` kini punya method
  nyata; `nosql` tetap deklaratif. Koneksi dibuka saat panggilan pertama,
  jadi DSN valid tetap `ok: true` walau server mati. `Satriafile`
  menambah link `pq` dan `mariadb`; `DEPENDENCIES.md` dan panduan
  instalasi mencatat `libpq-dev` + `libmariadb-dev` (tanpa
  `libmysqlclient-dev` karena simbolnya bentrok).
- **Atribut template client WASM: `bind:value`, `bind:checked`, `class:<nama>`, `key`**
  — `codegen/src/wasm/wasm_rpx.c` mengisi properti form dari scope dan
  menulis balik lewat event `input`/`change`, menambah/melepas kelas lewat
  `domToggleClass`, dan menulis `data-key` untuk `key`. Host ABI bertambah
  `dom_get_checked` + `dom_toggle_class` (helper 84/85, import 36/37);
  bridge `runtime/web/host.js.template` digenerate ulang. Regresi
  `tests/wasm/host/run_rpx_codegen.mjs` mencakup keempat atribut.
- **Watcher `rupa go dev` memantau aset** — `/assets` (CSS, gambar, font,
  audio, video) ikut memicu rebuild sehingga hash FNV-1a di `manifest.json`
  dan link CSS ber-hash diperbarui.
- **DOM reaktif WASM (`rupa.dom`)** — adapter WASM kini menerima selector
  maupun node handle, menyediakan `toggleClass`/`addClass`/`removeClass` serta
  binding `bindText`, `bindAttr`, `bindClass`, `bindValue`, dan `bindChecked`
  yang terhubung ke signal/effect. Binding form memasang listener `input`/
  `change`, mengembalikan disposer, dan membersihkan listener/effect saat
  scope dibuang; uji bridge mencakup update, event, dan dispose.
- **Harness browser dan benchmark DOM 10k** — `rupa test web` menjalankan
  harness Perl di `tests/browser/`; tes keyed, TodoMVC, dan renderer `.rpx`
  10.000 row memakai Firefox headless/Marionette. Workflow WASM CI memasang
  Firefox ESR dan menjalankan kategori ini. Benchmark baru di
  `examples/web-reactive/benchmark` mengukur render nyata, durasi klik, dan
  waktu sampai RAF tanpa ambang waktu yang bergantung mesin.

### Changed
- **Stdlib embedded dipindah dari `rupamod/` ke `modules/`** — proyek
  arsip di `Satriafile` sekarang `modules` (`projects.modules as mod`),
  jadi `~/.rupa/rupa_modules.tar` dan `bin/rupa` hanya memuat isi
  `modules/`. `rupamod/` menjadi registry module (submodule) untuk paket
  yang tidak perlu ikut binary, misalnya `rupamod/phpmyadmin` atau
  `rupamod/pq-client`. Build, test, README, `design/go.md`, `maps/`, dan
  `rupadocs` disinkronkan; peta barunya `maps/modules-layout.md`.
- **`range(a, b)` dan `[a..b]` kini setengah-terbuka** — nilai `b` tidak
  ikut lagi, sehingga `range(0, 10).sum()` = 45, sama dengan `for 10` dan
  `range` Python/JS. Sebelumnya endpoint inklusif (55), berbeda dari
  `for n`. `start >= end` menghasilkan array kosong. Parser `[a..b]` tidak
  berubah (tetap di-lower ke `range(a, b)`), jadi kedua bentuk selalu
  identik. `tests/execution/range.rp`, `tests/codegen/range.rp`, dan
  dokumentasi `rupadocs`/`maps/builtin.md` ikut diperbarui.
- **Normalisasi path import modul** — kandidat path modul menormalkan segmen
  `.` dan `..` sebelum pemeriksaan file/cache, sehingga ejaan path relatif
  berbeda menuju file yang sama memakai path kanonis. Penyusunan kandidat
  (`moduleTryCandidate`) memakai cek panjang + `memcpy`, bukan `snprintf`,
  sehingga warning `-Wformat-truncation` hilang dan path kelewat panjang
  gagal secara eksplisit.
- **Jam browser `nowMs()` monotonic** — bridge memakai `performance.now()`
  bila tersedia agar pengukuran durasi tidak terpengaruh perubahan jam sistem,
  dengan fallback `Date.now()`.
- **Target benchmark browser 10k diperjelas** — 16,7 ms adalah budget kerja
  per frame untuk update inkremental, bukan target full render 10.000 row.
  Audit `.rpx` mencatat sekitar 60.000 operasi bridge DOM per full render;
  Firefox headless lokal mengukur 847/889 ms, sementara hasil yang dilaporkan
  pengguna adalah Chrome 435/359 ms dan browser custom mode dev sekitar
  536 ms. Angka lintas browser belum sebanding; full-render budget menunggu
  pengukuran p50/p95 pada perangkat acuan. Jalur optimasi: keyed/granular
  update, uji `DocumentFragment`/batching, lalu virtualisasi atau chunking.
  Audit juga menemukan bridge menahan handle node setelah elemen dilepas dari
  DOM; stabilitas heap WASM/browser belum terbukti.

### Fixed
- **Kesetaraan `number` vs `decimal` salah** — `valueEquals()` menolak tipe
  berbeda, sehingga `bulan = minggu * ((hari * 30) / minggu)` (decimal
  `2592000000`) dianggap tidak sama dengan `bulan3 = hari * 30` (number
  `2592000000`), padahal `< <= > >=` dan aritmetika numerik menganggapnya sama.
  Perbandingan `==`/`!=` sekarang numerik lintas tipe dan exact: number dengan
  number lewat int64, decimal dengan decimal lewat f64, campuran hanya sama
  bila decimal adalah integer dalam range int64 yang sama (tanpa pembulatan
  double untuk integer besar). Diperbaiki konsisten di interpreter/IR
  (`valueEquals`), const-fold IR (`foldBinary`), backend C native
  (`rupa_cmp_num`), Track A WASM (`rt_eq`), dan Track B WASM (`buildEq`);
  `experiment/date.rp` kembali mencetak "Cara 3 sama dengan bulan". Regresi
  `tests/execution/decimal_equality.rp`, `tests/codegen/decimal_equality.rp`,
  dan `tests/wasm/decimal_equality.rp`.
- **Loop berheader `;` di dalam `while` gagal parse** — deteksi header gaya C
  (`init; cond`) mencari `;` pertama di seluruh rentang statement, jadi `;`
  milik `for` di dalam body `while` terbaca sebagai header `while`. Sekarang
  pencarian hanya untuk `for`/`rev`, berhenti di `{`/`:` pembuka body dan
  melewati token di dalam `()`/`[]`. `while i < 10 { for j = i; j < 10 { ... } }`
  berjalan normal.
- **Method class ikut tercetak saat `println(instance)`** — class belum punya
  policy visibilitas, jadi method (`construct`, `greet`, dst.) tersimpan
  sebagai entry fungsi di instance dan ikut tampil. Render object kini hanya
  menampilkan data: entry fungsi dilewati di `valuePrintTo`, `valuePrint`,
  `valueToString`, dan `rt_text_buf` (Track A). `println(new People())`
  mencetak `{}`, bukan `{construct: <function>}`. Metadata internal
  (`__*`, `_class`, `_created`, `_imports`) tetap disembunyikan.
- **Class dari modul tak terdaftar di `rupa test exec` dan render halaman** —
  registry tipe direset per program, tetapi cache modul tidak. Import yang
  dilayani dari cache tidak menjalankan body modul, jadi class/struct modul
  tidak terdaftar dan `new T()` gagal dengan `unknown type 'T' in new T()`.
  Terlihat di `tests/execution/moment.rp` setelah `chess_rules.rp`
  meng-import `rupa.moment`. `core/src/prompt/test_exec.c` dan
  `core/src/prompt/page.c` kini memanggil `moduleCacheReset()` bersama
  `analyzerReset()`. `rupa test exec` 57/57; `maps/module-cache.md` dan
  `design/compiler/module_cache.md` mencatat kontraknya.
- **Pemanggilan closure lewat nilai di WASM** — `obj.fn(...)` pada target
  WASM kini di-lower menjadi member-get + pemanggilan nilai, bukan
  `IR_INTERP`. `emitClosureCall` Track B membaca indeks tabel dan
  environment callee sebelum `g_env` ditimpa, dan callee berbentuk
  capture/param ikut mendapat sel frame. Track A memakai `rt_call_fn`
  untuk callee tanpa nama. Efeknya `rupa.reactive` (signal/computed/
  effect/batch/untrack/resource) berjalan di Track B lewat adapter
  `rupamod/reactive/wasm.rp`; regresi `tests/wasm/member_call.rp` dan
  `tests/wasm/reactive.rp`, `rupa test wasm` 29/29. Marker baru
  `wasm: track-b-only` melewati Track A untuk fitur yang belum ada di
  sana. Sisa kasus: param yang menutupi global saat di-capture masih
  terbaca dari sel global (`problems/27_12_2026.md`).
- **Segfault dan import dotted `rupadocs`** — normalisasi segmen path IR
  pengganti resolver lokal telah dilepas; resolver loader kini menerjemahkan
  path relatif dotted seperti `./app.main` dan `../modules.policy` menjadi
  path file/`index.rp` yang benar, sementara bentuk slash tetap didukung.
  Filter re-export juga
  mengabaikan entry object tanpa key sebelum membandingkannya dengan nama
  policy sebagai pertahanan tambahan.
- **Callback per-item TodoMVC** — handler toggle dan hapus kini menangkap ID
  masing-masing item, bukan variabel loop yang berubah. Tes browser memastikan
  aksi pada tab Semua dan Aktif hanya mengubah item yang diklik.
- **`dom.keyedApply` anchor WASM** — penempatan node kini berjalan dari
  kanan ke kiri atas `nextKeys`. Anchor selalu node di sebelah kanan yang
  sudah masuk DOM, dan hanya node baru atau node di `moves` yang dipindah.
  Sebelumnya adapter WASM bisa memanggil `insertBefore` dengan anchor yang
  belum jadi child (`Child to insert before is not a child of this node`).
  Alur yang sama dipakai `rupamod/dom/dom.rp` dan `rupamod/dom/wasm.rp`
  (helper `movedKey`). `tests/browser/run_keyed.pl` lulus semua di Firefox
  headless.

- **`IR_CHECK` `T[]` pada handle mc/mcc** — nama struct tidak lagi
  dipetakan menjadi `object[]`, jadi `Person[]` tetap memberi
  `memoryHandleTypeCheck` ukuran elemen (`sizeof(Person)`) untuk adopsi
  tipe handle. Tulis balik elemen struct (`arr[i].f = v` hasil lowering
  index_get + member_set + index_set) kini menyalin byte dari view
  bertipe sama di `memoryPtrAccess`. `tests/codegen/memory_typed_mc.rp`
  lolos (codegen 22/22, wasm 22/22).

### Added
- **Audio host ABI (`audioPlay`)** — builtin `audioPlay(path)` di target WASM
  memutar efek suara lewat import `rupa_host.audio_play(ptr,len)`. Bridge
  menyimpan cache `Audio` per path dan memakai clone agar suara pendek boleh
  tumpang tindih; kegagalan autoplay diabaikan. Helper ke-81 (`HELPER_COUNT`
  82), `IMP_AUDIO_PLAY` 33, allowlist capability `rupa go` dan MIME
  `.wav`/`.mp3`/`.ogg` di server statis ikut diperbarui.
- **Engine catur modular** — `examples/chess/engine` dipecah menjadi
  `piece.rp` (warna/jenis/glyph/nilai bidak), `board.rp` (koordinat, papan,
  serangan, generator langkah, kelas kotak), dan `chess.rp` (state, status,
  langkah, promosi, komputer, notasi, jam). `index.rp` tetap mengekspor
  ketiganya sebagai namespace `chess`.
- **Suara catur** — lima efek public domain di
  `examples/chess/assets/sounds/` (mulai, langkah, tangkap, skak, selesai)
  diputar dari client setelah aksi pemain/komputer, undo, dan waktu habis.

- **Landing page `examples/chess`** — halaman pembuka dengan progress
  loading 0–100% (`<progress>` + label persen), teks tahap, dan tombol
  "Mulai Bermain" yang baru tampil saat progress mencapai 100%. Latar
  memakai gradien + pola papan catur dari CSS, tanpa aset atau JS aplikasi.
  Aplikasi catur tetap tersembunyi sampai tombol diklik; jam baru berjalan
  setelah itu. Logika progress dan tombol ada di `app/client.rp` (WASM),
  markup di `res/page.rpx`, gaya di `assets/style.css`.

- **`mktemp(options?)`** — membuat file sementara privat (default) atau
  direktori (`dir: true`) secara atomik. Mendukung `base` sebagai prefix path
  dan `repeat` (1–1000; nilai lebih dari satu menghasilkan array path).

- **`builtinhelp(NO_PRETTY?)`** — mencetak daftar fungsi builtin global
  dalam JSON berurutan alfabetis, dengan nama dan arity metadata; argumen
  truthy memilih output satu baris. Fungsi mengembalikan `null`.

- **Global `fetch(url, config?)`** — builtin global tanpa import bergaya
  `fetch` JS untuk klien HTTP: `await fetch(...)` menghasilkan objek
  Response (`status`, `statusText`, `ok`, `url`, `redirected`, `headers`,
  `body`; method `text()`, `json()`, `headers.get()`, `headers.has()`) atau
  string error. Config mendukung `method`, `headers`, `body`, `redirect`
  (`follow`/`manual`/`error`), `timeout` (ms, `0` tanpa batas),
  `maxRedirects`, dan `insecure`; body tanpa `method` default `POST` dan
  body teks tanpa `Content-Type` memakai `text/plain;charset=UTF-8`.
  Lookup header tidak peka huruf besar/kecil di interpreter, mesin IR, dan
  backend C (fallback `valueObjectGet` untuk optimasi `.get("literal")`).
  Transport POSIX memakai `fork`/`execvp("curl")` tanpa shell dengan
  validasi URL/method/header dan file sementara `mkstemp`. Target WASM
  belum mendukung global `fetch` (tetap `netFetch` callback GET). Test
  `tests/execution/fetch.rp` dan `tests/codegen/fetch.rp`.

- **Range array `[a..b]` + global `range(a, b)`** — endpoint inklusif;
  `[0..11]` menghasilkan `[0,1,...,11]` dan di-lower di parser array menjadi
  `NODE_CALL range(0, 11)` sehingga identik dengan `range(0, 11)`, termasuk
  method array seperti `.sum()` (`[0..11].sum()` dan
  `range(0, 11).sum()` sama-sama `66`). Lexer kini hanya memperlakukan `.`
  sebagai desimal bila diikuti digit, sehingga `0..11` tidak gagal dan
  menghasilkan dua token `DOT` untuk parser. `range(start, end)` menerima
  dua bilangan bulat; `start > end` menghasilkan array kosong, argumen lain
  `TypeError`. Test `tests/execution/range.rp` dan `tests/codegen/range.rp`.

- **`dom.keyedApply` untuk keyed list** — hasil `keyedDiff` (LIS) kini
  diterapkan ke host lewat `remove`/`insertBefore`/`move`, sehingga node
  yang bertahan dipakai ulang dan listener tidak hilang. Tersedia di
  adapter server/JS (`rupamod/dom/dom.rp`, shared `keyed.rp`) dan WASM
  (`rupamod/dom/wasm.rp`, memakai `domRemove`/`domInsertBefore`/`domMove`).
  Diuji di `tests/execution/dom.rp`; build `examples/web-reactive/todo`
  tetap lolos. Adapter WASM mempertahankan salinan kecil algoritme keyed agar
  implementasinya mandiri dari adapter server.

- **`try`/`catch` di semua backend** — `NODE_TRY` di-lower menjadi
  `IR_TRY_START`/`IR_TRY_END`/`IR_TRY_CATCH`.
  Mesin IR memakai `tryStack` + `frameTryRecover`; backend C native memakai
  state `RupaTry` per fungsi + dispatch error setelah tiap instruksi sehingga
  sisa body try tidak jalan, dengan pesan TypeError/ReferenceError selaras
  interpreter. `tests/wasm/unsupported.rp` kembali ke `new T(n)`.
  `rupa test codegen` 22/22 hijau. Lihat entri async/await di bawah.

- **Async/await di backend WASM & native C** — plain `await` diturunkan ke
  opcode baru `IR_AWAIT` (nilai handle `{status,data,error}` dibuka menjadi
  data/error; nilai non-handle dikembalikan apa adanya). Fungsi
  `: promise`/`async` membungkus return/fallthrough menjadi handle SUCCESS
  dan error body menjadi handle ERROR di backend C native, Track A
  (`rt_promise_obj`/`rt_await`), dan Track B (`H_PROMISE`/`H_AWAIT`, helper
  ke-80/79, `HELPER_COUNT` 81). `await` beropsi loader/timeout dan legacy
  `async expr` tetap `IR_INTERP` dan ditolak jelas di WASM.
  `tests/wasm/async_await.rp` kini differential (bukan expect-fail) dan lulus
  identik di baseline/Track A/Track B. `rupa test wasm` 25/25 (24
  differential + `unsupported.rp` expect-fail).

- **`sizeof(Type)` di backend WASM** — nama tipe scalar, struct/class
  terdaftar, nested struct, dan `T[]` di-lower menjadi konstanta angka
  `IR_CONST` saat rewrite, memakai layout C-style yang sama dengan
  interpreter (bukan ukuran sel WASM). `sizeof(handle)` tetap fallback
  `IR_INTERP`. Uji differential baru `tests/wasm/sizeof.rp`;
  `tests/wasm/unsupported.rp` dipindah ke `try`/`catch`.

- **Fix cek parameter tipe di codegen C** — `IR_CHECK` dengan `funcName`
  NULL dulu ditulis sebagai string kosong `""` oleh `cstr()`, sehingga
  `rupa_check` menjalankan jalur return-type dan meloloskan `null`.
  Sekarang memakai `cstrOpt()` yang menulis `NULL`, jadi parameter opsional
  tetap divalidasi untuk argumen yang diberikan.
- **Jam catur + autoplay komputer di `examples/chess`** — dua jam hitung
  mundur 5 menit per sisi memakai `rupa.moment.getCountdown` (teks
  `MM:SS`, pembulatan ke atas, sisi aktif disorot); waktu habis menandai
  permainan selesai lewat `chess.flagTimeout`. Tombol "Komputer"
  menyalakan/mematikan autoplay sisi Hitam (`chess.computerMove`: pilih
  tangkapan bernilai tertinggi, promosi jadi ratu) dengan jeda 450 ms
  lewat `timerSet`; Undo membatalkan balasan komputer sekaligus. Adapter
  `rupamod/moment/wasm.rp` menyediakan `getCountdown` untuk timestamp
  angka di target WASM memakai host `nowMs()` (parser tanggal string tetap
  di modul interpreter). `HANDLER_POOL_BYTES` dinaikkan 16 KB → 256 KB
  karena closure timer tick dibuat tiap detik.

- **Helper string/array + modul namespace di backend WASM** — metode
  `slice`/`lower`/`upper`/`trim`/`contains`/`startsWith`/`endsWith` (string)
  dan `push`/`pop` (array) di-lower ke helper runtime WASM (helper 68–76)
  sehingga tidak lagi jatuh ke `IR_INTERP`; builtin `len`, `isNull`,
  `toNumber`, `toString` dikenali dari nama callee meski callee bertipe
  fungsi. Import modul lokal kini menerima `import * as m from ./mod`,
  `import m from ./index` untuk modul ber-`namespace`, serta re-export
  `export * from ./file` (tingkat modul maupun di dalam blok `namespace`)
  untuk target WASM; IR interpreter tetap memakai trampoline AST.
  Contoh `examples/chess` (engine `@chess` + SSR + hydrate) kini lolos
  `rupa go build` dan `rupa go dev`.

- **SSR + hydrate WASM** — integrasi target WASM dengan sistem yang sudah
  ada. Template `.rpx` dirender server lewat `rupa.view` + engine
  `bade/src/rpx.c` (`renderDocument`/`renderAll`); WASM hanya hydrate DOM
  yang sudah ada lewat `app/client.rp` dengan `import dom from rupa.dom`.
  Adapter `rupamod/dom/wasm.rp` memetakan subset API `rupa.dom` ke builtin
  host `dom*`; compiler WASM me-resolve `rupa.dom` ke adapter itu dan
  menurunkan member call namespace (`dom.text(...)`) menjadi panggilan
  langsung. Bridge menerjemahkan selector `@nama` menjadi `[id="@nama"]`
  dan memuat manifest/wasm relatif terhadap `import.meta.url`. `rupa go
  dev/build` mendeteksi `app/client.rp` + `serve.rp`: dev menjalankan SSR
  server + watcher/reload (build id dev ikut hash sumber `.rp/.rpx/spec`),
  build menulis halaman SSR lalu menyalin wasm/manifest ke `dist/__rupa/`.
  Demo `examples/web-reactive/todo` dimigrasi ke SSR + hydrate (hapus
  compiler template client `wasm_rpx.c` dan `res/view/app.rpx`).

- **Auto reload browser di `rupa go dev` tanpa `serve.rp`** — dev server
  default (dipakai proyek SSR/statis seperti `examples/todos`) kini
  menyisipkan script kecil ke halaman HTML. Script mem-polling endpoint
  `/__rupa/dev` tiap 1 detik; endpoint mengembalikan stamp dari mtime/ukuran
  file `.rp/.rpx/.css/.js/.mjs/.html` di root project. Stamp berubah →
  `location.reload()`. Watcher di server memantau stamp yang sama tiap
  400 ms dan mencetak `watch: perubahan file terdeteksi` di terminal, jadi
  ada umpan balik tanpa reload manual. Aktif hanya bila `hot.reload` true
  dan tidak ikut ke hasil `rupa go build` (build statis tetap bersih tanpa
  script). Halaman WASM tidak berubah karena sudah memakai polling
  `manifest.json` + watcher rebuild sendiri.

- **TodoMVC client-only + `domValue` WASM** — contoh baru
  `examples/web-reactive/todo` ditulis 100% Rupa (tanpa file JS aplikasi):
  tambah item, toggle selesai, filter semua/aktif/selesai, hapus, dan
  bersihkan item selesai memakai DOM builtins + `domValue(node)` untuk
  membaca `.value` input. Host ABI `rupa_host.dom_get_value` ditambahkan
  (allowlist capability kini 31 helper; bridge generated membaca `.value`
  field form), backend Track B memetakan `domValue` ke helper
  `H_DOM_VALUE`, dan `len(array)` diperbaiki membaca panjang aktual di
  header `+0` (bukan kapasitas `+4`) sehingga append berulang benar.
  `tests/wasm/host/check_budget.mjs` menerima argumen folder proyek dan CI
  memeriksa counter + todo; hasil todo: `app.wasm` 29099 B / ~9.1 KB gzip,
  bridge 17607 B / ~4.9 KB gzip, `capabilities=12`, `source_js=0`.

- **Penyimpanan modul tunggal di `~/.rupa`** — satria mengekspansi
  placeholder `{user}` pada path Buildfile/Satriafile (`/home/{user}`
  menjadi `$HOME` di POSIX dan `%USERPROFILE%` di Windows), sehingga
  arsip `rupa_modules.tar` dan embed tujuan berada di `~/.rupa`. Bade/rupa
  membaca dan mengelola satu arsip `~/.rupa/rupa_modules<ext>` serta
  ekstraksinya di `~/.rupa/extracted`; tidak ada lagi pemisahan
  global/local maupun penyimpanan modul di `/tmp`. `-g` lama diterima
  tanpa efek, dan usage CLI modul memakai nama `bade`.

- **Shorthand jumlah loop `for 3` / `rev 3`** — literal angka saja;
  diekspansi menjadi loop `for`/`rev` biasa dengan counter `i`
  (`for i = 0; i < 3` / `rev i = 3; i > 0`) tanpa kind baru, berlaku
  untuk body `:` maupun blok.

- **`for k, v of arr` dan `rev k, v of arr`** — loop array berpasangan:
  `k` binding indeks, `v` binding elemen; `rev` membaca dari elemen
  terakhir. Didukung di parser, interpreter, IR, codegen C, formatter,
  dan debug AST. Parser menerima binding kedua sebagai `LITERAL_ID`
  (hasil posisi value setelah koma), sehingga bentuk `for k,v of arr`
  tanpa spasi tidak lagi jatuh ke loop range kosong. Test regresi di
  `tests/execution/for_in.rp` + `tests/codegen/for_in.rp`.

- **`spec`/`spec.example` terlihat + `rupa spec web` format baru** — nama
  utama konfigurasi proyek kini `spec` dan `spec.example` (tanpa titik di
  depan); `.spec`/`.spec.example` tetap didukung dan dipakai sebagai
  fallback sehingga proyek lama tidak perlu migrasi. `rupa spec web`
  menghasilkan `spec.example` dengan format map (`root:`, `settings: { ... }`,
  `view.engine`, `build`, `hot.*`, `alias_paths`). `rupa spec -e/-d`
  mempertahankan pasangan nama sumber (visible ↔ legacy).

- **Template bridge web di-embed ke binary** — `runtime/web/host.js.template`
  di-embed lewat `bade.embedded.webhost` sehingga `rupa go dev/build` jalan
  di luar root repositori tanpa bergantung cwd; `RUPA_WEB_TEMPLATE` tetap
  menjadi override, dan pencarian fallback file/ancestor tersedia untuk
  build tanpa satria.

- **`rupa.keyboard` + builtin `ctrl`/`SIGINT`/`input`** — modul native
  `keyboard` (`key()`, `readLine(prompt?)`) untuk baca tombol/baris raw
  terminal; global `ctrl(ch)` (kode kontrol ASCII, mis. `ctrl('C') == 3`),
  konstanta sinyal POSIX `SIGINT`/`SIGHUP`/`SIGTERM`/`SIGQUIT`, dan
  `input(prompt?)` tersedia tanpa import. `toNumber` global kini
  mengikuti kontrak `rupa.io` (string invalid → `null`, bukan `0`).
  Test: `tests/execution/keyboard.rp`.

- **Anotasi `T[]` pada alokasi `mc`/`mcc`** — handle mentah `mc(n)`
  dan `mcc(count, size)` kini bisa diberi anotasi `number[]`,
  `Person[]`, dan seterusnya. Anotasi memasang tipe elemen ke handle,
  sehingga indeks dan member struct memakai ukuran elemen `T`. Tanpa
  anotasi, `mc` tetap blok byte mentah untuk `ptr`. Berlaku di
  interpreter, mesin IR, dan backend C.

- **Format `%s` membaca handle string** — `%s` pada `dupl("hello")`
  mencetak `hello`, bukan `<ptr>`; handle `new String()` dibaca lewat
  slot string-nya. Pointer non-string tetap `<ptr>`; berlaku di
  interpreter, mesin IR, backend C, dan `snprint`.

- **Format `%p` untuk print/println/snprint** — `%p` mencetak alamat
  pointer (`0x...`, paritas `printf` C) untuk `VALUE_PTR` non-null;
  `null`/bukan pointer mencetak `(nil)`. Sebelumnya `%p` tidak dikenali
  sebagai konversi sehingga `println("%p", p)` mencetak `%p <ptr>`.
  Berlaku di jalur interpreter, mesin IR, backend C, dan `snprint`.

- **Array `sort` berarah + literal postfix** — `sort(arr)`,
  `sort(arr, "asc"|"desc")` (builtin global), `arr.sort(order?)`, dan
  `collections.sort(arr, order?)` memakai satu implementasi
  (`collectionsSort`); default `"asc"`, nilai order lain menghasilkan
  `TypeError` (`sort() order must be "asc" or "desc"`), dan array asli
  tidak diubah. Parser kini menerima literal array diikuti postfix
  (`[1,2,3].sort("desc")`, `[1,2,3].length`, `[1,2,3][0]`).
  `reverseList` di `rupamod/dom/dom.rp` memakai loop `rev`.

- **Host ABI WebAssembly Track B (DOM & platform)** — builtin host
  Track B (`domQuery`, `domCreate`, `domText`, `domSetText`, `domSetAttr`,
  `domSetProp`, `domAppend`, `domInsertBefore`, `domRemove`, `domMove`,
  `domOn`, `domOff`, `domFocus`, `domScrollIntoView`, `domBatchBegin/End`,
  `logWrite`, `storageGet/Set`, `navPush/Replace/Current`, `nowMs`,
  `random`, `timerSet/Clear`, `queueMicrotask`, `netFetch`, `netAbort`)
  dipetakan ke helper runtime baru (`wasm_runtime_dom.c`,
  `wasm_runtime_host.c`). Import `rupa_host` (30 fungsi: 17 DOM + 11
  platform + 2 network) hanya ditambahkan bila program memakai builtin
  host (total 32 import bersama 2 WASI; program WASI murni tetap 2
  import dan valid di wasmtime); handler event/timer/microtask disimpan di
  tabel heap 1024 sel dan dipanggil host lewat export `rupa_dispatch`.
  `netFetch(url, fn)` mengembalikan id request dan handler `(status, body)`
  dipanggil lewat export `rupa_resume`; `netAbort(id)` membatalkan request
  aktif lewat `AbortController` dan menekan resume. Bridge generated
  `runtime/web/host.js.template` kini memuat binding DOM (handle node
  integer, listener delegasi root per jenis event, batch queue),
  localStorage, history, Date/Math, timer map, microtask, fetch/abort,
  dan pelaporan error. Uji mock Node di `tests/wasm/host/` (`run_host.mjs`
  21 call/64 write, `run_bridge.mjs` fake DOM + abort, benchmark boundary
  dan update 10k baris, `check_budget.mjs`). Contoh counter
  `experiment/webwasm` memakai DOM/event sepenuhnya di Rupa; bridge
  15142 B mentah / ~4.2 KB gzip (< 8 KB gzip), `app.wasm` 14657 B /
  ~5.4 KB gzip, `source_js=0`, `generated_js=1`. Kontrak
  `include/runtime/wasm/host.h` diperbarui.

- **Keamanan web WASM: CSP, capability import minimal, sanitasi DOM** —
  `rupa go build/dev` menulis meta CSP di `index.html` (`default-src
  'self'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self'; img-src
  'self' data:; connect-src 'self'; object-src 'none'; base-uri 'none';
  form-action 'self'`; tanpa `'unsafe-eval'`/inline script). Backend Track B
  kini hanya mengimpor helper `rupa_host` yang dipanggil IR (maks 30; counter
  contoh 7 helper + 2 WASI = 9 import) memakai `gWasmImportMap`; `goWasmEmit`
  mengaudit section import WASM terhadap allowlist, menolak import tak dikenal
  sebelum output ditimpa, dan menulis daftar `capabilities` ke `manifest.json`.
  Bridge generated menyaring batas DOM: tag `script`/`iframe`/`object`/`embed`/
  `style`/`link`/`meta`/`base` dsb. ditolak, atribut `on*`/`style`/`srcdoc`/
  `http-equiv` dan properti `innerHTML`/`outerHTML`/`srcdoc`/`style`/`__proto__`
  ditolak, URL `javascript:`/`vbscript:`/`data:` non-gambar ditolak, teks
  selalu lewat `textContent`; pelanggaran dilaporkan ke overlay error. Uji
  baru `tests/wasm/host/run_security.mjs` (`bridge_security.rp`),
  `check_budget.mjs` memeriksa CSP + `capabilities`, dan CI menjalankannya.
  Contoh `experiment/webwasm` kini `app.wasm` 13901 B / ~5.2 KB gzip,
  bridge 17397 B / ~4.9 KB gzip, `capabilities=9`.

- **Pembaruan WASM 20 Des 2026** — stream `print(stdout, ...)` /
  `print(stderr, ...)` dan variabel string bertipe
  (`IR_STRSLOT_GET`/`IR_STRSLOT_SET`) didukung kedua track; `rupa test
  wasm` 17/17 (16 differential + `unsupported.rp` expect-fail); reactive
  nested effect disposal + diamond test; benchmark 10k baris create+update
  (~12–15 ms total, 50k call host mock Node) dan boundary (~66–142
  ns/call); CI `.github/workflows/wasm.yml` + budget CSP `check_budget.mjs`;
  docs
  `guide/router.md`, `modules/syntax/app.md`, `syntax/reactive.md`,
  `modules/syntax/reactive.md`, `syntax/client-template.md` + maps
  disinkronkan.

- **Backend WebAssembly (`--target wasm32` / `wasm32-c`)** — Track B
  (`--target wasm32`) mengeluarkan module WASM langsung (encoder LEB128,
  module WASI `fd_write`/`proc_exit`, export `_start`, `rupa_start`,
  `rupa_alloc`, `rupa_free`, `rupa_gc`, `rupa_dispatch`, `rupa_resume`,
  `memory`; import
  `rupa_host` kondisional bila memakai builtin host); Track A
  (`--target wasm32-c`) menghasilkan C standalone lalu mengompilasi dengan
  `clang --target=wasm32-wasi`. Subset bersama: nilai
  null/number/decimal/boolean/string, array/object dasar (alloc, member,
  index, `length`, equality struktural, render), variabel dengan `const`
  guard, aritmetika `+ - * / %` dan unary `-` (modulo decimal/mixed
  memakai `fmod`, disamakan juga di IR fold/execute), perbandingan,
  logika `! && ||`, branch/jump/return, fungsi + rekursi, binding implisit
  loop `for`/`rev` lewat `IR_PROBE_ABSENT`/`IR_UNBIND`, `print`/`println`
  multi-arg, dan `check` tipe number/decimal/boolean/string. Format string
  `print` printf-style (`%s/%d/%i/%u/%x/%X/%o/%f/%F/%e/%E/%g/%G/%c/%%`,
  flag/width/presisi) didukung di Track A dan Track B. Track B memakai
  nilai sel 16 byte `{tag, len, payload}` (decimal = bit f64), shadow
  stack dengan area presence per nama, bump heap, 65 helper runtime
  (36 inti+format, 16 DOM, 13 platform/network), dan 13 tipe tetap. `IR_MARK_PUB`
  (no-op metadata), `IR_CAST` (salin nilai), enum konstan (di-lower ke
  `IR_ALLOC` object + `IR_MEMBER_SET` + binding member, dengan counter
  auto-increment/eksplisit/reset; enum bertipe `color`/nilai non-literal
  tetap fallback `IR_INTERP`), top-level global lintas fungsi (Track B:
  sel global data modul + fallback presence; Track A: `static Val gv_N`),
  dan closure tanpa/dengan capture lewat `IR_INTERP` + indirect call
  (`tests/wasm/closure.rp`, `tests/wasm/closure_capture.rp`, environment
  bersama untuk capture lokal), class/struct/module lokal (lowering IR
  murni), stream `print(stdout/stderr, ...)`, variabel string bertipe
  (`IR_STRSLOT_GET`/`IR_STRSLOT_SET`), dan enum konstan lewat IR murni
  didukung di kedua backend. Opcode/fitur di luar subset (`IR_REALLOC`,
  `IR_FREE`, `IR_INTERP` untuk `sizeof`/`new T(n)`/`try`/async/stdlib
  module/enum `color`/non-literal) ditolak dengan error
  jelas. Bridge host ada di `runtime/web/host.js.template` dan uji
  differential di `tests/wasm/` (`hello`, `arith`, `format`, `format_ext`,
  `decimal`, `loop_binding`, `array_object`, `global_pub`, `enum`,
  `stream`, `string_slot`, `closure`, `closure_capture`, `class`, `struct`,
  `module`, `unsupported`) dijalankan dengan wasmtime
  51.0.2 (Node WASI tetap tersedia); `rupa test wasm` 17/17. Arah transpile
  ke JS dibatalkan;
  section `transpile` dihapus dari `.spec`.

- **Infinite loop `for _` dan `rev _`** — wildcard `_` pada `for`/`rev`
  membuat loop tanpa kondisi sampai `break`/`return`; tersedia dalam bentuk
  blok (`for _ { ... }`) dan `:` satu baris (`for _: ...`). `for` dan `rev`
  sama-sama didukung. `_` bukan variable loop sehingga tidak ada binding
  yang dibuat. Berjalan di interpreter, IR, `rupa fmt`, dan codegen C.

- **Modul `paint` + library C++ `multimedia`** — modul native raster 2D
  (`bade/src/paint.c`) yang memanggil library C++ `multimedia`
  (`multimedia/src/graphic/graphic.cpp`) lewat C ABI. API: `image`, `fill`, `pixel`,
  `line`, `rect`, `frame`, `circle`, `ring`, `savePng`, `saveBmp`, `save`,
  `free`. PNG ditulis tanpa dependensi eksternal; BMP 24-bit juga
  tersedia. Bekerja lewat `import paint from rupa` di interpreter, IR, dan
  binary hasil `rupa <file> -o` (codegen ikut menautkan `libmultimedia.a`).

- **Modul `moment` (`rupamod/moment`)** — pustaka waktu yang ditulis
  dengan Rupa (dipindahkan dari `experiment/moment`): class `Moment`
  (`timeAgo`, `delta`, `countdown`, `expired`, `schedule`) dan helper
  `ref`, `create`, `getMoment`, `getTimeAgo`, `getBirthday`,
  `getExpired`, `getSchedule`, `getCountdown`. Akses lewat
  `import Moment from rupa.moment` (atau `import * as moment from rupa.moment`).

- **Modul `session` (`rupamod/session`)** — session stateless berbasis
  signed cookie HMAC-SHA256: `createSession`, `readSession`,
  `createSessionWithKey`, `readSessionWithKey`, `secretKey`, `cookieValue`,
  `setCookieHeader`, `clearCookieHeader`. Key diambil dari
  `.spec.settings.secretKey`; gunakan varian `*WithKey` untuk key eksplisit.

- **`spec.settings.secretKey`** — section `settings:` di `.spec` kini
  membaca `secretKey` dan mengeksposnya sebagai `spec.settings.secretKey`
  (string, atau `null` bila kosong/`-`). Template `.spec.example` ikut
  memuat `secretKey: -`.

- **`random()`** — builtin global yang mengembalikan `decimal` acak
  `0 <= x < 1` dari `/dev/urandom` (fallback `rand()`), tanpa import.
  Tersedia di interpreter, IR, REPL, dan codegen C.

- **`yield`** — `yield expr` di dalam function mengumpulkan value ke array
  dan function mengembalikan array itu saat selesai, sehingga
  `for v in gen(...)` langsung bisa dipakai. Bekerja di interpreter, IR,
  REPL, `rupa fmt`, `rupa ast`, dan codegen C; `yield` milik function
  terdalam dan function tanpa `yield` tidak berubah.

- **Destructuring** — `[a, b] = arr` membongkar array berdasarkan
  posisi dan `{name, age} = obj` membongkar object berdasarkan key.
  Rename key dengan `{x: p}`, ambil sisa dengan `...rest` di akhir pola
  (array atau object), serta `const`/`pub` pada pola. Item/key yang
  tidak ada menjadi `null`; RHS dengan tipe salah menjadi error runtime.
  Berjalan di interpreter, IR, REPL, `rupa fmt`, `rupa ast`, dan codegen C.

- **`try` / `catch`** — `try { ... } catch(error) { ... }` (dan
  `catch { ... }` tanpa parameter) menangkap error runtime. Statement di
  dalam `try` berhenti pada error pertama, pesan error di-bind ke
  variable catch sebagai string, error yang tertangkap tidak dilaporkan
  lagi, lalu program lanjut setelah `catch`. Bekerja di interpreter,
  IR (`rupa <file>`, `irexec`), REPL multiline, `rupa fmt`, `rupa ast`,
  dan codegen C.

### Fixed

- **Validasi anotasi parameter function + daftar type lengkap** — nama
  tipe parameter yang tidak dikenal (mis. `any`) kini ditolak dengan
  `TypeError` di interpreter dan IR; pseudo-type `Event`/`Input`/`promise`
  tetap longgar. Parameter bersifat opsional: argumen yang tidak diberikan
  diikat ke `null`, jadi `f(x: string); f()` sah (`x = null`), sementara
  argumen yang diberikan tetap divalidasi termasuk `null` eksplisit
  (`f(a: number, b: number)` dipanggil `f(1)` -> `b = null`; memanggil
  `f(1, null)` tetap `TypeError: expected 'number', got 'null'`). Jalur
  interpreter juga menyamakan validasi
  anotasi dengan IR: nama tipe tak dikenal ditolak dan struct divalidasi
  layout-nya. `rupadocs/res/syntax/annotation.md` memuat tabel lengkap
  type yang didukung (termasuk `unknown`, `FILE`, `ptr`, `function`,
  `null`, array, struct/class, `void`/`promise`, `Event`/`Input`).

- **Write-back mutasi array dari dalam function** — `push`/`pop` pada
  array milik scope induk kini menulis balik ke binding yang benar-benar
  dibaca, bukan membuat shadow lokal di frame function. Ekspresi
  `cond ? x.push(1) : y.push(2)` di dalam function mengubah array
  pemiliknya (mis. `experiment/tern_in_func.rp` menghasilkan `x: 1, y: 0`),
  termasuk lewat `if`, ternary, `pop`, dan field object bersarang; mutasi
  variabel lokal tetap lokal. Regresi di `tests/execution/array_methods.rp`.

- **Short-circuit `&&`/`||` di IR** — operand kanan sebelumnya ikut
  dibangun di blok yang sama sebelum branch, sehingga efek samping
  (`cond && arr.push(x)`) dan indeks (`inBoard(...) && board[...]`) tetap
  dievaluasi walau sisi kiri sudah menentukan hasil. Sekarang operand
  kanan dibangun di blok `log.rhs`, jadi short-circuit berlaku di
  interpreter IR dan backend WASM. Ini memperbaiki langkah pion ilegal di
  `examples/chess`: pion tidak lagi melompat ke kotak terisi untuk
  menangkap bidak/ratu, dan pengecekan serangan tidak membaca kotak di
  luar papan.

- **Material tidak cukup di `examples/chess`** — `case kind` memakai pola
  alternatif `|` yang di Rupa dibaca sebagai operator pipe, sehingga pion
  dan ratu tidak dikenali dan posisi K+P atau K+Q dianggap seri. Diganti
  dengan `if` eksplisit untuk P/R/Q dan N/B.

- **`rupa go dev` tanpa `serve.rp` pada entry app-style** — eksekusi
  prototipe `main.rp` di awal mode dev sebelumnya menghentikan proses bila
  entry memakai `main()`/`class main` (butuh `req`/`res`, mis. contoh
  `examples/todos`, sehingga muncul `req is not defined`). Prototipe itu
  kini dijalankan senyap dan kegagalannya tidak membatalkan dev server;
  halaman tetap dijalankan per request seperti biasa.

- **`sizeof(Struct)` di IR dan backend C** — deklarasi struct kini
  dijalankan lewat `IR_INTERP`, sehingga analyzer mengenal layout untuk
  `sizeof(Name)` dan validasi anotasi. Sebelumnya `sizeof(Person)` di
  `rupa irexec` dan binary `-o` menghasilkan `undefined`.

- **Member struct lewat handle di backend C** — helper `rupa_member_get`
  dan `rupa_member_set` kini meneruskan `VALUE_PTR` ke
  `memoryMemberGet/Set`. Sebelumnya akses field struct handle (termasuk
  array of struct) gagal dengan `member access on non-object`.

### Changed

- **Indent REPL mengikuti pasangan bracket** — baris yang dimulai
  bracket penutup (`}`, `]`, `)`) turun satu level dan sejajar dengan
  pembukanya (0 spasi untuk blok terluar), tidak lagi tetap di indent
  aktif. Ini berlaku untuk blok `{}` dan array/argumen multi-baris
  `[` ... `]` / `(` ... `)`. Indent dihitung
  ulang dari baris-baris yang sudah diketik tiap refresh display, jadi
  mengetik atau menghapus `}` langsung memperbaikinya, termasuk blok
  bersarang.

- **Segmen ketiga header loop dipakai** — `for i = 0; i < 10; i += 2`
  kini menjalankan step tiap iterasi dan GANTI tambahan bawaan (+1/-1),
  jadi hasilnya 0, 2, 4, 6, 8 seperti `for` di C. Sebelumnya segmen
  ketiga diabaikan diam-diam. Berlaku juga untuk `rev` (`i -= 2`),
  interpreter, IR, `rupa fmt`, dan codegen.

- **Arah `for`/`rev` ditegakkan di parser** — `for` selalu maju dan hanya
  menerima condition `<`/`<=`; `rev` selalu mundur dan hanya menerima
  `>`/`>=`. Condition berlawanan arah (`for i = 0; i > 5`, `rev i = 5;
  i <= 0`) kini `SyntaxError` dengan pesan yang menyebut operator arah
  yang benar, bukan loop yang jalan dengan arah lain. `rupa exec` juga
  melaporkan error parse ini (dulu dibuang diam-diam).

### Security

- **Whitelist file statis `rupa go dev`/`go build`** — mount statis dulu
  melayani file apa pun di akar project, jadi `/data/app.db` (SQLite),
  `/app/main.rp`, atau `.env` bisa diunduh lewat URL dan ikut tersalin ke
  `dist/`. Kini hanya ekstensi aset publik yang dilayani (HTML, CSS, JS,
  JSON, gambar, font, media, PDF, `.php` dieksekusi) dan path dengan
  segmen berawalan titik selalu 404. Build memakai jalur yang sama,
  sehingga data seperti `data/app.db` tidak lagi masuk `dist/`.

### Added

- **`printlog(...)` — log ke console browser** — global builtin seperti
  `println` (multi-arg + printf-style, tanpa newline) yang mengirim
  pesan ke `console.log` browser, bukan stdout server. Antrean diambil
  `rupa.dom` sebagai script `log`: ikut `dom.responseJson()` untuk event
  tanpa reload, dan disisipkan `renderDocument` sebagai
  `<script>console.log(...)</script>` untuk halaman penuh.

- **Patch HTML tanpa reload untuk `rupa.dom`** — `dom.html(marker, html)`
  mencatat pengganti elemen (diterapkan lewat `outerHTML`),
  `dom.responseJson()` menyertakan `html`, dan runtime browser mengirim
  seluruh field form `POST` (termasuk `id`/input teks) ke server. Contoh
  `examples/todos` kini punya CRUD penuh: tambah, ubah status, dan hapus
  daftar tanpa reload; marker item berulang memakai id unik berbasis data
  (`@todoItem-{{id}}`) dan class (`todoItem`, `todoOpen`, `todoDone`).

- **`favicon` pada shorthand `<Layout/>`** — `<Layout favicon="…" />`
  kini menghasilkan `<link rel="icon" …>` di `<head>`. Nilai boleh URL
  biasa/data URI atau pasangan atribut `key:value`
  (`favicon="data:,"` untuk favicon kosong,
  `favicon="rel:apple-touch-icon, href:/apple.png, sizes:180x180"`).
  Koma di dalam data URI dipertahankan; hanya koma yang diikuti nama
  atribut dikenal yang menjadi pemisah.

- **Target event fleksibel untuk `@onclick`** — target marker kini boleh
  selector CSS berkutip, jadi tidak bergantung pada id marker yang unik:
  `@onclick: ".card"`, `@onclick: "#picker"`,
  `@onclick: "button.primary"`. Bentuk lama `@onclick:abc` tetap jalan;
  tanpa kutip, `abc.class` berarti `id="@abc"` + class `.class`.
  Registry event menyimpan flag `css`, `dom.dispatch()` mencocokkan
  selector ternormalisasi, dan `renderDocument` menyisipkan metadata
  `{target, selector, event}` (`window.__rupaTargets`) untuk runtime
  browser. Listener klik mencocokkan elemen dengan `element.matches()`
  lalu mengirim target yang cocok ke server; fallback id berawalan `@`
  tetap tersedia.

- **SQLite nyata untuk `db.open`** — `db.open("sqlite://…")` kini
  mengembalikan koneksi dengan method `exec(sql, params?)`,
  `query(sql, params?)`, dan `ping()`. Backend native di
  `bade/src/sqlite.c` memakai libsqlite3; parameter `?` di-bind dari array
  (bukan interpolasi string), direktori induk dibuat otomatis, dan
  kegagalan SQL dilaporkan sebagai `ok: false` + `error` tanpa exception.
  `examples/todos` sekarang menyimpan tugas ke
  `data/<spec.settings.dbname>.db`, membuat tabel saat request pertama,
  lalu menampilkan daftar dari database.

- **Body respons halaman boleh object JSON** — hasil `main()` /
  `construct()` berbentuk `{ status, location, contentType, body }` kini
  menerima `body` berupa object/array/angka/bool dan menyerialisasikannya
  ke JSON. `app/health.rp` memakai `pub main()` untuk mengembalikan
  `{"status":"Ok","database":"connected",…}` (atau 503 +
  `{"status":"Error",…}` bila SQLite gagal dibuka) sehingga endpoint
  health tidak perlu menyusun string JSON manual.

- **Pragma `@unsafe:html` + larangan HTML mentah di `render`** — `render(el,
  "<h1>x</h1>")` kini gagal dengan `UnsafeHtmlError`. File yang memang perlu
  menyuntik HTML menulis pragma sekali di bagian atas (sebelum kode, boleh
  sesudah `import`): `@unsafe:html`, `` `unsafe html` ``, atau `'unsafe
  html'`. Dengan pragma itu, tag HTML juga bisa ditulis langsung sebagai
  literal string (`h = <h1>Hi, {name}!</h1>`) tanpa bentrok dengan operator
  `<`; isi `{expr}` tetap diinterpolasi. Jalur aman tetap marker
  `{{path}}`/`{{{path}}}` di template.

- **Server default `rupa go dev` tanpa `serve.rp`** — bila `serve.rp` tidak
  ada, dev server menyajikan aplikasi langsung: `/` dari entry `app/main.rp`
  atau `main.rp`, path lain sebagai halaman otomatis `app/<path>.rp`
  (fallback `app/<path>/main.rp`), lalu file statis di akar project seperti
  `python3 -m http.server`. Halaman di-parse ulang tiap request (modul lokal
  ikut di-reset), jadi hot reload aktif tanpa konfigurasi tambahan. Hasil
  halaman berupa object `{ status, location, contentType, body }` kini
  diterapkan ke respons HTTP.

- **Catatan network `rupa go dev`** — setiap request mencetak satu baris
  `PATH METHOD STATUS TYPE SIZE TIME` (`TIME` = durasi milidetik, `TYPE` =
  MIME tanpa charset). Berlaku untuk server app-style
  (`http.createServer`), `handle(method, path)`, dan dev server default;
  server biasa serta `rupa go build` tidak menulis log ini.

- **Marker event `@event:target`** — handler view dapat dideklarasikan di
  sumber Rupa: `@onclick:abc` membungkus `handleClick(e: Event)` dan
  merujuk elemen `id="@abc"`. Marker mendaftar ke registry event; prefix
  `on` menjadi nama event (`onclick` → `click`). `rupa.dom` menambah
  `handlers()` dan `dispatch(target, event, payload)`, dan `hydrate()`
  memasang handler marker ke host.

- **Interpolasi ekspresi `{expr}`** — kurung tunggal kini menerima ekspresi
  penuh, bukan hanya nama variabel: `"{x + 1}"`, `"{user.name}"`,
  `"{f()}"`. Bentuk lama `{{expr}}` tetap didukung. Kurung literal ditulis
  dengan escape `\{` dan `\}`.

- **Ekspresi multi-baris setelah operator** — baris baru setelah operator
  infix (`+`, `-`, `*`, `/`, `%`, `|`, `&&`, `||`, perbandingan, `=`, dan
  compound assignment) menjadi lanjutan ekspresi, bukan akhir statement.
  Baris berikutnya wajib dimulai value; `}`/`)`/EOF tetap dianggap input
  tidak lengkap.

- **`strings.replaceAll(value, old, new)`** — mengganti semua kemunculan,
  melengkapi `replace` yang tetap satu kali.

- **Modul native `html`** — `html.escape(text)` meng-escape `& < > " '`
  untuk menyisipkan teks ke markup.

- **Modul `dom`** — `import dom from rupa.dom` menyediakan binding DOM dan
  hydration (`query`, `text`, `attr`, `on`, class, `alert`, `hydrate`) di
  atas host yang dipasang runtime browser, plus `bindText`/`bindAttr`/
  `bindClass` yang mengikuti signal/computed.

- **Runtime browser otomatis untuk handler marker** — `renderDocument(...)`
  kini menyisipkan `dom.browserSource()` inline bila dokumen memuat marker
  dan program punya handler `@event:target`, jadi `@onclick:abc` bekerja
  seperti `onclick` tanpa user menulis tag `<script>`, route `/dom.js`,
  atau menyajikan sumber host sendiri. Server hanya menyediakan endpoint
  dispatch (mis. `POST /event`). Guard `window.RupaDOM` membuat sisipan
  aman bila dokumen dibangun dari beberapa render.

- **Host DOM browser + update tanpa reload** — `dom.browserSource()`
  menyediakan adapter DOM asli (query/text/attr/on/class/alert) dan
  jembatan event: submit form `action="/event"` dikirim lewat `fetch`,
  respons JSON `dom.responseJson()` berisi patch teks per marker serta
  script, lalu diterapkan tanpa reload. `dom.script(name, message)`
  mengantrekan script (mis. `alert`) sehingga aplikasi tidak menulis tag
  `<script>` atau HTML sendiri; `renderScripts()` merendernya pada dokumen
  penuh sebagai fallback tanpa JavaScript.

- **Adapter server bawaan + `dom.slot(name)`** — `rupa.dom` kini memasang
  adapter server-side secara otomatis, jadi aplikasi tidak perlu menulis
  `host.rp` atau memanggil `dom.install(...)`. Binding teks dicatat per
  marker dan dibaca lewat `dom.slot("@count")` (menerima `"count"` juga);
  alert server disimpan sekali pakai lewat `takeAlert()`. `install()`
  tetap tersedia untuk host kustom atau pengujian. Contoh reactive tidak
  lagi memuat `app/host.rp`.

- **Pseudo-tag `<layout>`** — di `.rpx`, `<layout></layout>` adalah akar
  dokumen: elemen ini otomatis terdaftar sebagai marker `layout` (tanpa
  perlu `id="@layout"`) dan dirender sebagai `<html>` dengan atribut
  dipertahankan, sehingga `renderDocument(r.id.layout, slots)` cukup
  menghasilkan `<!doctype html>` + `<html>…</html>`. Sebelumnya tag tanpa
  marker tidak terdaftar sehingga isi layout hilang dari output.

- **Shorthand `<Layout … />`** — satu tag self-closing membangun dokumen
  utuh: `id` menjadi marker akar, `lang`/atribut lain diteruskan ke
  `<html>`, `meta="@import#meta"` menerjemahkan `res/meta.rpx`,
  `styles="@import#global"` menghasilkan `<link>`/`<style>`, dan
  `components=[…]` mengisi `<body>` dari `res/components/` (string,
  `"nama#id"`, atau object props). Slot `content`/`scripts`
  ditambahkan otomatis untuk `renderDocument`. Ekspansi terjadi sebelum
  scan marker, jadi `r.id.<id>` tetap bekerja seperti layout biasa.

- **Operator kata `and` / `or`** — kini lexer memancarkan `&&` / `||`,
  sehingga `a == b and c == d` dievaluasi benar (sebelumnya sisa ekspresi
  dibuang diam-diam). Precedence dan short-circuit sama dengan simbol;
  di posisi value kata tetap identifier (`obj.and`, `{ and: 1 }`).

- **`renderAll(el, slots)` dan `renderDocument(el, slots)`** di `rupa.view`
  — merender banyak marker dalam satu pohon (layout multi-slot) dan
  menambahkan doctype untuk dokumen utuh.

- **Binding view `{{path}}`/`{{{path}}}` + `repeat`/`if`** — body dan
  nilai atribut `.rpx` menerima binding auto-escape (atau HTML mentah);
  `repeat="slot"` menggandakan elemen per item array (`@index`/`@first`/
  `@last`, fallback ke scope induk); `if="path"`/`if="!path"` membuang
  elemen falsy. Atribut direktif dibuang dari output, `<include src>`
  diperluas relatif ke `res/`, dan `renderHtml(source, slots)` memakai
  jalur sintaks yang sama untuk string HTML langsung.

- **`app.static(prefix, dir)` dan `app.notFound(handler)`** — penyajian file
  statis (dengan `Content-Type` dari ekstensi dan penolakan path traversal)
  serta handler 404 kustom di `http.createServer`.

### Changed

- **Counter `for`/`rev` kini variable biasa** — sebelumnya loop memegang
  counter internal dan menyalinnya ke variable user di awal tiap iterasi,
  jadi `i += 2` di body tertimpa dan jumlah iterasi tidak berubah
  (`for i = 0; i < 5 { i += 2 }` mencetak 2 3 4 5 6). Sekarang kondisi dan
  step membaca variable itu sendiri: `for i = 0; i < 5 { i += 2 }` mencetak
  2 lalu 5, dan `i` berakhir 6. Nilai akhir variable = nilai pertama yang
  gagal kondisi (bukan selalu `bound`); `for i = 0; …` tidak lagi melepas
  `i` setelah loop. Berlaku sama di interpreter, IR, dan codegen C.

- **Dev server default memakai ulang modul stdlib antar request** — pada
  `rupa go dev` tanpa `serve.rp`, modul `rupa.view`/`rupa.rpx` (beserta
  `fs`, `strings`, dan modul stabil lain) tidak lagi di-lex/parse/eksekusi
  ulang setiap request — biaya yang sebelumnya ~200 ms/request. Modul milik
  project tetap dieksekusi ulang agar perubahan `app/*.rp` langsung terlihat,
  sedangkan modul berstate (`dom`, `reactive`) selalu dibuang. Perubahan
  berkas di `res/` memicu reset penuh supaya template/komponen baru ikut
  dipindai. Permintaan steady-state turun dari ~1,2 s menjadi ~15–30 ms;
  request pertama atau pertama sesudah edit `res/` tetap memuat view penuh
  (~250–400 ms).

- **View engine memakai jalur native `rupa.rpx`** — `render`, `renderAll`,
  `renderDocument`, `renderHtml`, dan `resources.parse` kini didelegasikan
  ke modul native. API dan sintaks tidak berubah; buffer antara memakai
  `malloc`/`realloc`/`free`, jadi render berulang tidak lagi menumpuk arena
  GC. Benchmark template landing 3 KB, n=2000: ~8.2k render/detik (baseline
  Node ~1.1k), RSS ~29 MB.

- **`parseFresh` memadatkan objek elemen** — entri object, key, string
  kecil (`name`, `tag`, `open`, `source`), dan array `children` kini
  berada dalam satu blok GC per elemen; `body`/`html` tetap blok sendiri
  karena bisa sepanjang dokumen. Parse tanpa cache pada template landing
  3 KB turun dari ~266 µs menjadi ~68 µs/render (Node ~219 µs), tanpa
  mengubah bentuk objek hasil parse.

- **Slot cadangan native untuk `renderAll`/`renderDocument`/`renderHtml`** —
  argumen ketiga (opsional) adalah objek slot cadangan yang hanya dibaca
  bila slot utama tidak punya nilai. Wrapper `rupa.view` memakai ini untuk
  `meta` otomatis, sehingga tidak lagi menjalankan `json.merge`/salin
  objek pada setiap render. `renderHtml` juga melewati dua `replaceAll`
  saat sumber tidak memuat `@image#`. Pada benchmark landing 3 KB,
  `renderHtml-api` turun dari ~270 µs menjadi ~42 µs/render.

- **Modul native `stdstring` menjadi `strings`** — `import strings from rupa`
  kini menjadi nama resmi modul string (`length`, `upper`, `lower`, `trim`,
  `contains`, `startsWith`, `endsWith`, `replace`, `split`, `reverse`,
  `slice`). Nama lama `stdstring` tidak lagi didaftarkan, sehingga import
  dengan nama itu gagal dan harus diganti. Modul view (`resources`,
  `render`) dan dokumentasi ikut diperbarui.

- **`examples/web` memisahkan markup dan logika (SOC)** — semua tag HTML
  pindah ke `res/` (`layout.rpx`, `pages/landing.rpx`,
  `pages/docs.rpx`, `pages/not-found.rpx`); `app/` hanya berisi data
  (`lib/data.rp`), helper tipis `renderPage`, dan pemanggilan render.
  `serve.rp` hanya route/static/notFound — halaman 404 dan daftar
  fitur/langkah/modul dirender dari template dengan `repeat`. Dokumen
  `view.md` (syntax + modules) diperbarui: nama marker ganda tidak lagi
  menghentikan scan.

- **Help stdin memakai `rupa -`** — `cmd.txt` kini mencantumkan `rupa -`
  sebagai bentuk utama membaca program dari stdin (heredoc/pipe);
  `rupa -e --` tetap didukung sebagai alias.

- **Alokasi memori pindah ke API C-style `mc` / `mcc` / `remc`** —
  `mc(n)` = malloc `n` byte (tidak di-zero, elemen 1 byte),
  `mcc(count, size)` = calloc `count` elemen sebesar `size` byte
  (zeroed), `remc(ptr, n)` = realloc ke `n` byte dengan isi terkopi.
  Ketiganya builtin global tanpa import dan bekerja di interpreter
  maupun backend `-o`. `remc` mempertahankan metadata elemen bila
  ukuran baru masih kelipatan ukuran elemen lama, jadi hasil `mcc` dan
  `new T()` tetap bisa diindeks.

- **`new Contract()` dan `new Recontract()` dihapus** — alokasi tidak
  lagi diturunkan dari anotasi; ukuran selalu eksplisit dalam byte di
  call. `new T()` (mis. `new Number(4)`, `new People()`) dan
  `new ClassName()` tetap dipertahankan untuk blok bertipe dan
  instansiasi class; `new T()` kini juga mencatat tipe elemen di
  registry sehingga anotasi `p: People = new People()` memeriksa tipe
  dengan benar. Test lama dimigrasikan ke `mc/mcc/remc` atau `new T()`.

- **`res.body` langsung terbaca tanpa `return res`** — dulu respons hanya
  diambil dari object hasil `return` handler, sehingga
  `res.body = "..."` lalu selesai menghasilkan body kosong. Sekarang field
  `res.status`/`res.body` dibaca balik setelah handler (dan setelah
  `main(req, res)` halaman) selesai, termasuk pada `http.server`.

- **`serve.rp` tanpa `handle` tidak lagi gagal boot** — `handle(method, path)`
  kini opsional. Tanpa handler, `rupa go dev` melayani teks `rupa` (perilaku
  dev server default), sehingga `serve.rp` bisa dipakai hanya untuk
  kustomisasi lain seperti import dan inisialisasi. Hot reload tidak lagi
  menolak `serve.rp` yang hanya berisi inisialisasi.

### Fixed

- **`rupa go build` tanpa `serve.rp` app-style tidak lagi hanya
  menjalankan entry** — sebelumnya perintah mencetak “build mode — tidak
  ada serve.rp app/build.rp, menjalankan …” lalu mengeksekusi
  `app/main.rp` sekali tanpa menghasilkan file. Sekarang halaman server
  default yang sama dengan `rupa go dev` di-crawl (`/` dari entry,
  `app/<path>.rp` untuk path lain, aset statis ikut), lalu ditulis ke
  `build.dest` (default `dist/`). `build.rp` tetap menjadi escape hatch.

- **Contoh/docs favicon memakai data URI yang salah** — `favicon="href:data,"`
  menghasilkan `href="data,"`, bukan data URI (tanpa `:`), sehingga browser
  menganggapnya URL relatif dan meminta `/data,` ke dev server. Contoh
  `examples/todos`, dokumentasi, dan test kini memakai `favicon="data:,"`
  (atau `href:data:,` untuk bentuk pasangan atribut).

- **Lexer menghitung baris/kolom secara inkremental** — posisi token dulu
  dihitung dengan memindai ulang sumber dari awal untuk SETIAP token,
  sehingga kompleksitasnya O(n²): berkas 1.200 baris seperti
  `view/resources.rp` butuh ~900 ms hanya untuk lexing. Perhitungan kini
  melanjutkan dari posisi terakhir (O(n)); berkas yang sama turun ke
  ~20 ms tanpa mengubah nomor baris/kolom pada pesan error.

- **Literal HTML tanpa `@unsafe:html` kini memberi warning** — file tanpa
  pragma yang menulis `println(<h1>Hello</h1>)` dulu membuang statement
  diam-diam (exit 0, tanpa output) karena `<` dibaca operator pembanding.
  Lexer sekarang mendeteksi bentuk tag utuh di posisi nilai dan mencetak
  `warning: HTML literal requires @unsafe:html …` sekali per input, lalu
  tetap memperlakukan `<` sebagai pembanding. Perbandingan `a < b` tidak
  berubah; alur lengkap ada di `maps/unsafe-html.md`.

- **Interpolasi ekspresi rusak setelah file lain dieksekusi** — pool AST
  kanonik lintas file menyimpan subtree dengan induk sebelum anak, sedangkan
  `parseInterpExpr` me-remap id secara berurutan (asumsi anak < induk).
  Akibatnya `"{1 + 2}"` bisa menjadi `nullnull` saat file dijalankan sesudah
  file lain dengan ekspresi sama (mis. di `rupa test`). Capture sekarang
  memakai urutan post-order.

- **Sort best-of-5 benchmark tidak berjalan** — `rev j >= 0 && ...` tidak
  mengeksekusi body (kondisi gabungan), sehingga `measure()` jarang
  mengurutkan sampel dan "best" bisa mengambil run pertama yang masih
  memuat GC. Diganti `while`, jadi `best`/`median` kini benar-benar
  diurutkan.

- **`json.stringify` meng-escape karakter kontrol** — newline/CR/tab dan
  karakter < 0x20 kini ditulis sebagai `\n`, `\r`, `\t`, `\b`, `\f`, atau
  `\u00XX`. Sebelumnya newline mentah membuat JSON tidak valid (mis. patch
  event DOM ditolak host browser).

- **Argumen call multi-baris** — object/array literal multi-baris kini
  boleh langsung menjadi argumen call: `g({\n a: 1\n})`, termasuk di RHS
  assignment, `return`, call statement, method call, dan body `:`.
  Span statement diperluas sampai delimiter tertutup
  (`grammarCloseLineSpan`) alih-alih berhenti di pergantian baris, jadi
  sisa properti tidak lagi dibaca sebagai statement liar (`SyntaxError`)
  atau argumen diam-diam hilang (`return g({...})` mengembalikan nilai
  salah).

- **View engine: teks literal sebelum binding dan atribut direktif** —
  `applyBindings` dulu membuang teks literal sebelum `{{...}}` sehingga
  `<p>Halo {{nama}}</p>` kehilangan `<p>Halo `; sekarang prefix ikut.
  `stripAttr` juga tidak pernah membuang `repeat`/`if` (mencari kutip
  kedua yang tidak ada), sehingga atribut direktif bocor ke output.
  Pencocokan tag tutup kini menghitung sarang tag bernama sama, jadi
  `<div id="@landing">` yang berisi `<div>` lain tetap utuh.

- **Import modul gagal lex/parse tidak lagi menghasilkan object setengah
  jadi** — loader sekarang melaporkan `ImportError` yang menunjuk file dan
  pesan lexer/parser aslinya, alih-alih mengeksekusi token parsial lalu
  memunculkan `TypeError: '<nama>' is not a function` di pemanggil.

- **Status 404 kustom tidak lagi menjadi 200** — `app.notFound()` mengisi
  body lewat `res.body`, dan snapshot status awal antrean (200) tidak lagi
  menimpa status 404 yang sudah diset.

- **Body respons `res.json()`/`res.send()` tertimpa isi sampah** — buffer
  body respons tidak di-NUL-kan saat request di-enqueue, lalu snapshot
  `res.body` (dibuat sebelum handler) menyalin memori sampah dan menimpa
  body yang baru ditulis. Buffer sekarang diinisialisasi kosong, sehingga
  `res.json({...})`/`res.json(42)` mengirim JSON yang benar.

### Removed

- **`pincmp`, `dupin`, `maxdupin` dipensiunkan** — ketiganya masih
  terdaftar di `rupaMemoryInit()` sebagai nama legacy yang tidak
  terdokumentasi. Penggantinya sudah tersedia dan lebih aman:
  `compare(a, b, n)` untuk `pincmp`, `dupl(str)` / `dupl(str, n)` untuk
  `dupin` / `maxdupin`. Tidak ada alias kompatibilitas, jadi pemanggil
  lama langsung gagal dengan `TypeError`.

### Added

- **`pub` dan keyword `class` opsional pada class** — deklarasi class
  menerima prefix `pub` (`pub Name: Type {}`) sebagai export surface
  module, dan keyword `class` boleh ditulis eksplisit
  (`pub class Name: Type {}`, `class Name extends Parent {}`). Tanpa
  keyword tetap sah dan menjadi bentuk default; formatter
  mempertahankan keduanya.

- **`children` pada `resources` (`rupa.view`)** — setiap elemen marker
  membawa daftar marker yang berada di dalam html-nya (child langsung,
  urut posisi), sehingga komponen/template bertingkat bisa dirangkai
  tanpa parsing ulang body.

- **Hot reload & alias import dari `.spec`** — parser `.spec` kini
  mendukung key bertitik (`hot.reload`), list/map inline maupun multiline,
  dan komentar `#` di dalamnya. `hot.reload` (default true) dan
  `hot.list` mengatur file/direktori yang dipantau `rupa go dev`
  (direktori rekursif untuk `*.rp`; kosong = `serve.rp` + entry).
  `alias_paths` mendaftarkan `@nama` → direktori (template `{root}`),
  dipakai resolver import dengan pencocokan berbatas segmen dan alias
  terpanjang menang. Server gaya `http.createServer()` kini di-reload
  penuh: semua server dihentikan, `serve.rp` dieksekusi ulang, lalu bind
  kembali pada port yang sama.

- **`modhelp(module?, NO_PRETTY?)`** — builtin global tanpa import untuk
  introspeksi modul stdlib: `modhelp()` mencetak daftar modul,
  `modhelp("http")` mencetak JSON pretty berisi `functions` (nama +
  arity) dan `constants` (tipe/ukuran/nilai), sedangkan
  `modhelp("http", NO_PRETTY)` mencetak satu baris. `NO_PRETTY` adalah
  konstanta global `true`; modul tak dikenal = `ModuleError`.

- **Route berparameter `:nama`** — `app.get('/card/:id', handler)` mengisi
  `req.params.id` (string, belum di-decode); beberapa param per path
  (`/user/:name/post/:id`) juga didukung. Rute exact selalu menang atas
  pattern, lalu pattern dicoba sesuai urutan registrasi. Rute halaman `_`
  melewati segmen `:param` saat mencari file (`/card/:id` →
  `app/card/main.rp`). Path yang hanya cocok dengan method lain tetap 405.

- **Key object berkutip** — `{"nama-key": nilai}` kini terdaftar dengan
  key tanpa tanda kutip (unescape seperti string literal) di interpreter
  maupun IR; akses lewat `obj["nama-key"]` juga bekerja di IR (dulu hanya
  array). `a.x` tetap untuk key berbentuk identifier.

- **`main()` halaman tanpa param + render sebagai statement** — halaman
  app boleh `main()`, `main(req)`, atau `main(req, res)`; tanpa param,
  `req`/`res` tersedia sebagai binding halaman. Body diambil dari
  `res.body`, string hasil `return`, atau expression statement terakhir —
  jadi `main(): void { render(...) }` sah tanpa `res.body =`/`return`
  (yang bentrok dengan return type void). Handler route juga memakai
  string hasil expression statement terakhir sebagai body.

- **`http.createServer()` — app + route table (gaya Node)** —
  `app.get/post/put/patch/delete/head/options(path, handler?)`, dengan
  handler `(req, res)`, `(req)`, atau `()`. `app.listen(port, log?)` bind
  di thread pemanggil (kegagalan bind jadi error Rupa, bukan server diam),
  mencetak `log` (string atau fungsi), lalu memblokir seperti Node — tidak
  perlu `thread.sleep()` dan `rupa go dev` otomatis mengambil alih server.
  Route yang tidak ada menjawab `404`, path sama dengan method lain `405`;
  body default `text/html`; `HEAD` mengirim header saja. Sekalian
  konstanta ala Node yang bisa diterapkan: `http.METHODS`,
  `http.STATUS_CODES` (juga dipakai untuk status text respons),
  `http.maxHeaderSize`, `http.validateHeaderName`, dan
  `http.validateHeaderValue` — `res.setHeader` memvalidasi nama/nilai yang
  sama (CR/LF ditolak).

- **Rute halaman otomatis: `app.get('/', _)`** — `_` (placeholder null
  global) atau handler yang tidak diisi berarti file halaman dicari relatif
  cwd: `/` → `app/main.rp`, `/about` → `app/about.rp` lalu
  `app/about/main.rp`, `/a/b` → `app/a/b.rp` lalu `app/a/b/main.rp`.
  Halaman di-parse ulang tiap request (simpan file = langsung dipakai) dan
  `main(req, res)` dipanggil dengan konvensi yang sama seperti handler,
  jadi `res.body` cukup diisi tanpa `return`. Handler yang `return` string
  juga dipakai sebagai body bila `res.body` kosong.

- **`serve.rp` dapat menentukan port dan mengambil alih server** — binding
  `port = <angka>` di `serve.rp` menang atas `.spec.settings.port`; perubahan
  port ikut diterapkan lewat rebind saat hot reload. Tanpa `handle`,
  `serve.rp` boleh menjalankan server sendiri (`http.server(...)` atau loop
  `net.accept`): runner tidak membuka listener, dan untuk `http.server`
  runner hanya menjaga proses tetap hidup. Hot reload nonaktif di mode
  ambil-alih.

- **Import path `@` (relatif ke direktori kerja)** — `import x from @lib.util`
  memuat `<cwd>/lib/util.rp`, berbeda dari `./`/`../` yang relatif ke file
  pemanggil. Berlaku untuk semua bentuk import/export yang menerima `from`,
  termasuk wildcard (`* as m`), selective, dan alias entry. Path tetap
  ditulis `@...` di AST dan formatter.

- **Buffer source dinamis untuk `-e` dan mode file** — `state->buffer`
  dan `input->content` sekarang tumbuh via `gcrealloc` mengikuti ukuran
  source, alih-alih dibatasi `MAX_BUFFER_SIZE` (64 KB). File dan kode
  `-e`/`-e --` yang lebih besar dari 64 KB berjalan utuh; batas praktis
  hanya `INT_MAX` (plus kegagalan alokasi). REPL masih memakai batas
  buffer editor yang lama.

- **`rupa -e --` — eksekusi kode dari stdin** — penanda `--` setelah `-e`
  membuat program dibaca dari stdin sampai EOF, sehingga bisa dipakai
  dengan heredoc atau pipe: `rupa -e -- <<RP ... RP`. `-e <code>` tetap
  berperilaku sama. Batas ukuran mengikuti buffer state (64 KB) dan
  kelebihan dilaporkan, bukan dipotong diam-diam.

- **`snprint(dest, size, fmt, ...)` — format ke buffer GC** — function
  bawaan global (tanpa import) dengan semantik `snprintf` C: `size`
  termasuk slot NUL, hasil selalu NUL-terminated bila `size > 0`,
  return jumlah karakter tanpa NUL (bisa lebih besar dari `size - 1`
  saat terpotong), dan `snprint(null, 0, fmt, ...)` menjadi mode hitung
  panjang. Konversi sama dengan `print` (`%s/%d/%f/...`, `%%` → `%`),
  `%s` merender semua tipe Rupa, arg berlebih dipisah spasi. Guard:
  `dest` wajib handle GC (view ditolak = `MemoryError`), `size` tidak
  boleh melebihi ukuran blok (`RangeError`) — divalidasi sebelum buffer
  ditulis. Interpolasi `{x}` tidak dilakukan (C-like); `{{ ... }}`
  sudah dievaluasi parser sebelum argumen diterima. Native function,
  jadi berlaku sama di interpreter, mesin IR, dan backend `-o`.

- **`println(...)` — print dengan newline otomatis** — function bawaan
  global (tanpa import) yang menerima argumen sama persis dengan
  `print`: multi-arg, printf-style (`%s/%d/%f/...`), stream target
  (`stdout`/`stderr`), dan color (`U_RED`, ...). Satu `\n` selalu
  ditulis di stream yang sama setelah output dirender — juga untuk
  `println()` tanpa argumen — dengan reset ANSI sebelum newline dan
  return `null`. Native function variadic, jadi otomatis berlaku di
  interpreter, mesin IR, dan backend `-o` tanpa node/keyword baru.
  Newline manual di format (`println("hi\n")`) tetap dihitung, jadi
  menghasilkan dua newline.

- **Anonymous function (arrow) `(x) => ...`** — fungsi tanpa nama kini
  bisa ditulis sebagai ekspresi: `f = (x) => x * 2`, body blok
  `(a, b) => { return a + b }`, tanpa parameter `() => 42`, atau satu
  parameter `x => x + 1`. Parameter boleh beranotasi (`(x: number) =>`)
  dan closure menangkap environment saat ekspresi dievaluasi, jadi
  rekursi lewat binding nama dan callback inline keduanya bekerja.
  Node AST memakai `NODE_FUNCTION_DECL` dengan `name = -1`; interpreter
  mengembalikan `VALUE_FUNCTION`, IR/backend `-o` memakai trampoline
  `IR_INTERP` sehingga semantiknya sama. Formatter mencetak kembali
  bentuk `=>`.

- **`collections` menjadi native module** — `map`, `filter`, `reduce`,
  `find`, `some`, `every`, `sum`, `unique`, `sort`, dan `chunk` pindah
  dari `rupamod/collections` (Rupa) ke `bade/src/collections.c`
  (native), tetap diimpor dengan `import collections from rupa`.
  Callback boleh fungsi Rupa bernama, arrow anonymous, atau native
  function; native memanggilnya lewat API baru
  `interpretCallValue()`. `rupamod/collections` dihapus agar tidak
  membayangi modul bawaan.

- **Method array `arr.map(...)`, `arr.filter(...)`, dst.** — sepuluh
  fungsi `collections` kini juga tersedia sebagai method pada tipe
  array: `map`, `filter`, `reduce`, `find`, `some`, `every`, `sum`,
  `unique`, `sort`, dan `chunk`. Receiver otomatis menjadi argumen
  pertama, jadi `arr.map(x => x * 2)` setara dengan
  `collections.map(arr, x => x * 2)` dan keduanya memakai implementasi
  native yang sama. Chaining seperti
  `arr.filter(x => x % 2 == 0).map(x => x * 10)` bekerja, `reduce`
  boleh tanpa nilai awal, dan array asli tidak berubah (kecuali
  `push`/`pop`). Pemanggilan di jalur `-o` mengikuti trampoline
  method call yang sudah ada.

- **Fix parser: colon di argumen call** — argumen call yang memuat
  object literal atau body blok arrow (mis.
  `assertEq(rows.map(x => { return { v: x } }).map(o => o.v), ...)`)
  tidak lagi salah ditafsirkan sebagai anotasi tipe; pemindai `:`
  parameter kini mengabaikan colon di dalam `(...)`, `[...]`, dan
  `{...}`.

- **`for c in array` — loop iterasi elemen** — bentuk baru `for <nama> in
  <ekspresi>: body` (atau dengan blok `{ }`) mengiterasi elemen array
  secara berurutan, jadi `for c in chars: print(c.name)` mencetak field
  tiap objek tanpa indeks manual. Iterable dievaluasi sekali (snapshot),
  `break`/`continue` bekerja seperti loop lain. Binding implisit
  mengikuti aturan loop Rupa: dilepas setelah loop bila belum ada
  sebelumnya, tetap hidup dengan nilai iterasi terakhir bila sudah ada.
  Didukung di interpreter, IR, dan backend C (`-o`) dengan semantik yang
  sama; iterable non-array = TypeError. Parser menerima `in` sebagai
  identifier biasa sehingga tidak ada keyword baru.

### Fixed

- **Komentar `//` di ekor statement menelan statement itu** — lexer
  memancarkan komentar sebagai dua token (`/` + `COMMENT`), sehingga
  parser membaca `/` sebagai operator pembagian. `x = 1 // c` diurai
  menjadi `x = 1 / <komentar>`, ekspresinya gagal, lalu grammar komentar
  mengambil seluruh baris: `SyntaxError` dan `x = 1` hilang dari AST.
  Yang kena: assignment/declarasi yang berakhir dengan nilai (`x = 1`,
  `buf = []`, `o = {a: 1}`, `buf[0] = 1`). Kini komentar adalah SATU
  token `COMMENT` (tanpa token `/` pembuka), grammar komentar hanya
  cocok bila komentar membuka statement, dan ekspresi membuang token
  komentar di kedua ujung rentangnya. Pembagian biasa (`x = 8 / 2`) dan
  komentar blok (`/* */`) tidak berubah; formatter tetap
  mempertahankan komentar ekor apa adanya.

- **`rupa fmt` tidak merapikan spasi di dalam baris** — formatter
  berbasis source hanya menormalkan indentasi, baris kosong, dan object
  literal; spasi antar-token tidak pernah disentuh, sehingga `x=1`,
  `for j=i; j < 20:` dan `println(i,j)` lolos apa adanya (padahal
  dokumentasi menjanjikan `x = 1`). Sekarang ada pass spasi
  token-level: satu spasi di sekitar operator biner (`=`, `?=`, `->`,
  `==`, `&&`, `+`, ...), setelah `,` dan `:`, tanpa spasi di dalam
  `(...)`/`[...]` dan di sekitar `.`, dengan operator unary
  (`-1`, `!x`, `&x`, `i++`) tetap menempel. String, komentar, path
  (`../modules.x`), dan indentasi awal baris tidak diubah.

- **Body colon-form tidak pernah diindentasi** — `for i < 3:` dan
  `if x:` diikuti statement di baris berikutnya dibiarkan rata kiri
  karena penghitung indentasi hanya melihat `{`/`}`. Kini body colon
  mendapat satu level indentasi (rantai header bersarang menambah satu
  level per baris), dan `else:` yang mengikuti body tetap sejajar.

- **`fmt` merusak heap & mengacak file berisi object literal** —
  `fmtCollapseObjects` menulis object inline yang lebih panjang dari
  sumber (`{a:1}` → `{ a: 1 }`) ke buffer berukuran `len + 1` lalu
  menghitung `curLen -= oldEnd - newEnd` dengan selisih negatif pada
  `size_t`, sehingga panjang membengkak dan ekor baris ikut tertimpa.
  Akibatnya `rupa fmt` bisa abort (`malloc(): invalid size`) atau
  menghasilkan `} }` dan menggabungkan dua baris. Buffer kini tumbuh
  sesuai kebutuhan, ekor dipindah sebelum object ditulis, dan panjang
  dihitung ulang dengan aritmetika yang benar.

## [Unreleased] — 2026-09-28

### Added

- **`os.exec(cmd, callback?)` — output streaming tanpa `print` pembungkus** —
  argumen kedua opsional berupa fungsi; callback dipanggil per baris
  (newline ikut) selagi command berjalan, jadi `print(line)` langsung
  terlihat tanpa menunggu command selesai. Tanpa callback, `os.exec`
  tetap mengembalikan seluruh output sebagai string. Stderr command
  kini digabung ke output (`2>&1`), parameter callback beranotasi
  (`line: string`) ikut terikat, dan stdout di-flush per baris agar
  streaming juga bekerja saat output di-pipe/redirect. Salah satu
  pemakaian: `os.exec(cmd, log)` menggantikan `print(os.exec(cmd))`
  pada perintah build panjang (mis. matrix compile satria).

- **Default private untuk surface module (tutup kebocoran import)** —
  file tanpa `pub` dan tanpa `export` sekarang TIDAK menerbitkan apa
  pun; `import term` pada file seperti itu = ImportError (sebelumnya
  seluruh binding ikut whole-env dan bisa diakses publik). Binding
  non-pub diterbitkan null + nilai asli di `_private`, jadi akses luar
  = PrivateError dan import member private = ImportError. Import
  antar-file **se-package** (directory dengan `index.rp`) tetap boleh
  memakai member private; `export ... from ./X` tetap menjadi cap
  publikasi (member privat X yang disebut diekspor dengan nilai asli).
  Sintaks `export pub hello = "hello"` kini setara `pub hello = "hello"`.
  Implementasi: `buildWholeEnvValue` selalu filter `isPub`, helper
  `modObjectLookup`/`modPublishObject`/`modObjectInternal`
  (loader_export.c), label `__package` di module cache, validasi
  private di `interpretModImport`, dan metadata disembunyikan di
  konversi teks object (binary.c textOf).
- **Argumen program `RUPA_ARGC` / `RUPA_ARGS` + `main(argc, args)`** —
  `rupa app.rp x y` kini menangkap argumen setelah nama file. Binding
  global `RUPA_ARGC` (jumlah) dan `RUPA_ARGS` (array string) tersedia
  di interpreter dan binary hasil `-o`; `main` dengan dua parameter
  otomatis dipanggil dengan keduanya (zero-param tetap tanpa argumen).
  IRFunction entry program di-rename `__program` agar user `main`
  tidak bertabrakan di backend C; runner menangkap argumen
  (runnerSetProgramArgs) dan mengikatnya per env eksekusi
  (runnerBindArgs).

- **`rupa profile --optimizer [root]`** — deteksi pekerjaan duplikasi
  lintas file: pindai file .rp (rekursif, default cwd), jalankan
  lex+parse per file dengan trace event pool canonical (publish/adopt
  di caches/syntax/canonical.c), lalu laporkan grup ekspresi yang
  di-adopt (>= 2 kemunculan) dengan file:baris pertama/terakhir,
  cuplikan sumber, dan saran patch (ekstraksi helper). Tidak mengubah
  file — patch otomatis sumber user berisiko; laporan bersifat saran.
- **`rupa profile --cache`** — laporan daftar cache in-process:
  pipeline (AST+IR per file, status valid/basi), canonical pool,
  statistik hit/miss/rate pipeline + canonical + memo parse, FileCache,
  dan module cache. API inspeksi baru: `pipelineCacheEntryCount/Path/
  Valid`, `syntaxCanonicalCount`, `moduleCacheCount`.
- **`rupa profile --clean`** — reset seluruh cache in-process
  (pipeline, canonical, FileCache, module) via `runnerFileCacheReset`
  + reset yang sudah ada. Berguna sebagai titik audit; cache CLI tunggal
  memang hidup hanya selama proses.
- **Header publik terverifikasi (item header publik librupa)** —
  audit konsumer eksternal: `#include <rupa.h>` + link `lib/librupa.a`
  / `lib/librupa.so` cukup untuk embed runtime penuh (loader/execute,
  semantic/value API, IR + debugIRModule, GC). Ditemukan & dibereskan:
  `lib/librupa.a` lama memuat objek basi `memory.o` (unit monolitik
  sebelum split) yang membuat link gagal simbol duplikat — arsip
  dibangun ulang bersih. Test konsumer: embed loader (`main` →
  `loader(argv, argc)`) menjalankan file .rp dan `-e` dengan benar.
- **`pub` — visibility eksplisit + namespace file-level (design fn &
  namespace)** — `pub a() {}` / `pub x = 10` menandai binding publik;
  default TANPA `pub` = private. Export surface module: bila file
  punya `pub`, hanya member pub yang diterbitkan (private = null +
  metadata `_private`, akses dari luar = PrivateError); file tanpa
  `pub` = perilaku lama, kompatibel penuh. Policy export lama tetap
  berlaku. Namespace file-level `namespace user` (tanpa `{ }`):
  seluruh export surface file dibungkus object bernama namespace —
  `import user from ./b` lalu `user.x`, `user.add(1,2)`; akses member
  private = PrivateError di jalur IR (IR_MEMBER_GET) dan interpreter
  (interpretMember). Implementasi: keyword `pub` (lexer/keyword), flag
  `isPub` (AstFunctionDecl/AstAssignment), `isPub` + `bare` di AstMod,
  binding flag `isPub` + env `hasPub` (semMarkPub/semHasPub), opcode
  `IR_MARK_PUB`, parser `namespace <nama>` bare di grammar_module_export,
  filter pub di buildWholeEnvValue, pembungkus namespace di loader.c.
- **Binding variabel loop implisit (design loop)** — `for i < 10 {}`
  tanpa deklarasi: `i` tidak lagi bocor ke scope luar; `print(i)`
  setelah loop = undefined (ReferenceError). Variable yang sudah ada
  (`i = 0; for i < 10`) tetap hidup dengan nilai akhirnya (10).
  Implementasi lintas jalur: `semUnsetLocal` + flag `dead` di binding
  (semGet/semFind melewati dead, semSet menghidupkan kembali), opcode
  IR baru `IR_PROBE_ABSENT`/`IR_UNBIND` (emit di buildLoop, probe env
  runtime sebagai sumber kebenaran), dan unbind di interpreter
  loop_for/loop_rev.
- **Statement satu baris `x = 1; y = 2` / `x = 1, y = 2`**
  (design/variable.txt) — `,`/`;` top-level memisah statement dalam
  satu baris via `grammarStatementSplit` di grammar.c; parser sebelumnya
  menelan separator dan menghasilkan AST salah (`x = 1 = 2`). `,` di
  akhir baris diperlakukan terminator kosong; statement ber-keyword
  tidak di-split (header `for i=0; i<10` dan daftar `import a, b`
  dikonsumsi grammar masing-masing). `grammarParseStatement` dipecah:
  `grammarParseStatementBody` menampung pemilihan grammar.
- **Backend C menutup gap opcode loop/pub** — `rupa <file> -o` gagal
  `unsupported IR opcode 34` untuk program ber-loop (`tests/stress/
  el.rp`): `IR_PROBE_ABSENT`/`IR_UNBIND`/`IR_MARK_PUB` (opcode baru
  loop binding + pub) kini di-emit ke C via helper `rupa_absent`/
  `rupa_unbind` + `semMarkPub`. Semantik compiled = interpreter
  (loop var implisit undefined setelah loop, pub surface).
- **Compile `-o` dari direktori mana pun** — codegen sebelumnya memakai
  path relatif (`-Iinclude -I.`, `lib/librupa.a`) yang menunjuk cwd
  user; compile dari luar project gagal dengan implicit declaration
  (`semUnsetLocal` dsb) karena menemukan header setengah jalan.
  Root project kini di-resolve dari lokasi binary (`/proc/self/exe`
  → `<root>/bin/`) dengan sanity check `include/rupa.h`; `RUPA_LIB`
  tetap bisa menimpa. Diverifikasi compile+jalankan dari
  `~/rupa/experiments` dan `/tmp`.
- **Empty-body loop peeling** — observasi `rupa profile`: `for i <
  100000 {}` menghabiskan ~97% waktu di stage execute padahal body
  kosong (blok body hanya jump step). Loop for/rev dengan body BLOCK
  kosong, kondisi ident-kiri, bound literal, dan variable belum
  ter-bind kini di-peel saat rewrite: nol iterasi di-emit, cukup
  final store (for: variable = bound) + unbind implisit — IR turun
  dari ~700rb instruksi per loop ke 2–3. Loop lain (body berisi
  statement, while, bound non-literal, variable eksplisit, ident-
  kanan, ber-init) jalan jalur normal. File `tests/codegen/
  loop_empty_peel.rp` ditambahkan (codegen 8→9).
- **Bug revive binding** (ditemukan test codegen baru): tulis ke
  binding yang sudah di-unbind loop (tombstone `dead`) tidak
  menghidupkannya di jalur canon mesin IR — `for i<5 {}; i=0;
  print(i)` mencetak `undefined`, harusnya `0`. `semSetCanon`,
  `semSetConst`, dan `semSetConstCanon` kini sejajar `semSet`:
  menulis menghidupkan ulang binding dead.
- **Test kategori baru `codegen`** — `rupa test codegen`: 7 file di
  `tests/codegen/*.rp` di-compile via backend C lalu output binary
  dibandingkan dengan eksekusi interpreter (harus identik). Cover:
  loop binding implisit/eksplisit, rev loop, loop 50rb iterasi,
  IR_MARK_PUB (pub/private), statement satu baris `;`/`,`, kontrol &
  data (if/while/array/object/call). Runner `src/prompt/test_codegen.c`
  + helper `runnerCaptureStdoutTo` (runner.c).
- **Import member private = ImportError** — `import x from ./mod` saat
  `x` non-pub (mode pub) kini ditolak saat import dengan
  `ImportError: 'x' is private and cannot be imported from './mod'`;
  sebelumnya ter-bind null lalu gagal `TypeError` saat dipanggil.
- Header internal `src/prompt/profile.h` + unit baru `profile_stats.c`,
  `profile_clean.c`, `profile_optimizer.c` — inti profileRun tetap di
  runner.c.
- Jalur mati di `run()` (blok interpreter lama setelah return backend
  IR) dihapus.

### Fixed

- **Param beranotasi hilang dari `IRFunction` (binary `-o` tidak mengikat argumen)** —
  `f(a: string, b: number)` didaftarkan dengan `param_count` 0 karena nama
  param diambil lewat `nodeName` yang hanya mengenal identifier polos,
  sehingga parameter beranotasi dilewati. Akibatnya binary hasil
  `rupa x.rp -o x` membaca param sebagai `undefined` (dan interpolasi
  `{param}` jadi `null`) sementara interpreter benar. `buildFunctionDecl`
  kini memakai `irParamName` (sudah sadar `NODE_ANNOTATION`), jadi IR,
  `irexec`, dan hasil `-o` mengikat param dengan nilai yang sama.

### Changed

- **Modularisasi file membengkak** — semua file >1000 line dipecah
  menjadi unit kecil (rules.md: modular, jangan membengkak). Contract
  lintas-unit di header internal; deklarasi publik tetap di header lama
  (lib/prompt/prompt.h, lib/modules/rupa_modules.h, module.h):
  - `src/prompt/test.c` (1157) → `test_internal.h` + 7 unit:
    `test_common.c` (printSource/lexParse), `test_syntax.c` (test+testAst),
    `test_ir.c` (testIR+testIRExec), `test_exec.c`, `test_repl.c`,
    `test_fmt.c`, `test_dispatch.c` (dispatcher + tabel kategori).
  - `src/stdlib/memory.c` (1040) → 4 unit: `memory_new.c` (new/Contract),
    `memory_index.c` (indexing VALUE_PTR), `memory_member.c` (member
    access struct + string slot), `memory_builtin.c` (del/dupl/compare
    + memoryInit).
  - `src/compiler/ir/execute.c` (1039) → `execute_internal.h` (struct
    IRMachine) + 4 unit: `execute_machine.c` (register/get/set/binary),
    `execute_call.c` (execCall + lookup), `execute_function.c`
    (execFunction + handler instruksi), `execute.c` (entry modul).
  - `src/compiler/interpreter/modules/loader.c` (1004) → 4 unit:
    `loader_state.c` (state global, circular guard, module cache),
    `loader_path.c` (resolusi path import), `loader_export.c`
    (export entries), `loader.c` (entry); contract di module.h.
  - (Sesi sebelumnya) `src/compiler/ir/rewrite.c` (1624) → 7 unit;
    `src/formatter/format_normalize.c` (1214) → 3 unit.
  - Fungsi static lintas-unit menjadi non-static dengan prefix
    sesuai domain (`testLexParse`, `modJoinPath`, `modFileExists`,
    dll.) untuk menghindari bentrok dengan helper static TU lain.
- Selesai item: tidak ada lagi file .c/.h di src/ dan lib/ yang
  melebihi 1000 line (terbesar: src/prompt/go.c 833).

## [Unreleased] — 2026-09-27

### Added

- **Print format engine** — dua pola baru di
  atas pola 1 (interpolasi) & pola 2 (multi-arg) yang sudah ada:
  - **Pola 3 — printf-style**: `print("%s\n", "hello")`. Konversi
    `%s %d %i %u %x %X %o %f %F %e %E %g %G %c` + `%%`, dengan flags
    `-` `+` `0`, width, dan precision. `%s` me-stringify semua tipe
    sejajar pola 2; string tanpa konversi valid dicetak apa adanya
    (`"50%"` aman). Arg lebih banyak dari konversi disambung spasi.
  - **Pola 4 — stream target**: `print(stderr, format, ...)` — arg
    pertama `stdout`/`stderr` menjadi stream tujuan (format pola
    1/2/3 tetap berlaku di sisa arg). Binding baru `stdout`/`stderr`
    (`VALUE_PTR` handle `FILE*`, registered di `builtinsInit`),
    divalidasi ketat di `printStreamOf()` — handle memori (pin/
    Contract) tidak mungkin lolos.
  - Engine terpusat di `src/stdlib/print_format.c`
    (`printRenderArgs()`): satu pintu render untuk interpreter
    (statement.c), mesin IR (execute.c), dan REPL — file mode (IR)
    dan interpreter kini identik urutan & formatnya.
  - `value.c` kini menyediakan render-to-buffer (`valuePrintTo`,
    `printBufAppend`, `printStringInterpTo`) sehingga interpolasi
    pola 1 bisa diarahkan ke stream mana pun (pola 4).
  - Parser: literal `true`/`false`/`null` di dalam `{ }` kini bentuk
    node boolean/nullable langsung — `print("{true}")` menghasilkan
    `true`, bukan `null` (sejajar parseAtom + fallback evalInterpExpr
    untuk expression lain di jalur unresolved).
  - IR `buildPrint`: satu call `print` dengan SEMUA args (sebelumnya
    satu call per arg) agar engine melihat daftar arg utuh.
- **Test baru**: `tests/execution/print_format_stream.rp`.
- **`#` non-hex kini LexerError** — token HASHTAG tidak pernah sah di
  rupa (komentar = `//` atau `/* */`; `#` hanya hex color literal).
  Lexer menolak langsung (`x = 1 # zz`, `1 + # 2`, baris `# ...`)
  — sebelumnya token ditelan parser diam-diam bila statement lain
  sukses. Error muncul konsisten di semua jalur: file, `-e`, REPL.
- **Error lexer/parser tidak dibuang diam lagi**:
  - `runner.c` (file mode): SyntaxError parse = fatal meski statement
    lain sukses — dulu error dibuang dan program jalan parsial
    (baris `# ...` di antara statement lolos tanpa jejak).
  - `generateAst` (ast.c, jalur `-e`/REPL): Request kini membawa
    Error (dulu NULL) — SyntaxError parse tercetak dan eksekusi
    dibatalkan; error runtime tetap dicetak sekali oleh interpreter.
  - `processInput` (input.c): LexerError dicetak + reset size
    (pola repl_input.c) — dulu ditelan, `-e` exit 0 sukses.
- `grammar_comment.c`: cabang HASHTAG+COMMENT dihapus (mati sejak
  `#` menjadi hex color literal).
- **`rupa profile` silent + Cache akurat** — dua perbaikan:
  - **Output program di-suppress**: stdout dialihkan ke /dev/null
    (NUL di Windows) selama eksekusi terukur; yang tampil hanya
    laporan profiler. Error runtime/lexer tetap terlihat (stderr).
  - **Cache: selalu miss → warmup run**: cache pipeline (AST+IR)
    bersifat in-process — satu file dieksekusi tepat sekali per
    proses, jadi mustahil hit. `profileRun` kini dua fase: warmup
    senyap tanpa profiler (mengisi cache) lalu measured run
    (`Cache: hit`, lexer/parser/rewrite = 0.0 ms karena ter-cache);
    pengukuran tidak tercemar stage warmup. Error warmup tidak
    dobel (stderr ikut disuppress khusus warmup).
- **Color print**
  - `#` dilepas dari peran komentar → hex color literal `#rgb` /
    `#rrggbb` (ala CSS, 3-digit di-expand) berupa NUMBER 24-bit.
    Komentar satu baris kini `//`, blok `/* */`; `#` non-hex =
    HASHTAG → SyntaxError.
  - Lexer `0x...`: literal hex biasa (sebelumnya LexerError).
  - Binding warna bawaan `U_RED/U_GREEN/.../U_CYAN` (VALUE_COLOR);
    `print(U_RED, "%s", ...)` merender ANSI truecolor
    `\033[38;2;R;G;Bm ... \033[0m` di print engine (interpreter + IR).
  - Custom warna: `enum Color { BLACK: color = #000000 }` — member
    enum bertipe `color` berjalan sebagai stream/color target pola 4.
  - `valueString`: escape `\xNN` (1–2 digit hex → raw byte) untuk
    ANSI manual; `processor.c rollback()` fix double-free token GC.
- **Enforcement return-type non-void** — `getName(): string { return 1 }`
  kini `TypeError: function 'getName' declared to return 'string' but
got 'number'` (sebelumnya hanya `void` yang di-enforce). Validasi
  scalar, struct terdaftar, `T[]` (nested), dan VALUE_PTR handle
  Contract (`memoryHandleTypeCheck`), dijalankan saat return/call:
  - IR: `buildReturn` emit `IR_CHECK` varian `irCheckFunctionAt`
    (payload nama fungsi) pada return eksplisit — lokasi error tetap
    node value (`baris:kolom` presisi); closure path `execCall`
    memvalidasi hasil FLOW_RETURN via `analyzerCheckReturnType` —
    nilai yang gagal kontrak tidak dipropagasi.
  - Interpreter: `interpretCall` memvalidasi hasil call (sejajar IR);
    return sintetis fall-through body tidak dicek (null, konsisten
    kedua jalur).
  - Pesan void diberi nama fungsi di semua titik:
    `function 'foo' is void and cannot return a value`
    (declaration probe, interpretCall, IR_RETURN, execCall closure).
- **Opcode disassembler (`rupa ir`)** — `src/compiler/ir/debug.c` ditulis
  ulang sebagai disassembler lengkap per opcode untuk tooling:
  - pc 4-digit kontinu antar fungsi; signature `; ---- function f(params)
    -> rettype`; header block `name:  ; N insns`.
  - SEMUA operand tercetak: binary/unary, member/index get-set, call
    (`; argc=N`), jump/branch (`-> block`), alloc (count/elemsz/zeroed),
    realloc, free, strslot get/set, cast. Konstanta string ter-escape
    (`\n`, `\"`, byte non-printable); `IR_VALUE_FUNCTION` tampil `fn:name`;
    tipe array rekursif `T[]`.
  - `IR_CHECK` varian return-type menampilkan `; fn=X node#N` — kontrak
    `function 'f' declared to return ...` kini terlihat di listing.
  - `IR_STRSLOT_GET/SET` kini ikut tercetak (dulu hilang); prefix dobel
    pada ret/free/check diperbaiki; opcode enum yang belum didisasm
    jatuh ke marker `<op ?>` (tidak pernah dicetak diam).
  - Header modul: jumlah function/block/instruction + histogram opcode
    (`; opcodes: add x3 ...`).
- **Build library `librupa.a` + `librupa.so`** — satria diperbarui
  (v0.1.2, di repo tools/satria) mendukung produksi library dari object
  build yang sama (`output.libraryName` / `libraryShared` / `libDir`,
  `-fPIC` otomatis saat shared aktif, `exclude` untuk melepas `main.c`
  dari pengemasan tanpa memengaruhi binary). Buildfile rupa kini
  memproduksi `lib/librupa.a` (182 object, tanpa `main.o`) dan
  `lib/librupa.so` (mengekspor API: `debugIRModule`, `semCreateEnv`,
  `stdlibInit`, ...) — `main.c` tetap ikut binary `bin/rupa`.

### Changed

- Pola 2 kini merender seluruh arg ke satu buffer lalu ditulis
  sekali ke stream — output multi-arg tidak lagi terselang-seling
  dengan stderr.

## [Unreleased] — 2026-09-18

### Added

- **Class** — deklarasi class tanpa keyword:
  `Name: Type {}` diparse ke node `NODE_CLASS_DECL` baru (unit grammar
  `grammar_class.c`), bukan lagi menumpang struct. AST printer menampilkan
  `Class:` + `Type:`, formatter mempertahankan anotasi `: Type` (round-trip).
  Runtime: registrasi type + layout field sejajar struct (interpreter + IR).
  Nama constructor ditetapkan `construct()`.
- **Return-type annotation + void** — `foo(): void { }` / `foo(): number { }`:
  keyword `void`, grammar `AstFunctionDecl.returnType`, printer AST, formatter.
  Enforcement void di interpreter (declaration + call) dan IR
  (IR_RETURN + execCall closure path): fungsi void yang `return` nilai =
  `TypeError` fatal. Bare `return` tanpa nilai sah (kembalikan null).
- **Number 64-bit** — union `as.number` diperlebar int32 → long long:
  aritmetika int (interpreter + IR), literal AST, semua formatter/print `%lld`,
  stdlib yang menerima number ikut 64-bit. `sizeof(number)` = 8 (analyzer,
  rupamemory, provenance memory.c; blok 4-byte lama tetap didukung).
- **Enum** — keyword `enum` aktif + bentuk AST eksplisit (member sebagai
  `Annotation(Name, Type, Value)` / `Identifier` bare, bukan statement
  acak). Akses member tak dikenal pada enum = `EnumError` (bukan null);
  penulisan member enum ditolak. Object biasa tetap backward compatible.
- **Const** — keyword `const` (lexer, sejajar bahasa lain): binding
  immutable `const x: number = 1` / `const y = x + 2`. Implementasi
  binding-level, bukan nilai: store deklarasi (IR `irStoreAt` ber-flag)
  menulis + mengunci slot; executor menolak store berikutnya ke slot
  terkunci (`ConstError`) saat eksekusi mencapai store — statement
  sebelum tetap jalan. Deklarasi const di loop/fungsi re-init sah.
- **Test baru**: `tests/syntax/number64.rp`, `tests/syntax/void_ret.rp`,
  `tests/syntax/class.rp`, `tests/syntax/enum.rp`, `tests/syntax/const.rp`.

### Fixed

- **Blok akhir fungsi kosong tidak diberi `return`** — `buildFunctionDecl`
  sekarang menambah `return null` juga saat blok terakhir kosong (mis.
  `for 64 { ... }` di akhir fungsi). Sebelumnya backend WASM mengalirkan
  blok kosong ke blok berikutnya dalam daftar (`loop.step`), sehingga
  tombol "Putar" di `examples/chess` (`applyOrder`) macet karena loop tak
  berujung.
- **Bare `return` di akhir blok** gagal lex (`LexerError: incomplete or
invalid input`) — bug pre-existing sejak sebelum perubahan ini:
  - Lexer (`construct.c`): newline saat `expectValue` setelah `return`
    telanjang kini mengakhiri statement di file mode (guard `!bracket &&
!paren` — `return {` multiline object tetap bekerja).
  - Grammar (`grammar_return.c`): `return` tanpa ekspresi sah — node RETURN
    dengan `expression = -1`, bukan error parse.
  - `run()` (file mode) kini `createGlobalState(length, false)` — sebelumnya
    `state->isRepl` bernilai true di file mode (sekalian print() tidak lagi
    menambah newline ekstra REPL).
- Formatter memangkas anotasi `: Type` pada class decl (kini round-trip).

### Changed

- **File mode jalan via IR** — `rupa <file.rp>` mengeksekusi lewat IR machine
  (`runWithIR = true`); interpreter tree-walking tetap tersedia via
  `--test` / `--test-exec`.
- Perkembangan interpreter dan IR wajib sinkron (keduanya jalur eksekusi
  default sekarang).
- `docs/TODO.md` diringkas: status ringkas per kategori, tanpa narasi panjang.

## [2026-09-16] — refactor arsitektur

- Restructure compiler, runtime, dan arsitektur proyek (commit 2026-09-16).
