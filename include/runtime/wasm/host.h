#pragma once
/*
 * Kontrak host ABI WebAssembly Rupa (design/wasm.md, maps/host-abi.md).
 *
 * Track B (`--target wasm32`) memakai import WASI dasar untuk stdout/exit.
 * Import `rupa_host` (DOM + platform) hanya ditambahkan bila program
 * memakai salah satu builtin host (domQuery, domOn, storageGet, ...):
 *   - program WASI murni: 2 import (wasi_snapshot_preview1)
 *   - program dengan builtin host: maksimum 36 import (2 WASI + 34 rupa_host)
 * dengan tipe WASM dasar (i32/i64/f64).
 *
 * String adalah UTF-8 di linear memory sebagai (ptr, len); host wajib
 * menyalin sebelum kembali. Pair `{ptr i32, len i32}` adalah 8 byte di
 * linear memory. Nilai DOM adalah handle integer (0 = null/tidak ada).
 *
 * File ini dokumentasi kontrak untuk encoder/emitter WASM dan bridge host;
 * tidak di-include oleh kode C runtime.
 */

/* ---- Export WASM ----
 * memory                     linear memory (exported)
 * _start() -> ()             entry WASI; memanggil program
 * rupa_start() -> i32        entry aplikasi; 0 sukses
 * rupa_alloc(size i32) -> i32 alokasi bump heap
 * rupa_free(ptr i32) -> ()   stub (belum ada free-list/GC)
 * rupa_gc() -> ()            stub (belum ada mark-sweep)
 * rupa_dispatch(id i32, event_handle i32) -> () panggil handler event/timer/
 *                            microtask dari host; event_handle = 0 bila tidak ada
 * rupa_resume(id i32, status i32, ptr i32, len i32) -> ()
 *                            panggil handler fetch dengan (status, body)
 */

/* ---- Import WAJI: wasi_snapshot_preview1 ----
 * fd_write(fd i32, iovs i32, iovs_len i32, nwritten i32) -> i32
 * proc_exit(code i32) -> ()
 */

/* ---- Import rupa_host: DOM ----
 * dom_query(sel_ptr, sel_len) -> node_id
 * dom_create(tag_ptr, tag_len) -> node_id
 * dom_create_text(text_ptr, text_len) -> node_id
 * dom_set_text(node_id, text_ptr, text_len) -> ()
 * dom_set_attr(node_id, name_ptr, name_len, value_pair_ptr) -> ()
 *   value_pair_ptr menunjuk 8 byte {ptr, len} teks nilai.
 * dom_remove_attr(node_id, name_ptr, name_len) -> ()
 * dom_set_prop(node_id, name_ptr, name_len, value_pair_ptr) -> ()
 *   properti DOM (checked/disabled/value/...); host menyesuaikan tipe.
 * dom_get_value(node_id, out_ptr, out_cap) -> i32
 *   baca properti value form; panjang byte ditulis, atau -1 bila node
 *   tidak ada/bukan field ber-value.
 * dom_get_checked(node_id) -> i32
 *   status properti checked: 1/0, atau -1 bila node tidak punya checked.
 * dom_toggle_class(node_id, name_ptr, name_len, on) -> ()
 *   classList.toggle(nama, !!on); nama non-token ditolak bridge.
 * dom_append(parent_id, child_id) -> ()
 * dom_insert_before(parent_id, child_id, ref_id) -> ()
 * dom_remove(node_id) -> ()
 * dom_move(parent_id, node_id, ref_id) -> ()
 * dom_add_event(node_id, event_ptr, event_len, handler_id) -> ()
 *   host memanggil export rupa_dispatch(handler_id, event_handle) saat event
 *   terjadi; event_handle merujuk tabel event di bridge.
 * dom_remove_event(node_id, event_ptr, event_len) -> ()
 * dom_focus(node_id) -> ()
 * dom_scroll_into_view(node_id) -> ()
 * dom_batch_begin() -> ()
 * dom_batch_end() -> ()
 */

/* ---- Import rupa_host: event handle (langkah 1 design/clientssr.md) ----
 * Handler WASM dengan parameter `e: Event` / `e: HTMLElement` menerima
 * handle event (integer). Properti dibaca lewat import berikut; host
 * mengembalikan panjang byte yang ditulis atau -1 bila tidak ada.
 *   event_type(handle, out_ptr, out_cap) -> i32    e.type (Event)
 *   event_id(handle, out_ptr, out_cap) -> i32      e.id (Event/HTMLElement)
 *   event_value(handle, out_ptr, out_cap) -> i32   e.value (HTMLElement)
 *   event_checked(handle) -> i32                   e.checked (HTMLElement):
 *                                                  1/0, atau -1 bila tiada.
 */

/* ---- Import rupa_host: platform ----
 * log_write(level i32, text_ptr, text_len) -> ()
 *   level 0=debug 1=info 2=warn 3=error.
 * storage_get(key_ptr, key_len, out_ptr, out_cap) -> i32
 *   mengembalikan panjang byte yang ditulis, atau -1 bila tidak ada.
 * storage_set(key_ptr, key_len, val_ptr, val_len) -> ()
 * nav_push(path_ptr, path_len) -> ()
 * nav_replace(path_ptr, path_len) -> ()
 * nav_current(out_ptr, out_cap) -> i32
 *   mengembalikan panjang byte path saat ini, atau -1 bila tidak tersedia.
 * env_now_ms() -> f64
 *   milidetik Unix (Date.now()).
 * env_random() -> f64
 *   0 <= x < 1 (Math.random()).
 * timer_set(delay_ms i32, handler_id i32) -> timer_id i32
 * timer_clear(timer_id i32) -> ()
 * queue_microtask(handler_id i32) -> ()
 * net_fetch(url_ptr, url_len, handler_id i32) -> request_id i32
 *   host fetch GET; saat selesai menulis body ke rupa_alloc(len) lalu
 *   memanggil rupa_resume(handler_id, status, body_ptr, body_len).
 * net_abort(request_id i32) -> ()
 *   batalkan request net_fetch yang masih berjalan; handler tidak dipanggil.
 * audio_play(path_ptr, path_len) -> ()
 *   putar efek suara dari URL/path (mis. "/assets/sounds/move.wav").
 *   Host boleh meng-cache elemen Audio per path dan mengabaikan kegagalan
 *   (mis. autoplay ditolak browser sebelum gestur pengguna).
 * audio_loop(path_ptr, path_len) -> ()
 *   putar musik latar berulang (loop). Path baru menghentikan loop lama.
 * audio_stop_loop() -> ()
 *   hentikan musik latar yang sedang berjalan.
 *
 * Belum diimplementasi (rencana): opsi method/header/body fetch,
 * promise/await di WASM, pembebasan handle event yang disimpan lintas
 * pemanggilan, batching berbasis scheduler/reactive.
 */
