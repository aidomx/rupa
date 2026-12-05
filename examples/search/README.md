# examples/search

Pencarian dokumen yang ditulis sepenuhnya dengan bahasa Rupa — tanpa
dependency, tanpa layanan eksternal.

```sh
bin/rupa examples/search "Siapa kakak rose?"
```

Contoh keluaran:

```
Query  : Siapa kakak rose?
Korpus : 7 dokumen, 3 hasil

1. Rose   (skor 9.57)
   Kakak Rose bernama Dahlia, sedangkan adiknya bernama Lily.
   rose.txt

2. Lily   (skor 3.07)
   Kakak Lily ada dua, yaitu Dahlia dan Rose.
   lily.txt
```

Jumlah hasil bisa diatur dengan angka di akhir (maksimal 50):

```sh
bin/rupa examples/search "kakak" 5
```

Tanpa argumen, program mencetak petunjuk pemakaian dan daftar dokumen.

## Struktur

| Berkas | Isi |
| --- | --- |
| `index.rp` | CLI: baca korpus, jalankan pencarian, cetak hasil |
| `modules/text.rp` | normalisasi + tokenisasi (`regex`, buang stopword), pemecah kalimat |
| `modules/rank.rp` | skor TF-IDF, peringkat, pemilihan kalimat jawaban |
| `docs/*.txt` | korpus: satu dokumen per file, baris pertama = judul |

Semua logika ada di Rupa. `fs`, `os`, dan `process` dipakai untuk
membaca file/argumen; `regex` dan `strings` untuk mengolah teks.

## Cara kerja

1. Setiap dokumen di `docs/` dinormalisasi dengan `regex` (selain huruf
   dan angka jadi spasi), lalu dipecah menjadi token huruf kecil. Kata
   tanya/sambung (`siapa`, `yang`, `di`, ...) dibuang.
2. Query di-tokenisasi dengan aturan yang sama.
3. Dokumen diberi peringkat berdasarkan **cakupan** (jumlah kata kunci
   berbeda yang muncul), lalu **skor**:
   - `tf`: frekuensi kata, jenuh setelah kemunculan pertama;
   - `idf`: kata yang langka di korpus bernilai lebih tinggi;
   - bonus untuk kata yang muncul di judul dan untuk frasa query yang
     persis berurutan.
4. Untuk hasil teratas, dipilih kalimat yang paling banyak memuat kata
   kunci sebagai kutipan jawaban.

## Menambah dokumen

Buat file `.txt` baru di `docs/` dengan baris pertama sebagai judul,
lalu jalankan ulang program — tidak ada langkah index terpisah.
