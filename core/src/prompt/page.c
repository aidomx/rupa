#include <rupa.h>

/**
 * @brief Halaman otomatis untuk rute `_` — `app.get('/', _)`.
 *
 * Konvensi file (relatif cwd, sama dengan aturan import `@`):
 *
 *   "/"          → app/main.rp
 *   "/about"     → app/about.rp, fallback app/about/main.rp
 *   "/a/b"       → app/a/b.rp,   fallback app/a/b/main.rp
 *   "/card/:id"  → app/card.rp,  fallback app/card/main.rp
 *
 * Halaman dijalankan penuh (top-level statement + import), lalu `main`
 * dipanggil dengan (req, res) — param opsional, sama dengan handler:
 *
 *   main(req, res) {
 *     render(r.id.title, "Hello")
 *   }
 *
 * Param boleh dikosongkan (`main()`); `req` dan `res` tetap tersedia
 * sebagai binding halaman. `res.body`/`res.status` yang ditulis halaman
 * langsung terlihat oleh pemanggil (entry list object shared), jadi tidak
 * perlu `return`. Return string juga diterima sebagai body, dan expression
 * statement terakhir (`render(...)`) otomatis dipakai sebagai body — jadi
 * `main(): void { render(...) }` sah tanpa `res.body =`/`return`.
 *
 * File di-parse ulang tiap request — perilaku dev server: simpan file,
 * request berikutnya langsung memakai versi baru tanpa restart.
 */

/* ==================== resolver path ==================== */

/* Akar project untuk path halaman relatif (`app/...`). `rupa go` memasang
 * root dari .spec supaya halaman otomatis tetap ketemu walau perintah
 * dijalankan dari subdirektori. NULL/"." = relatif cwd (perilaku lama). */
static const char *g_page_root = NULL;

void pageSetRoot(const char *root) {
  g_page_root = (root && *root && strcmp(root, ".") != 0) ? root : NULL;
}

/* Gabungkan path halaman relatif dengan akar project (bila ada). */
static int pageRootJoin(char *out, size_t cap, const char *rel) {
  const char *root = g_page_root;
  if (root && *root) return snprintf(out, cap, "%s/%s", root, rel);
  return snprintf(out, cap, "%s", rel);
}

/* ==================== cache dev server default ==================== */

/* Signature isi res/: hash tiap file dari path + ukuran + mtime. Dipakai
 * untuk mendeteksi template/komponen/meta yang berubah. XOR agar urutan
 * readdir tidak memengaruhi hasil. */
