#include <rupa.h>

#include "format_object.h"
#include "format_scan.h"
#include "format_space.h"

/*
 * Source normalization for the formatter.
 *
 * This file only handles rules that cannot safely be delegated to the AST
 * serializer when source-based formatting is active:
 *
 *   - indentation
 *   - maximum consecutive empty lines
 *   - empty block collapsing
 *   - object literal collapse
 *   - object literal inline spacing
 *
 * Scanning helpers live in format_scan.c, object canonicalization in
 * format_object.c; the public API is declared in lib/formatter/formatter.h.
 */

/* ========================================================================== */
/* Delimiter indentation state                                                */
/* ========================================================================== */

#define FMT_DELIM_MAX 1024

/*
 * Multi-delimiter lines (`[{`, `} else {`) hanya menambah SATU level
 * indentasi. Setiap delimiter mencatat baris pembukanya; level dihitung dari
 * kelompok baris pembuka yang masih aktif, bukan dari jumlah delimiter.
 */
typedef struct {
  char kind[FMT_DELIM_MAX];
  int line[FMT_DELIM_MAX];
  int count;
  int level;
  int brackets;
} FmtIndentState;

static void fmtIndentOpen(FmtIndentState *s, char kind, int line) {
  if (s->count >= FMT_DELIM_MAX) return;
  if (s->count == 0 || s->line[s->count - 1] != line) s->level++;
  s->kind[s->count] = kind;
  s->line[s->count] = line;
  s->count++;
  if (kind == '[') s->brackets++;
}

static void fmtIndentClose(FmtIndentState *s, char kind) {
  char openKind = kind == '}' ? '{' : '[';
  if (s->count == 0 || s->kind[s->count - 1] != openKind) return;
  int openLine = s->line[--s->count];
  if (s->count == 0 || s->line[s->count - 1] != openLine) s->level--;
  if (kind == ']' && s->brackets > 0) s->brackets--;
}

/* ========================================================================== */
/* Source compliance                                                          */
/* ========================================================================== */

/*
 * Apakah baris [start, end) berakhir dengan `:` pembuka body (colon-form)?
 * Komentar ekor baris diabaikan supaya `x = 1 // catatan:` tidak dianggap
 * header.
 */
static bool fmtLineEndsWithColon(const char *s, size_t start, size_t end) {
  size_t codeEnd = end;
  bool str = false;
  bool esc = false;
  char quote = 0;

  for (size_t i = start; i < end; i++) {
    char ch = s[i];
    char nx = (i + 1 < end) ? s[i + 1] : 0;

    if (str) {
      if (esc)
        esc = false;
      else if (ch == '\\')
        esc = true;
      else if (ch == quote)
        str = false;
      continue;
    }

    if (ch == '"' || ch == '\'') {
      str = true;
      quote = ch;
      continue;
    }

    if (ch == '#' || (ch == '/' && (nx == '/' || nx == '*'))) {
      codeEnd = i;
      break;
    }
  }

  while (codeEnd > start && isspace((unsigned char)s[codeEnd - 1]))
    codeEnd--;

  return codeEnd > start && s[codeEnd - 1] == ':';
}

