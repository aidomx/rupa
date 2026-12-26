#include <rupa.h>

/* Cari operator range `..` pada level teratas di dalam literal array.
 * Lexer memecah `..` menjadi dua token DOT (agar path impor `../x` tidak
 * berubah), jadi parser menggabungkannya di sini. Mengembalikan indeks
 * DOT pertama, atau -1 bila tidak ada. */
static int findRangeDot(Token *t, int a, int b, int *secondOut, bool *hasComma) {
  int depth = 0;
  *secondOut = -1;
  *hasComma = false;
  for (int i = a; i < b; i++) {
    TokenType q = t->data[i].type;
    if (q == LPAREN || q == LBLOCK || q == LBRACE) {
      depth++;
      continue;
    }
    if (q == RPAREN || q == RBLOCK || q == RBRACE) {
      if (depth > 0) depth--;
      continue;
    }
    if (depth != 0) continue;
    if (q == COMMA) {
      *hasComma = true;
      continue;
    }
    if (q != DOT) continue;
    int j = i + 1;
    while (j < b && grammarIsWhitespace(t, j)) j++;
    if (j < b && t->data[j].type == DOT) {
      *secondOut = j;
      return i;
    }
  }
  return -1;
}

int grammarParseArrayLiteral(Request *r, int a, int b) {
  Token *t = r->tokens;
  int c = grammarMatchClose(t, a, b, LBLOCK, RBLOCK);

  if (c != b - 1) return GRAMMAR_NO_MATCH;

  /* `[start..end]` = gula sintaks untuk `range(start, end)`; keduanya
   * menghasilkan AST call yang sama sehingga method seperti `.sum()`
   * berjalan identik. */
  int dot2 = -1;
  bool hasComma = false;
  int dot1 = findRangeDot(t, a + 1, c, &dot2, &hasComma);
  if (dot1 >= 0) {
    if (hasComma) return -1;
    int startId = grammarParseExpr(r, a + 1, dot1);
    int endId = grammarParseExpr(r, dot2 + 1, c);
    if (startId < 0 || endId < 0) return -1;
    int callee = createId(r->node, "range");
    if (callee < 0) return -1;
    int *args = gcmall(sizeof(int) * 2);
    if (!args) return -1;
    args[0] = startId;
    args[1] = endId;
    return createCall(r->node, callee, args, 2);
  }

  int *es = NULL, n = grammarParseArgs(r, a + 1, c, &es);

  return createArray(r->node, es, n);
}
