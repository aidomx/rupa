#include <bade.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

/* cache.c — pembersih cache modul di ~/.rupa.
 *
 * Semantik aman:
 *   bade cache                 tampilkan status cache
 *   bade cache --clean         hapus cache turunan (~/.rupa/extracted) saja;
 *                              arsip modul dan paket `bade add` tidak disentuh
 *   bade cache --clean --all   hapus cache turunan + arsip modul; arsip
 *                              embedded dipulihkan otomatis oleh rupa
 *
 * Penghapusan pohon memakai lstat(): symlink hanya di-unlink, tidak pernah
 * diikuti, sehingga cache tidak bisa menghapus file di luar ~/.rupa. */

#define BADE_CACHE_PATH_MAX 4096
#define BADE_CACHE_ARCHIVE_BASE "rupa_modules"

/* Daftar yang sama dengan ARCHIVE_EXTS di loader/manager. */
static const char *const CACHE_ARCHIVE_EXTS[] = {
    ".tar.gz", ".tgz", ".tar", ".tar.xz", ".tar.bz2", ".txz", NULL};

static void cacheUsage(FILE *out) {
  fprintf(out, "Usage: bade cache [--clean [--all]]\n\n");
  fprintf(out, "Cache modul di ~/.rupa:\n");
  fprintf(out, "  bade cache                 Tampilkan status cache\n");
  fprintf(out, "  bade cache --clean         Hapus ~/.rupa/extracted saja\n");
  fprintf(out, "                             (arsip modul dan paket tetap aman)\n");
  fprintf(out, "  bade cache --clean --all   Hapus juga arsip modul; paket hasil\n");
  fprintf(out, "                             `bade add` ikut terhapus dan arsip\n");
  fprintf(out, "                             embedded dipulihkan saat rupa dipakai\n");
}

static int cacheJoin(char *out, size_t cap, const char *dir, const char *name) {
  int n = snprintf(out, cap, "%s/%s", dir, name);
  return (n > 0 && (size_t)n < cap) ? 0 : -1;
}

/* Hapus file/direktori tanpa mengikuti symlink. Mengembalikan 0 bila jalur
 * sudah tidak ada atau berhasil dihapus, -1 bila ada yang gagal. */
static int cacheRemoveTree(const char *path) {
  struct stat st;
  if (lstat(path, &st) != 0) {
    if (errno == ENOENT) return 0;
    fprintf(stderr, "Error: cannot inspect '%s': %s\n", path, strerror(errno));
    return -1;
  }

  if (!S_ISDIR(st.st_mode)) {
    if (unlink(path) != 0) {
      fprintf(stderr, "Error: cannot remove '%s': %s\n", path, strerror(errno));
      return -1;
    }
    return 0;
  }

  DIR *dir = opendir(path);
  if (!dir) {
    fprintf(stderr, "Error: cannot open '%s': %s\n", path, strerror(errno));
    return -1;
  }

  int result = 0;
  struct dirent *entry;
  while ((entry = readdir(dir)) != NULL) {
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;

    size_t len = strlen(path) + 1 + strlen(entry->d_name) + 1;
    char *child = malloc(len);
    if (!child) {
      fprintf(stderr, "Error: out of memory while cleaning '%s'.\n", path);
      result = -1;
      continue;
    }
    snprintf(child, len, "%s/%s", path, entry->d_name);
    if (cacheRemoveTree(child) != 0) result = -1;
    free(child);
  }
  closedir(dir);

  if (result == 0 && rmdir(path) != 0) {
    fprintf(stderr, "Error: cannot remove directory '%s': %s\n", path, strerror(errno));
    result = -1;
  }
  return result;
}

static bool cachePathExists(const char *path) {
  struct stat st;
  return lstat(path, &st) == 0;
}

static void cacheStatus(const char *modulesDir) {
  char extracted[BADE_CACHE_PATH_MAX];
  if (cacheJoin(extracted, sizeof(extracted), modulesDir, "extracted") != 0) {
    fprintf(stderr, "Error: cache path is too long.\n");
    return;
  }

  char *archive = getGlobalArchive();
  printf("Cache root:     %s\n", modulesDir);
  printf("Derived cache:  %s (%s)\n", extracted,
         cachePathExists(extracted) ? "present" : "absent");
  if (archive) {
    printf("Module archive: %s (present)\n", archive);
    free(archive);
  } else {
    printf("Module archive: none\n");
  }
}

static int cacheClean(const char *modulesDir, bool includeArchive) {
  int result = 0;
  bool removed = false;
  bool removedArchive = false;

  char extracted[BADE_CACHE_PATH_MAX];
  if (cacheJoin(extracted, sizeof(extracted), modulesDir, "extracted") != 0) {
    fprintf(stderr, "Error: cache path is too long.\n");
    return 1;
  }
  if (cachePathExists(extracted)) {
    if (cacheRemoveTree(extracted) != 0) {
      result = 1;
    } else {
      printf("Cleaned derived cache: %s\n", extracted);
      removed = true;
    }
  }

  if (includeArchive) {
    for (int i = 0; CACHE_ARCHIVE_EXTS[i]; i++) {
      char archive[BADE_CACHE_PATH_MAX];
      int n = snprintf(archive, sizeof(archive), "%s/%s%s", modulesDir,
                       BADE_CACHE_ARCHIVE_BASE, CACHE_ARCHIVE_EXTS[i]);
      if (n < 0 || (size_t)n >= sizeof(archive)) {
        fprintf(stderr, "Error: archive path is too long.\n");
        result = 1;
        continue;
      }

      struct stat st;
      if (lstat(archive, &st) != 0) {
        if (errno == ENOENT) continue;
        fprintf(stderr, "Error: cannot inspect '%s': %s\n", archive, strerror(errno));
        result = 1;
        continue;
      }
      if (S_ISDIR(st.st_mode)) {
        fprintf(stderr, "Error: refusing to remove directory '%s'.\n", archive);
        result = 1;
        continue;
      }
      if (unlink(archive) != 0) {
        fprintf(stderr, "Error: cannot remove '%s': %s\n", archive, strerror(errno));
        result = 1;
        continue;
      }
      printf("Removed module archive: %s\n", archive);
      removed = true;
      removedArchive = true;
    }
  }

  if (result == 0 && !removed) printf("Cache is already clean.\n");
  if (removedArchive) {
    printf("Module archive removed; paket hasil `bade add` ikut terhapus. "
           "Arsip embedded dipulihkan saat rupa dijalankan.\n");
  }
  return result;
}

int stdlibCacheCommand(const char *args[], int length) {
  bool clean = false;
  bool all = false;

  for (int i = 0; i < length; i++) {
    const char *arg = args[i];
    if (!arg) continue;
    if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
      cacheUsage(stdout);
      return 0;
    }
    if (strcmp(arg, "--clean") == 0) {
      clean = true;
    } else if (strcmp(arg, "--all") == 0) {
      all = true;
    } else {
      fprintf(stderr, "cache: unknown argument '%s'\n", arg);
      cacheUsage(stderr);
      return 1;
    }
  }

  if (all && !clean) {
    fprintf(stderr, "cache: --all hanya berlaku bersama --clean\n");
    cacheUsage(stderr);
    return 1;
  }

  char modulesDir[BADE_CACHE_PATH_MAX];
  if (!getModulesDir(modulesDir, sizeof(modulesDir))) {
    fprintf(stderr, "Error: HOME/USERPROFILE is not set.\n");
    return 1;
  }

  if (!clean) {
    cacheStatus(modulesDir);
    return 0;
  }
  return cacheClean(modulesDir, all);
}
