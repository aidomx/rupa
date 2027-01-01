#include <rupa.h>

/* Operator pembanding paling atas pada node kondisi loop (`<`, `<=`, `>`, `>=`),
 * atau NULL bila kondisinya bukan perbandingan (mis. `for x`). */
static const char *loopCondOp(Request *r, int cond) {
  if (!r->node || cond < 0 || cond >= r->node->length)
    return NULL;
  AstNode *n = &r->node->ast[cond];
  if (n->type != NODE_BINARY || !n->binary.op)
    return NULL;
  return n->binary.op;
}

/* Arah loop tidak bisa diganggu gugat: `for` selalu maju (hanya `<`/`<=`),
 * `rev` selalu mundur (hanya `>`/`>=`). Kondisi dengan arah berlawanan
 * dilaporkan sebagai SyntaxError, bukan diam-diam dibalik. */
static bool loopDirectionOk(const char *kind, const char *op) {
  if (!op)
    return true;
  if (!strcmp(kind, "for"))
    return strcmp(op, ">") && strcmp(op, ">=");
  if (!strcmp(kind, "rev"))
    return strcmp(op, "<") && strcmp(op, "<=");
  return true;
}

static int loopDirectionError(Request *r, Token *t, int a, const char *kind,
                             const char *op) {
  char message[256];
  if (!strcmp(kind, "for"))
    snprintf(message, sizeof(message),
             "'for' counts up: use '<' or '<=' instead of '%s' (use 'rev' to count down)",
             op);
  else
    snprintf(message, sizeof(message),
             "'rev' counts down: use '>' or '>=' instead of '%s' (use 'for' to count up)",
             op);
  if (r->error)
    addSourceError(r->error, "SyntaxError", message, t->data[a].line, t->data[a].row,
                   ERR_SYNTAX);
  return GRAMMAR_ERROR;
}

static bool loopIsCompareOp(const char *op) {
  return op && (!strcmp(op, "<") || !strcmp(op, "<=") ||
                !strcmp(op, ">") || !strcmp(op, ">="));
}

/* Shorthand loop memakai nama counter internal unik. Referensi `i` di body
 * di-rename ke nama itu, sehingga shorthand bersifat scoped: nested
 * `for len(...)` tidak saling menimpa counter `i` milik loop luar. */
static const char *loopIdentName(const AstNode *n) {
  if (!n) return NULL;
  if (n->type == NODE_IDENTIFIER) return n->identifier.name;
  if (n->type == NODE_LITERAL_ID) return n->string.value;
  return NULL;
}

static int loopRenameRefs(Request *r, int id, const char *from, const char *to,
                          int depth);

static int *loopRenameList(Request *r, const int *in, int len, const char *from,
                           const char *to, int depth, bool *changed) {
  if (!in || len <= 0) return NULL;
  int *out = gcmall(sizeof(int) * (size_t)len);
  if (!out) return NULL;
  for (int k = 0; k < len; k++) {
    out[k] = loopRenameRefs(r, in[k], from, to, depth + 1);
    if (out[k] != in[k]) *changed = true;
  }
  return out;
}

static bool loopParamShadows(Node *node, const int *params, int len,
                             const char *name) {
  if (!node || !params || !name) return false;
  for (int k = 0; k < len; k++) {
    if (params[k] < 0 || params[k] >= node->length) continue;
    const char *pn = loopIdentName(&node->ast[params[k]]);
    if (pn && !strcmp(pn, name)) return true;
  }
  return false;
}

