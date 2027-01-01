#include <rupa.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "prompt/client_segment.h"

typedef struct {
  int startLine;
  int endLine;
  int firstTok;
  int lastTok;
  bool marker;
  bool import;
  bool handler;
  bool consumed;
  char *name;
  char *chunk;
} TokChunk;

static char *csStrdup(const char *s) {
  if (!s) return NULL;
  size_t n = strlen(s) + 1;
  char *p = malloc(n);
  if (p) memcpy(p, s, n);
  return p;
}

static char *csDupRange(const char *s, size_t n) {
  char *out = malloc(n + 1);
  if (!out) return NULL;
  memcpy(out, s, n);
  out[n] = 0;
  return out;
}

static bool csParseEventMarker(const char *chunk, char **eventOut,
                               char **targetOut, bool *cssOut) {
  if (eventOut) *eventOut = NULL;
  if (targetOut) *targetOut = NULL;
  if (cssOut) *cssOut = false;
  if (!chunk || !eventOut || !targetOut || !cssOut) return false;

  const char *p = chunk;
  while (*p == 32 || *p == 9) p++;
  if (*p++ != 64) return false;
  const char *eventStart = p;
  while (*p && *p != 58 && *p != 10 && *p != 13) p++;
  if (*p != 58 || (size_t)(p - eventStart) <= 2 ||
      eventStart[0] != 111 || eventStart[1] != 110)
    return false;
  const char *eventEnd = p;
  while (eventEnd > eventStart &&
         (eventEnd[-1] == 32 || eventEnd[-1] == 9))
    eventEnd--;
  char *event = csDupRange(eventStart + 2, (size_t)(eventEnd - eventStart - 2));
  if (!event || !event[0]) {
    free(event);
    return false;
  }

  p++;
  while (*p == 32 || *p == 9) p++;
  const char *targetStart = p;
  const char *targetEnd = p;
  bool css = false;
  if (*p == 34 || *p == 39) {
    char quote = *p++;
    targetStart = p;
    while (*p && *p != quote && *p != 10 && *p != 13) p++;
    if (*p != quote) {
      free(event);
      return false;
    }
    targetEnd = p;
    css = true;
  } else {
    while (*p && *p != 10 && *p != 13 && *p != 32 && *p != 9) p++;
    targetEnd = p;
  }
  if (targetEnd == targetStart) {
    free(event);
    return false;
  }
  char *target = csDupRange(targetStart, (size_t)(targetEnd - targetStart));
  if (!target) {
    free(event);
    return false;
  }
  *eventOut = event;
  *targetOut = target;
  *cssOut = css;
  return true;
}

static bool csAddEventMarker(ClientSegmentList *list, const char *event,
                             const char *target, const char *handler, bool css) {
  if (!list || !event || !target || !handler) return false;
  if (list->markerCount >= list->markerCapacity) {
    int next = list->markerCapacity ? list->markerCapacity * 2 : 4;
    ClientEventMarker *grown =
        realloc(list->markers, (size_t)next * sizeof(*grown));
    if (!grown) return false;
    list->markers = grown;
    list->markerCapacity = next;
  }
  ClientEventMarker marker = {csStrdup(event), csStrdup(target),
                              csStrdup(handler), css};
  if (!marker.event || !marker.target || !marker.handler) {
    free(marker.event);
    free(marker.target);
    free(marker.handler);
    return false;
  }
  list->markers[list->markerCount++] = marker;
  return true;
}

int clientSegmentsAdd(ClientSegmentList *list, const char *path, int startLine,
                      const char *source) {
  if (!list || !source) return 1;
  if (list->count >= list->capacity) {
    int next = list->capacity ? list->capacity * 2 : 4;
    ClientSegment *grown = realloc(list->items, (size_t)next * sizeof(*grown));
    if (!grown) return 1;
    list->items = grown;
    list->capacity = next;
  }
  ClientSegment *s = &list->items[list->count];
  s->path = csStrdup(path ? path : "<client>");
  s->source = csStrdup(source);
  s->startLine = startLine > 0 ? startLine : 1;
  if (!s->path || !s->source) {
    free(s->path);
    free(s->source);
    s->path = NULL;
    s->source = NULL;
    return 1;
  }
  list->count++;
  return 0;
}

