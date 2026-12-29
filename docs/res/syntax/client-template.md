# Client Template

Template `.rpx` Rupa dirender di server oleh `rupa.view` (`render`,
`renderAll`, `renderDocument`, `renderHydratable`). Pada alur SSR + hydrate,
server merender DOM dan client WASM menghidrasinya lewat `rupa.dom` (lihat
bagian bawah). Project web WASM juga dapat menempatkan template client di
`res/view/`; compiler menghasilkan fungsi renderer yang harus dipanggil
eksplisit oleh source client.

## Template server

- `{{path}}` meng-escape teks; `{{{path}}}` menyisipkan HTML tepercaya.
- `repeat="slot"` menggandakan elemen untuk tiap item array; scope item
  menyediakan `{{@index}}`, `{{@first}}`, `{{@last}}` dengan fallback ke
  scope induk.
- `if="path"` / `if="!path"` menghapus elemen saat nilai falsy/truthy.
- `<include src="...">`, shorthand `<Layout>`, serta `meta`/`styles`/
  `favicon`/`components` membentuk dokumen penuh.

Lihat [View](../modules/syntax/view.md) dan
[SSR dan Hydration](../guide/ssr-hydration.md).

## Binding client yang ada

`rupa.dom` menyediakan binding berbasis signal di atas host adapter:

| API | Efek |
|---|---|
| `dom.bindText(target, source)` | `textContent` mengikuti sumber |
| `dom.bindAttr(target, name, source)` | atribut mengikuti sumber (`null` menghapus) |
| `dom.bindClass(target, name, source)` | class mengikuti truthiness |
| `dom.bindValue(target, source)` | properti `value` + event input |
| `dom.bindChecked(target, source)` | properti `checked` + event change |

Semua binding mengembalikan `dispose()` dan berjalan di interpreter/
native. `dom.bindValue`/`dom.bindChecked` juga melepas listener host lewat
`dom.off` saat di-dispose atau saat scope pemilik unmount (`onCleanup`).
`dom.on`/marker `@onclick:target` menghubungkan event ke handler Rupa.
Referensi lengkap ada di [Modules — dom](../modules/syntax/dom.md).

## SSR + hydrate WASM

Untuk proyek `wasm: true` yang memiliki `serve.rp` dan `app/client.rp`:

1. `app/main.rp` merender halaman dari `.rpx` dengan `renderDocument`
   (template punya marker `id="@nama"`, mis. `id="@add"`, `id="@todos"`).
2. `serve.rp` menyajikan halaman di `/` dan aset WASM di `/__rupa`
   (`dist/`), CSS di `/assets`.
3. `app/client.rp` dikompilasi ke `dist/app.wasm`. Client memakai
   `import dom from rupa.dom` untuk mencari elemen marker, memasang event,
   dan memperbarui DOM.

```rupa
import dom from rupa.dom

dom.hydrate()
dom.on("@add", "click", () => addNew())
dom.text("@open", 0)
```

Adapter WASM `modules/dom/wasm.rp` memetakan subset API ke builtin host
`dom*`: `query`, `text`, `attr`, `prop`, `on`, `off`, `value`, `create`,
`createText`, `append`, `appendNode`, `remove`, `clear`, `focus`,
`textNode`/`attrNode`/`propNode`/`onNode`, dan `hydrate`. Selector `@nama`
diterjemahkan bridge menjadi `[id="@nama"]`. Bridge memuat manifest dan
`app.wasm` relatif terhadap lokasi dirinya (`import.meta.url`).

`rupa go dev` menjalankan server SSR + watcher wasm/reload. `rupa go build`
menulis halaman SSR ke `dist/index.html`, menyalin wasm/manifest ke
`dist/__rupa/`, dan tetap menyertakan aset di `dist/assets/`.

## Renderer `.rpx` di WASM

Saat build web WASM, `codegen/src/wasm/wasm_rpx.c` memindai
`res/view/**/*.rpx` dan menambahkan fungsi seperti `rpx_page(root, scope)`
untuk `res/view/page.rpx`. Fungsi ini membangun node melalui builtin DOM;
client harus menyediakan `root` dan scope, lalu memanggil renderer sendiri.
Subset saat ini mencakup markup, `{{path}}` di teks/atribut, `if`, `repeat`
dengan `@index`/`@first`/`@last`, `on:<event>` tanpa payload event,
`bind:value`/`bind:checked`, `class:<nama>`, `key`, dan `<include
src="...">` relatif ke `res/view/`.

- `bind:value="path"` mengisi properti `value` dari scope lalu menulis
  `domValue(node)` ke path saat event `input`.
- `bind:checked="path"` mengisi properti `checked` lalu menulis
  `domChecked(node)` (boolean) ke path saat event `change`.
- `class:<nama>="cond"` memanggil `domToggleClass(node, nama, cond)` di
  atas atribut `class` statis.
- `key="path"` menulis atribut `data-key`; renderer masih membangun ulang
  node, jadi keyed diff/update granular belum dilakukan.

Target `bind:`/`key` harus property path (`item.field` boleh di dalam
repeat). `{{{raw}}}`, `<script>`, repeat bersarang, dan ekspresi selain
property path belum didukung. Renderer membuat node baru setiap kali
dipanggil; descriptor dan binding reaktif belum tersedia.

## Belum tersedia

- Modul stdlib `rupa.*` lain di WASM di luar `rupa.dom` (belum ada adapter
  `wasm.rp`).
- Sintaks client `bind:value`, `bind:checked`, `key`, dan `class:` di
  template server (baru didukung di renderer `.rpx` WASM).
- Integrasi `keyedApply` ke renderer contoh TodoMVC (sekarang masih
  membangun ulang list). `dom.keyedApply` sendiri sudah memakai
  `remove`/`insertBefore`/`move` di adapter server, browser, dan WASM.
- Perbandingan `data-rid` server vs client atau update granular per node.
