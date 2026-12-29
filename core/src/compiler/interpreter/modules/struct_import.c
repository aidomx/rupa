#include <rupa.h>
/* setelah rupa.h: guard-nya bergantung RUPA_PACKAGE_H */
#include "module.h"

/* struct_import.c — `import:struct AType from ./a`.
 *
 * Struct bukan nilai runtime: yang diimpor adalah deklarasi TYPE dari file
 * sumber. Unit ini me-resolve file, mem-parse AST-nya, lalu mendaftarkan
 * struct ke analyzer + env tanpa mengeksekusi file itu sebagai module.
 *
 * Import biasa (`import AType from ./a`) untuk struct ditolak dengan pesan
 * yang menunjuk ke bentuk `import:struct` (lihat dispatch.c).
 */

/* Parse file menjadi Node tanpa eksekusi. NULL bila gagal. Dipakai
 * import:struct dan import:enum. */
Node *modParseFileAst(const char *path) {
  if (!path) return NULL;
  State *state = createGlobalState(10, false);
  if (!state || !state->buffer) return NULL;
  clearReplState(state->repl);
  clearInput(state->input);
  clearStateToken(state->tokens);
  clearStateContext(state->context);
  state->size = 0;
  if (!readfile(path, state->buffer)) return NULL;
  addToHistory(state);
  addToInput(state);
  lexer(state);
  Token *tokens = state->tokens;
  Flags *flags = state->input->flags;
  if (!tokens || tokens->length == 0 || (flags && flags->isWaiting)) return NULL;
  Request request = createRequest(tokens, 10);
  Node *node = processGenerate(&request);
  if (!node || node->length <= 0) return NULL;
  return node;
}

int modAstProgramRoot(Node *node) {
  if (!node) return -1;
  for (int i = 0; i < node->length; i++)
    if (node->ast[i].type == NODE_PROGRAM) return i;
  return -1;
}

static const char *structDeclName(Node *node, const AstNode *a) {
  if (!node || !a || a->type != NODE_STRUCT_DECL) return NULL;
  int id = a->asStruct.name;
  if (id < 0 || id >= node->length) return NULL;
  AstNode *n = &node->ast[id];
  if (n->type == NODE_IDENTIFIER) return n->identifier.name;
  if (n->type == NODE_LITERAL_ID) return n->string.value;
  return NULL;
}

static bool structFileHasDecl(Node *node, int root, const char *name) {
  if (!node || !name || root < 0 || root >= node->length) return false;
  AstNode *prog = &node->ast[root];
  if (prog->type != NODE_PROGRAM) return false;
  for (AstDeclaration *d = prog->program.declarations; d; d = d->next) {
    int id = d->nodeId;
    if (id < 0 || id >= node->length) continue;
    const char *n = structDeclName(node, &node->ast[id]);
    if (n && !strcmp(n, name)) return true;
  }
  return false;
}

/* Apakah file `source` mendeklarasikan struct bernama `name`? Dipakai
 * import biasa untuk menolak struct dengan pesan yang tepat. */
bool modSourceHasStruct(const char *source, const char *name) {
  if (!source || !name) return false;
  char *path = modResolveFullPath(source);
  if (!path) return false;
  Node *node = modParseFileAst(path);
  free(path);
  if (!node) return false;
  return structFileHasDecl(node, modAstProgramRoot(node), name);
}

/* Daftarkan semua struct top-level file sumber (bukan hanya yang diminta)
 * supaya field yang merujuk struct lain di file yang sama ikut dikenal. */
static void structRegisterFileTypes(Node *node, int root, RuntimeEnv *env) {
  if (!node || root < 0 || root >= node->length) return;
  AstNode *prog = &node->ast[root];
  if (prog->type != NODE_PROGRAM) return;
  for (AstDeclaration *d = prog->program.declarations; d; d = d->next) {
    int id = d->nodeId;
    if (id < 0 || id >= node->length) continue;
    AstNode *a = &node->ast[id];
    const char *name = structDeclName(node, a);
    if (!name) continue;
    if (env) semDeclare(env, name, "struct");
    struct StructField *fields = NULL;
    int count = structExtractFields(node, a->asStruct.body, &fields);
    analyzerDeclareStruct(name, fields, count);
  }
}

InterpreterResult interpretStructImport(Node *n, int id, RuntimeEnv *e, Error *x) {
  if (!n || id < 0 || id >= n->length) return resultNormal(valueNull());
  AstMod *mod = &n->ast[id].mod;
  int line = n->ast[id].line, row = n->ast[id].row;
  const char *source = mod->source;
  if (!source || !*source) {
    if (x)
      addError(x, (ErrorInfo){.code = "ImportError",
                              .message = "import:struct needs a source, e.g. "
                                         "`import:struct AType from ./a`",
                              .line = line,
                              .row = row,
                              .type = ERR});
    return resultFlow(FLOW_ERROR, valueNull());
  }

  char *path = modResolveFullPath(source);
  Node *node = path ? modParseFileAst(path) : NULL;
  free(path);
  if (!node) {
    if (x) {
      static char message[MAX_MESSAGE_LENGTH];
      snprintf(message, sizeof(message),
               "Cannot import struct from '%s' — file not found or failed to parse", source);
      addError(x, (ErrorInfo){.code = "ImportError",
                              .message = message,
                              .line = line,
                              .row = row,
                              .type = ERR});
    }
    return resultFlow(FLOW_ERROR, valueNull());
  }

  int root = modAstProgramRoot(node);
  structRegisterFileTypes(node, root, e);

  bool failed = false;
  for (int i = 0; i < mod->entryCount; i++) {
    AstModEntry *en = &mod->entries[i];
    if (!en->name) continue;
    if (!structFileHasDecl(node, root, en->name)) {
      if (x) {
        static char message[MAX_MESSAGE_LENGTH];
        snprintf(message, sizeof(message), "'%s' is not a struct in '%s'", en->name, source);
        addError(x, (ErrorInfo){.code = "ImportError",
                                .message = message,
                                .line = line,
                                .row = row,
                                .type = ERR});
      }
      failed = true;
      continue;
    }
    const char *bindName = en->key ? en->key : en->name;
    if (e) semDeclare(e, bindName, "struct");
  }
  return failed ? resultFlow(FLOW_ERROR, valueNull()) : resultNormal(valueNull());
}