void clientSegmentsFree(ClientSegmentList *list) {
  if (!list) return;
  for (int i = 0; i < list->count; i++) {
    free(list->items[i].path);
    free(list->items[i].source);
  }
  free(list->items);
  for (int i = 0; i < list->markerCount; i++) {
    free(list->markers[i].event);
    free(list->markers[i].target);
    free(list->markers[i].handler);
  }
  free(list->markers);
  memset(list, 0, sizeof(*list));
}

static char *csReadFile(const char *path) {
  if (!path || !*path) return NULL;
  FILE *fp = fopen(path, "rb");
  if (!fp) return NULL;
  if (fseek(fp, 0, SEEK_END) != 0) {
    fclose(fp);
    return NULL;
  }
  long size = ftell(fp);
  if (size < 0) {
    fclose(fp);
    return NULL;
  }
  rewind(fp);
  char *data = malloc((size_t)size + 1);
  if (!data) {
    fclose(fp);
    return NULL;
  }
  size_t got = fread(data, 1, (size_t)size, fp);
  fclose(fp);
  data[got] = '\0';
  return data;
}

static bool csIsWordChar(char c) {
  return isalnum((unsigned char)c) || c == '_';
}

static bool csMentionsWord(const char *text, const char *word) {
  if (!text || !word || !*word) return false;
  size_t wl = strlen(word);
  for (const char *p = text; (p = strstr(p, word)) != NULL; p++) {
    bool left = (p == text) || !csIsWordChar(p[-1]);
    bool right = !csIsWordChar(p[wl]);
    if (left && right) return true;
  }
  return false;
}

static bool csImportSafeClient(const char *chunk) {
  return chunk && (strstr(chunk, "rupa.dom") != NULL ||
                   strstr(chunk, "rupa.reactive") != NULL);
}

static bool csImportUsed(const char *chunk, const char *selected) {
  if (!chunk || !selected) return false;
  size_t n = strlen(chunk);
  char *buf = malloc(n + 1);
  if (!buf) return false;
  size_t bi = 0;
  bool inPath = false;
  for (size_t i = 0; i <= n; i++) {
    char c = i < n ? chunk[i] : '\0';
    if (c == '\n' || c == '\r') c = ' ';
    if (c == '"' || c == '\'') {
      inPath = !inPath;
      c = ' ';
    }
    buf[bi++] = inPath ? ' ' : c;
  }
  buf[bi] = '\0';
  bool used = false;
  char *save = NULL;
  for (char *tok = strtok_r(buf, " \t,;{}()[]", &save); tok;
       tok = strtok_r(NULL, " \t,;{}()[]", &save)) {
    if (!strcmp(tok, "import") || !strcmp(tok, "from") || !strcmp(tok, "as") ||
        !strcmp(tok, "rupa"))
      continue;
    if (!tok[0] || isdigit((unsigned char)tok[0])) continue;
    if (csMentionsWord(selected, tok)) {
      used = true;
      break;
    }
  }
  free(buf);
  return used;
}

static char *csSliceLines(const char *src, int startLine, int endLine) {
  if (!src || startLine < 1) return csStrdup("");
  int line = 1;
  const char *start = src;
  while (*start && line < startLine) {
    if (*start == '\n') line++;
    start++;
  }
  if (!*start && line < startLine) return csStrdup("");
  const char *end = start;
  int cur = line;
  while (*end && cur <= endLine) {
    if (*end == '\n') cur++;
    end++;
  }
  size_t len = (size_t)(end - start);
  char *out = malloc(len + 1);
  if (!out) return NULL;
  memcpy(out, start, len);
  out[len] = '\0';
  return out;
}

static int csFallback(const char *path, const char *source, ClientSegmentList *out) {
  return clientSegmentsAdd(out, path, 1, source);
}

static void csChunksFree(TokChunk *chunks, int count) {
  for (int i = 0; i < count; i++) {
    free(chunks[i].name);
    free(chunks[i].chunk);
  }
  free(chunks);
}

static bool csIsWhitespaceToken(TokenType t) {
  return t == NEWLINE || t == TAB || t == COMMENT;
}

