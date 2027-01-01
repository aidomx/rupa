#include <rupa.h>

int grammarParseBlock(Request *r, int open, int close) {
  int *ids = NULL, n = 0, p = open + 1;
  while (p < close) {
    while (p < close && grammarIsWhitespace(r->tokens, p))
      p++;
    if (p >= close)
      break;
    int id = grammarParseStatement(r, &p, close);
    if (id >= 0)
      grammarPushId(&ids, &n, id);
    else
      p++;
  }
  int blockId = createBlock(r->node, ids, n);
  /* Simpan line token penutup '}' di .row NODE_BLOCK. Node block mewarisi
   * .line token pembuka '{', jadi formatter (fmtNodeEndLine) tidak bisa
   * tahu baris akhir block empty `{}\n}` tanpa info ini — dipakai untuk
   * preservasi blank line antar member class/struct. .row NODE_BLOCK
   * tidak dibaca di unit lain. */
  if (blockId >= 0 && close >= 0 && close < r->tokens->length)
    r->node->ast[blockId].row = r->tokens->data[close].line;
  return blockId;
}

/* Indentasi awal baris header yang memiliki token `colon`: mundur ke
 * NEWLINE/SEMICOLON terdekat, lalu ambil kolom token pertama. Baris
 * kontinuasi header (operator di akhir baris) ikut satu logical line. */
static int colonHeaderIndent(Token *t, int colon) {
  /* Header = token di baris sumber yang sama dengan `:`. Tidak bergantung pada
   * token NEWLINE: di dalam block `{ ... }` NEWLINE bisa tidak ada, sehingga
   * pencarian mundur dulu melewati `if` dan berhenti di `while` (bug sys_fs_db). */
  int line = t->data[colon].line;
  int i = colon;
  while (i > 0) {
    TokenType q = t->data[i - 1].type;
    if (q == NEWLINE || q == SEMICOLON || q == LBRACE) break;
    if (t->data[i - 1].line != line) break;
    i--;
  }
  while (i < colon && grammarIsWhitespace(t, i)) i++;
  if (i >= t->length) return 1;
  return t->data[i].row;
}

/* Body `:` bentuk block indentasi: semua statement yang kolom awalnya lebih
 * dalam dari header sampai ada baris yang kembali ke kolom <= header. */
static int grammarParseIndentedBlock(Request *r, int start, int limit, int headerIndent,
                                    int *next) {
  Token *t = r->tokens;
  int *ids = NULL, n = 0;
  int p = start;
  while (p < limit) {
    while (p < limit && grammarIsWhitespace(t, p)) p++;
    if (p >= limit || isToken(t, p, ENDOF)) break;
    if (t->data[p].row <= headerIndent) break;
    int before = p;
    int id = grammarParseStatement(r, &p, limit);
    if (id >= 0)
      grammarPushId(&ids, &n, id);
    else if (p <= before)
      p++;
  }
  if (next) *next = p;
  return createBlock(r->node, ids, n);
}

/* Build a keyword body. A ':' body may be one statement on the same line,
 * a '{}' block, or an indented block on following lines. A '{...}' body owns
 * the complete brace range. This prevents the next top-level statement from
 * being accidentally absorbed as part of a single-line body. */
int grammarParseKeywordBody(Request *r, int bodyStart, int limit, int *next) {
  Token *t = r->tokens;
  int originalStart = bodyStart;
  while (bodyStart < limit && grammarIsWhitespace(t, bodyStart))
    bodyStart++;
  if (next)
    *next = bodyStart;
  if (bodyStart >= limit)
    return -1;

  if (t->data[bodyStart].type == LBRACE) {
    int c = grammarMatchClose(t, bodyStart, limit, LBRACE, RBRACE);
    if (c < 0)
      return -1;
    if (next)
      *next = c + 1;
    return grammarParseBlock(r, bodyStart, c);
  }

  /* `:` diikuti baris baru: bila token berikutnya lebih menjorok dari
   * header, parse sebagai block indentasi. `:` yang langsung diikuti
   * statement di baris yang sama tetap jalur satu statement di bawah. */
  {
    int colon = originalStart - 1;
    while (colon >= 0 && grammarIsWhitespace(t, colon)) colon--;
    if (colon >= 0 && t->data[colon].type == COLON &&
        t->data[bodyStart].line != t->data[colon].line) {
      int headerIndent = colonHeaderIndent(t, colon);
      if (!isToken(t, bodyStart, ENDOF) && t->data[bodyStart].row > headerIndent) {
        int nextPos = bodyStart;
        int block = grammarParseIndentedBlock(r, bodyStart, limit, headerIndent, &nextPos);
        if (block >= 0) {
          if (next) *next = nextPos;
          return block;
        }
      }
    }
  }

  int end = grammarLineEnd(t, bodyStart);
  if (end > limit)
    end = limit;
  end = grammarCloseLineSpan(t, bodyStart, end, limit);

  /* Some smart-lexer constructs keep a brace handler on one token line even
   * though the original source contains physical newlines. For a ':' body,
   * an elseif/else at the same nesting level is therefore also a reliable
   * hard boundary. */
  if (end == limit) {
    int paren = 0, bracket = 0, brace = 0;
    for (int i = bodyStart; i < limit; i++) {
      TokenType q = t->data[i].type;
      if (q == LPAREN)
        paren++;
      else if (q == RPAREN && paren > 0)
        paren--;
      else if (q == LBLOCK)
        bracket++;
      else if (q == RBLOCK && bracket > 0)
        bracket--;
      else if (q == LBRACE)
        brace++;
      else if (q == RBRACE && brace > 0)
        brace--;
      else if (q == KEYWORD && paren == 0 && bracket == 0 && brace == 0 &&
               (!strcmp(t->data[i].value, "else if") ||
                !strcmp(t->data[i].value, "else"))) {
        end = i;
        break;
      }
    }
  }

  int p = bodyStart, id = grammarParseStatement(r, &p, end);
  if (id < 0)
    return -1;
  if (next)
    *next = end;
  return createBlock(r->node, &id, 1);
}
