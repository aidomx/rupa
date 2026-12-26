#include <bade.h>

#include <stdarg.h>

/* fetch(url, config?) — global builtin dengan bentuk dekat `fetch` JS.
 *
 * Transport memakai proses `curl` tanpa shell: argv disusun langsung dan
 * dijalankan dengan fork/execvp, sehingga URL/header/body tidak pernah
 * diinterpretasikan shell. Respons dikumpulkan di file sementara mkstemp
 * (mode 0600) lalu dibersihkan.
 *
 * Return berupa async handle `{status, data, error}` yang sejajar promise
 * Rupa: `await fetch(...)` membuka data (objek Response) atau pesan error.
 * Response memiliki field status/statusText/ok/url/redirected/headers/body
 * serta method text()/json(); headers punya method get()/has().
 */

#define FETCH_DEFAULT_TIMEOUT_MS 30000
#define FETCH_DEFAULT_MAX_REDIRECTS 10
#define FETCH_PATH_MAX 1024

typedef struct {
  const char *method;
  const char *body;
  size_t bodyLen;
  bool hasBody;
  char **headerLines;
  size_t headerCount;
  const char *redirect;
  long long timeoutMs;
  long long maxRedirects;
  bool insecure;
} FetchOptions;

typedef struct {
  const char **items;
  size_t count;
  size_t cap;
} FetchArgs;

static InterpreterResult fetchFailure(const char *fmt, ...) {
  char msg[512];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);
  return resultNormal(valueAsyncHandle("ERROR", valueNull(), valueString(msg)));
}

static bool fetchPrefixNoCase(const char *text, const char *prefix) {
  if (!text || !prefix) return false;
  while (*prefix) {
    unsigned char c = (unsigned char)*text++;
    if (!c) return false;
    if ((unsigned char)tolower(c) != (unsigned char)tolower((unsigned char)*prefix++))
      return false;
  }
  return true;
}

static bool fetchEqualNoCase(const char *a, const char *b) {
  if (!a || !b) return false;
  return strlen(a) == strlen(b) && fetchPrefixNoCase(a, b);
}

static bool fetchArgsPush(FetchArgs *args, const char *value) {
  if (args->count == args->cap) {
    size_t next = args->cap ? args->cap * 2 : 32;
    const char **grown = realloc((void *)args->items, next * sizeof(*grown));
    if (!grown) return false;
    args->items = grown;
    args->cap = next;
  }
  args->items[args->count++] = value;
  return true;
}

static void fetchArgsFree(FetchArgs *args) {
  free((void *)args->items);
  args->items = NULL;
  args->count = 0;
  args->cap = 0;
}

static bool fetchStartsWithHttp(const char *url) {
  return fetchPrefixNoCase(url, "http://") || fetchPrefixNoCase(url, "https://");
}

static char *fetchTrimCopy(const char *text) {
  if (!text) return strdup("");
  while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') text++;
  const char *end = text + strlen(text);
  while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' ||
                        end[-1] == '\n'))
    end--;
  size_t len = (size_t)(end - text);
  char *out = malloc(len + 1);
  if (!out) return NULL;
  memcpy(out, text, len);
  out[len] = '\0';
  return out;
}

static bool fetchTokenValid(const char *name) {
  if (!name || !*name) return false;
  for (const unsigned char *p = (const unsigned char *)name; *p; p++) {
    unsigned char c = *p;
    bool token = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || strchr("!#$%&'*+-.^_`|~", c) != NULL;
    if (!token) return false;
  }
  return true;
}

static bool fetchHeaderValueValid(const char *value) {
  if (!value) return true;
  for (const unsigned char *p = (const unsigned char *)value; *p; p++) {
    if (*p == '\r' || *p == '\n' || *p == '\0') return false;
  }
  return true;
}