static const char *csTokenText(Node *node, Token *tokens, int idx) {
  (void)node;
  if (!tokens || idx < 0 || idx >= tokens->length) return NULL;
  return tokens->data[idx].value;
}

/* Ambil nama deklarasi top-level: token identifier pertama setelah keyword
 * pembuka (const/pub/class/struct/enum). Import tidak punya nama deklarasi. */
static const char *csChunkDeclName(Token *tokens, const TokChunk *c) {
  for (int i = c->firstTok; i <= c->lastTok; i++) {
    DataToken *d = &tokens->data[i];
    if (d->type == KEYWORD && d->value &&
        (!strcmp(d->value, "const") || !strcmp(d->value, "pub") ||
         !strcmp(d->value, "class") || !strcmp(d->value, "struct") ||
         !strcmp(d->value, "enum") || !strcmp(d->value, "export") ||
         !strcmp(d->value, "import") || !strcmp(d->value, "from")))
      continue;
    if (d->type == IDENTIFIER || d->type == LITERAL_ID) return d->value;
    return NULL;
  }
  return NULL;
}

static bool csChunkIsImport(Token *tokens, const TokChunk *c) {
  if (c->firstTok <= c->lastTok) {
    DataToken *d = &tokens->data[c->firstTok];
    if (d->type == KEYWORD && d->value && !strcmp(d->value, "import")) return true;
  }
  return false;
}

