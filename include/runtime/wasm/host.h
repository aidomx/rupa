#pragma once
/*
 * Kontrak host ABI WebAssembly Rupa (design/wasm.md).
 *
 * Semua import berada di module "rupa" dan memakai tipe WASM dasar
 * (i32/i64/f64). String adalah UTF-8 di linear memory sebagai
 * (ptr, len); host wajib menyalin sebelum kembali.
 *
 * File ini adalah kontrak dokumentasi untuk encoder/emitter WASM dan
 * bridge host. Tidak di-include oleh kode C runtime.
 */

/* ---- Import: log ---- */
/* log_write(level, ptr, len) -> () ; level 0=debug 1=info 2=warn 3=error */
#define RUPA_LOG_DEBUG 0
#define RUPA_LOG_INFO 1
#define RUPA_LOG_WARN 2
#define RUPA_LOG_ERROR 3

/* ---- Export WASM ---- */
/* rupa_start() -> i32            entry aplikasi; 0 sukses
 * rupa_alloc(size) -> ptr        alokasi dari host (bila perlu)
 * rupa_free(ptr)                 free
 * rupa_gc()                      trigger GC manual (dev)
 * memory                         linear memory (exported)
 */

/* ---- Import platform (Fase 2) ----
 * net_fetch(url_ptr, url_len, opt_ptr, opt_len) -> request_id
 * net_abort(request_id)
 * timer_set(delay_ms, callback_id) -> timer_id
 * timer_clear(timer_id)
 * queue_microtask(callback_id)
 * storage_get(key_ptr, key_len) -> ptr
 * storage_set(key_ptr, key_len, val_ptr, val_len)
 * nav_push(path_ptr, path_len)
 * nav_replace(path_ptr, path_len)
 * nav_current() -> ptr
 * env_now_ms() -> f64
 * env_random() -> f64
 *
 * ---- Import DOM (Fase 2): lihat todos/5_12_2026.md bagian 7.1 ----
 * dom_create, dom_create_text, dom_set_text, dom_set_attr,
 * dom_remove_attr, dom_set_prop, dom_append, dom_insert_before,
 * dom_remove, dom_move, dom_add_event, dom_remove_event, dom_focus,
 * dom_scroll_into_view, dom_batch_begin, dom_batch_end
 */