bool fmtSourceConfigCompliant(const char *src, size_t len, const FormatterConfig *c) {
  if (!src || !c) return true;

  FmtIndentState indent = {0};
  int lineNo = 0;
  int colonIndent[FMT_DELIM_MAX];
  int colonCount = 0;
  int emptyRun = 0;
  bool inString = false;
  char quote = 0;
  bool escape = false;
  bool lineComment = false;
  bool blockComment = false;
  int lineStart = 0;

  /*
   * Check indentation and empty-line rules.
   */
  for (size_t i = 0; i <= len; i++) {
    char ch = i < len ? src[i] : '\n';
    char nx = (i + 1 < len) ? src[i + 1] : 0;

    if (lineComment) {
      if (ch == '\n')
        lineComment = false;
      else
        continue;
    }

    if (blockComment) {
      if (ch == '*' && nx == '/') {
        blockComment = false;
        i++;
      }
      continue;
    }

    if (inString) {
      if (escape)
        escape = false;
      else if (ch == '\\')
        escape = true;
      else if (ch == quote)
        inString = false;
      continue;
    }

    if (ch == '"' || ch == '\'') {
      inString = true;
      quote = ch;
      continue;
    }

    if (ch == '#') {
      lineComment = true;
      continue;
    }

    if (ch == '/' && nx == '/') {
      lineComment = true;
      i++;
      continue;
    }

    if (ch == '/' && nx == '*') {
      blockComment = true;
      i++;
      continue;
    }

    if (ch == '\n' || i == len) {
      int p = lineStart;

      while (p < (int)i && (src[p] == ' ' || src[p] == '\t' || src[p] == '\r')) {
        p++;
      }

      bool blank = p >= (int)i;
      int origIndent = p - lineStart;

      if (blank) {
        emptyRun++;
        if (emptyRun > c->maxEmpty) return false;
      } else {
        emptyRun = 0;

        /* Block `:` indentasi selesai saat baris kembali ke kolom <= header. */
        while (colonCount > 0 && origIndent <= colonIndent[colonCount - 1]) colonCount--;

        int expectedDepth = indent.level + colonCount;

        if (src[p] == '}' || src[p] == ']') {
          expectedDepth = expectedDepth > 0 ? expectedDepth - 1 : 0;
        }

        int spaces = p - lineStart;

        if (spaces != expectedDepth * c->indentWidth) return false;
      }

      if (!blank && indent.brackets == 0 &&
          fmtLineEndsWithColon(src, (size_t)lineStart, i)) {
        if (colonCount < FMT_DELIM_MAX) colonIndent[colonCount++] = origIndent;
      }
      lineStart = (int)i + 1;
      lineNo++;
      continue;
    }

    if (ch == '{' || ch == '[') {
      fmtIndentOpen(&indent, ch, lineNo);
    } else if (ch == '}' || ch == ']') {
      fmtIndentClose(&indent, ch);
    }
  }

  if (len == 0 || src[len - 1] != '\n') return false;

  /*
   * Inspect brace pairs for object-literal and empty-block rules.
   */
  for (size_t i = 0; i < len; i++) {
    if (src[i] != '{') continue;

    size_t close = 0;

    if (!fmtFindMatchingBrace(src, len, i, &close)) continue;

    bool object = fmtBraceIsObject(src, len, i, close);
    bool multiline = fmtObjectHasNewline(src, i, close);

    /*
     * Empty block/object handling.
     */
    if (fmtObjectIsEmpty(src, i, close)) {
      if (multiline && !c->keepEmptyBlock) return false;

      i = close;
      continue;
    }

    if (object) {
      /*
       * A multiline object with collapse enabled must collapse when its
       * canonical inline representation fits the configured limit.
       */
      if (multiline && c->objectCollapse && !fmtObjectHasComment(src, len, i, close)) {
        size_t inlineLen = 0;
        char *inlineObject = fmtObjectInlineSource(src, len, i, close, c, &inlineLen);

        if (!inlineObject) return false;

        bool fits = c->objectLimit <= 0 || (int)inlineLen <= c->objectLimit;

        free(inlineObject);

        if (fits) return false;
      }

      /*
       * Inline object must already have the canonical object spacing.
       *
       * Only compare the object itself. Spacing outside the object belongs
       * to its containing expression and is handled elsewhere.
       */
      if (!multiline) {
        size_t canonicalLen = 0;
        char *canonical = fmtObjectInlineSource(src, len, i, close, c, &canonicalLen);

        if (!canonical) return false;

        size_t sourceObjectLen = close - i + 1;

        bool same =
            canonicalLen == sourceObjectLen && memcmp(canonical, src + i, sourceObjectLen) == 0;

        free(canonical);

        if (!same) return false;
      }
    }

    i = close;
  }

  /*
   * Spasi antar-token (operator, koma) juga bagian dari kontrak
   * formatter: sumber yang indentasinya sudah rapi tapi masih menulis
   * `x=1` tetap harus diformat.
   */
  size_t spacedLen = 0;
  char *spaced = fmtNormalizeSpaces(src, len, &spacedLen);

  if (!spaced) return true;

  bool spacedSame = spacedLen == len && memcmp(spaced, src, len) == 0;

  free(spaced);

  if (!spacedSame) return false;

  return true;
}

/* ========================================================================== */
/* Full source normalization                                                  */
/* ========================================================================== */

