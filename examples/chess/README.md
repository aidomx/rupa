# Catur Rupa

Contoh aplikasi catur berbasis Rupa. Halaman dirender di server, lalu
interaksi papan diaktifkan oleh client WebAssembly.

## Menjalankan

Unduh `rupa` dengan:
```bash
git clone https://github.com/aidomx/rupa
cd rupa
cat README.md
```
Ikuti petunjuk instalasi rupa, setelah selesai unduh repo dengan :
```bash
git clone https://github.com/aidomx/chess
cd chess
rupa go dev
```

Buka alamat yang dicetak oleh server, lalu pilih **Mulai Bermain**. Port
server diatur melalui `settings.port` pada `spec`.

Untuk membuat build situs:

```bash
cd chess
rupa go build
```

Hasil build berada di `dist/`.

## Kontrol

- Pilih bidak lalu kotak tujuan untuk bergerak.
- **Komputer** mengaktifkan atau menonaktifkan giliran hitam otomatis. Saat
  dinonaktifkan, kedua sisi dapat dimainkan manual.
- **Undo** membatalkan langkah terakhir; saat komputer aktif, langkah pemain
  dan balasan komputer dibatalkan bersama.
- **Putar** membalik orientasi papan.
- **Musik** mengaktifkan atau menonaktifkan musik latar dan suara permainan.

Permainan memiliki jam lima menit per sisi, promosi pion, rokade, *en passant*,
deteksi skak/skakmat dan pat, serta kondisi seri karena aturan 50 langkah atau
material tidak cukup.