static bool fetchValueToText(RuntimeValue value, char *scratch, size_t scratchSize,
                             const char **out) {
  switch (value.type) {
  case VALUE_STRING:
    *out = value.as.string ? value.as.string : "";
    return true;
  case VALUE_NUMBER:
    snprintf(scratch, scratchSize, "%lld", value.as.number);
    *out = scratch;
    return true;
  case VALUE_DECIMAL:
    snprintf(scratch, scratchSize, "%g", value.as.decimal);
    *out = scratch;
    return true;
  case VALUE_BOOLEAN:
    *out = value.as.boolean ? "true" : "false";
    return true;
  case VALUE_NULL:
    *out = "null";
    return true;
  default:
    return false;
  }
}

static bool fetchHasMarker(RuntimeValue value, const char *name) {
  if (value.type != VALUE_OBJECT || !name) return false;
  for (struct RuntimeObjectEntry *e = value.as.object.entries; e; e = e->next)
    if (e->key && !strcmp(e->key, name))
      return e->value.type == VALUE_BOOLEAN && e->value.as.boolean;
  return false;
}

/* Lookup header case-insensitive khusus object bertag __fetchHeaders.
 * Dipanggil valueObjectGet sebagai fallback sehingga jalur yang
 * mengoptimalkan headers.get("X") menjadi akses field tetap benar. */
bool fetchHeadersLookup(RuntimeValue headers, const char *key, RuntimeValue *out) {
  if (headers.type != VALUE_OBJECT || !key || !*key ||
      !fetchHasMarker(headers, "__fetchHeaders"))
    return false;
  for (struct RuntimeObjectEntry *e = headers.as.object.entries; e; e = e->next)
    if (e->key && fetchEqualNoCase(e->key, key)) {
      if (out) *out = e->value;
      return true;
    }
  return false;
}

/* Method handle response/headers — terikat receiver seperti fs handle. */
bool fetchIsHandle(RuntimeValue value) {
  return fetchHasMarker(value, "__fetch") || fetchHasMarker(value, "__fetchHeaders");
}

static InterpreterResult fetchResponseText(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                           Error *error) {
  (void)argc;
  (void)env;
  (void)error;
  RuntimeValue body = valueNull();
  if (argv && argc > 0 && argv[0].type == VALUE_OBJECT &&
      valueObjectGet(argv[0], "body", &body) && body.type == VALUE_STRING)
    return resultNormal(body);
  return resultNormal(valueString(""));
}

static InterpreterResult fetchResponseJson(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                           Error *error) {
  (void)argc;
  (void)env;
  RuntimeValue body = valueNull();
  if (!argv || argc < 1 || argv[0].type != VALUE_OBJECT ||
      !valueObjectGet(argv[0], "body", &body) || body.type != VALUE_STRING ||
      !body.as.string) {
    if (error)
      addError(error, (ErrorInfo){.code = (char *)"TypeError",
                                  .message = (char *)"fetch().json() expects a response",
                                  .line = 0,
                                  .row = 0,
                                  .type = ERR_INTERNAL});
    return resultFlow(FLOW_ERROR, valueNull());
  }
  JsonParser parser = {.text = body.as.string, .position = 0};
  bool ok = true;
  RuntimeValue result = parseJsonValue(&parser, &ok);
  skipJsonWhitespace(&parser);
  if (!ok || parser.text[parser.position] != '\0') {
    if (error)
      addError(error, (ErrorInfo){.code = (char *)"TypeError",
                                  .message = (char *)"fetch().json() received invalid JSON",
                                  .line = 0,
                                  .row = 0,
                                  .type = ERR_INTERNAL});
    return resultFlow(FLOW_ERROR, valueNull());
  }
  return resultNormal(result);
}

static InterpreterResult fetchHeadersGet(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                         Error *error) {
  (void)env;
  (void)error;
  if (!argv || argc < 2 || argv[0].type != VALUE_OBJECT ||
      argv[1].type != VALUE_STRING || !argv[1].as.string)
    return resultNormal(valueNull());
  RuntimeValue value = valueNull();
  bool found = fetchHeadersLookup(argv[0], argv[1].as.string, &value) &&
               value.type == VALUE_STRING;
  return resultNormal(found ? value : valueNull());
}

