# Aturan kerja proyek rupa

1. **Build**
Gunakan `satria -w -j4`, atur Satriafile untuk mengaktifkan fitur yang dibutuhkan:
- `background = true`
Memindahkan output build kelatar belakang dengan resiko waktu build yang relatif lebih lambat apalagi jika perubahan kode cukup banyak dan menyentuh header.

Atau jika ingin menyembunyikan output build gunakan `satria -w -j4 > /dev/null 2>&1`.

Untuk memantau build yang sedang berjalan dilatar belakang gunakan perintah `satria -w watch` atau `tail -f .satria/background.log`.

- `log = true`
Untuk melihat warning, error, atau gagal saat build, ini jauh lebih berguna daripada hanha memindahkan output build, karena hanya mencatat stderr bukan seluruh output build.

`satria --log` untuk melihat log atau `cat .satria/build.log`

Catatan: `build.log` hanya ditulis saat build punya stderr, dan isi lama dihapus
setiap build dimulai (satria sejak 28-12-2026). Bila tidak ada warning,
`satria --log` menjawab `build.log belum tersedia`. Log yang masih lama berarti
binary `satria` di PATH belum diperbarui.

- build time
Saat perubahan menyentuh `include/` sebagai global header waktu untuk build cenderung lebih lama, jadi biarkan user ambil alih untuk membuild sendiri kecuali incremental build itu jauh lebih cepat.

2. **Analisis**
Untuk mengurangi biaya analisis yang berulang dan cukup besar, setiap perubahan sekecil apapun catat di `maps/`, baik yang baru atau lama.

3. **Sinkronisasi**
Antara dokumentasi dan kode perlu disinkronkan agar tidak ada yang basi.

4. **Dokumentasi**
Dokumentasi rupa ada di `docs`

5. **Design**
Di rupa kode adalah sumber kebenaran, sinkronkan kode dengan `design/`, jika baru maka catat.

6. **Problems**
Catatan `problems/` yang ditemukan, untuk yang baru ditemukan maka catat, untuk yang lama periksa apakah masih terbuka.

7. **Todos**
Daftar `todos/` yang bisa dikerjakan, jika daftar pekerjaan sudah ada dikode, perbarui Catatan pekerjaannya.

8. **Test**
`bin/rupa help test` untuk melihat daftar test yang bisa dijalankan.

`tests/codegen` dan `tests/wasm` berjalan cukup lambat, jika tidak ada perubahan yang menyangkut atau punya efek yang berpengaruh terhadap codegen atau wasm sebaiknya dilewati.

```bash
# Menampilkan semua test perkategori
bin/rupa -lt
# Menampilkan daftar spesifik
bin/rupa -lt codegen
# Memilih dari daftar
bin/rupa test codegen 1,2
```
Cukup berguna jika hanya ingin menjalankan test yang sedang bermasalah atau baru dibuat.

9. Editing
Gunakan _rupa_ untuk membaca, menulis, edit file bukan _python3_, sekaligus sebagai uji batas kemampuan, uji fleksibelitas, uji kemudahan.
```bash
bin/rupa - <<'RP'
modhelp()
RP
```
Jika batasan ditemukan, itulah kandidat yang bisa ditambahkan.
Jika terasa lambat untuk performanya, bisa ditingkatkan atau lakukan optimasi.

	9.1 referensi dokumentasi
	  Dokumentasi lengkap tersedia di docs/res
	  Tidak perlu dipelajari semua, cukup perkasus, misal json maka pelajari syntax json dari bahasa _rupa_.
	  Jika belum tersedia atau hal baru itu bisa dicatat ke design/ atau problems/, sebelum diputuskan untuk ditambahkan atau tidak.

	9.2 referensi alur kerja
	  Alur kerja tersedia di `maps/*.md` ini sudah tertulis di poin 2.
