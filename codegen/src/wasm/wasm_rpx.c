#include "wasm_backend_internal.h"
#include "compiler/codegen/wasm.h"

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct RpxBuf {
  char *data;
  size_t len;
  size_t cap;
  bool failed;
} RpxBuf;

typedef struct RpxAttr {
  char *name;
  char *value;
} RpxAttr;

typedef enum RpxNodeKind {
  RPX_ROOT,
  RPX_TEXT,
  RPX_ELEMENT,
  RPX_INCLUDE,
} RpxNodeKind;

typedef struct RpxNode {
  RpxNodeKind kind;
  char *name;
  char *text;
  RpxAttr *attrs;
  size_t attr_count;
  size_t attr_cap;
  struct RpxNode **children;
  size_t child_count;
  size_t child_cap;
  struct RpxNode *parent;
} RpxNode;

typedef struct RpxParser {
  const char *src;
  size_t len;
  size_t pos;
  const char *path;
  char **error;
} RpxParser;

typedef struct RpxFile {
  char *path;
  char *relative;
  char *name;
} RpxFile;

typedef struct RpxFiles {
  RpxFile *items;
  size_t count;
  size_t cap;
  char **error;
  const WasmRpxEventMarker *markers;
  size_t marker_count;
} RpxFiles;

typedef struct RpxEmit {
  RpxBuf *out;
  RpxBuf *helpers;
  const char *function_name;
  unsigned int next_id;
  unsigned int next_handler;
  char **error;
  const char *path;
  const RpxFiles *files;
} RpxEmit;

static const WasmRpxEventMarker *rpxFindMarkerForNode(
    const RpxEmit *emit, const RpxNode *node, const char *event) {
  if (!emit || !emit->files || !node || !event) return NULL;
  const char *id = NULL;
  for (size_t i = 0; i < node->attr_count; i++) {
    if (!strcmp(node->attrs[i].name, "id")) {
      id = node->attrs[i].value;
      break;
    }
  }
  if (!id || id[0] != 64) return NULL;
  for (size_t i = emit->files->marker_count; i > 0; i--) {
    const WasmRpxEventMarker *marker = &emit->files->markers[i - 1];
    if (!marker->css && marker->event && marker->target && marker->handler &&
        !strcmp(marker->event, event) && !strcmp(id + 1, marker->target))
      return marker;
  }
  return NULL;
}

static bool rpxBufReserve(RpxBuf *b, size_t add) {
  if (!b || b->failed || add > SIZE_MAX - b->len - 1) return false;
  size_t need = b->len + add + 1;
  if (need <= b->cap) return true;
  size_t cap = b->cap ? b->cap : 256;
  while (cap < need) {
    if (cap > SIZE_MAX / 2) {
      cap = need;
      break;
    }
    cap *= 2;
  }
  char *p = realloc(b->data, cap);
  if (!p) {
    b->failed = true;
    return false;
  }
  b->data = p;
  b->cap = cap;
  return true;
}

static bool rpxBufAddN(RpxBuf *b, const char *s, size_t n) {
  if (!rpxBufReserve(b, n)) return false;
  if (n) memcpy(b->data + b->len, s, n);
  b->len += n;
  b->data[b->len] = '\0';
  return true;
}

static bool rpxBufAdd(RpxBuf *b, const char *s) {
  return s && rpxBufAddN(b, s, strlen(s));
}

static bool rpxBufPrintf(RpxBuf *b, const char *fmt, ...) {
  va_list ap, copy;
  va_start(ap, fmt);
  va_copy(copy, ap);
  int n = vsnprintf(NULL, 0, fmt, copy);
  va_end(copy);
  if (n < 0 || !rpxBufReserve(b, (size_t)n)) {
    va_end(ap);
    return false;
  }
  vsnprintf(b->data + b->len, b->cap - b->len, fmt, ap);
  va_end(ap);
  b->len += (size_t)n;
  return true;
}

static void rpxSetError(char **out, const char *fmt, ...) {
  if (!out || *out) return;
  va_list ap, copy;
  va_start(ap, fmt);
  va_copy(copy, ap);
  int n = vsnprintf(NULL, 0, fmt, copy);
  va_end(copy);
  if (n >= 0) {
    *out = malloc((size_t)n + 1);
    if (*out) vsnprintf(*out, (size_t)n + 1, fmt, ap);
  }
  va_end(ap);
}

static char *rpxDupN(const char *s, size_t n) {
  char *copy = malloc(n + 1);
  if (!copy) return NULL;
  memcpy(copy, s, n);
  copy[n] = '\0';
  return copy;
}

static void rpxNodeFree(RpxNode *node) {
  if (!node) return;
  for (size_t i = 0; i < node->attr_count; i++) {
    free(node->attrs[i].name);
    free(node->attrs[i].value);
  }
  for (size_t i = 0; i < node->child_count; i++)
    rpxNodeFree(node->children[i]);
  free(node->attrs);
  free(node->children);
  free(node->name);
  free(node->text);
  free(node);
}

static RpxNode *rpxNodeNew(RpxNodeKind kind) {
  RpxNode *node = calloc(1, sizeof(*node));
  if (node) node->kind = kind;
  return node;
}

static bool rpxNodeAddChild(RpxNode *parent, RpxNode *child) {
  if (parent->child_count == parent->child_cap) {
    size_t cap = parent->child_cap ? parent->child_cap * 2 : 8;
    if (cap < parent->child_cap || cap > SIZE_MAX / sizeof(*parent->children))
      return false;
    RpxNode **items = realloc(parent->children, cap * sizeof(*items));
    if (!items) return false;
    parent->children = items;
    parent->child_cap = cap;
  }
  child->parent = parent;
  parent->children[parent->child_count++] = child;
  return true;
}

static bool rpxNodeAddAttr(RpxNode *node, char *name, char *value) {
  for (size_t i = 0; i < node->attr_count; i++) {
    if (!strcmp(node->attrs[i].name, name)) return false;
  }
  if (node->attr_count == node->attr_cap) {
    size_t cap = node->attr_cap ? node->attr_cap * 2 : 8;
    if (cap < node->attr_cap || cap > SIZE_MAX / sizeof(*node->attrs))
      return false;
    RpxAttr *items = realloc(node->attrs, cap * sizeof(*items));
    if (!items) return false;
    node->attrs = items;
    node->attr_cap = cap;
  }
  node->attrs[node->attr_count++] = (RpxAttr){name, value};
  return true;
}

