#include <rupa.h>
#include "test_internal.h"

/* ================================================================
 * test_web.c — browser/headless test runner (`rupa test web`)
 *
 * Setiap harness .pl di tests/browser/ dijalankan dengan perl.
 * Harness bertanggung jawab build proyek uji, menyalakan server statis,
 * dan memverifikasi DOM lewat Firefox headless + Marionette. Runner
 * hanya memeriksa prasyarat, exit code, dan mencetak ringkasan.
 * ================================================================ */

static int webRunHarness(const char *path) {
  if (!path || !*path) return 1;

  /* Quote path as a single shell word (aman untuk spasi/tanda kutip). */
  size_t need = strlen(path) * 4 + 16;
  char *cmd = malloc(need);
  if (!cmd) return 1;
  char *p = cmd;
  p += sprintf(p, "perl '");
  for (const char *s = path; *s; s++) {
    if (*s == '\'') {
      memcpy(p, "'\\''", 4);
      p += 4;
    } else {
      *p++ = *s;
    }
  }
  *p++ = '\'';
  *p = '\0';

  fflush(stdout);
  int status = system(cmd);
  free(cmd);
  if (status == -1) return 1;
#if defined(_WIN32)
  return status;
#else
  return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
#endif
}

int testWeb(const char *paths[], int length) {
  if (!length) {
    printf("No test files.\n");
    return 0;
  }

  if (system("perl -MFirefox::Marionette -e 1 > /dev/null 2>&1") != 0) {
    fprintf(stderr,
            "web test: butuh perl + Firefox::Marionette (libfirefox-marionette-perl)\n");
    return 1;
  }

  int passed = 0, failed = 0;
  printf("> Web browser tests (Firefox headless via Marionette)\n");

  for (int i = 0; i < length; i++) {
    const char *path = paths[i];
    printf("\n--- %s ---\n", path);
    fflush(stdout);

    if (webRunHarness(path) == 0) {
      printf("PASS | %s\n", path);
      passed++;
    } else {
      printf("FAIL | %s\n", path);
      failed++;
    }
  }

  printf("\n> Web test summary\n");
  printf("Passed : %d\n", passed);
  printf("Failed : %d\n", failed);
  printf("Status : %s\n", failed == 0 ? "Success" : "Failed");
  return failed == 0 ? 0 : 1;
}
