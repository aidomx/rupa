# Dependencies

Sebelum membangun dan menjalankan Rupa, pastikan dependensi berikut sudah terpasang:

## Wajib

- **GCC** → compiler utama
- **Make** → build automation tool
- **Bear** → generate `compile_commands.json` untuk clangd
- **Clangd (>=21)** → language server untuk C/C++
- **Openssl** → library for stdlib crypto
- **SQLite 3 (dev)** → backend modul `db.open("sqlite://…")` (`libsqlite3-dev`)

## Opsional

- **GDB** → debugger untuk development
- **Valgrind** → memory checker