static void rpxSkipSpace(RpxParser *p) {
  while (p->pos < p->len &&
         (p->src[p->pos] == ' ' || p->src[p->pos] == '\t' ||
          p->src[p->pos] == '\r' || p->src[p->pos] == '\n'))
    p->pos++;
}

static bool rpxNameChar(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9') || c == '_' || c == '-' || c == ':';
}

static bool rpxParseError(RpxParser *p, const char *message) {
  rpxSetError(p->error, "%s:%zu: %s", p->path, p->pos + 1, message);
  return false;
}

static bool rpxIsVoidTag(const char *name) {
  static const char *const names[] = {
      "area", "base", "br", "col", "embed", "hr", "img", "input",
      "link", "meta", "param", "source", "track", "wbr"};
  for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
    if (!strcmp(name, names[i])) return true;
  return false;
}

static bool rpxParseChildren(RpxParser *p, RpxNode *parent,
                             const char *end_tag);

static bool rpxParseElement(RpxParser *p, RpxNode *parent) {
  p->pos++;
  size_t name_start = p->pos;
  while (p->pos < p->len && rpxNameChar(p->src[p->pos])) p->pos++;
  if (p->pos == name_start) return rpxParseError(p, "expected element name");
  RpxNode *node = rpxNodeNew(RPX_ELEMENT);
  if (!node) return rpxParseError(p, "out of memory");
  node->name = rpxDupN(p->src + name_start, p->pos - name_start);
  if (!node->name) {
    rpxNodeFree(node);
    return rpxParseError(p, "out of memory");
  }
  bool self_closing = false;
  while (p->pos < p->len) {
    rpxSkipSpace(p);
    if (p->pos >= p->len) break;
    if (p->src[p->pos] == '>') {
      p->pos++;
      break;
    }
    if (p->src[p->pos] == '/' && p->pos + 1 < p->len &&
        p->src[p->pos + 1] == '>') {
      p->pos += 2;
      self_closing = true;
      break;
    }
    size_t attr_start = p->pos;
    while (p->pos < p->len && rpxNameChar(p->src[p->pos])) p->pos++;
    if (p->pos == attr_start) {
      rpxNodeFree(node);
      return rpxParseError(p, "invalid attribute name");
    }
    char *attr_name = rpxDupN(p->src + attr_start, p->pos - attr_start);
    if (!attr_name) {
      rpxNodeFree(node);
      return rpxParseError(p, "out of memory");
    }
    rpxSkipSpace(p);
    char *attr_value = strdup("");
    if (p->pos < p->len && p->src[p->pos] == '=') {
      p->pos++;
      rpxSkipSpace(p);
      if (p->pos >= p->len ||
          (p->src[p->pos] != '"' && p->src[p->pos] != '\'')) {
        free(attr_name);
        free(attr_value);
        rpxNodeFree(node);
        return rpxParseError(p, "attribute values must be quoted");
      }
      char quote = p->src[p->pos++];
      size_t value_start = p->pos;
      while (p->pos < p->len && p->src[p->pos] != quote) p->pos++;
      if (p->pos >= p->len) {
        free(attr_name);
        free(attr_value);
        rpxNodeFree(node);
        return rpxParseError(p, "unterminated attribute value");
      }
      free(attr_value);
      attr_value = rpxDupN(p->src + value_start, p->pos - value_start);
      p->pos++;
    }
    if (!attr_value || !rpxNodeAddAttr(node, attr_name, attr_value)) {
      free(attr_name);
      free(attr_value);
      rpxNodeFree(node);
      return rpxParseError(p, "duplicate attribute or out of memory");
    }
  }
  if (p->pos >= p->len && (p->len == 0 || p->src[p->len - 1] != '>')) {
    rpxNodeFree(node);
    return rpxParseError(p, "unterminated start tag");
  }
  if (!strcmp(node->name, "script")) {
    rpxNodeFree(node);
    return rpxParseError(p, "<script> is not supported in WASM templates");
  }
  if (!strcmp(node->name, "include")) node->kind = RPX_INCLUDE;
  if (!rpxNodeAddChild(parent, node)) {
    rpxNodeFree(node);
    return rpxParseError(p, "out of memory");
  }
  if (!self_closing && !rpxIsVoidTag(node->name) &&
      !rpxParseChildren(p, node, node->name))
    return false;
  return true;
}

static bool rpxParseChildren(RpxParser *p, RpxNode *parent,
                             const char *end_tag) {
  while (p->pos < p->len) {
    if (p->src[p->pos] == '<' && p->pos + 3 < p->len &&
        !memcmp(p->src + p->pos, "<!--", 4)) {
      const char *end = strstr(p->src + p->pos + 4, "-->");
      if (!end) return rpxParseError(p, "unterminated HTML comment");
      p->pos = (size_t)(end - p->src) + 3;
      continue;
    }
    if (p->src[p->pos] == '<' && p->pos + 1 < p->len &&
        p->src[p->pos + 1] == '/') {
      p->pos += 2;
      size_t start = p->pos;
      while (p->pos < p->len && rpxNameChar(p->src[p->pos])) p->pos++;
      size_t n = p->pos - start;
      rpxSkipSpace(p);
      if (p->pos >= p->len || p->src[p->pos] != '>')
        return rpxParseError(p, "invalid closing tag");
      p->pos++;
      if (!end_tag || strlen(end_tag) != n ||
          memcmp(p->src + start, end_tag, n))
        return rpxParseError(p, "closing tag does not match opening tag");
      return true;
    }
    if (p->src[p->pos] == '<') {
      if (p->pos + 1 < p->len && p->src[p->pos + 1] == '!') {
        const char *end = memchr(p->src + p->pos, '>', p->len - p->pos);
        if (!end) return rpxParseError(p, "unterminated declaration");
        p->pos = (size_t)(end - p->src) + 1;
        continue;
      }
      if (!rpxParseElement(p, parent)) return false;
      continue;
    }
    size_t start = p->pos;
    while (p->pos < p->len && p->src[p->pos] != '<') p->pos++;
    RpxNode *text = rpxNodeNew(RPX_TEXT);
    if (!text) return rpxParseError(p, "out of memory");
    text->text = rpxDupN(p->src + start, p->pos - start);
    if (!text->text || !rpxNodeAddChild(parent, text)) {
      rpxNodeFree(text);
      return rpxParseError(p, "out of memory");
    }
  }
  if (end_tag) return rpxParseError(p, "missing closing tag");
  return true;
}

