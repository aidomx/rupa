#include <rupa.h>

int grammarParseStruct(Request *r, int a, int b, int limit, int *pos) {
  (void)b;
  Token *t = r->tokens;

  /* `pub Name { ... }` — struct yang boleh dipakai lintas module lewat
   * `import:struct Name from ...`. Prefix `pub` hanya penanda; deklarasi
   * type tetap compile-time, tidak menjadi nilai runtime. */
  int i = a;
  if (i < limit && t->data[i].type == KEYWORD && t->data[i].value &&
      !strcmp(t->data[i].value, "pub"))
    i++;

  // Name { } => struct/blueprint
  if (t->data[i].type != IDENTIFIER || i + 1 >= limit ||
      t->data[i + 1].type != LBRACE)
    return GRAMMAR_NO_MATCH;

  int close = grammarMatchClose(t, i + 1, limit, LBRACE, RBRACE);
  if (close < 0)
    return GRAMMAR_NO_MATCH;

  int name = parseAtom(r, &t->data[i]);
  int body = grammarParseBlock(r, i + 1, close);
  *pos = close + 1;
  return createStructDecl(r->node, name, body);
}
