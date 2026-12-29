# reactive

Alur reactive core `modules/reactive` (`rupa.reactive`). Status: API
sinkron lengkap (signal, computed, effect, batch, untrack, scope,
resource, onCleanup), teruji di interpreter dan backend native; belum
di-link ke WASM karena import package `rupa.*` masih `IR_INTERP`.
Leak test mount/unmount 1000x + update 100k ada di
`tests/stress/leak.rp` (heap stabil, listener form dilepas). Dokumentasi
pengguna: `rupadocs/res/syntax/reactive.md` dan
`rupadocs/res/modules/syntax/reactive.md`.

## Diagram alur

```text
signal(initial)
  handle.get()   -> track(tracker.current, source) -> nilai
  handle.set(v)  -> nilai sama? berhenti
                 -> source.value = v
                 -> notify(source)
                      for subscriber:
                        computed -> invalidateNode (dirty + teruskan)
                        effect   -> enqueue(pending.effects)
                      pending.depth == 0 ? flush()

computed(fn)
  get() -> track(current, node) -> evaluate()
           dirty? tracker.current = node -> unsubscribe -> compute()
           catat dependency baru -> dirty=false

effect(fn)
  buat node {id, sources, disposed, running}
  daftar dispose di owner.current (bila dalam scope)
  run() langsung sekali; invalidasi berikutnya lewat enqueue/flush
    lepas disposer anak -> node.sources=[] -> fn()
    syncSources(node, oldSources): lepas/pasang subscriber source
    sesuai dependency yang benar-benar dibaca
  dispose() -> disposed=true + unsubscribe;

onCleanup(fn)
  daftar fn ke owner.current.disposers (effect atau scope);
  dipanggil saat owner di-run ulang / di-dispose

batch(fn)
  pending.depth++ -> fn() -> pending.depth--
  depth==0 ? flush() (satu kali per batch, mendukung nested)

scope(fn)
  owner.current = node -> fn() -> owner.current = previous
  dispose() -> panggil semua disposer anak (termasuk scope bersarang)

resource(load)
  signal loading/data/error; refetch() memanggil `async load()`
  status SUCCESS -> data.set; selain itu -> error.set
```

## Tabel titik keputusan

| Lokasi | Keputusan |
|---|---|
| `modules/reactive/reactive.rp : signal/set` | `==` nilai sama = tidak notify; selain itu ubah nilai lalu `notify` |
| `: computed/evaluate` | lazy: hitung hanya saat `dirty`; lepas dependency lama sebelum mencatat ulang |
| `: effect/run` | guard `disposed`/`running`; `tracker.current` diisi selama `fn()` |
| `: batch` | `pending.depth` menghitung nested batch; flush hanya di depth 0 |
| `: scope` | effect anak didaftarkan ke `owner.current` lewat `disposers` |
| `: onCleanup` | daftarkan fn pembersihan (listener/timer) ke `owner.current.disposers` |
| `: syncSources` | subscriber source hanya berubah bila daftar dependency berubah (run berulang dengan source sama tidak menyalin array) |
| `: untrack` | simpan `tracker.current`, set null, jalankan fn, pulihkan |
| `: resource` | `async load()` eager; status `SUCCESS` menentukan data vs error |

## Tabel file terkait

| File | Peran |
|---|---|
| `modules/reactive/reactive.rp` | implementasi signal/computed/effect/batch/scope/resource; effect memiliki anak (nested effect disposal) |
| `modules/reactive/index.rp` | export package `rupa.reactive` |
| `modules/dom/dom.rp` | konsumen `effect` untuk binding DOM |
| `tests/execution/reactive.rp` | unit test API + batch/scope/dispose + diamond + nested effect |
| `tests/stress/leak.rp` | leak test mount/unmount 1000x + update 100k (heap stabil) |
| `todos/5_12_2026.md` | rencana Fase 3 |

## Perintah verifikasi

```sh
satria -w -j4 --dev
./bin/rupa exec tests/execution/reactive.rp
./bin/rupa exec tests/stress/leak.rp
```

## Batas dan known issues

- Sinkron: flush di akhir `set`/`batch`, belum ada scheduler microtask.
- Cleanup lewat nilai balik callback belum didukung karena bug interpreter
  pada closure yang mengembalikan closure.
- Belum ada deep equality (`==` struktural dipakai untuk object).
- Belum bisa di-link ke WASM: import package `rupa.*` masih `IR_INTERP`.
- Test sudah mencakup diamond dependency, nested effect (dispose anak saat
  re-run/dispose induk), batch bersarang, scope bersarang, dan leak test
  1000x mount/unmount + update 100k (heap stabil ~6 MB; ~80 detik di
  interpreter); belum ada async cancel atau keyed reorder DOM nyata.