static int loopRenameRefs(Request *r, int id, const char *from, const char *to,
                          int depth) {
  if (!r || !r->node || id < 0 || id >= r->node->length || depth > 512)
    return id;
  AstNode *orig = &r->node->ast[id];
  const char *iname = loopIdentName(orig);
  if (iname) {
    if (strcmp(iname, from)) return id;
    int nid = createId(r->node, to);
    if (nid < 0) return id;
    r->node->ast[nid].line = orig->line;
    r->node->ast[nid].row = orig->row;
    return nid;
  }

  bool changed = false;
  AstNode out = *orig;
  switch (orig->type) {
  case NODE_BLOCK: {
    int *items = loopRenameList(r, orig->block.statements, orig->block.length,
                                from, to, depth, &changed);
    if (changed) out.block.statements = items;
    break;
  }
  case NODE_ASSIGN: {
    out.assign.target = loopRenameRefs(r, orig->assign.target, from, to, depth + 1);
    out.assign.value = loopRenameRefs(r, orig->assign.value, from, to, depth + 1);
    changed = out.assign.target != orig->assign.target ||
              out.assign.value != orig->assign.value;
    break;
  }
  case NODE_CONDITIONAL_ASSIGN: {
    out.conditionalAssign.target =
        loopRenameRefs(r, orig->conditionalAssign.target, from, to, depth + 1);
    out.conditionalAssign.value =
        loopRenameRefs(r, orig->conditionalAssign.value, from, to, depth + 1);
    changed = out.conditionalAssign.target != orig->conditionalAssign.target ||
              out.conditionalAssign.value != orig->conditionalAssign.value;
    break;
  }
  case NODE_ANNOTATION: {
    out.annotation.name = loopRenameRefs(r, orig->annotation.name, from, to, depth + 1);
    out.annotation.value = loopRenameRefs(r, orig->annotation.value, from, to, depth + 1);
    changed = out.annotation.name != orig->annotation.name ||
              out.annotation.value != orig->annotation.value;
    break;
  }
  case NODE_DESTRUCTURE: {
    out.asDestructure.value =
        loopRenameRefs(r, orig->asDestructure.value, from, to, depth + 1);
    changed = out.asDestructure.value != orig->asDestructure.value;
    break;
  }
  case NODE_RETURN: {
    out.asReturn.expression =
        loopRenameRefs(r, orig->asReturn.expression, from, to, depth + 1);
    changed = out.asReturn.expression != orig->asReturn.expression;
    break;
  }
  case NODE_PRINT: {
    int *items = loopRenameList(r, orig->print.args, orig->print.length,
                                from, to, depth, &changed);
    if (changed) out.print.args = items;
    break;
  }
  case NODE_IF: {
    out.asIf.condition = loopRenameRefs(r, orig->asIf.condition, from, to, depth + 1);
    out.asIf.thenBlock = loopRenameRefs(r, orig->asIf.thenBlock, from, to, depth + 1);
    out.asIf.elseBlock = loopRenameRefs(r, orig->asIf.elseBlock, from, to, depth + 1);
    changed = out.asIf.condition != orig->asIf.condition ||
              out.asIf.thenBlock != orig->asIf.thenBlock ||
              out.asIf.elseBlock != orig->asIf.elseBlock;
    break;
  }
  case NODE_TRY: {
    out.asTry.body = loopRenameRefs(r, orig->asTry.body, from, to, depth + 1);
    bool shadow = orig->asTry.errorVar && !strcmp(orig->asTry.errorVar, from);
    if (!shadow)
      out.asTry.handler = loopRenameRefs(r, orig->asTry.handler, from, to, depth + 1);
    changed = out.asTry.body != orig->asTry.body ||
              out.asTry.handler != orig->asTry.handler;
    break;
  }
  case NODE_LOOP: {
    out.loop.init = loopRenameRefs(r, orig->loop.init, from, to, depth + 1);
    out.loop.condition = loopRenameRefs(r, orig->loop.condition, from, to, depth + 1);
    out.loop.step = loopRenameRefs(r, orig->loop.step, from, to, depth + 1);
    bool shadow = (orig->loop.iterName && !strcmp(orig->loop.iterName, from)) ||
                  (orig->loop.iterIndexName && !strcmp(orig->loop.iterIndexName, from));
    if (!shadow)
      out.loop.body = loopRenameRefs(r, orig->loop.body, from, to, depth + 1);
    changed = out.loop.init != orig->loop.init ||
              out.loop.condition != orig->loop.condition ||
              out.loop.step != orig->loop.step ||
              out.loop.body != orig->loop.body;
    break;
  }
  case NODE_CASE: {
    out.asCase.subject = loopRenameRefs(r, orig->asCase.subject, from, to, depth + 1);
    for (int k = 0; k < orig->asCase.length; k++) {
      int nb = loopRenameRefs(r, orig->asCase.entries[k].body, from, to, depth + 1);
      if (nb != orig->asCase.entries[k].body) {
        if (!changed) out.asCase.entries = gcmall(sizeof(struct AstCaseEntry) * (size_t)orig->asCase.length);
        if (out.asCase.entries)
          memcpy(out.asCase.entries, orig->asCase.entries, sizeof(struct AstCaseEntry) * (size_t)orig->asCase.length);
        out.asCase.entries[k].body = nb;
        changed = true;
      }
    }
    changed = changed || out.asCase.subject != orig->asCase.subject;
    break;
  }
  case NODE_FUNCTION_DECL: {
    if (!loopParamShadows(r->node, orig->function.params, orig->function.paramLength, from)) {
      out.function.body =
          loopRenameRefs(r, orig->function.body, from, to, depth + 1);
      changed = out.function.body != orig->function.body;
    }
    break;
  }
  case NODE_MARKER: {
    out.asClass.body = loopRenameRefs(r, orig->asClass.body, from, to, depth + 1);
    changed = out.asClass.body != orig->asClass.body;
    break;
  }
  case NODE_CALL: {
    out.call.callee = loopRenameRefs(r, orig->call.callee, from, to, depth + 1);
    int *items = loopRenameList(r, orig->call.args, orig->call.length,
                                from, to, depth, &changed);
    if (changed) out.call.args = items;
    changed = changed || out.call.callee != orig->call.callee;
    break;
  }
  case NODE_ARRAY: {
    int *items = loopRenameList(r, orig->array.elements, orig->array.length,
                                from, to, depth, &changed);
    if (changed) out.array.elements = items;
    break;
  }
  case NODE_OBJECT: {
    for (int k = 0; k < orig->object.length; k++) {
      int nv = loopRenameRefs(r, orig->object.entries[k].value, from, to, depth + 1);
      if (nv != orig->object.entries[k].value) {
        if (!changed)
          out.object.entries = gcmall(sizeof(struct AstObjectEntry) * (size_t)orig->object.length);
        if (out.object.entries)
          memcpy(out.object.entries, orig->object.entries,
                 sizeof(struct AstObjectEntry) * (size_t)orig->object.length);
        out.object.entries[k].value = nv;
        changed = true;
      }
    }
    break;
  }
  case NODE_MEMBER: {
    out.member.object =
        loopRenameRefs(r, orig->member.object, from, to, depth + 1);
    changed = out.member.object != orig->member.object;
    break;
  }
  case NODE_SUBSCRIPT: {
    out.subscript.posId =
        loopRenameRefs(r, orig->subscript.posId, from, to, depth + 1);
    out.subscript.index =
        loopRenameRefs(r, orig->subscript.index, from, to, depth + 1);
    changed = out.subscript.posId != orig->subscript.posId ||
              out.subscript.index != orig->subscript.index;
    break;
  }
  case NODE_BINARY: {
    out.binary.left = loopRenameRefs(r, orig->binary.left, from, to, depth + 1);
    out.binary.right = loopRenameRefs(r, orig->binary.right, from, to, depth + 1);
    changed = out.binary.left != orig->binary.left ||
              out.binary.right != orig->binary.right;
    break;
  }
  case NODE_UPDATE: {
    out.update.target = loopRenameRefs(r, orig->update.target, from, to, depth + 1);
    out.update.value = loopRenameRefs(r, orig->update.value, from, to, depth + 1);
    changed = out.update.target != orig->update.target ||
              out.update.value != orig->update.value;
    break;
  }
  case NODE_MEMBER_ASSIGN: {
    out.memberAssign.target =
        loopRenameRefs(r, orig->memberAssign.target, from, to, depth + 1);
    out.memberAssign.value =
        loopRenameRefs(r, orig->memberAssign.value, from, to, depth + 1);
    changed = out.memberAssign.target != orig->memberAssign.target ||
              out.memberAssign.value != orig->memberAssign.value;
    break;
  }
  case NODE_ASYNC: {
    out.async.request = loopRenameRefs(r, orig->async.request, from, to, depth + 1);
    out.async.handler = loopRenameRefs(r, orig->async.handler, from, to, depth + 1);
    out.async.timeout = loopRenameRefs(r, orig->async.timeout, from, to, depth + 1);
    out.async.loaderId = loopRenameRefs(r, orig->async.loaderId, from, to, depth + 1);
    out.async.timeoutId = loopRenameRefs(r, orig->async.timeoutId, from, to, depth + 1);
    changed = out.async.request != orig->async.request ||
              out.async.handler != orig->async.handler ||
              out.async.timeout != orig->async.timeout ||
              out.async.loaderId != orig->async.loaderId ||
              out.async.timeoutId != orig->async.timeoutId;
    break;
  }
  case NODE_AWAIT: {
    out.await.expression =
        loopRenameRefs(r, orig->await.expression, from, to, depth + 1);
    out.await.loader = loopRenameRefs(r, orig->await.loader, from, to, depth + 1);
    out.await.timeout = loopRenameRefs(r, orig->await.timeout, from, to, depth + 1);
    changed = out.await.expression != orig->await.expression ||
              out.await.loader != orig->await.loader ||
              out.await.timeout != orig->await.timeout;
    break;
  }
  case NODE_STRING_INTERP: {
    int *items = loopRenameList(r, orig->stringInterp.parts, orig->stringInterp.length,
                                from, to, depth, &changed);
    if (changed) out.stringInterp.parts = items;
    break;
  }
  case NODE_THEN: {
    out.then.condition = loopRenameRefs(r, orig->then.condition, from, to, depth + 1);
    out.then.result = loopRenameRefs(r, orig->then.result, from, to, depth + 1);
    changed = out.then.condition != orig->then.condition ||
              out.then.result != orig->then.result;
    break;
  }
  case NODE_FALLBACK: {
    out.fallback.primary =
        loopRenameRefs(r, orig->fallback.primary, from, to, depth + 1);
    out.fallback.fallback =
        loopRenameRefs(r, orig->fallback.fallback, from, to, depth + 1);
    changed = out.fallback.primary != orig->fallback.primary ||
              out.fallback.fallback != orig->fallback.fallback;
    break;
  }
  case NODE_YIELD: {
    out.asYield.expression =
        loopRenameRefs(r, orig->asYield.expression, from, to, depth + 1);
    changed = out.asYield.expression != orig->asYield.expression;
    break;
  }
  default:
    return id;
  }
  if (!changed) return id;
  return createAst(r->node, out);
}