static RpxNode *rpxParse(const char *src, size_t len, const char *path,
                        char **error) {
  for (size_t i = 0; i < len; i++) {
    unsigned char c = (unsigned char)src[i];
    if (c < 0x20 && c != '\t' && c != '\r' && c != '\n') {
      rpxSetError(error, "%s:%zu: unsupported control character in template",
                  path, i + 1);
      return NULL;
    }
  }
  RpxNode *root = rpxNodeNew(RPX_ROOT);
  if (!root) {
    rpxSetError(error, "%s: out of memory", path);
    return NULL;
  }
  RpxParser parser = {.src = src, .len = len, .path = path, .error = error};
  if (!rpxParseChildren(&parser, root, NULL)) {
    rpxNodeFree(root);
    return NULL;
  }
  return root;
}

static const char *rpxAttr(const RpxNode *node, const char *name) {
  for (size_t i = 0; i < node->attr_count; i++)
    if (!strcmp(node->attrs[i].name, name)) return node->attrs[i].value;
  return NULL;
}

static char *rpxIncludeFunctionName(const char *src) {
  if (!src || !*src || src[0] == '/') return NULL;
  if (src[0] == '.' && src[1] == '/') src += 2;
  size_t len = strlen(src);
  if (len >= 4 && !strcmp(src + len - 4, ".rpx")) len -= 4;
  RpxBuf name = {0};
  if (!rpxBufAdd(&name, "rpx_")) return NULL;
  size_t segment_start = 0;
  for (size_t i = 0; i < len; i++) {
    char c = src[i];
    if (c == '/' || c == '\\') {
      if (i == segment_start || (i - segment_start == 2 &&
                                 src[segment_start] == '.' &&
                                 src[segment_start + 1] == '.'))
        goto fail;
      segment_start = i + 1;
    }
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '_') {
      if (!rpxBufAddN(&name, &c, 1)) goto fail;
    } else if (c == '/' || c == '-' || c == '.') {
      if (!rpxBufAdd(&name, "_")) goto fail;
    } else {
      goto fail;
    }
  }
  if (len == segment_start ||
      (len - segment_start == 2 && src[segment_start] == '.' &&
       src[segment_start + 1] == '.'))
    goto fail;
  return name.data;
fail:
  free(name.data);
  return NULL;
}

static bool rpxIncludeExists(const RpxFiles *files, const char *name) {
  if (!files || !name) return false;
  for (size_t i = 0; i < files->count; i++)
    if (!strcmp(files->items[i].name, name)) return true;
  return false;
}

static bool rpxValidatePath(const char *s) {
  if (!s || !*s) return false;
  bool expect_ident = true;
  for (const char *p = s; *p; p++) {
    if (*p == '.') {
      if (expect_ident) return false;
      expect_ident = true;
    } else if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
               *p == '_' || (!expect_ident && *p >= '0' && *p <= '9')) {
      expect_ident = false;
    } else {
      return false;
    }
  }
  return !expect_ident;
}

static bool rpxAppendQuoted(RpxBuf *out, const char *s, size_t len) {
  if (!rpxBufAdd(out, "\"")) return false;
  for (size_t i = 0; i < len; i++) {
    unsigned char c = (unsigned char)s[i];
    if (c == '"' || c == '\\') {
      char esc[2] = {'\\', (char)c};
      if (!rpxBufAddN(out, esc, sizeof(esc))) return false;
    } else if (c == '\n') {
      if (!rpxBufAdd(out, "\\n")) return false;
    } else if (c == '\r') {
      if (!rpxBufAdd(out, "\\r")) return false;
    } else if (c == '\t') {
      if (!rpxBufAdd(out, "\\t")) return false;
    } else if (c < 0x20) {
      if (!rpxBufPrintf(out, "\\x%02x", c)) return false;
    } else if (!rpxBufAddN(out, (const char *)&s[i], 1)) {
      return false;
    }
  }
  return rpxBufAdd(out, "\"");
}

static bool rpxAppendExpr(RpxBuf *out, const char *value, bool in_repeat,
                          const char *item_name, const char *index_name,
                          const char *count_name, char **error,
                          const char *path) {
  if (!value || !*value) {
    rpxSetError(error, "%s: empty template expression", path);
    return false;
  }
  if (!strcmp(value, "@index") || !strcmp(value, "@first") ||
      !strcmp(value, "@last")) {
    if (!in_repeat) {
      rpxSetError(error, "%s: %s is only valid inside repeat", path, value);
      return false;
    }
    if (!strcmp(value, "@index")) return rpxBufAdd(out, index_name);
    if (!strcmp(value, "@first"))
      return rpxBufPrintf(out, "%s == 0", index_name);
    return rpxBufPrintf(out, "%s == %s - 1", index_name, count_name);
  }
  if (!rpxValidatePath(value)) {
    rpxSetError(error, "%s: expression must be a property path: %s", path,
                value);
    return false;
  }
  if (!strncmp(value, "item.", 5)) {
    if (!in_repeat) {
      rpxSetError(error, "%s: item path is only valid inside repeat: %s",
                  path, value);
      return false;
    }
    return rpxBufPrintf(out, "%s.%s", item_name, value + 5);
  }
  return rpxBufPrintf(out, "scope.%s", value);
}

static bool rpxAppendInterpolated(RpxBuf *out, const char *s, bool in_repeat,
                                 const char *item_name,
                                 const char *index_name,
                                 const char *count_name, char **error,
                                 const char *path) {
  size_t len = strlen(s), pos = 0;
  bool first = true;
  while (pos < len) {
    const char *open = strstr(s + pos, "{{");
    if (!open) {
      if (!first && !rpxBufAdd(out, " + ")) return false;
      if (!rpxAppendQuoted(out, s + pos, len - pos)) return false;
      return true;
    }
    size_t open_pos = (size_t)(open - s);
    if (open_pos > pos) {
      if (!first && !rpxBufAdd(out, " + ")) return false;
      if (!rpxAppendQuoted(out, s + pos, open_pos - pos)) return false;
      first = false;
    }
    if (open_pos + 2 < len && s[open_pos + 2] == '{') {
      rpxSetError(error, "%s: {{{raw}}} is not supported in WASM templates",
                  path);
      return false;
    }
    const char *close = strstr(open + 2, "}}");
    if (!close) {
      rpxSetError(error, "%s: unterminated {{path}} expression", path);
      return false;
    }
    size_t expr_len = (size_t)(close - (open + 2));
    char *expr = rpxDupN(open + 2, expr_len);
    if (!expr) return false;
    while (*expr == ' ' || *expr == '\t') memmove(expr, expr + 1, strlen(expr));
    size_t expr_n = strlen(expr);
    while (expr_n && (expr[expr_n - 1] == ' ' || expr[expr_n - 1] == '\t'))
      expr[--expr_n] = '\0';
    if (!first && !rpxBufAdd(out, " + ")) {
      free(expr);
      return false;
    }
    if (!rpxBufAdd(out, "toString(") ||
        !rpxAppendExpr(out, expr, in_repeat, item_name, index_name,
                       count_name, error, path) ||
        !rpxBufAdd(out, ")")) {
      free(expr);
      return false;
    }
    free(expr);
    first = false;
    pos = (size_t)(close - s) + 2;
  }
  if (first) return rpxAppendQuoted(out, "", 0);
  return true;
}