static InterpreterResult fetchHeadersHas(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                         Error *error) {
  (void)env;
  (void)error;
  if (!argv || argc < 2 || argv[0].type != VALUE_OBJECT ||
      argv[1].type != VALUE_STRING || !argv[1].as.string)
    return resultNormal(valueBoolean(false));
  RuntimeValue value = valueNull();
  bool found = fetchHeadersLookup(argv[0], argv[1].as.string, &value) &&
               value.type == VALUE_STRING;
  return resultNormal(valueBoolean(found));
}

NativeFn fetchHandleMethodFn(const char *name) {
  if (!name) return NULL;
  if (!strcmp(name, "text")) return fetchResponseText;
  if (!strcmp(name, "json")) return fetchResponseJson;
  if (!strcmp(name, "get")) return fetchHeadersGet;
  if (!strcmp(name, "has")) return fetchHeadersHas;
  return NULL;
}

#ifdef RUPA_POSIX

static bool fetchMakeTemp(char *buf, size_t cap, const char *tag, int *fdOut) {
  const char *tmp = getenv("TMPDIR");
  if (!tmp || !*tmp) tmp = "/tmp";
  size_t n = strlen(tmp);
  while (n > 1 && tmp[n - 1] == '/') n--;
  int written = snprintf(buf, cap, "%.*s/rupa_fetch_%s_XXXXXX", (int)n, tmp, tag);
  if (written <= 0 || (size_t)written >= cap) return false;
  int fd = mkstemp(buf);
  if (fd < 0) return false;
  if (fdOut) *fdOut = fd;
  else close(fd);
  return true;
}

static char *fetchReadFile(const char *path, size_t *lenOut) {
  FILE *fp = fopen(path, "rb");
  if (!fp) return NULL;
  size_t cap = 4096, len = 0;
  char *buf = malloc(cap);
  if (!buf) {
    fclose(fp);
    return NULL;
  }
  for (;;) {
    if (len + 2048 + 1 > cap) {
      size_t next = cap * 2;
      char *grown = realloc(buf, next);
      if (!grown) {
        free(buf);
        fclose(fp);
        return NULL;
      }
      buf = grown;
      cap = next;
    }
    size_t n = fread(buf + len, 1, cap - len - 1, fp);
    len += n;
    if (n == 0) break;
  }
  fclose(fp);
  buf[len] = '\0';
  if (lenOut) *lenOut = len;
  return buf;
}

static bool fetchWriteBody(const char *path, const char *body, size_t len) {
  FILE *fp = fopen(path, "wb");
  if (!fp) return false;
  bool ok = fwrite(body, 1, len, fp) == len;
  if (fclose(fp) != 0) ok = false;
  return ok;
}

static void fetchAppendHeaderValue(RuntimeValue *headers, const char *key,
                                   const char *value) {
  RuntimeValue existing = valueNull();
  if (valueObjectGet(*headers, key, &existing) && existing.type == VALUE_STRING &&
      existing.as.string) {
    size_t a = strlen(existing.as.string);
    size_t b = strlen(value);
    char *joined = malloc(a + 2 + b + 1);
    if (joined) {
      memcpy(joined, existing.as.string, a);
      memcpy(joined + a, ", ", 2);
      memcpy(joined + a + 2, value, b + 1);
      valueObjectSet(headers, key, valueString(joined));
      free(joined);
      return;
    }
  }
  valueObjectSet(headers, key, valueString(value));
}

