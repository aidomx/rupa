# Dependencies

Sebelum membangun dan menjalankan Rupa, pastikan dependensi berikut sudah terpasang:

## Wajib

- **GCC** → compiler utama
- **Satria** → build automation tool
- **Clangd (>=21)** → language server untuk C/C++
- **Openssl** → library for stdlib crypto
- **SQLite 3 (dev)** → backend modul `db.open("sqlite://…")` (`libsqlite3-dev`)
- **libpq (dev)** → client PostgreSQL untuk `db.open("psql://…")` (`libpq-dev`)
- **MariaDB Connector/C (dev)** → client MariaDB dan MySQL untuk
  `db.open("mariadb://…")` dan `db.open("mysql://…")` (`libmariadb-dev`).
  Jangan pasang `libmysqlclient-dev` atau `default-libmysqlclient-dev`:
  simbolnya bentrok dengan libmariadb.

## Opsional

- **GDB** → debugger untuk development
- **Valgrind** → memory checker
- **Wasmtime** → menjalankan tes diferensial WASI (`tests/wasm/run_wasm.mjs`)
- **Node.js** → menjalankan tes mock host/bridge (`tests/wasm/host/run_host.mjs`,
  `run_bridge.mjs`) dan Runner WASI Node
- **Firefox ESR + `libfirefox-marionette-perl`** → tes browser nyata secara
  headless untuk demo WebAssembly (`experiment/webwasm`) lewat Marionette.
  Tidak butuh X11/DISPLAY; di proot/Termux tanpa X11, jalankan dengan sandbox
  dimatikan:

  ```sh
  MOZ_HEADLESS=1 \
  MOZ_DISABLE_CONTENT_SANDBOX=1 \
  MOZ_DISABLE_GMP_SANDBOX=1 \
  MOZ_DISABLE_RDD_SANDBOX=1 \
  MOZ_DISABLE_SOCKET_PROCESS_SANDBOX=1 \
  perl tes_marionette.pl http://127.0.0.1:8080/
  ```

  (`Firefox::Marionette->new(binary => '/usr/bin/firefox-esr', visible => 0)`;
  `rupa go dev` di proyek `wasm: true` sudah menyajikan `dist/` di port 8080.)
  Alat tes ini dev-only dan tidak ikut dikirim ke aplikasi. Chrome/Safari dan
  reload otomatis di browser nyata belum diuji.