static bool rpxAppendAttributeValue(RpxBuf *out, const char *s,
                                    bool in_repeat, const char *item_name,
                                    const char *index_name,
                                    const char *count_name, char **error,
                                    const char *path) {
  size_t len = strlen(s);
  if (len >= 4 && !strncmp(s, "{{", 2) && s[2] != '{') {
    const char *close = strstr(s + 2, "}}");
    if (close && close + 2 == s + len) {
      char *expr = rpxDupN(s + 2, (size_t)(close - s - 2));
      if (!expr) return false;
      while (*expr == ' ' || *expr == '\t')
        memmove(expr, expr + 1, strlen(expr));
      size_t expr_len = strlen(expr);
      while (expr_len && (expr[expr_len - 1] == ' ' ||
                          expr[expr_len - 1] == '\t'))
        expr[--expr_len] = '\0';
      bool ok = rpxAppendExpr(out, expr, in_repeat, item_name, index_name,
                              count_name, error, path);
      free(expr);
      return ok;
    }
  }
  return rpxAppendInterpolated(out, s, in_repeat, item_name, index_name,
                               count_name, error, path);
}

static bool rpxEmitIndent(RpxEmit *e, unsigned int depth) {
  for (unsigned int i = 0; i < depth; i++)
    if (!rpxBufAdd(e->out, "  ")) return false;
  return true;
}

static bool rpxEmitHandler(RpxEmit *e, const char *handler, bool in_repeat,
                           char *handler_name, size_t handler_cap);

/* bind:value / bind:checked — set properti awal, lalu tulis balik ke scope
 * saat event input/change. Target harus property path (`item.text` boleh). */
static bool rpxEmitBind(RpxEmit *e, const char *var, const char *name,
                        const char *value, bool in_repeat,
                        const char *item_name, const char *index_name,
                        const char *count_name, unsigned int depth) {
  const char *prop = name + 5;
  bool checked = !strcmp(prop, "checked");
  if (strcmp(prop, "value") && !checked) {
    rpxSetError(e->error, "%s: '%s' must be bind:value or bind:checked",
                e->path, name);
    return false;
  }
  RpxBuf target = {0};
  if (!rpxAppendExpr(&target, value, in_repeat, item_name, index_name,
                     count_name, e->error, e->path))
    goto fail;
  if (target.len == 0) goto fail;
  unsigned int id = e->next_handler++;
  const char *fn = e->function_name;
  const char *getter = checked ? "domChecked" : "domValue";
  const char *event = checked ? "change" : "input";
  if (!rpxEmitIndent(e, depth) ||
      !rpxBufPrintf(e->out, "domSetProp(%s, ", var) ||
      !rpxAppendQuoted(e->out, prop, strlen(prop)) ||
      !rpxBufPrintf(e->out, ", %s)\n", target.data))
    goto fail;
  if (!rpxBufPrintf(e->helpers,
                    "\n%s_b_%u(scope, item, idx, count, node) {\n"
                    "  return () => %s_s_%u(scope, item, idx, count, %s(node))\n"
                    "}\n"
                    "%s_s_%u(scope, item, idx, count, value) {\n"
                    "  %s = value\n"
                    "}\n",
                    fn, id, fn, id, getter, fn, id, target.data))
    goto fail;
  if (!rpxEmitIndent(e, depth) ||
      !rpxBufPrintf(e->out, "domOn(%s, ", var) ||
      !rpxAppendQuoted(e->out, event, strlen(event)) ||
      !rpxBufPrintf(e->out, ", %s_b_%u(scope, %s, %s, %s, %s))\n",
                    fn, id, in_repeat ? item_name : "null",
                    in_repeat ? index_name : "0",
                    in_repeat ? count_name : "0", var)) {
    goto fail;
  }
  free(target.data);
  return true;
fail:
  free(target.data);
  return false;
}

/* class:<nama>="cond" — tambah/lepas kelas sesuai truthiness kondisi. */
static bool rpxEmitClassToggle(RpxEmit *e, const char *var, const char *name,
                               const char *value, bool in_repeat,
                               const char *item_name, const char *index_name,
                               const char *count_name, unsigned int depth) {
  const char *cls = name + 6;
  if (!*cls) {
    rpxSetError(e->error, "%s: class: requires a class name", e->path);
    return false;
  }
  for (const char *p = cls; *p; p++) {
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
          (*p >= '0' && *p <= '9') || *p == '_' || *p == '-')) {
      rpxSetError(e->error, "%s: invalid class name in '%s'", e->path, name);
      return false;
    }
  }
  RpxBuf cond = {0};
  if (!rpxAppendExpr(&cond, value, in_repeat, item_name, index_name,
                     count_name, e->error, e->path))
    goto fail;
  if (!rpxEmitIndent(e, depth) ||
      !rpxBufPrintf(e->out, "domToggleClass(%s, ", var) ||
      !rpxAppendQuoted(e->out, cls, strlen(cls)) ||
      !rpxBufPrintf(e->out, ", %s)\n", cond.data))
    goto fail;
  free(cond.data);
  return true;
fail:
  free(cond.data);
  return false;
}

/* key="path" — tandai identitas node dengan atribut data-key. */
static bool rpxEmitKey(RpxEmit *e, const char *var, const char *value,
                       bool in_repeat, const char *item_name,
                       const char *index_name, const char *count_name,
                       unsigned int depth) {
  RpxBuf expr = {0};
  if (!rpxAppendExpr(&expr, value, in_repeat, item_name, index_name,
                     count_name, e->error, e->path))
    goto fail;
  if (!rpxEmitIndent(e, depth) ||
      !rpxBufPrintf(e->out, "domSetAttr(%s, \"data-key\", toString(%s))\n",
                    var, expr.data))
    goto fail;
  free(expr.data);
  return true;
fail:
  free(expr.data);
  return false;
}

