#include <rupa.h>

static int findNewStart(History *h, int start, int end) {
  if (!h) return 0;

  int currentStart = start;
  for (int i = start; i < end; i++) {
    if (i < h->size - 1 && h->entries[i + 1]) currentStart = i + 1;
  }

  return currentStart;
}

/* inputReserve — pastikan content muat `need` byte (termasuk NUL).
 * contentCapacity tidak direset oleh clearInput agar state yang dipakai
 * ulang tidak mengalokasikan ulang dari nol. */
bool inputReserve(Input *input, size_t need) {
  if (!input || need == 0)
    return false;
  if (input->content && need <= (size_t)input->contentCapacity)
    return true;
  if (need > (size_t)INT_MAX)
    return false;

  size_t cap = input->content && input->contentCapacity > 0
                   ? (size_t)input->contentCapacity
                   : (size_t)MAX_BUFFER_SIZE;
  while (cap < need) {
    if (cap > (size_t)INT_MAX / 2) {
      cap = need;
      break;
    }
    cap *= 2;
  }

  char *grown = gcrealloc(input->content, cap);
  if (!grown)
    return false;

  input->content = grown;
  input->contentCapacity = (int)cap;
  return true;
}

Input *addToInput(State *state) {
  if (!state) return NULL;

  History *h = state->history;
  Input *input = state->input;

  // re-start by newline
  int start = findNewStart(h, 0, state->size);
  for (int i = start; i < state->size; i++) {
    char *buffer = h->entries[i];
    size_t len = strlen(buffer);

    if (!inputReserve(input, (size_t)input->length + len + 2)) {
      fprintf(stderr, "Input is too large.\n");
      return NULL;
    }

    memcpy(input->content + input->length, buffer, len);
    input->length += len;

    // add newline
    if (input->length > 0 && input->content[input->length - 1] != '\n')
      input->content[input->length++] = '\n';
  }

  // endof string
  if (input->length == 0) return NULL;
  input->content[input->length] = '\0';

  return input;
}

/* Token menyimpan line (1-based) dan row (1-based kolom). Ubah ke offset
 * absolut byte untuk addSourceErrorAt. */
static int inputSourcePos(const char *source, int line, int row) {
  if (!source) return 0;
  if (line < 1) line = 1;
  if (row < 1) row = 1;
  int l = 1, p = 0;
  while (source[p] && l < line) {
    if (source[p] == '\n') l++;
    p++;
  }
  return p + row - 1;
}

/* Offset delimiter pembuka terakhir yang belum tertutup, atau -1. */
static int inputLastUnmatchedOpen(Token *tokens, const char *source) {
  if (!tokens || !tokens->data) return -1;
  int stackPos[1024];
  unsigned char stackType[1024];
  int depth = 0;
  for (int i = 0; i < tokens->length; i++) {
    TokenType t = tokens->data[i].type;
    if (t == LBRACE || t == LBLOCK || t == LPAREN) {
      if (depth < 1024) {
        stackPos[depth] = inputSourcePos(source, tokens->data[i].line, tokens->data[i].row);
        stackType[depth] = (unsigned char)t;
        depth++;
      }
    } else if (t == RBRACE || t == RBLOCK || t == RPAREN) {
      TokenType want = (t == RBRACE) ? LBRACE : (t == RBLOCK) ? LBLOCK : LPAREN;
      if (depth > 0 && stackType[depth - 1] == (unsigned char)want) depth--;
    }
  }
  return depth > 0 ? stackPos[depth - 1] : -1;
}

int processInput(State *state) {
  if (!state) return 0;

  if (state->isRepl) printf("\n");
  ReplState *repl = state->repl;
  Buffer *buffer = repl->buffer;

  if (buffer->length == 0 || isblank(*buffer->value)) return 0;

  if (strcmp(buffer->value, ".help") == 0) {
    help(true);
    return 0;
  }

  if (strcmp(buffer->value, ".clear") == 0) {
    clearScreen();
    welcomeMessage();
    repl->editor->lineNumber = 0;
    /*clearInput(state->input);*/
    /*clearReplState(repl);*/
    /*clearStateToken(state->tokens);*/
    return 0;
  }

  if (strcmp(buffer->value, ".exit") == 0) {
    state->isRepl = false;
    clearInput(state->input);
    clearReplState(repl);
    clearStateToken(state->tokens);
    return 0;
  }

  if (buffer->value[0] == '.') return 0;

  setIndent(repl);
  // Jika gagal menyimpan pada history hentikan
  if (!addToHistory(state)) return 0;
  // Hentikan jika transfer history pada input besar
  // mengalami kegagalan saat proses transmisi
  if (!addToInput(state)) return 0;

  lexer(state);

  Flags *flags = state->input->flags;
  Token *tokens = state->tokens;
  int status = 0;

  if (!flags->isWaiting && (tokens && tokens->length > 0)) {
    status = generateAst(tokens);
    /* Statement complete — clear tokens so next line starts fresh.
     * Safe for both REPL multiline and file mode: file calls
     * processInput once with the whole program, REPL calls it
     * per-line. */
    clearStateToken(state->tokens);
  }

  /* Input tidak lengkap (kurung/brace/string terbuka) pada seluruh-buffer
   * non-REPL (`rupa -`, `-e`): laporkan error, jangan diam lalu sukses. */
  if (flags->isWaiting && !state->isRepl &&
      (!state->error || state->error->size == 0)) {
    int pos = inputLastUnmatchedOpen(tokens, state->input->content);
    if (pos < 0) pos = state->input->length > 0 ? state->input->length - 1 : 0;
    addSourceErrorAt(state->error, "LexerError", "incomplete or invalid input",
                     state->input->content, pos, ERR_UNEXPECTED_EOF);
  }

  /* LexerError (token tak sah, mis. `#` non-hex) = fatal di jalur
   * -e/REPL juga. Cek SETELAH blok atas: lexer yang gagal me-rollback
   * tokens jadi kosong sehingga blok terlewati — tanpa ini error
   * ditelan dan exit diam-diam sukses. Print + reset size = pola
   * repl_input.c agar error tak ter-reprint stale antar baris. */
  if (state->error && state->error->size > 0) {
    printErrors(state->error);
    state->error->size = 0;
    status = 1;
  }

  resetFlags(flags);
  return status;
}
