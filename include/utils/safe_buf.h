#ifndef RUPA_UTILS_SAFE_BUF_H
#define RUPA_UTILS_SAFE_BUF_H

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Jalankan perintah shell. Kegagalan dilaporkan ke stderr, alur pemanggil
 * tidak berubah (perintah bantu seperti `rm -rf` tetap best-effort). */
static inline int rupaRunShell(const char *cmd) {
  int rc = system(cmd);
  if (rc != 0) fprintf(stderr, "Warning: perintah shell gagal (status %d)\n", rc);
  return rc;
}

/* Salin src ke dst berkapasitas cap. Terpotong bila tidak muat, selalu
 * null-terminated. Mengembalikan false bila terpotong. */
static inline bool rupaCopyStr(char *dst, size_t cap, const char *src) {
  if (!dst || cap == 0) return false;
  size_t n = src ? strlen(src) : 0;
  bool fits = n < cap;
  if (!fits) n = cap - 1;
  if (n) memcpy(dst, src, n);
  dst[n] = '\0';
  return fits;
}

/* Gabungkan a + sep + b ke dst berkapasitas cap. Mengembalikan false bila
 * hasilnya tidak muat (isi dst tetap terpotong dan null-terminated). */
static inline bool rupaCat3(char *dst, size_t cap, const char *a, const char *sep,
                            const char *b) {
  if (!dst || cap == 0) return false;
  bool ok = true;
  ok = rupaCopyStr(dst, cap, a) && ok;
  size_t used = strlen(dst);
  if (sep) {
    size_t n = strlen(sep);
    if (used + n >= cap) { n = cap - 1 - used; ok = false; }
    memcpy(dst + used, sep, n);
    used += n;
    dst[used] = '\0';
  }
  if (b) {
    size_t n = strlen(b);
    if (used + n >= cap) { n = cap - 1 - used; ok = false; }
    memcpy(dst + used, b, n);
    used += n;
    dst[used] = '\0';
  }
  return ok;
}

#endif