/* `for <expr>` / `rev <expr>` — singkatan loop counter `i` (scoped):
 *   for len(arr) -> for __rupa_loop_N = 0; __rupa_loop_N < len(arr)
 *   rev 3        -> rev __rupa_loop_N = 3; __rupa_loop_N > 0
 * Referensi `i` di body di-rename ke counter internal supaya nested
 * shorthand tidak saling menimpa. Node dibangun di sini agar semua
 * backend memakai loop init yang sama. */
static int buildCountExprLoop(Request *r, const char *kind, int bound, int body) {
  char hidden[48];
  snprintf(hidden, sizeof(hidden), "__rupa_loop_%d", r->loopCounter++);
  if (body >= 0)
    body = loopRenameRefs(r, body, "i", hidden, 0);
  int name = createId(r->node, hidden);
  int zero = createNumber(r->node, 0);
  if (name < 0 || zero < 0 || bound < 0) return GRAMMAR_NO_MATCH;

  DataToken op = {.value = !strcmp(kind, "for") ? "<" : ">",
                  .type = !strcmp(kind, "for") ? LESS_THAN : GREATER_THAN};
  int init = createAssignment(r->node, name, -1, !strcmp(kind, "for") ? zero : bound);
  int cond = createBinary(r->node, &op, name, !strcmp(kind, "for") ? bound : zero);
  if (init < 0 || cond < 0) return GRAMMAR_NO_MATCH;
  return createLoopInit(r->node, kind, init, cond, -1, body);
}