char *fmtNormalizeSource(const char *src, size_t len, const FormatterConfig *c, size_t *outLen) {
  if (!src || !c || !outLen) return NULL;

  size_t normalizedLen = 0;

  char *work = fmtCollapseObjects(src, len, c, &normalizedLen);

  if (!work) return NULL;

  size_t cap = normalizedLen + normalizedLen / 4 + 256;

  if (cap < 256) cap = 256;

  char *out = malloc(cap);

  if (!out) {
    free(work);
    return NULL;
  }

  size_t w = 0;

  FmtIndentState indent = {0};
  int lineNo = 0;
  int emptyRun = 0;

  bool str = false;
  bool esc = false;
  bool lineComment = false;
  bool blockComment = false;
  int colonIndent[FMT_DELIM_MAX];
  int colonCount = 0;

  char quote = 0;

  size_t line = 0;

  while (line < normalizedLen) {
    size_t end = line;

    while (end < normalizedLen && work[end] != '\n')
      end++;

    size_t p = line;

    while (p < end && (work[p] == ' ' || work[p] == '\t' || work[p] == '\r')) {
      p++;
    }

    bool blank = p == end;
    bool lineInsideBlockComment = blockComment;

    if (blank) {
      if (emptyRun < c->maxEmpty) {
        if (w + 1 >= cap) {
          cap *= 2;
          char *tmp = realloc(out, cap);
          if (!tmp) {
            free(out);
            free(work);
            return NULL;
          }
          out = tmp;
        }

        out[w++] = '\n';
        emptyRun++;
      }

      line = end + (end < normalizedLen ? 1 : 0);
      lineNo++;
      continue;
    }

    emptyRun = 0;

    /*
     * Body colon-form (`for x < 3:` / `if x:`) mengindentasi body-nya.
     * Satu header bisa punya satu statement di baris yang sama atau block
     * indentasi beberapa baris; block berakhir saat baris kembali ke kolom
     * <= header. Bracket multi-baris (`[...]`) ikut menambah satu level
     * indentasi; beberapa delimiter pada baris yang sama hanya dihitung
     * satu level.
     */
    int origIndent = (int)(p - line);
    while (colonCount > 0 && origIndent <= colonIndent[colonCount - 1]) colonCount--;
    int expected = indent.level + colonCount;

    if (work[p] == '}' || work[p] == ']') expected = expected > 0 ? expected - 1 : 0;

    if (lineInsideBlockComment) expected = -1;

    if (expected >= 0) {
      size_t count = (size_t)expected * (size_t)c->indentWidth;

      if (w + count + 1 >= cap) {
        while (w + count + 1 >= cap)
          cap *= 2;

        char *tmp = realloc(out, cap);

        if (!tmp) {
          free(out);
          free(work);
          return NULL;
        }

        out = tmp;
      }

      for (size_t k = 0; k < count; k++)
        out[w++] = ' ';
    } else {
      /*
       * Preserve indentation for continuation lines which are not governed
       * by block indentation.
       */
      size_t lead = p - line;

      if (w + lead + 1 >= cap) {
        while (w + lead + 1 >= cap)
          cap *= 2;

        char *tmp = realloc(out, cap);

        if (!tmp) {
          free(out);
          free(work);
          return NULL;
        }

        out = tmp;
      }

      memcpy(out + w, work + line, lead);
      w += lead;
    }

    size_t contentLen = end - p;

    if (w + contentLen + 2 >= cap) {
      while (w + contentLen + 2 >= cap)
        cap *= 2;

      char *tmp = realloc(out, cap);

      if (!tmp) {
        free(out);
        free(work);
        return NULL;
      }

      out = tmp;
    }

    memcpy(out + w, work + p, contentLen);
    w += contentLen;

    if (end < normalizedLen) out[w++] = '\n';

    /*
     * Update lexical state from the original normalized line.
     */
    for (size_t i = line; i < end; i++) {
      char ch = work[i];
      char nx = (i + 1 < end) ? work[i + 1] : 0;

      if (lineComment) continue;

      if (blockComment) {
        if (ch == '*' && nx == '/') {
          blockComment = false;
          i++;
        }
        continue;
      }

      if (str) {
        if (esc)
          esc = false;
        else if (ch == '\\')
          esc = true;
        else if (ch == quote)
          str = false;

        continue;
      }

      if (ch == '"' || ch == '\'') {
        str = true;
        quote = ch;
        continue;
      }

      if (ch == '#') {
        lineComment = true;
        continue;
      }

      if (ch == '/' && nx == '/') {
        lineComment = true;
        i++;
        continue;
      }

      if (ch == '/' && nx == '*') {
        blockComment = true;
        i++;
        continue;
      }

      if (ch == '{' || ch == '[') {
        fmtIndentOpen(&indent, ch, lineNo);
      } else if (ch == '}' || ch == ']') {
        fmtIndentClose(&indent, ch);
      }
    }

    lineComment = false;

    /*
     * Deteksi header colon-form untuk baris berikutnya. Baris continuation
     * di dalam `[...]` dan isi blok komentar tidak dihitung.
     */
    if (indent.brackets == 0 && !lineInsideBlockComment &&
        fmtLineEndsWithColon(work, line, end)) {
      if (colonCount < FMT_DELIM_MAX) colonIndent[colonCount++] = origIndent;
    }

    line = end + (end < normalizedLen ? 1 : 0);
    lineNo++;
  }

  free(work);

  /*
   * Formatter output always ends with exactly one final newline.
   */
  if (w == 0 || out[w - 1] != '\n') {
    if (w + 1 >= cap) {
      cap++;
      char *tmp = realloc(out, cap);

      if (!tmp) {
        free(out);
        return NULL;
      }

      out = tmp;
    }

    out[w++] = '\n';
  }

  out[w] = '\0';

  /*
   * Pass terakhir: spasi antar-token (`x=1` → `x = 1`, `f(a,b)` →
   * `f(a, b)`, `for j=i;` → `for j = i;`).
   */
  size_t spacedLen = 0;
  char *spaced = fmtNormalizeSpaces(out, w, &spacedLen);

  free(out);

  if (!spaced) return NULL;

  *outLen = spacedLen;

  return spaced;
}