int clientSegmentsFromFile(const char *path, ClientSegmentList *out) {
  if (!out) return 1;
  char *source = csReadFile(path);
  if (!source) return 1;

  State *state = createGlobalState(1, false);
  if (!state || !state->buffer) {
    int rc = csFallback(path, source, out);
    free(source);
    return rc;
  }
  clearReplState(state->repl);
  clearInput(state->input);
  clearStateToken(state->tokens);
  clearStateContext(state->context);
  state->size = 0;
  analyzerReset();

  Buffer *buffer = state->buffer;
  size_t len = strlen(source);
  if (len > (size_t)INT_MAX - 1 || !bufferReserve(buffer, len + 1)) {
    int rc = csFallback(path, source, out);
    free(source);
    return rc;
  }
  memcpy(buffer->value, source, len);
  buffer->value[len] = '\0';
  buffer->length = (int)len;

  addToHistory(state);
  addToInput(state);
  lexer(state);

  Flags *flags = state->input->flags;
  Token *tokens = state->tokens;
  if (!tokens || tokens->length == 0 || (flags && flags->isWaiting)) {
    int rc = csFallback(path, source, out);
    free(source);
    return rc;
  }

  TokChunk *chunks = calloc((size_t)tokens->length, sizeof(*chunks));
  if (!chunks) {
    int rc = csFallback(path, source, out);
    free(source);
    return rc;
  }
  int chunkCount = 0;
  int depth = 0;
  int active = -1;
  int lastSigLine = 1;
  for (int i = 0; i < tokens->length; i++) {
    DataToken *d = &tokens->data[i];
    if (d->type == ENDOF) break;
    if (d->type == NEWLINE) {
      if (active >= 0 && depth == 0) {
        chunks[active].lastTok = i - 1;
        chunks[active].endLine = lastSigLine;
        active = -1;
      }
      continue;
    }
    if (d->type == TAB || d->type == COMMENT) continue;
    if (active < 0) {
      active = chunkCount++;
      chunks[active].startLine = d->line > 0 ? d->line : 1;
      chunks[active].firstTok = i;
    }
    chunks[active].lastTok = i;
    lastSigLine = d->line > 0 ? d->line : lastSigLine;
    if (d->type == LPAREN || d->type == LBLOCK || d->type == LBRACE) depth++;
    else if (d->type == RPAREN || d->type == RBLOCK || d->type == RBRACE) {
      if (depth > 0) depth--;
    }
  }
  if (active >= 0) {
    chunks[active].lastTok = tokens->length - 1;
    chunks[active].endLine = lastSigLine;
  }
  while (chunkCount > 0 && chunks[chunkCount - 1].firstTok > chunks[chunkCount - 1].lastTok)
    chunkCount--;

  /* Klasifikasi chunk: marker @on<event>:target dan handler = chunk
   * sesudahnya. */
  int handlerCount = 0;
  for (int i = 0; i < chunkCount; i++) {
    TokChunk *c = &chunks[i];
    c->chunk = csSliceLines(source, c->startLine, c->endLine);
    if (!c->chunk) c->chunk = csStrdup("");
    c->import = csChunkIsImport(tokens, c);
    c->name = csStrdup(csChunkDeclName(tokens, c));
    if (c->lastTok >= c->firstTok && tokens->data[c->firstTok].type == AT) {
      char *at = strchr(c->chunk, '@');
      if (at && !strncmp(at + 1, "on", 2) && strchr(at + 1, ':')) {
        c->marker = true;
        if (i + 1 < chunkCount && !chunks[i + 1].marker) {
          chunks[i + 1].handler = true;
          chunks[i + 1].consumed = true;
          handlerCount++;
          const char *handler = csChunkDeclName(tokens, &chunks[i + 1]);
          char *event = NULL, *target = NULL;
          bool css = false;
          if (handler && csParseEventMarker(c->chunk, &event, &target, &css)) {
            bool added = csAddEventMarker(out, event, target, handler, css);
            free(event);
            free(target);
            if (!added) {
              csChunksFree(chunks, chunkCount);
              free(source);
              return 1;
            }
          }
        }
      }
    }
  }

  if (handlerCount == 0) {
    csChunksFree(chunks, chunkCount);
    int rc = csFallback(path, source, out);
    free(source);
    return rc;
  }

  bool *picked = calloc((size_t)chunkCount, sizeof(*picked));
  if (!picked) {
    csChunksFree(chunks, chunkCount);
    int rc = csFallback(path, source, out);
    free(source);
    return rc;
  }

  size_t selLen = 0;
  for (int i = 0; i < chunkCount; i++)
    if (chunks[i].handler) selLen += strlen(chunks[i].chunk) + 2;
  char *selected = malloc(selLen + 1);
  if (!selected) {
    free(picked);
    csChunksFree(chunks, chunkCount);
    int rc = csFallback(path, source, out);
    free(source);
    return rc;
  }
  selected[0] = '\0';
  for (int i = 0; i < chunkCount; i++) {
    if (!chunks[i].handler) continue;
    strcat(selected, chunks[i].chunk);
    strcat(selected, "\n");
  }

  bool changed = true;
  while (changed) {
    changed = false;
    for (int i = 0; i < chunkCount; i++) {
      if (picked[i] || chunks[i].marker || chunks[i].handler) continue;
      bool take = false;
      if (chunks[i].import) {
        take = csImportSafeClient(chunks[i].chunk) &&
               csImportUsed(chunks[i].chunk, selected);
      } else if (chunks[i].name && chunks[i].name[0]) {
        take = csMentionsWord(selected, chunks[i].name);
      }
      if (!take) continue;
      size_t old = strlen(selected);
      selected = realloc(selected, old + strlen(chunks[i].chunk) + 2);
      if (!selected) break;
      strcat(selected, chunks[i].chunk);
      strcat(selected, "\n");
      picked[i] = true;
      changed = true;
    }
  }
  free(selected);

  size_t sharedLen = 0;
  int sharedLine = 0;
  for (int i = 0; i < chunkCount; i++) {
    if (!picked[i]) continue;
    if (!sharedLine) sharedLine = chunks[i].startLine;
    sharedLen += strlen(chunks[i].chunk) + 2;
  }
  if (sharedLen > 0) {
    char *shared = malloc(sharedLen + 1);
    if (shared) {
      shared[0] = '\0';
      for (int i = 0; i < chunkCount; i++) {
        if (!picked[i]) continue;
        strcat(shared, chunks[i].chunk);
        strcat(shared, "\n");
      }
      clientSegmentsAdd(out, path, sharedLine, shared);
      free(shared);
    }
  }
  for (int i = 0; i < chunkCount; i++) {
    if (!chunks[i].handler) continue;
    clientSegmentsAdd(out, path, chunks[i].startLine, chunks[i].chunk);
  }

  free(picked);
  csChunksFree(chunks, chunkCount);
  free(source);
  return out->count > 0 ? 0 : 1;
}