static bool rpxEmitNode(RpxEmit *e, const RpxNode *node, const char *parent,
                       bool in_repeat, const char *item_name,
                       const char *index_name, const char *count_name,
                       unsigned int depth);

static bool rpxEmitElementBody(RpxEmit *e, const RpxNode *node,
                               const char *parent, bool in_repeat,
                               const char *item_name, const char *index_name,
                               const char *count_name, unsigned int depth,
                               bool skip_repeat, bool skip_if) {
  if (node->kind == RPX_INCLUDE) {
    const char *src = rpxAttr(node, "src");
    if (!src || !*src) {
      rpxSetError(e->error, "%s: <include> requires src", e->path);
      return false;
    }
    if (node->child_count) {
      rpxSetError(e->error, "%s: <include> cannot have child nodes", e->path);
      return false;
    }
    char *name = rpxIncludeFunctionName(src);
    if (!name) {
      rpxSetError(e->error, "%s: invalid include path: %s", e->path, src);
      return false;
    }
    if (!rpxIncludeExists(e->files, name)) {
      rpxSetError(e->error, "%s: included template not found: %s", e->path,
                  src);
      free(name);
      return false;
    }
    if (!rpxEmitIndent(e, depth) ||
        !rpxBufPrintf(e->out, "rpx_%s_render(%s, scope, %s, %s, %s)\n",
                      name + 4, parent,
                      in_repeat ? item_name : "null",
                      in_repeat ? index_name : "0",
                      in_repeat ? count_name : "0")) {
      free(name);
      return false;
    }
    free(name);
    return true;
  }

  const char *repeat = rpxAttr(node, "repeat");
  const char *condition = rpxAttr(node, "if");
  bool own_repeat = !skip_repeat && repeat && *repeat;
  if (own_repeat) {
    if (in_repeat) {
      rpxSetError(e->error, "%s: nested repeat is not supported yet", e->path);
      return false;
    }
    if (!rpxValidatePath(repeat) || strchr(repeat, '.')) {
      rpxSetError(e->error, "%s: repeat must name a scope array: %s",
                  e->path, repeat);
      return false;
    }
    if (!rpxEmitIndent(e, depth)) return false;
    unsigned int id = e->next_id++;
    char arr[48], idx[48], item[48], count[48];
    snprintf(arr, sizeof(arr), "rpx_items_%u", id);
    snprintf(idx, sizeof(idx), "rpx_idx_%u", id);
    snprintf(item, sizeof(item), "rpx_item_%u", id);
    snprintf(count, sizeof(count), "rpx_count_%u", id);
    if (!rpxBufPrintf(e->out, "%s = scope.%s\n", arr, repeat) ||
        !rpxEmitIndent(e, depth) ||
        !rpxBufPrintf(e->out, "%s = 0\n", idx) ||
        !rpxEmitIndent(e, depth) ||
        !rpxBufPrintf(e->out, "%s = len(%s)\n", count, arr) ||
        !rpxEmitIndent(e, depth) ||
        !rpxBufPrintf(e->out, "while %s < %s {\n", idx, count) ||
        !rpxEmitIndent(e, depth + 1) ||
        !rpxBufPrintf(e->out, "%s = %s[%s]\n", item, arr, idx))
      return false;
    bool ok = rpxEmitElementBody(e, node, parent, true, item, idx, count,
                                 depth + 1, true, false);
    if (!ok) return false;
    if (!rpxEmitIndent(e, depth + 1) ||
        !rpxBufPrintf(e->out, "%s = %s + 1\n", idx, idx) ||
        !rpxEmitIndent(e, depth) || !rpxBufAdd(e->out, "}\n"))
      return false;
    return true;
  }

  if (!skip_if && condition && *condition) {
    bool negate = condition[0] == '!';
    const char *path = condition + (negate ? 1 : 0);
    RpxBuf expr = {0};
    if (!rpxAppendExpr(&expr, path, in_repeat, item_name, index_name,
                       count_name, e->error, e->path)) {
      free(expr.data);
      return false;
    }
    if (!rpxEmitIndent(e, depth) ||
        !rpxBufPrintf(e->out, "if %s%s {\n", negate ? "!" : "",
                      expr.data ? expr.data : "")) {
      free(expr.data);
      return false;
    }
    free(expr.data);
    if (!rpxEmitElementBody(e, node, parent, in_repeat, item_name, index_name,
                            count_name, depth + 1, skip_repeat, true))
      return false;
    return rpxEmitIndent(e, depth) && rpxBufAdd(e->out, "}\n");
  }

  unsigned int id = e->next_id++;
  char var[48];
  snprintf(var, sizeof(var), "rpx_node_%u", id);
  if (node->kind == RPX_INCLUDE)
    return rpxEmitElementBody(e, node, parent, in_repeat, item_name,
                              index_name, count_name, depth, true, true);
  if (!rpxEmitIndent(e, depth) ||
      !rpxBufPrintf(e->out, "%s = domCreate(", var) ||
      !rpxAppendQuoted(e->out, node->name, strlen(node->name)) ||
      !rpxBufAdd(e->out, ")\n"))
    return false;

  for (size_t i = 0; i < node->attr_count; i++) {
    const char *name = node->attrs[i].name;
    const char *value = node->attrs[i].value;
    if (!strcmp(name, "repeat") || !strcmp(name, "if")) continue;
    if (!strncmp(name, "bind:", 5) || !strncmp(name, "class:", 6) ||
        !strcmp(name, "key"))
      continue;
    if (!strncmp(name, "on:", 3)) {
      if (!name[3]) {
        rpxSetError(e->error, "%s: event attribute requires an event name",
                    e->path);
        return false;
      }
      if (rpxFindMarkerForNode(e, node, name + 3)) continue;
      char handler_name[96];
      if (!rpxEmitHandler(e, value, in_repeat,
                          handler_name, sizeof(handler_name)))
        return false;
      if (!rpxEmitIndent(e, depth) ||
          !rpxBufPrintf(e->out, "domOn(%s, ", var) ||
          !rpxAppendQuoted(e->out, name + 3, strlen(name + 3)) ||
          !rpxBufPrintf(e->out, ", %s(scope, %s, %s, %s))\n",
                        handler_name, in_repeat ? item_name : "null",
                        in_repeat ? index_name : "0",
                        in_repeat ? count_name : "0"))
        return false;
      continue;
    }
    RpxBuf expr = {0};
    if (!rpxAppendAttributeValue(&expr, value, in_repeat, item_name, index_name,
                                 count_name, e->error, e->path)) {
      free(expr.data);
      return false;
    }
    if (!rpxEmitIndent(e, depth) ||
        !rpxBufPrintf(e->out, "domSetAttr(%s, ", var) ||
        !rpxAppendQuoted(e->out, name, strlen(name)) ||
        !rpxBufPrintf(e->out, ", %s)\n", expr.data ? expr.data : "\"\"")) {
      free(expr.data);
      return false;
    }
    free(expr.data);
  }

  if (e->files) {
    for (size_t i = 0; i < e->files->marker_count; i++) {
      const WasmRpxEventMarker *marker = &e->files->markers[i];
      if (rpxFindMarkerForNode(e, node, marker->event) != marker) continue;
      if (!rpxValidatePath(marker->handler)) {
        rpxSetError(e->error, "%s: invalid event marker handler", e->path);
        return false;
      }
      if (!rpxEmitIndent(e, depth) ||
          !rpxBufPrintf(e->out, "domOn(%s, ", var) ||
          !rpxAppendQuoted(e->out, marker->event, strlen(marker->event)) ||
          !rpxBufPrintf(e->out, ", %s)\n", marker->handler))
        return false;
    }
  }

  for (size_t i = 0; i < node->attr_count; i++) {
    const char *name = node->attrs[i].name;
    const char *value = node->attrs[i].value;
    if (!strncmp(name, "bind:", 5))
      if (!rpxEmitBind(e, var, name, value, in_repeat, item_name, index_name,
                       count_name, depth))
        return false;
  }
  for (size_t i = 0; i < node->attr_count; i++) {
    const char *name = node->attrs[i].name;
    const char *value = node->attrs[i].value;
    if (!strncmp(name, "class:", 6))
      if (!rpxEmitClassToggle(e, var, name, value, in_repeat, item_name,
                              index_name, count_name, depth))
        return false;
  }
  for (size_t i = 0; i < node->attr_count; i++) {
    const char *name = node->attrs[i].name;
    const char *value = node->attrs[i].value;
    if (!strcmp(name, "key"))
      if (!rpxEmitKey(e, var, value, in_repeat, item_name, index_name,
                      count_name, depth))
        return false;
  }

  if (!rpxEmitIndent(e, depth) ||
      !rpxBufPrintf(e->out, "domAppend(%s, %s)\n", parent, var))
    return false;
  for (size_t i = 0; i < node->child_count; i++)
    if (!rpxEmitNode(e, node->children[i], var, in_repeat, item_name,
                     index_name, count_name, depth))
      return false;
  return true;
}