static int buildCountLoop(Request *r, const char *kind, long long count, int body) {
  int bound = createNumber(r->node, count);
  if (bound < 0) return GRAMMAR_NO_MATCH;
  return buildCountExprLoop(r, kind, bound, body);
}

int grammarParseLoop(Request *r, int a, int b, int limit, int *pos) {
  Token *t = r->tokens;
  const char *k = t->data[a].value;

  if (strcmp(k, "for") && strcmp(k, "rev") && strcmp(k, "while"))
    return GRAMMAR_NO_MATCH;

  /* for-of berpasangan: `for k, v of chars` / `rev k, v of chars`.
   * `of` bukan keyword, jadi token-nya IDENTIFIER bernilai "of".
   * Binding kedua (setelah `,`) datang sebagai LITERAL_ID karena lexer
   * memperlakukannya sebagai posisi value; terima keduanya. */
  if ((!strcmp(k, "for") || !strcmp(k, "rev")) && a + 5 < b &&
      (t->data[a + 1].type == IDENTIFIER ||
       t->data[a + 1].type == LITERAL_ID) &&
      t->data[a + 2].type == COMMA &&
      (t->data[a + 3].type == IDENTIFIER ||
       t->data[a + 3].type == LITERAL_ID) &&
      t->data[a + 4].type == IDENTIFIER && t->data[a + 4].value &&
      !strcmp(t->data[a + 4].value, "of")) {
    int sep = b;
    for (int i = a + 5; i < b; i++)
      if (t->data[i].type == COLON || t->data[i].type == LBRACE) {
        sep = i;
        break;
      }
    if (sep > a + 5) {
      int iterable = grammarParseExpr(r, a + 5, sep);
      if (iterable >= 0 && iterable != GRAMMAR_NO_MATCH) {
        int bs = (sep < b && t->data[sep].type == COLON) ? sep + 1 : sep;
        int next = b;
        int body = grammarParseKeywordBody(r, bs, limit, &next);
        *pos = next;
        return createLoopInPair(r->node, t->data[a + 1].value, t->data[a + 3].value,
                                iterable, !strcmp(k, "rev"), body);
      }
    }
    return GRAMMAR_NO_MATCH;
  }

  /* for-in: `for c in chars: ...` / `for c in chars { ... }`.
   * `in` bukan keyword, jadi token-nya IDENTIFIER bernilai "in".
   * Binding = identifier pertama, iterable = ekspresi setelah `in`
   * (dipisah `:` atau `{` seperti loop lain). */
  if (!strcmp(k, "for") && a + 2 < b &&
      t->data[a + 1].type == IDENTIFIER &&
      t->data[a + 2].type == IDENTIFIER && t->data[a + 2].value &&
      !strcmp(t->data[a + 2].value, "in")) {
    int sep = b;
    for (int i = a + 3; i < b; i++)
      if (t->data[i].type == COLON || t->data[i].type == LBRACE) {
        sep = i;
        break;
      }
    if (sep > a + 3) {
      int iterable = grammarParseExpr(r, a + 3, sep);
      if (iterable >= 0 && iterable != GRAMMAR_NO_MATCH) {
        int bs = (sep < b && t->data[sep].type == COLON) ? sep + 1 : sep;
        int next = b;
        int body = grammarParseKeywordBody(r, bs, limit, &next);
        *pos = next;
        return createLoopIn(r->node, t->data[a + 1].value, iterable, body);
      }
    }
    return GRAMMAR_NO_MATCH;
  }

  /* Shorthand jumlah literal: `for 3 { ... }` / `rev 3 { ... }`.
   * Ekspresi bound lain ditangani jalur shorthand di akhir parser loop. */
  if ((!strcmp(k, "for") || !strcmp(k, "rev")) && a + 1 < b &&
      t->data[a + 1].type == NUMBER) {
    int sep = -1;
    for (int i = a + 2; i < b; i++) {
      if (grammarIsWhitespace(t, i)) continue;
      if (t->data[i].type == COLON || t->data[i].type == LBRACE) sep = i;
      break;
    }
    if (sep > 0) {
      int bs = (t->data[sep].type == COLON) ? sep + 1 : sep;
      int next = b;
      int body = grammarParseKeywordBody(r, bs, limit, &next);
      *pos = next;
      long long count = t->data[a + 1].value ? strtoll(t->data[a + 1].value, NULL, 10) : 0;
      return buildCountLoop(r, k, count, body);
    }
  }

  /* Infinite loop: `for _: ...` / `for _ { ... }` dan pasangannya
   * `rev _: ...` / `rev _ { ... }`. Wildcard `_` bukan variable; loop
   * berjalan tanpa kondisi sampai `break`/`return` (atau batas runtime).
   * untuk `for` dan `rev`. */
  if ((!strcmp(k, "for") || !strcmp(k, "rev")) && a + 1 < b &&
      t->data[a + 1].value && !strcmp(t->data[a + 1].value, "_")) {
    int sep = -1;
    for (int i = a + 2; i < b; i++) {
      if (grammarIsWhitespace(t, i)) continue;
      if (t->data[i].type == COLON || t->data[i].type == LBRACE)
        sep = i;
      break;
    }
    if (sep > 0) {
      int bs = (t->data[sep].type == COLON) ? sep + 1 : sep;
      int next = b;
      int body = grammarParseKeywordBody(r, bs, limit, &next);
      *pos = next;
      return createLoop(r->node, k, -1, body);
    }
  }

  /* old_loop/mixed (design/next_loop.txt): `for i=0; i < 10: ...` /
   * `rev i=10; i > 0 { ... }` — header berisi `init; cond` dipisah
   * SEMICOLON. Increment/decrement diurus sistem (for maju, rev
   * mundur) — tidak ada bagian ketiga. Hanya `for`/`rev`: `while`
   * tidak punya header bersemi, jadi jangan telan `;` milik loop lain. */
  int semi = -1;
  if (!strcmp(k, "for") || !strcmp(k, "rev")) {
    int paren = 0, bracket = 0;
    for (int i = a + 1; i < b; i++) {
      TokenType q = t->data[i].type;
      if (q == LPAREN)
        paren++;
      else if (q == RPAREN && paren > 0)
        paren--;
      else if (q == LBLOCK)
        bracket++;
      else if (q == RBLOCK && bracket > 0)
        bracket--;
      else if (paren || bracket)
        continue;
      else if (q == SEMICOLON) {
        semi = i;
        break;
      } else if (q == LBRACE || q == COLON)
        break; /* header sudah habis — `;` berikutnya milik body */
    }
  }

  if (semi > a + 1 && semi < b) {
    int sep = b;
    for (int i = semi + 1; i < b; i++)
      if (t->data[i].type == COLON || t->data[i].type == LBRACE) {
        sep = i;
        break;
      }
    if (sep > semi + 1) {
      /* Init diparse sebagai statement assignment sungguhan
       * (NODE_ASSIGN — sama dengan `i = 0` statement biasa), bukan
       * expression: `=` di Rupa bukan expression, jadi grammarParseExpr
       * akan menghasilkan Binary("=") yang tidak menulis variable. */
      /* Segmen ketiga opsional: `; i += 2` — step tiap iterasi,
       * GANTI increment/decrement bawaan (+1/-1). `;` penutup gaya C
       * (`i += 2; {`) diabaikan. */
      int semi2 = -1;
      for (int i = semi + 1; i < sep; i++)
        if (t->data[i].type == SEMICOLON) {
          semi2 = i;
          break;
        }
      int condEnd = semi2 > 0 ? semi2 : sep;
      int step = -1;
      if (semi2 > 0) {
        int s0 = semi2 + 1, s1 = sep;
        while (s1 > s0 &&
               (t->data[s1 - 1].type == SEMICOLON || grammarIsWhitespace(t, s1 - 1)))
          s1--;
        if (s1 > s0) {
          int stmp = s0;
          step = grammarParseAssignment(r, s0, s1, &stmp);
          /* Step compound (`i += 2`, `i -= 1`, ...) bukan assignment polos:
           * coba grammarParseUpdate sebelum menyerah. Tanpa ini, seluruh
           * header `for` gagal dan error yang keluar `unexpected token 'for'`. */
          if (step == GRAMMAR_NO_MATCH) {
            int utmp = s0;
            step = grammarParseUpdate(r, s0, s1, &utmp);
          }
          if (step < 0 || step == GRAMMAR_NO_MATCH)
            return GRAMMAR_NO_MATCH;
        }
      }
      int ptmp = semi;
      int init = grammarParseAssignment(r, a + 1, semi, &ptmp);
      int cond = grammarParseExpr(r, semi + 1, condEnd);
      if (init < 0 || init == GRAMMAR_NO_MATCH || cond < 0)
        return GRAMMAR_NO_MATCH;
      if (!loopDirectionOk(k, loopCondOp(r, cond)))
        return loopDirectionError(r, t, a, k, loopCondOp(r, cond));
      int bs = (sep < b && t->data[sep].type == COLON) ? sep + 1 : sep;
      int next = b;
      int body = grammarParseKeywordBody(r, bs, limit, &next);
      *pos = next;
      return createLoopInit(r->node, k, init, cond, step, body);
    }
    /* `init;` tanpa cond → biarkan jalur umum (semicolon bukan bagian
     * header loop yang sah di sini). */
  }

  int sep = b;
  for (int i = a + 1; i < b; i++)
    if (t->data[i].type == COLON || t->data[i].type == LBRACE) {
      sep = i;
      break;
    }
  int c = grammarParseExpr(r, a + 1, sep);
  if (c >= 0 && !loopDirectionOk(k, loopCondOp(r, c)))
    return loopDirectionError(r, t, a, k, loopCondOp(r, c));
  int bs = (sep < b && t->data[sep].type == COLON) ? sep + 1 : sep;
  int next = b;
  int body = grammarParseKeywordBody(r, bs, limit, &next);
  *pos = next;
  AstNode *cn = (c >= 0 && c < r->node->length) ? &r->node->ast[c] : NULL;
  if ((!strcmp(k, "for") || !strcmp(k, "rev")) && cn &&
      cn->type != NODE_IDENTIFIER && cn->type != NODE_LITERAL_ID &&
      !(cn->type == NODE_BINARY && loopIsCompareOp(cn->binary.op)))
    return buildCountExprLoop(r, k, c, body);
  return createLoop(r->node, k, c, body);
}