static unsigned long long pageHashBytes(unsigned long long h, const void *data,
                                        size_t len) {
  const unsigned char *p = data;
  for (size_t i = 0; i < len; i++) {
    h ^= p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static long pageMtimeNsec(const struct stat *st) {
#if defined(__APPLE__)
  return st->st_mtimespec.tv_nsec;
#else
  return st->st_mtim.tv_nsec;
#endif
}

static unsigned long long pageHashFile(unsigned long long h, const char *path,
                                       const struct stat *st) {
  time_t sec = st->st_mtime;
  long nsec = pageMtimeNsec(st);
  h = pageHashBytes(h, path, strlen(path));
  h = pageHashBytes(h, &st->st_size, sizeof(st->st_size));
  h = pageHashBytes(h, &sec, sizeof(sec));
  h = pageHashBytes(h, &nsec, sizeof(nsec));
  return h;
}

static unsigned long long pageHashRes(const char *dir) {
  DIR *d = opendir(dir);
  if (!d) return 0;

  unsigned long long sig = 0;
  struct dirent *entry;
  while ((entry = readdir(d)) != NULL) {
    if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
    char full[PATH_MAX];
    int n = snprintf(full, sizeof(full), "%s/%s", dir, entry->d_name);
    if (n < 0 || n >= (int)sizeof(full)) continue;

    struct stat st;
    /* lstat: symlink tidak diikuti agar tidak ada rekursi melingkar. */
    if (lstat(full, &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      sig ^= pageHashRes(full);
    } else if (S_ISREG(st.st_mode)) {
      unsigned long long fh = 14695981039346656037ULL;
      sig ^= pageHashFile(fh, full, &st);
    }
  }
  closedir(d);
  return sig;
}

/* Hash metadata semua file .rp di akar project (kecuali dist/data/hidden)
 * — dipakai untuk invalidasi cache environment halaman saat source berubah. */
static unsigned long long pageHashRpTree(unsigned long long h, const char *dir) {
  DIR *d = opendir(dir);
  if (!d) return h;
  struct dirent *entry;
  while ((entry = readdir(d)) != NULL) {
    if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
    if (entry->d_name[0] == '.') continue;
    char full[PATH_MAX];
    int n = snprintf(full, sizeof(full), "%s/%s", dir, entry->d_name);
    if (n < 0 || n >= (int)sizeof(full)) continue;
    struct stat st;
    if (lstat(full, &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      if (!strcmp(entry->d_name, "dist") || !strcmp(entry->d_name, "data") ||
          !strcmp(entry->d_name, "node_modules"))
        continue;
      h = pageHashRpTree(h, full);
    } else if (S_ISREG(st.st_mode)) {
      size_t flen = strlen(full);
      if (flen > 3 && !strcmp(full + flen - 3, ".rp"))
        h = pageHashFile(h, full, &st);
    }
  }
  closedir(d);
  return h;
}

/* Cache environment halaman (hasil eksekusi top-level) antar request dev.
 * Hanya aktif setelah pageDevPrepare(); invalidasi lewat epoch saat source
 * .rp atau res/ berubah. Handler event disimpan sebagai snapshot karena
 * registry global di-reset per request. */
#define PAGE_CACHE_MAX 8

typedef struct {
  char *marker;
  char *event;
  RuntimeValue handler;
  bool css;
} PageCachedEvent;

typedef struct {
  bool used;
  char path[PATH_MAX];
  unsigned long long epoch;
  time_t mtime_sec;
  long mtime_nsec;
  long long size;
  RuntimeEnv *env;
  bool unsafe_html;
  PageCachedEvent *events;
  int event_count;
  unsigned long long last_use;
} PageCacheEntry;

static PageCacheEntry g_page_cache[PAGE_CACHE_MAX];
static unsigned long long g_page_cache_clock = 0;
static bool g_page_cache_enabled = false;
static unsigned long long g_page_cache_epoch = 0;
static unsigned long long g_page_cache_sig = 0;

static void pageCacheDrop(PageCacheEntry *e) {
  if (!e || !e->used) return;
  for (int i = 0; i < e->event_count; i++) {
    free(e->events[i].marker);
    free(e->events[i].event);
  }
  free(e->events);
  memset(e, 0, sizeof(*e));
}

static PageCacheEntry *pageCacheFind(const char *path, const struct stat *st) {
  for (int i = 0; i < PAGE_CACHE_MAX; i++) {
    PageCacheEntry *e = &g_page_cache[i];
    if (!e->used) continue;
    if (strcmp(e->path, path) != 0) continue;
    if (e->epoch != g_page_cache_epoch) {
      pageCacheDrop(e);
      return NULL;
    }
    if (e->mtime_sec == st->st_mtime && e->mtime_nsec == pageMtimeNsec(st) &&
        e->size == (long long)st->st_size) {
      e->last_use = ++g_page_cache_clock;
      return e;
    }
    pageCacheDrop(e);
    return NULL;
  }
  return NULL;
}

static PageCacheEntry *pageCacheSlot(const char *path) {
  PageCacheEntry *victim = NULL;
  for (int i = 0; i < PAGE_CACHE_MAX; i++) {
    if (!g_page_cache[i].used) {
      victim = &g_page_cache[i];
      break;
    }
    if (!victim || g_page_cache[i].last_use < victim->last_use)
      victim = &g_page_cache[i];
  }
  pageCacheDrop(victim);
  snprintf(victim->path, sizeof(victim->path), "%s", path);
  victim->epoch = g_page_cache_epoch;
  victim->used = true;
  victim->last_use = ++g_page_cache_clock;
  return victim;
}

static void pageCacheInvalidateAll(void) {
  for (int i = 0; i < PAGE_CACHE_MAX; i++) pageCacheDrop(&g_page_cache[i]);
}

/* Siapkan cache modul untuk satu request dev server default.
 *
 * Modul stdlib yang stabil (`view`, `render`, `resources`, `fs`, …)
 * dipertahankan antar request supaya tidak di-lex/parse/eksekusi ulang —
 * itu biaya ~200 ms per request. Modul project dan modul state (`dom`,
 * `reactive`) tetap dibuang. `res/` berubah → reset penuh agar
 * `resources` memindai template baru. */
void pageDevPrepare(const char *root) {
  static bool ready = false;
  static char lastRoot[PATH_MAX];
  static unsigned long long lastResSig = 0;
  static unsigned long long lastRpSig = 0;

  char canon[PATH_MAX];
  const char *base = (root && *root) ? root : ".";
  if (!realpath(base, canon)) snprintf(canon, sizeof(canon), "%s", base);
  size_t len = strlen(canon);
  while (len > 1 && canon[len - 1] == '/')
    canon[--len] = '\0';

  char resDir[PATH_MAX];
  int n = snprintf(resDir, sizeof(resDir), "%s/res", canon);
  unsigned long long resSig =
      (n > 0 && n < (int)sizeof(resDir)) ? pageHashRes(resDir) : 0;
  unsigned long long rpSig = pageHashRpTree(1469598103934665603ULL, canon);

  bool full = !ready || strcmp(canon, lastRoot) != 0 || resSig != lastResSig;
  bool code_changed = !ready || strcmp(canon, lastRoot) != 0 || rpSig != lastRpSig;
  ready = true;
  lastResSig = resSig;
  lastRpSig = rpSig;
  snprintf(lastRoot, sizeof(lastRoot), "%s", canon);

  moduleCacheResetDev(canon, full);

  g_page_cache_enabled = true;
  unsigned long long combined = resSig ^ rpSig;
  if (full || code_changed || combined != g_page_cache_sig) {
    g_page_cache_sig = combined;
    g_page_cache_epoch++;
    pageCacheInvalidateAll();
    if (g_page_cache_epoch == 0) g_page_cache_epoch = 1;
  }
}

/* ==================== resolver path halaman ==================== */

#define PAGE_ROUTE_MAX_SEGMENTS 32
#define PAGE_ROUTE_MAX_PARAMS 16
#define PAGE_ROUTE_MAX_DYN 16

typedef struct {
  char segs[PAGE_ROUTE_MAX_SEGMENTS][256];
  int count;
} PageRouteSegments;

typedef struct {
  char name[64];
  char value[256];
} PageRouteParam;

static bool pagePathIsFile(const char *path) {
  struct stat st;
  return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static bool pagePathIsDir(const char *path) {
  struct stat st;
  return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static bool pageJoinPath(char *out, size_t cap, const char *dir, const char *name) {
  int n = snprintf(out, cap, "%s/%s", dir, name);
  return n > 0 && (size_t)n < cap;
}

/* Nama folder dinamis `[nama]` → nama parameter. 0 bila bukan bentuk sah. */
static size_t pageDynamicName(const char *name, char *out, size_t cap) {
  if (!name || name[0] != '[') return 0;
  const char *end = strchr(name + 1, ']');
  if (!end || end[1] != '\0') return 0;
  size_t len = (size_t)(end - (name + 1));
  if (len == 0 || len >= cap) return 0;
  if (!(isalpha((unsigned char)name[1]) || name[1] == '_')) return 0;
  for (size_t i = 1; i < len; i++)
    if (!(isalnum((unsigned char)name[1 + i]) || name[1 + i] == '_')) return 0;
  memcpy(out, name + 1, len);
  out[len] = '\0';
  return len;
}

/* Pecah route menjadi segmen; segmen `:param` dilewati supaya
 * `/card/:id` tetap memakai app/card.rp / app/card/main.rp. */
static int pageSplitRoute(const char *route, PageRouteSegments *rs) {
  if (!route || route[0] != '/') return -1;
  if (strstr(route, "..")) return -1;
  rs->count = 0;
  const char *src = route;
  while (*src == '/') src++;
  while (*src) {
    const char *end = strchr(src, '/');
    size_t len = end ? (size_t)(end - src) : strlen(src);
    if (len > 0 && src[0] != ':') {
      if (rs->count >= PAGE_ROUTE_MAX_SEGMENTS) return -1;
      if (len >= sizeof(rs->segs[0])) return -1;
      memcpy(rs->segs[rs->count], src, len);
      rs->segs[rs->count][len] = '\0';
      rs->count++;
    }
    if (!end) break;
    src = end + 1;
  }
  return rs->count;
}

/* Coba file halaman akar untuk satu path dasar: `<base>.rp`, lalu
 * `<base>/main.rp`, lalu `<base>/index.rp`. */
static bool pageTryRootFile(const char *base, char *out, size_t cap) {
  char candidate[PATH_MAX];
  int n = snprintf(candidate, sizeof(candidate), "%s.rp", base);
  if (n > 0 && (size_t)n < sizeof(candidate) && pagePathIsFile(candidate)) {
    rupaCopyStr(out, cap, candidate);
    return true;
  }
  n = snprintf(candidate, sizeof(candidate), "%s/main.rp", base);
  if (n > 0 && (size_t)n < sizeof(candidate) && pagePathIsFile(candidate)) {
    rupaCopyStr(out, cap, candidate);
    return true;
  }
  n = snprintf(candidate, sizeof(candidate), "%s/index.rp", base);
  if (n > 0 && (size_t)n < sizeof(candidate) && pagePathIsFile(candidate)) {
    rupaCopyStr(out, cap, candidate);
    return true;
  }
  return false;
}

static int pageStrCmp(const void *a, const void *b) {
  return strcmp((const char *)a, (const char *)b);
}

/* Kumpulkan folder dinamis `[nama]` di `dir` (urut nama agar deterministik). */
static int pageListDynamicDirs(const char *dir, char names[][256], int max) {
  DIR *d = opendir(dir);
  if (!d) return 0;
  int count = 0;
  struct dirent *entry;
  while ((entry = readdir(d)) != NULL && count < max) {
    char param[64];
    if (!pageDynamicName(entry->d_name, param, sizeof(param))) continue;
    char full[PATH_MAX];
    if (!pageJoinPath(full, sizeof(full), dir, entry->d_name)) continue;
    if (!pagePathIsDir(full)) continue;
    snprintf(names[count], 256, "%s", entry->d_name);
    count++;
  }
  closedir(d);
  if (count > 1) qsort(names, (size_t)count, 256, pageStrCmp);
  return count;
}

/* Lewati segmen route dari `idx` di direktori `dir`: segmen literal dulu,
 * lalu folder dinamis `[nama]`. Parameter dinamis dikumpulkan di `params`. */
static bool pageResolveWalk(const char *dir, const PageRouteSegments *rs, int idx,
                            char *out, size_t cap, PageRouteParam *params,
                            int *paramCount, int depth) {
  if (depth > PAGE_ROUTE_MAX_SEGMENTS || idx >= rs->count) return false;
  const char *seg = rs->segs[idx];
  bool last = (idx == rs->count - 1);

  char base[PATH_MAX];
  if (!pageJoinPath(base, sizeof(base), dir, seg)) return false;
  if (last) {
    if (pageTryRootFile(base, out, cap)) return true;
  } else if (pagePathIsDir(base) &&
             pageResolveWalk(base, rs, idx + 1, out, cap, params, paramCount, depth + 1)) {
    return true;
  }

  char dynNames[PAGE_ROUTE_MAX_DYN][256];
  int dynCount = pageListDynamicDirs(dir, dynNames, PAGE_ROUTE_MAX_DYN);
  for (int i = 0; i < dynCount; i++) {
    char param[64];
    if (!pageDynamicName(dynNames[i], param, sizeof(param))) continue;
    char dynDir[PATH_MAX];
    if (!pageJoinPath(dynDir, sizeof(dynDir), dir, dynNames[i])) continue;
    if (last) {
      char rootOut[PATH_MAX];
      if (!pageTryRootFile(dynDir, rootOut, sizeof(rootOut))) continue;
      if (*paramCount >= PAGE_ROUTE_MAX_PARAMS) return false;
      snprintf(params[*paramCount].name, sizeof(params[*paramCount].name), "%s", param);
      snprintf(params[*paramCount].value, sizeof(params[*paramCount].value), "%s", seg);
      (*paramCount)++;
      rupaCopyStr(out, cap, rootOut);
      return true;
    }
    if (*paramCount >= PAGE_ROUTE_MAX_PARAMS) continue;
    int saved = *paramCount;
    snprintf(params[saved].name, sizeof(params[saved].name), "%s", param);
    snprintf(params[saved].value, sizeof(params[saved].value), "%s", seg);
    *paramCount = saved + 1;
    if (pageResolveWalk(dynDir, rs, idx + 1, out, cap, params, paramCount, depth + 1))
      return true;
    *paramCount = saved;
  }
  return false;
}

/* Route → path file halaman. false bila tidak ada kandidat yang ada.
 * Mengisi `params`/`paramCount` dengan segmen folder `[nama]` yang cocok. */
static bool pageResolvePath(const char *route, char *out, size_t cap,
                            PageRouteParam *params, int *paramCount) {
  if (paramCount) *paramCount = 0;
  PageRouteSegments rs;
  int count = pageSplitRoute(route, &rs);
  if (count < 0) return false;

  if (count == 0) {
    char mainPath[PATH_MAX];
    pageRootJoin(mainPath, sizeof(mainPath), "app/main.rp");
    if (!pagePathIsFile(mainPath)) return false;
    rupaCopyStr(out, cap, mainPath);
    return true;
  }

  char appDir[PATH_MAX];
  pageRootJoin(appDir, sizeof(appDir), "app");
  int localCount = 0;
  PageRouteParam localParams[PAGE_ROUTE_MAX_PARAMS];
  if (!params) params = localParams;
  if (!paramCount) paramCount = &localCount;
  return pageResolveWalk(appDir, &rs, 0, out, cap, params, paramCount, 0);
}

/* ==================== resolver nama controller ==================== */

/* `Login` → `login`, `admin/Login` → `admin/Login` (segmen terakhir
 * ditangani terpisah oleh pageLowerLastSegment). */
static void pageLowerFirst(char *s) {
  if (s && s[0] >= 'A' && s[0] <= 'Z') s[0] = (char)(s[0] - 'A' + 'a');
}

static void pageLowerLastSegment(char *s) {
  char *slash = strrchr(s, '/');
  pageLowerFirst(slash ? slash + 1 : s);
}

static bool pageFileExists(const char *path) {
  struct stat st;
  return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

/* Nama controller dari route string → path file halaman.
 *
 *   "Login"         → app/login.rp, fallback app/Login.rp
 *   "admin/Login"   → app/admin/login.rp, fallback app/admin/Login.rp
 *   "login.rp"      → app/login.rp
 *   "app/login.rp"  → apa adanya
 *
 * Fallback `app/<nama>/main.rp` juga dicoba, sama seperti pageResolvePath. */
static bool pageResolveModule(const char *module, char *out, size_t cap) {
  if (!module || !module[0] || strstr(module, "..")) return false;

  char name[512];
  snprintf(name, sizeof(name), "%s", module);

  /* Path eksplisit berakhiran .rp. */
  size_t nlen = strlen(name);
  if (nlen > 3 && !strcmp(name + nlen - 3, ".rp")) {
    char candidate[PATH_MAX];
    const char *rel = name;
    if (rel[0] == '/') rel++;
    if (!strncmp(rel, "app/", 4)) {
      pageRootJoin(candidate, sizeof(candidate), rel);
    } else {
      char tmp[PATH_MAX];
      snprintf(tmp, sizeof(tmp), "app/%s", rel);
      pageRootJoin(candidate, sizeof(candidate), tmp);
    }
    if (pageFileExists(candidate)) {
      snprintf(out, cap, "%s", candidate);
      return true;
    }
    return false;
  }

  char lower[512], lowerSeg[512];
  snprintf(lower, sizeof(lower), "%s", name);
  snprintf(lowerSeg, sizeof(lowerSeg), "%s", name);
  pageLowerFirst(lower);
  pageLowerLastSegment(lowerSeg);

  const char *bases[3];
  int baseCount = 0;
  bases[baseCount++] = lower;
  if (strcmp(lowerSeg, lower) != 0) bases[baseCount++] = lowerSeg;
  if (strcmp(name, lower) != 0 && strcmp(name, lowerSeg) != 0) bases[baseCount++] = name;

  char candidate[PATH_MAX];
  char tmp[PATH_MAX];
  for (int i = 0; i < baseCount; i++) {
    snprintf(tmp, sizeof(tmp), "app/%s.rp", bases[i]);
    pageRootJoin(candidate, sizeof(candidate), tmp);
    if (pageFileExists(candidate)) {
      snprintf(out, cap, "%s", candidate);
      return true;
    }
  }
  for (int i = 0; i < baseCount; i++) {
    snprintf(tmp, sizeof(tmp), "app/%s/main.rp", bases[i]);
    pageRootJoin(candidate, sizeof(candidate), tmp);
    if (pageFileExists(candidate)) {
      snprintf(out, cap, "%s", candidate);
      return true;
    }
  }
  return false;
}

/* ==================== panggil main(req, res) ==================== */

/* Body main diakhiri expression statement (`render(...)`) atau memang
 * berupa ekspresi (`main() => render(...)`)? Nilainya dipakai sebagai
 * body halaman, jadi `render(...)` cukup sebagai statement terakhir —
 * tidak perlu `res.body =` dan tidak bentrok dengan `main(): void`
 * (yang hanya melarang `return <nilai>`). */
static bool pageBodyEndsWithExpression(Node *node, int body) {
  if (!node || body < 0 || body >= node->length) return true;
  AstNode *b = &node->ast[body];
  if (b->type != NODE_BLOCK) return true;
  if (b->block.length <= 0) return false;
  AstNode *last = &node->ast[b->block.statements[b->block.length - 1]];
  /* Call statement diparse langsung sebagai NODE_CALL (tanpa wrapper
   * expression statement), sedangkan ekspresi lain dibungkus RETURN
   * dengan explicitReturn=false. Keduanya expression statement. */
  if (last->type == NODE_CALL) return true;
  return last->type == NODE_RETURN && !last->asReturn.explicitReturn &&
         last->asReturn.expression >= 0;
}

static RuntimeValue pageCallEntry(RuntimeValue fn, RuntimeValue self,
                                  RuntimeValue req, RuntimeValue res,
                                  Error *error) {
  if (fn.type != VALUE_FUNCTION || !fn.as.function) return valueNull();
  RuntimeFunction *function = fn.as.function;

  RuntimeEnv *local = semCreateEnv(function->closure);
  if (!local) return valueNull();

  /* class main: construct() dipanggil dengan `this` = instance. */
  if (self.type == VALUE_OBJECT) semSet(local, "this", self);

  int argc = function->paramLength < 2 ? function->paramLength : 2;
  for (int i = 0; i < argc; i++) {
    bool isConst = function->paramConst && function->paramConst[i];
    if (!bindTypedParam(local, function->node, function->params[i],
                        i == 0 ? req : res, isConst, error))
      return valueNull();
  }
  if (!bindMissingParams(local, function->node, function->params, function->paramLength,
                         argc, function->paramConst, error))
    return valueNull();

  InterpreterResult result = interpretNode(function->node, function->body, local, error);
  if (result.flow == FLOW_RETURN) {
    if (!interpretCheckReturn(function, result, error)) return valueNull();
    return result.value;
  }
  if (result.flow == FLOW_NORMAL && pageBodyEndsWithExpression(function->node, function->body))
    return result.value;
  return valueNull();
}

/* ==================== eksekusi halaman ==================== */

/* Hasil halaman: string = body; object = response lengkap
 * { status, location, contentType, body } (bentuk yang dipakai
 * class main construct() / fungsi main). res.body eksplisit menang.
 *
 * `body` boleh object/array/angka/bool: nilainya diserialisasi JSON,
 * sehingga endpoint seperti `{ body: { status: "Ok" } }` tidak perlu
 * memanggil json.stringify sendiri. */
static bool pageBodyFromValue(RuntimeValue value, RuntimeValue *out) {
  switch (value.type) {
    case VALUE_OBJECT:
    case VALUE_ARRAY:
    case VALUE_NUMBER:
    case VALUE_DECIMAL:
    case VALUE_BOOLEAN:
      break;
    default:
      return false;
  }

  InterpreterResult json = jsonStringify(1, &value, NULL, NULL);
  if (json.flow != FLOW_NORMAL || json.value.type != VALUE_STRING ||
      !json.value.as.string)
    return false;
  *out = json.value;
  return true;
}

static void pageApplyReturnedBody(RuntimeValue res, RuntimeValue returned) {
  RuntimeValue current = valueNull();
  bool has_body = valueObjectGet(res, "body", &current) && current.type == VALUE_STRING &&
                  current.as.string && current.as.string[0];

  if (returned.type == VALUE_STRING && returned.as.string && returned.as.string[0]) {
    if (!has_body) valueObjectSet(&res, "body", valueString(returned.as.string));
    return;
  }
  if (returned.type != VALUE_OBJECT) return;

  RuntimeValue field;
  if (valueObjectGet(returned, "status", &field) && field.type == VALUE_NUMBER)
    valueObjectSet(&res, "status", field);
  if (!has_body && valueObjectGet(returned, "body", &field)) {
    if (field.type == VALUE_STRING && field.as.string && field.as.string[0]) {
      valueObjectSet(&res, "body", valueString(field.as.string));
    } else {
      RuntimeValue json;
      if (pageBodyFromValue(field, &json)) valueObjectSet(&res, "body", json);
    }
  }
  if (valueObjectGet(returned, "contentType", &field) && field.type == VALUE_STRING &&
      field.as.string && field.as.string[0])
    valueObjectSet(&res, "contentType", valueString(field.as.string));
  if (valueObjectGet(returned, "location", &field) && field.type == VALUE_STRING &&
      field.as.string && field.as.string[0])
    valueObjectSet(&res, "location", valueString(field.as.string));
}

/* Jalankan satu file halaman. `entry` NULL/kosong = main() / class main
 * construct(); selain itu nama method `main.<entry>` atau fungsi top-level
 * `<entry>`. */
/* POST dengan field `event` yang cocok dengan handler `@post: <target>` (registry
 * `(target, "post")`): handler itu yang menjawab dan kode halaman tidak dijalankan.
 * Payload = req.form; objek balikan handler dipakai sebagai respons. */
static bool pageDispatchPost(RuntimeValue req, RuntimeValue res, Error *error) {
  RuntimeValue method = valueNull();
  if (!valueObjectGet(req, "method", &method) || method.type != VALUE_STRING ||
      !method.as.string || strcmp(method.as.string, "POST") != 0)
    return false;
  RuntimeValue form = valueNull();
  if (!valueObjectGet(req, "form", &form) || form.type != VALUE_OBJECT) return false;
  RuntimeValue evField = valueNull();
  if (!valueObjectGet(form, "event", &evField) || evField.type != VALUE_STRING ||
      !evField.as.string)
    return false;
  const char *target = evField.as.string;
  if (target[0] == '@') target++;
  int count = eventRegistryCount();
  /* 1) `@post: <target>` cocok dengan field event. */
  if (target[0]) {
    for (int i = 0; i < count; i++) {
      const char *marker = NULL, *event = NULL;
      RuntimeValue handler = valueNull();
      bool css = false;
      if (!eventRegistryGet(i, &marker, &event, &handler, &css)) continue;
      if (!marker || !event || strcmp(event, "post") != 0 || strcmp(marker, target) != 0)
        continue;
      if (handler.type != VALUE_FUNCTION || !handler.as.function) return false;
      RuntimeValue returned = pageCallEntry(handler, valueNull(), form, res, error);
      pageApplyReturnedBody(res, returned);
      return true;
    }
  }
  /* 2) `@route: "POST"` (atau `@request: "POST"`): semua POST dengan method itu. */
  for (int i = 0; i < count; i++) {
    const char *marker = NULL, *event = NULL;
    RuntimeValue handler = valueNull();
    bool css = false;
    if (!eventRegistryGet(i, &marker, &event, &handler, &css)) continue;
    if (!marker || !event) continue;
    if (strcmp(event, "route") != 0 && strcmp(event, "request") != 0) continue;
    if (strcmp(marker, method.as.string) != 0) continue;
    if (handler.type != VALUE_FUNCTION || !handler.as.function) return false;
    RuntimeValue returned = pageCallEntry(handler, valueNull(), form, res, error);
    pageApplyReturnedBody(res, returned);
    return true;
  }
  return false;
}

static bool pageExecute(const char *path, const char *entry, RuntimeValue req,
                        RuntimeValue res, Error *error) {
  Error *local_error = error ? error : createError(10);
  bool own_error = error == NULL;

  /* Cache hit: environment top-level (main + handler) sudah siap; cukup
   * pasang req/res baru, pulihkan handler event, lalu panggil entry. */
  RuntimeEnv *env = NULL;
  RuntimeValue main_val = valueNull();
  bool has_main = false;
  if (g_page_cache_enabled) {
    struct stat pst;
    if (stat(path, &pst) == 0 && S_ISREG(pst.st_mode)) {
      PageCacheEntry *ce = pageCacheFind(path, &pst);
      if (ce) {
        env = ce->env;
        setSourceFilePath(path);
        resetUnsafeHtmlMode();
        if (ce->unsafe_html) setUnsafeHtmlMode(true);
        eventRegistryReset();
        for (int i = 0; i < ce->event_count; i++)
          eventRegistryAdd(ce->events[i].marker, ce->events[i].event,
                           ce->events[i].handler, ce->events[i].css);
        semSet(env, "req", req);
        semSet(env, "res", res);
        has_main = semGet(env, "main", &main_val);
        goto page_call_entry;
      }
    }
  }

  State *state = createGlobalState(1, false);
  if (!state || !state->buffer) {
    if (own_error) local_error = NULL;
    return false;
  }
  clearReplState(state->repl);
  clearInput(state->input);
  clearStateToken(state->tokens);
  clearStateContext(state->context);
  state->size = 0;
  analyzerReset();
  eventRegistryReset();
  /* Sama dengan serve.c: halaman adalah program baru. Tanpa reset cache
   * modul, import yang sudah di-cache dipakai ulang tanpa menjalankan body
   * modul, sehingga class/struct modul tidak terdaftar di analyzer dan
   * `new T()` gagal dengan "unknown type". */
  moduleCacheReset();

  Buffer *buffer = state->buffer;
  if (!readfile(path, buffer)) {
    if (own_error) local_error = NULL;
    return false;
  }
  setSourceFilePath(path);
  resetUnsafeHtmlMode();
  addToHistory(state);
  addToInput(state);
  lexer(state);

  Flags *flags = state->input->flags;
  Token *tokens = state->tokens;
  if (!tokens || tokens->length == 0 || (flags && flags->isWaiting)) {
    printErrors(state->error);
    if (own_error) local_error = NULL;
    return false;
  }

  Request request = createRequestWithError(tokens, 10, state->error);
  Node *node = processGenerate(&request);
  if (!node || node->length <= 0 || !hasAstDeclarations(tokens)) {
    printErrors(state->error);
    if (own_error) local_error = NULL;
    return false;
  }

  int root = -1;
  for (int j = 0; j < node->length; j++)
    if (node->ast[j].type == NODE_PROGRAM) {
      root = j;
      break;
    }
  if (root < 0) {
    if (own_error) local_error = NULL;
    return false;
  }

  env = semCreateEnv(NULL);
  if (!env) {
    if (own_error) local_error = NULL;
    return false;
  }
  stdlibInit(env);
  builtinsInit(env);
  testHelperInit(env);
  /* Binding halaman: `main()` tanpa param tetap bisa memakai req/res. */
  semSet(env, "req", req);
  semSet(env, "res", res);

  InterpreterResult top = interpretNode(node, root, env, local_error);
  if (top.flow == FLOW_ERROR || (local_error && local_error->size > 0)) {
    printErrors(local_error);
    if (local_error) local_error->size = 0;
    if (own_error) local_error = NULL;
    return true; /* halaman ada tetapi error — 500 ditangani pemanggil */
  }

  has_main = semGet(env, "main", &main_val);

  /* Simpan environment halaman untuk request berikutnya (dev cache). */
  if (g_page_cache_enabled) {
    struct stat pst;
    if (stat(path, &pst) == 0 && S_ISREG(pst.st_mode)) {
      PageCacheEntry *ce = pageCacheSlot(path);
      ce->mtime_sec = pst.st_mtime;
      ce->mtime_nsec = pageMtimeNsec(&pst);
      ce->size = (long long)pst.st_size;
      ce->env = env;
      ce->unsafe_html = unsafeHtmlMode();
      ce->event_count = eventRegistryCount();
      if (ce->event_count > 0) {
        ce->events = calloc((size_t)ce->event_count, sizeof(*ce->events));
        if (!ce->events) {
          ce->event_count = 0;
        } else {
          for (int i = 0; i < ce->event_count; i++) {
            const char *marker = NULL;
            const char *event = NULL;
            RuntimeValue handler = valueNull();
            bool css = false;
            if (!eventRegistryGet(i, &marker, &event, &handler, &css)) continue;
            ce->events[i].marker = strdup(marker ? marker : "");
            ce->events[i].event = strdup(event ? event : "");
            ce->events[i].handler = handler;
            ce->events[i].css = css;
          }
        }
      }
    }
  }

page_call_entry:
  if (entry && entry[0]) {
    /* Handler bernama: `Login.handlerSubmit`. Utamakan method pada object
     * `main` (class main), lalu fungsi top-level dengan nama yang sama. */
    RuntimeValue fn = valueNull();
    RuntimeValue self = valueNull();
    bool found = false;

    if (has_main && main_val.type == VALUE_OBJECT) {
      RuntimeValue member = valueNull();
      if (valueObjectGet(main_val, entry, &member) && member.type == VALUE_FUNCTION) {
        fn = member;
        self = main_val;
        found = true;
      }
    }
    if (!found) {
      RuntimeValue top_fn = valueNull();
      if (semGet(env, entry, &top_fn) && top_fn.type == VALUE_FUNCTION) {
        fn = top_fn;
        found = true;
      }
    }

    if (!found) {
      char msg[768];
      snprintf(msg, sizeof(msg), "handler '%s' tidak ditemukan di %s", entry, path);
      fprintf(stderr, "serve: %s\n", msg);
      valueObjectSet(&res, "status", valueNumber(500));
      valueObjectSet(&res, "body", valueString(msg));
    } else {
      RuntimeValue returned = pageCallEntry(fn, self, req, res, local_error);
      if (local_error && local_error->size > 0) {
        printErrors(local_error);
        local_error->size = 0;
      }
      pageApplyReturnedBody(res, returned);
    }
  } else if (has_main) {
    if (pageDispatchPost(req, res, local_error)) {
      if (own_error) local_error = NULL;
      return true;
    }
    RuntimeValue returned = valueNull();
    bool has_entry = false;

    if (main_val.type == VALUE_FUNCTION && main_val.as.function) {
      returned = pageCallEntry(main_val, valueNull(), req, res, local_error);
      has_entry = true;
    } else if (main_val.type == VALUE_OBJECT) {
      /* class main: construct() adalah entry point, setara function main. */
      RuntimeValue ctor = valueNull();
      if (valueObjectGet(main_val, "construct", &ctor) &&
          ctor.type == VALUE_FUNCTION && ctor.as.function) {
        returned = pageCallEntry(ctor, main_val, req, res, local_error);
        has_entry = true;
      }
    }

    if (has_entry) {
      if (local_error && local_error->size > 0) {
        printErrors(local_error);
        local_error->size = 0;
      }
      pageApplyReturnedBody(res, returned);
    }
  }

  if (own_error) local_error = NULL;
  return true;
}

/* Isi `req.params` dengan parameter folder `[nama]` hasil resolusi route. */
static void pageApplyRouteParams(RuntimeValue req, const PageRouteParam *params,
                                 int count) {
  if (count <= 0 || req.type != VALUE_OBJECT) return;
  RuntimeValue paramsObj = valueNull();
  if (!valueObjectGet(req, "params", &paramsObj) || paramsObj.type != VALUE_OBJECT)
    paramsObj = valueObject(NULL);
  for (int i = 0; i < count; i++)
    valueObjectSet(&paramsObj, params[i].name, valueString(params[i].value));
  valueObjectSet(&req, "params", paramsObj);
}

bool pageRun(const char *route, RuntimeValue req, RuntimeValue res, Error *error) {
  char path[PATH_MAX];
  PageRouteParam params[PAGE_ROUTE_MAX_PARAMS];
  int paramCount = 0;
  if (!pageResolvePath(route, path, sizeof(path), params, &paramCount)) return false;
  pageApplyRouteParams(req, params, paramCount);
  return pageExecute(path, NULL, req, res, error);
}

/* Jalankan file halaman eksplisit (path absolut/relatif) — dipakai dev
 * server default untuk entry app/main.rp atau main.rp. */
bool pageRunPath(const char *path, RuntimeValue req, RuntimeValue res, Error *error) {
  if (!path || !path[0]) return false;
  return pageExecute(path, NULL, req, res, error);
}

/* Route handler string: `Login` atau `Login.handlerSubmit`. Modul `Login`
 * merujuk `app/login.rp`; `Login.handlerSubmit` memanggil method
 * `handlerSubmit` di file yang sama. */
bool pageRunSpec(const char *spec, RuntimeValue req, RuntimeValue res, Error *error) {
  if (!spec || !spec[0]) return false;

  char module[512];
  const char *entry = NULL;

  size_t slen = strlen(spec);
  const char *dot = strrchr(spec, '.');
  /* Titik terakhir yang bukan ekstensi `.rp` memisahkan modul dan entry. */
  if (dot && !(slen > 3 && !strcmp(dot, ".rp"))) {
    size_t len = (size_t)(dot - spec);
    if (len == 0 || len >= sizeof(module)) return false;
    memcpy(module, spec, len);
    module[len] = '\0';
    entry = dot + 1;
    if (!entry[0]) return false;
  } else {
    snprintf(module, sizeof(module), "%s", spec);
  }

  char path[PATH_MAX];
  if (!pageResolveModule(module, path, sizeof(path))) return false;
  return pageExecute(path, entry, req, res, error);
}