static bool rpxEmitNode(RpxEmit *e, const RpxNode *node, const char *parent,
                       bool in_repeat, const char *item_name,
                       const char *index_name, const char *count_name,
                       unsigned int depth) {
  if (node->kind == RPX_TEXT) {
    if (!node->text || !*node->text) return true;
    RpxBuf expr = {0};
    if (!rpxAppendInterpolated(&expr, node->text, in_repeat, item_name,
                              index_name, count_name, e->error, e->path)) {
      free(expr.data);
      return false;
    }
    unsigned int id = e->next_id++;
    if (!rpxEmitIndent(e, depth) ||
        !rpxBufPrintf(e->out, "rpx_text_%u = domText(%s)\n", id,
                      expr.data ? expr.data : "\"\"") ||
        !rpxEmitIndent(e, depth) ||
        !rpxBufPrintf(e->out, "domAppend(%s, rpx_text_%u)\n", parent, id)) {
      free(expr.data);
      return false;
    }
    free(expr.data);
    return true;
  }
  return rpxEmitElementBody(e, node, parent, in_repeat, item_name, index_name,
                            count_name, depth, false, false);
}

static bool rpxParseHandlerArg(RpxBuf *out, const char *start, size_t len,
                               bool in_repeat, const char *item_name,
                               const char *index_name, const char *count_name,
                               char **error, const char *path) {
  while (len && (*start == ' ' || *start == '\t')) {
    start++;
    len--;
  }
  while (len && (start[len - 1] == ' ' || start[len - 1] == '\t')) len--;
  if (!len) return false;
  if ((start[0] == '"' || start[0] == '\'') &&
      len >= 2 && start[len - 1] == start[0]) {
    RpxBuf decoded = {0};
    for (size_t i = 1; i + 1 < len; i++) {
      char c = start[i];
      if (c == '\\') {
        if (++i + 1 >= len) {
          free(decoded.data);
          return false;
        }
        switch (start[i]) {
          case 'n': c = '\n'; break;
          case 'r': c = '\r'; break;
          case 't': c = '\t'; break;
          case '\\': c = '\\'; break;
          case '"': c = '"'; break;
          case '\'': c = '\''; break;
          default:
            free(decoded.data);
            return false;
        }
      }
      if (!rpxBufAddN(&decoded, &c, 1)) {
        free(decoded.data);
        return false;
      }
    }
    bool ok = rpxAppendQuoted(out, decoded.data ? decoded.data : "",
                              decoded.len);
    free(decoded.data);
    return ok;
  }
  if ((start[0] >= '0' && start[0] <= '9') || start[0] == '-' ||
      start[0] == '.') {
    char *number = rpxDupN(start, len);
    if (!number) return false;
    char *end = NULL;
    strtod(number, &end);
    bool valid = end == number + len;
    free(number);
    return valid && rpxBufAddN(out, start, len);
  }
  if ((len == 4 && !memcmp(start, "true", 4)) ||
      (len == 5 && !memcmp(start, "false", 5)) ||
      (len == 4 && !memcmp(start, "null", 4)))
    return rpxBufAddN(out, start, len);
  char *path_expr = rpxDupN(start, len);
  if (!path_expr) return false;
  bool ok = rpxAppendExpr(out, path_expr, in_repeat, item_name, index_name,
                          count_name, error, path);
  free(path_expr);
  return ok;
}