/* Ambil blok header terakhir (setelah redirect/interim) dari dump curl. */
static RuntimeValue fetchParseHeaders(const char *text, char *statusText,
                                      size_t statusTextCap) {
  RuntimeValue headers = valueObject(NULL);
  valueObjectSet(&headers, "__fetchHeaders", valueBoolean(true));
  if (statusText && statusTextCap) statusText[0] = '\0';
  if (!text) return headers;

  const char *p = text;
  while (*p) {
    const char *lineEnd = p;
    while (*lineEnd && *lineEnd != '\n' && *lineEnd != '\r') lineEnd++;
    size_t len = (size_t)(lineEnd - p);

    if (len >= 5 && fetchPrefixNoCase(p, "HTTP/")) {
      headers = valueObject(NULL);
      valueObjectSet(&headers, "__fetchHeaders", valueBoolean(true));
      if (statusText && statusTextCap) {
        const char *sp = memchr(p, ' ', len);
        if (sp) {
          const char *cur = sp + 1;
          const char *end = p + len;
          while (cur < end && (*cur == ' ' || *cur == '\t')) cur++;
          while (cur < end && *cur >= '0' && *cur <= '9') cur++;
          while (cur < end && (*cur == ' ' || *cur == '\t')) cur++;
          size_t n = (size_t)(end - cur);
          if (n >= statusTextCap) n = statusTextCap - 1;
          memcpy(statusText, cur, n);
          statusText[n] = '\0';
          while (n > 0 && (statusText[n - 1] == ' ' || statusText[n - 1] == '\t'))
            statusText[--n] = '\0';
        }
      }
    } else if (len > 0) {
      const char *colon = memchr(p, ':', len);
      if (colon && colon > p) {
        size_t keyLen = (size_t)(colon - p);
        const char *value = colon + 1;
        const char *end = p + len;
        while (value < end && (*value == ' ' || *value == '\t')) value++;
        while (end > value && (end[-1] == ' ' || end[-1] == '\t')) end--;
        char *key = malloc(keyLen + 1);
        if (key) {
          for (size_t i = 0; i < keyLen; i++) {
            unsigned char c = (unsigned char)p[i];
            key[i] = (char)((c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c);
          }
          key[keyLen] = '\0';
          size_t valueLen = (size_t)(end - value);
          char *val = malloc(valueLen + 1);
          if (val) {
            memcpy(val, value, valueLen);
            val[valueLen] = '\0';
            fetchAppendHeaderValue(&headers, key, val);
            free(val);
          }
          free(key);
        }
      }
    }

    p = lineEnd;
    while (*p == '\r' || *p == '\n') p++;
  }
  return headers;
}

static char *fetchTrimMessage(char *text) {
  if (!text) return NULL;
  size_t len = strlen(text);
  while (len > 0 && (text[len - 1] == '\n' || text[len - 1] == '\r' ||
                     text[len - 1] == ' ' || text[len - 1] == '\t'))
    text[--len] = '\0';
  while (*text == ' ' || *text == '\t' || *text == '\n' || *text == '\r') text++;
  return text;
}

static InterpreterResult fetchRunCurl(const char *url, const FetchOptions *opts) {
  char bodyPath[FETCH_PATH_MAX] = "";
  char headerPath[FETCH_PATH_MAX] = "";
  char metaPath[FETCH_PATH_MAX] = "";
  char errPath[FETCH_PATH_MAX] = "";
  char sendPath[FETCH_PATH_MAX] = "";
  int fd = -1;
  FetchArgs args = {0};
  InterpreterResult result = resultNormal(valueNull());
  pid_t pid = -1;
  int waitStatus = 0;
  char *headerText = NULL;
  char *bodyText = NULL;
  char *metaText = NULL;
  char *errText = NULL;
  char *finalUrl = NULL;

  if (!fetchMakeTemp(bodyPath, sizeof(bodyPath), "body", &fd)) {
    result = fetchFailure("fetch() could not create a temporary file");
    goto cleanup;
  }
  close(fd);
  fd = -1;
  if (!fetchMakeTemp(headerPath, sizeof(headerPath), "headers", &fd)) {
    result = fetchFailure("fetch() could not create a temporary file");
    goto cleanup;
  }
  close(fd);
  fd = -1;
  if (!fetchMakeTemp(metaPath, sizeof(metaPath), "meta", &fd)) {
    result = fetchFailure("fetch() could not create a temporary file");
    goto cleanup;
  }
  close(fd);
  fd = -1;
  if (!fetchMakeTemp(errPath, sizeof(errPath), "error", &fd)) {
    result = fetchFailure("fetch() could not create a temporary file");
    goto cleanup;
  }
  close(fd);
  fd = -1;

  if (opts->hasBody) {
    if (!fetchMakeTemp(sendPath, sizeof(sendPath), "send", &fd)) {
      result = fetchFailure("fetch() could not create a temporary file");
      goto cleanup;
    }
    close(fd);
    fd = -1;
    if (!fetchWriteBody(sendPath, opts->body ? opts->body : "", opts->bodyLen)) {
      result = fetchFailure("fetch() could not write request body");
      goto cleanup;
    }
  }

  char timeoutBuf[64];
  char maxRedirsBuf[32];
  char bodyArg[FETCH_PATH_MAX + 2];
  timeoutBuf[0] = '\0';
  snprintf(maxRedirsBuf, sizeof(maxRedirsBuf), "%lld", opts->maxRedirects);
  if (opts->timeoutMs > 0) {
    double seconds = (double)opts->timeoutMs / 1000.0;
    snprintf(timeoutBuf, sizeof(timeoutBuf), "%.3f", seconds);
  }
  if (opts->hasBody) snprintf(bodyArg, sizeof(bodyArg), "@%s", sendPath);

#define FETCH_PUSH(value)                                                                  \
  do {                                                                                     \
    if (!fetchArgsPush(&args, (value))) {                                                  \
      result = fetchFailure("fetch() out of memory");                                      \
      goto cleanup;                                                                        \
    }                                                                                      \
  } while (0)

  FETCH_PUSH("curl");
  FETCH_PUSH("--silent");
  FETCH_PUSH("--show-error");
  FETCH_PUSH("--globoff");
  FETCH_PUSH("--compressed");
  FETCH_PUSH("--proto");
  FETCH_PUSH("=http,https");
  FETCH_PUSH("--proto-redir");
  FETCH_PUSH("=http,https");
  bool methodHead = !strcmp(opts->method, "HEAD");
  FETCH_PUSH("--output");
  /* curl --head menulis header respons ke output biasa; buang ke /dev/null
   * supaya response.body untuk HEAD tetap string kosong. */
  FETCH_PUSH(methodHead ? "/dev/null" : bodyPath);
  FETCH_PUSH("--dump-header");
  FETCH_PUSH(headerPath);
  FETCH_PUSH("--write-out");
  FETCH_PUSH("%{http_code}\n%{url_effective}\n%{num_redirects}");

  if (opts->timeoutMs > 0) {
    FETCH_PUSH("--max-time");
    FETCH_PUSH(timeoutBuf);
  }

  if (methodHead) {
    FETCH_PUSH("--head");
  } else {
    FETCH_PUSH("--request");
    FETCH_PUSH(opts->method);
  }

  if (opts->redirect && !strcmp(opts->redirect, "manual")) {
    /* tanpa --location: kembalikan respons 3xx apa adanya */
  } else if (opts->redirect && !strcmp(opts->redirect, "error")) {
    FETCH_PUSH("--location");
    FETCH_PUSH("--max-redirs");
    FETCH_PUSH("0");
  } else {
    FETCH_PUSH("--location");
    FETCH_PUSH("--max-redirs");
    FETCH_PUSH(maxRedirsBuf);
  }

  if (opts->insecure) FETCH_PUSH("--insecure");

  for (size_t i = 0; i < opts->headerCount; i++) {
    FETCH_PUSH("--header");
    FETCH_PUSH(opts->headerLines[i]);
  }

  if (opts->hasBody) {
    FETCH_PUSH("--data-binary");
    FETCH_PUSH(bodyArg);
  }

  FETCH_PUSH(url);
  FETCH_PUSH(NULL);

#undef FETCH_PUSH

  pid = fork();
  if (pid < 0) {
    result = fetchFailure("fetch() failed to start curl: %s", strerror(errno));
    goto cleanup;
  }
  if (pid == 0) {
    int fdin = open("/dev/null", O_RDONLY);
    int fdout = open(metaPath, O_WRONLY | O_TRUNC);
    int fderr = open(errPath, O_WRONLY | O_TRUNC);
    if (fdin < 0 || fdout < 0 || fderr < 0) _exit(127);
    dup2(fdin, STDIN_FILENO);
    dup2(fdout, STDOUT_FILENO);
    dup2(fderr, STDERR_FILENO);
    if (fdin > 2) close(fdin);
    if (fdout > 2) close(fdout);
    if (fderr > 2) close(fderr);
    execvp("curl", (char *const *)args.items);
    const char msg[] = "fetch: curl executable not found\n";
    ssize_t ignored = write(STDERR_FILENO, msg, sizeof(msg) - 1);
    (void)ignored;
    _exit(127);
  }

  while (waitpid(pid, &waitStatus, 0) < 0) {
    if (errno != EINTR) {
      result = fetchFailure("fetch() failed while waiting for curl: %s", strerror(errno));
      goto cleanup;
    }
  }
  pid = -1;

  errText = fetchReadFile(errPath, NULL);
  int exitCode = -1;
  if (WIFEXITED(waitStatus)) exitCode = WEXITSTATUS(waitStatus);
  else if (WIFSIGNALED(waitStatus)) exitCode = 128 + WTERMSIG(waitStatus);

  if (exitCode != 0) {
    char *msg = fetchTrimMessage(errText);
    if (exitCode == 127) {
      result = fetchFailure("fetch() requires the curl executable");
    } else if (exitCode == 28) {
      result = fetchFailure("Request timed out");
    } else if (exitCode == 47) {
      result = fetchFailure(opts->redirect && !strcmp(opts->redirect, "error")
                                ? "Redirect error"
                                : "Too many redirects");
    } else if (msg && *msg) {
      result = fetchFailure("%s", msg);
    } else {
      result = fetchFailure("fetch failed (curl exit %d)", exitCode);
    }
    goto cleanup;
  }

  metaText = fetchReadFile(metaPath, NULL);
  long long status = 0;
  long long redirects = 0;
  if (metaText && *metaText) {
    char *end = NULL;
    status = strtoll(metaText, &end, 10);
    if (end && *end == '\n') end++;
    char *line = end;
    char *nl = line ? strchr(line, '\n') : NULL;
    if (nl) {
      finalUrl = malloc((size_t)(nl - line) + 1);
      if (finalUrl) {
        memcpy(finalUrl, line, (size_t)(nl - line));
        finalUrl[nl - line] = '\0';
      }
      redirects = strtoll(nl + 1, NULL, 10);
    } else if (line && *line) {
      finalUrl = fetchTrimCopy(line);
    }
  }
  if (!finalUrl || !*finalUrl) {
    free(finalUrl);
    finalUrl = strdup(url);
  }
  if (status <= 0 || !finalUrl) {
    result = fetchFailure("fetch() received no HTTP status from curl");
    goto cleanup;
  }

  headerText = fetchReadFile(headerPath, NULL);
  bodyText = fetchReadFile(bodyPath, NULL);
  char statusText[256];
  RuntimeValue headers = fetchParseHeaders(headerText, statusText, sizeof(statusText));

  RuntimeValue response = valueObject(NULL);
  valueObjectSet(&response, "__fetch", valueBoolean(true));
  valueObjectSet(&response, "status", valueNumber(status));
  valueObjectSet(&response, "statusText", valueString(statusText));
  valueObjectSet(&response, "ok", valueBoolean(status >= 200 && status < 300));
  valueObjectSet(&response, "url", valueString(finalUrl));
  valueObjectSet(&response, "redirected", valueBoolean(redirects > 0));
  valueObjectSet(&response, "headers", headers);
  valueObjectSet(&response, "body", valueString(bodyText ? bodyText : ""));
  result = resultNormal(valueAsyncHandle("SUCCESS", response, valueNull()));

cleanup:
  if (pid > 0) {
    int ignoredStatus = 0;
    while (waitpid(pid, &ignoredStatus, 0) < 0 && errno == EINTR) {
    }
  }
  if (fd >= 0) close(fd);
  if (bodyPath[0]) unlink(bodyPath);
  if (headerPath[0]) unlink(headerPath);
  if (metaPath[0]) unlink(metaPath);
  if (errPath[0]) unlink(errPath);
  if (sendPath[0]) unlink(sendPath);
  fetchArgsFree(&args);
  free(headerText);
  free(bodyText);
  free(metaText);
  free(errText);
  free(finalUrl);
  return result;
}

#else

static InterpreterResult fetchRunCurl(const char *url, const FetchOptions *opts) {
  (void)url;
  (void)opts;
  return fetchFailure("fetch() is not supported on this platform");
}

#endif

static void fetchFreeHeaderLines(char **lines, size_t count) {
  if (!lines) return;
  for (size_t i = 0; i < count; i++) free(lines[i]);
  free(lines);
}

static bool fetchPushHeaderLine(FetchOptions *opts, size_t *cap, const char *line) {
  if (opts->headerCount == *cap) {
    size_t next = *cap ? *cap * 2 : 8;
    char **grown = realloc(opts->headerLines, next * sizeof(*grown));
    if (!grown) return false;
    opts->headerLines = grown;
    *cap = next;
  }
  opts->headerLines[opts->headerCount++] = strdup(line);
  return opts->headerLines[opts->headerCount - 1] != NULL;
}

static bool fetchParseNumber(RuntimeValue value, long long *out) {
  if (value.type == VALUE_NUMBER) {
    *out = value.as.number;
    return true;
  }
  if (value.type == VALUE_DECIMAL) {
    *out = (long long)value.as.decimal;
    return true;
  }
  return false;
}

InterpreterResult builtinFetch(int argc, RuntimeValue *argv, RuntimeEnv *env, Error *error) {
  (void)env;
  (void)error;

  InterpreterResult result = resultNormal(valueNull());
  FetchOptions opts;
  memset(&opts, 0, sizeof(opts));
  opts.method = "GET";
  opts.redirect = "follow";
  opts.timeoutMs = FETCH_DEFAULT_TIMEOUT_MS;
  opts.maxRedirects = FETCH_DEFAULT_MAX_REDIRECTS;
  char *url = NULL;
  char *methodOwned = NULL;
  char *bodyOwned = NULL;
  size_t headerCap = 0;
  bool methodProvided = false;
  bool contentTypeProvided = false;

  if (argc < 1 || argv[0].type != VALUE_STRING || !argv[0].as.string) {
    result = fetchFailure("fetch() expects a URL string");
    goto done;
  }
  url = fetchTrimCopy(argv[0].as.string);
  if (!url) {
    result = fetchFailure("fetch() out of memory");
    goto done;
  }
  if (!*url) {
    result = fetchFailure("fetch() expects a non-empty URL");
    goto done;
  }
  if (strpbrk(url, "\r\n")) {
    result = fetchFailure("fetch() URL contains invalid characters");
    goto done;
  }
  if (!fetchStartsWithHttp(url)) {
    result = fetchFailure("fetch() URL must start with http:// or https://");
    goto done;
  }

  RuntimeValue config = valueNull();
  if (argc >= 2 && argv[1].type != VALUE_NULL) {
    if (argv[1].type != VALUE_OBJECT) {
      result = fetchFailure("fetch() config must be an object");
      goto done;
    }
    config = argv[1];
  }

  RuntimeValue value = valueNull();
  if (valueObjectGet(config, "method", &value) && value.type != VALUE_NULL) {
    if (value.type != VALUE_STRING || !value.as.string || !*value.as.string) {
      result = fetchFailure("fetch() config.method must be a non-empty string");
      goto done;
    }
    methodOwned = fetchTrimCopy(value.as.string);
    if (!methodOwned || !fetchTokenValid(methodOwned)) {
      result = fetchFailure("fetch() config.method is not a valid HTTP method");
      goto done;
    }
    for (char *p = methodOwned; *p; p++) {
      if (*p >= 'a' && *p <= 'z') *p = (char)(*p - ('a' - 'A'));
    }
    opts.method = methodOwned;
    methodProvided = true;
  }

  if (valueObjectGet(config, "headers", &value) && value.type != VALUE_NULL) {
    if (value.type != VALUE_OBJECT) {
      result = fetchFailure("fetch() config.headers must be an object");
      goto done;
    }
    for (struct RuntimeObjectEntry *e = value.as.object.entries; e; e = e->next) {
      if (!e->key || !e->key[0]) continue;
      /* Metadata hidden object (mis. headers hasil fetch) bukan header. */
      if (e->key[0] == '_' && e->key[1] == '_') continue;
      if (fetchEqualNoCase(e->key, "content-type")) contentTypeProvided = true;
      if (!fetchTokenValid(e->key)) {
        result = fetchFailure("fetch() config.headers has invalid header name '%s'", e->key);
        goto done;
      }
      char scratch[64];
      const char *text = NULL;
      if (!fetchValueToText(e->value, scratch, sizeof(scratch), &text)) {
        result = fetchFailure("fetch() header '%s' value must be a scalar", e->key);
        goto done;
      }
      if (!fetchHeaderValueValid(text)) {
        result = fetchFailure("fetch() header '%s' has invalid value", e->key);
        goto done;
      }
      size_t len = strlen(e->key) + 2 + strlen(text) + 1;
      char *line = malloc(len);
      if (!line) {
        result = fetchFailure("fetch() out of memory");
        goto done;
      }
      snprintf(line, len, "%s: %s", e->key, text);
      bool pushed = fetchPushHeaderLine(&opts, &headerCap, line);
      free(line);
      if (!pushed) {
        result = fetchFailure("fetch() out of memory");
        goto done;
      }
    }
  }

  if (valueObjectGet(config, "body", &value) && value.type != VALUE_NULL) {
    char scratch[64];
    const char *text = NULL;
    if (!fetchValueToText(value, scratch, sizeof(scratch), &text)) {
      result = fetchFailure("fetch() config.body must be a string or scalar");
      goto done;
    }
    bodyOwned = strdup(text);
    if (!bodyOwned) {
      result = fetchFailure("fetch() out of memory");
      goto done;
    }
    opts.body = bodyOwned;
    opts.bodyLen = strlen(bodyOwned);
    opts.hasBody = true;
  }

  if (opts.hasBody) {
    /* Sejajar fetch JS: body tanpa method eksplisit = POST, dan body teks
     * tanpa Content-Type eksplisit memakai text/plain;charset=UTF-8. */
    if (!methodProvided) opts.method = "POST";
    if (!contentTypeProvided &&
        !fetchPushHeaderLine(&opts, &headerCap, "Content-Type: text/plain;charset=UTF-8")) {
      result = fetchFailure("fetch() out of memory");
      goto done;
    }
  }

  if (valueObjectGet(config, "redirect", &value) && value.type != VALUE_NULL) {
    if (value.type != VALUE_STRING || !value.as.string ||
        (strcmp(value.as.string, "follow") != 0 && strcmp(value.as.string, "manual") != 0 &&
         strcmp(value.as.string, "error") != 0)) {
      result = fetchFailure("fetch() config.redirect must be \"follow\", \"manual\", or \"error\"");
      goto done;
    }
    opts.redirect = value.as.string;
  }

  if (valueObjectGet(config, "timeout", &value) && value.type != VALUE_NULL) {
    long long timeout = 0;
    if (!fetchParseNumber(value, &timeout) || timeout < 0) {
      result = fetchFailure("fetch() config.timeout must be a non-negative number");
      goto done;
    }
    opts.timeoutMs = timeout;
  }

  if (valueObjectGet(config, "maxRedirects", &value) && value.type != VALUE_NULL) {
    long long maxRedirects = 0;
    if (!fetchParseNumber(value, &maxRedirects) || maxRedirects < 0) {
      result = fetchFailure("fetch() config.maxRedirects must be a non-negative number");
      goto done;
    }
    opts.maxRedirects = maxRedirects;
  }

  if (valueObjectGet(config, "insecure", &value) && value.type != VALUE_NULL)
    opts.insecure = valueTruthy(value);

  result = fetchRunCurl(url, &opts);

done:
  fetchFreeHeaderLines(opts.headerLines, opts.headerCount);
  free(methodOwned);
  free(bodyOwned);
  free(url);
  return result;
}