static bool rpxEmitHandler(RpxEmit *e, const char *handler, bool in_repeat,
                           char *handler_name, size_t handler_cap) {
  if (!handler || !*handler) {
    rpxSetError(e->error, "%s: on:<event> requires a handler", e->path);
    return false;
  }
  const char *open = strchr(handler, '(');
  const char *close = open ? strrchr(open + 1, ')') : NULL;
  size_t name_len = open ? (size_t)(open - handler) : strlen(handler);
  if (open && (!close || close[1] != '\0')) {
    rpxSetError(e->error, "%s: invalid event handler expression: %s",
                e->path, handler);
    return false;
  }
  char *function = rpxDupN(handler, name_len);
  if (!function) return false;
  if (!rpxValidatePath(function) || strchr(function, '.')) {
    rpxSetError(e->error, "%s: event handler must be a function name: %s",
                e->path, handler);
    free(function);
    return false;
  }
  size_t id = e->next_handler++;
  char local_name[96];
  int written = snprintf(local_name, sizeof(local_name), "%s_h_%u",
                         e->function_name, (unsigned int)id);
  if (written < 0 || (size_t)written >= sizeof(local_name) ||
      strlen(local_name) + 1 > handler_cap) {
    free(function);
    return false;
  }
  strcpy(handler_name, local_name);
  if (!rpxBufPrintf(e->helpers,
                    "\n%s(scope, item, idx, count) {\n"
                    "  return () => %s(",
                    handler_name, function)) {
    free(function);
    return false;
  }
  free(function);
  if (open) {
    const char *arg = open + 1;
    const char *end = close;
    bool quoted = false;
    char quote = '\0';
    size_t arg_count = 0;
    while (arg < end) {
      const char *comma = arg;
      for (; comma < end; comma++) {
        if (quoted) {
          if (*comma == '\\' && comma + 1 < end) {
            comma++;
            continue;
          }
          if (*comma == quote) quoted = false;
        } else if (*comma == '"' || *comma == '\'') {
          quoted = true;
          quote = *comma;
        } else if (*comma == ',') {
          break;
        }
      }
      while (arg < comma && (*arg == ' ' || *arg == '\t')) arg++;
      while (comma > arg && (comma[-1] == ' ' || comma[-1] == '\t'))
        comma--;
      if (comma == arg) {
        rpxSetError(e->error, "%s: empty event handler argument", e->path);
        return false;
      }
      if (arg_count++ && !rpxBufAdd(e->helpers, ", ")) return false;
      if (!rpxParseHandlerArg(e->helpers, arg, (size_t)(comma - arg),
                              in_repeat, "item", "idx", "count",
                              e->error, e->path)) {
        rpxSetError(e->error, "%s: unsupported event handler argument",
                    e->path);
        return false;
      }
      arg = comma < end ? comma + 1 : end;
    }
  }
  return rpxBufAdd(e->helpers, ")\n}\n");
}

static bool rpxHasAttrPrefix(const RpxNode *node, const char *prefix) {
  size_t n = strlen(prefix);
  for (size_t i = 0; i < node->attr_count; i++)
    if (!strncmp(node->attrs[i].name, prefix, n)) return true;
  return false;
}

static bool rpxValidateAttrs(RpxNode *node, const char *path, char **error) {
  if (node->kind == RPX_INCLUDE) {
    for (size_t i = 0; i < node->attr_count; i++) {
      if (strcmp(node->attrs[i].name, "src")) {
        rpxSetError(error, "%s: <include> only supports src", path);
        return false;
      }
    }
    return true;
  }
  if (rpxHasAttrPrefix(node, "on:")) {
    for (size_t i = 0; i < node->attr_count; i++) {
      if (!strncmp(node->attrs[i].name, "on:", 3)) {
        for (const char *p = node->attrs[i].value; *p; p++) {
          if (!strncmp(p, "{{{", 3)) {
            rpxSetError(error, "%s: event handlers cannot contain template expressions", path);
            return false;
          }
        }
      }
    }
  }
  for (size_t i = 0; i < node->child_count; i++)
    if (!rpxValidateAttrs(node->children[i], path, error)) return false;
  return true;
}

static bool rpxEmitTemplate(RpxBuf *out, const RpxFile *file, RpxNode *root,
                            const RpxFiles *files, char **error) {
  RpxBuf body = {0}, helpers = {0};
  RpxEmit emit = {.out = &body,
                  .helpers = &helpers,
                  .function_name = file->name,
                  .next_id = 0,
                  .next_handler = 0,
                  .path = file->path,
                  .files = files,
                  .error = error};
  if (!rpxBufPrintf(&body,
                    "\n%s(root, scope) {\n"
                    "  %s_render(root, scope, null, 0, 0)\n"
                    "}\n\n"
                    "%s_render(root, scope, item, idx, count) {\n",
                    file->name, file->name, file->name))
    goto fail;
  for (size_t i = 0; i < root->child_count; i++)
    if (!rpxEmitNode(&emit, root->children[i], "root", false, "item", "idx",
                     "count", 1))
      goto fail;
  if (!rpxBufAdd(&body, "}\n") ||
      !rpxBufAddN(out, helpers.data ? helpers.data : "", helpers.len) ||
      !rpxBufAddN(out, body.data ? body.data : "", body.len))
    goto fail;
  free(helpers.data);
  free(body.data);
  return true;
fail:
  if ((helpers.failed || body.failed || out->failed) && error && !*error)
    rpxSetError(error, "%s: out of memory while generating template",
                file->path);
  free(helpers.data);
  free(body.data);
  return false;
}

static bool rpxReadFile(const char *path, char **data, size_t *len,
                        char **error) {
  FILE *fp = fopen(path, "rb");
  if (!fp) {
    rpxSetError(error, "%s: cannot open template", path);
    return false;
  }
  if (fseek(fp, 0, SEEK_END) != 0) {
    fclose(fp);
    rpxSetError(error, "%s: cannot seek template", path);
    return false;
  }
  long size = ftell(fp);
  if (size < 0 || (unsigned long)size > SIZE_MAX - 1) {
    fclose(fp);
    rpxSetError(error, "%s: invalid template size", path);
    return false;
  }
  rewind(fp);
  char *buf = malloc((size_t)size + 1);
  if (!buf) {
    fclose(fp);
    rpxSetError(error, "%s: out of memory", path);
    return false;
  }
  size_t got = fread(buf, 1, (size_t)size, fp);
  bool read_ok = got == (size_t)size;
  bool close_ok = fclose(fp) == 0;
  bool ok = read_ok && close_ok;
  if (!ok) {
    free(buf);
    rpxSetError(error, "%s: failed to read template", path);
    return false;
  }
  buf[got] = '\0';
  *data = buf;
  *len = got;
  return true;
}

static char *rpxFunctionName(const char *relative) {
  RpxBuf name = {0};
  if (!rpxBufAdd(&name, "rpx_")) return NULL;
  size_t n = strlen(relative);
  if (n >= 4 && !strcmp(relative + n - 4, ".rpx")) n -= 4;
  for (size_t i = 0; i < n; i++) {
    char c = relative[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '_') {
      if (!rpxBufAddN(&name, &c, 1)) goto fail;
    } else if (c == '/' || c == '\\' || c == '-' || c == '.') {
      if (!rpxBufAdd(&name, "_")) goto fail;
    } else {
      goto fail;
    }
  }
  return name.data;
fail:
  free(name.data);
  return NULL;
}

static bool rpxFilesAdd(RpxFiles *files, const char *path,
                        const char *relative) {
  if (files->count == files->cap) {
    size_t cap = files->cap ? files->cap * 2 : 8;
    if (cap < files->cap || cap > SIZE_MAX / sizeof(*files->items))
      return false;
    RpxFile *items = realloc(files->items, cap * sizeof(*items));
    if (!items) return false;
    files->items = items;
    files->cap = cap;
  }
  RpxFile file = {strdup(path), strdup(relative), rpxFunctionName(relative)};
  if (!file.path || !file.relative || !file.name) {
    free(file.path);
    free(file.relative);
    free(file.name);
    return false;
  }
  for (size_t i = 0; i < files->count; i++) {
    if (!strcmp(files->items[i].name, file.name)) {
      rpxSetError(files->error,
                  "template names '%s' and '%s' produce the same Rupa function",
                  files->items[i].relative, relative);
      free(file.path);
      free(file.relative);
      free(file.name);
      return false;
    }
  }
  files->items[files->count++] = file;
  return true;
}

static int rpxFileCompare(const void *a, const void *b) {
  const RpxFile *left = a;
  const RpxFile *right = b;
  return strcmp(left->relative, right->relative);
}

static bool rpxScanDir(RpxFiles *files, const char *base, const char *dir,
                       const char *relative, unsigned int depth) {
  if (depth > 32) {
    rpxSetError(files->error, "%s: template directory nesting is too deep", dir);
    return false;
  }
  DIR *d = opendir(dir);
  if (!d) {
    rpxSetError(files->error, "%s: cannot read template directory", dir);
    return false;
  }
  bool ok = true;
  struct dirent *entry;
  while (ok && (entry = readdir(d)) != NULL) {
    if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
    char path[PATH_MAX], rel[PATH_MAX];
    int pn = snprintf(path, sizeof(path), "%s/%s", dir, entry->d_name);
    int rn = relative[0]
                 ? snprintf(rel, sizeof(rel), "%s/%s", relative, entry->d_name)
                 : snprintf(rel, sizeof(rel), "%s", entry->d_name);
    if (pn < 0 || (size_t)pn >= sizeof(path) ||
        rn < 0 || (size_t)rn >= sizeof(rel)) {
      rpxSetError(files->error, "%s: template path is too long", dir);
      ok = false;
      break;
    }
    struct stat st;
    if (lstat(path, &st) != 0) {
      rpxSetError(files->error, "%s: cannot inspect template path", path);
      ok = false;
      break;
    }
    if (S_ISDIR(st.st_mode)) {
      ok = rpxScanDir(files, base, path, rel, depth + 1);
    } else if (S_ISREG(st.st_mode)) {
      size_t n = strlen(rel);
      if (n >= 4 && !strcmp(rel + n - 4, ".rpx"))
        ok = rpxFilesAdd(files, path, rel);
    }
  }
  closedir(d);
  (void)base;
  return ok;
}

static void rpxFilesFree(RpxFiles *files) {
  for (size_t i = 0; i < files->count; i++) {
    free(files->items[i].path);
    free(files->items[i].relative);
    free(files->items[i].name);
  }
  free(files->items);
}

char *wasmRpxExpandSource(const char *projectRoot,
                          const WasmRpxEventMarker *markers,
                          size_t markerCount, char **errorMessage) {
  if (errorMessage) *errorMessage = NULL;
  if (!projectRoot || !*projectRoot) {
    rpxSetError(errorMessage, "WASM template expansion requires a project root");
    return NULL;
  }
  char view_dir[PATH_MAX];
  int n = snprintf(view_dir, sizeof(view_dir), "%s/res/view", projectRoot);
  if (n < 0 || (size_t)n >= sizeof(view_dir)) {
    rpxSetError(errorMessage, "%s: template path is too long", projectRoot);
    return NULL;
  }
  struct stat st;
  if (stat(view_dir, &st) != 0) {
    if (errno == ENOENT) {
      char *empty = calloc(1, 1);
      if (!empty) rpxSetError(errorMessage, "out of memory");
      return empty;
    }
    rpxSetError(errorMessage, "%s: cannot inspect template directory",
                view_dir);
    return NULL;
  }
  if (!S_ISDIR(st.st_mode)) {
    rpxSetError(errorMessage, "%s: expected a directory", view_dir);
    return NULL;
  }

  RpxFiles files = {.error = errorMessage,
                    .markers = markers,
                    .marker_count = markerCount};
  if (!rpxScanDir(&files, projectRoot, view_dir, "", 0)) {
    rpxFilesFree(&files);
    return NULL;
  }
  if (files.count > 1)
    qsort(files.items, files.count, sizeof(*files.items), rpxFileCompare);

  RpxBuf out = {0};
  bool ok = true;
  for (size_t i = 0; ok && i < files.count; i++) {
    char *data = NULL;
    size_t len = 0;
    RpxNode *root = NULL;
    if (!rpxReadFile(files.items[i].path, &data, &len, errorMessage)) {
      ok = false;
      break;
    }
    if (memchr(data, '\0', len)) {
      rpxSetError(errorMessage, "%s: NUL byte in template",
                  files.items[i].path);
      free(data);
      ok = false;
      break;
    }
    root = rpxParse(data, len, files.items[i].path, errorMessage);
    if (!root || !rpxValidateAttrs(root, files.items[i].path, errorMessage) ||
        !rpxEmitTemplate(&out, &files.items[i], root, &files, errorMessage))
      ok = false;
    rpxNodeFree(root);
    free(data);
  }
  rpxFilesFree(&files);
  if (!ok || out.failed) {
    if (out.failed) rpxSetError(errorMessage, "out of memory expanding WASM templates");
    free(out.data);
    return NULL;
  }
  if (!out.data) {
    out.data = calloc(1, 1);
    if (!out.data) rpxSetError(errorMessage, "out of memory");
  }
  return out.data;
}
