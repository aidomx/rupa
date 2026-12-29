#include <rupa.h>
/* setelah rupa.h: guard-nya bergantung RUPA_PACKAGE_H */
#include "module.h"

/* enum_import.c — `import:enum EType from ./a`.
 *
 * Enum adalah nilai runtime (object berisi member + marker __enum) dan
 * juga deklarasi type. Unit ini mem-parse AST file sumber tanpa
 * mengeksekusinya, lalu membangun enum yang diminta langsung di env
 * pengimpor (interpretEnumImported): nama enum di-bind, member private
 * tidak di-bind flat, dan akses member private ditolak lewat
 * enumMemberReadable.
 *
 * Import biasa (`import EType from ./a`) untuk enum ditolak dengan pesan
 * yang menunjuk ke bentuk `import:enum` (lihat dispatch.c).
 */

static const char *enumDeclName(Node *node, const AstNode *a) {
  if (!node || !a || a->type != NODE_ENUM_DECL) return NULL;
  int id = a->asEnum.name;
  if (id < 0 || id >= node->length) return NULL;
  AstNode *n = &node->ast[id];
  if (n->type == NODE_IDENTIFIER) return n->identifier.name;
  if (n->type == NODE_LITERAL_ID) return n->string.value;
  return NULL;
}

static int enumFindDeclId(Node *node, int root, const char *name) {
  if (!node || !name || root < 0 || root >= node->length) return -1;
  AstNode *prog = &node->ast[root];
  if (prog->type != NODE_PROGRAM) return -1;
  for (AstDeclaration *d = prog->program.declarations; d; d = d->next) {
    int id = d->nodeId;
    if (id < 0 || id >= node->length) continue;
    const char *n = enumDeclName(node, &node->ast[id]);
    if (n && !strcmp(n, name)) return id;
  }
  return -1;
}

/* Apakah file `source` mendeklarasikan enum bernama `name`? Dipakai
 * import biasa untuk menolak enum dengan pesan yang tepat. */
bool modSourceHasEnum(const char *source, const char *name) {
  if (!source || !name) return false;
  char *path = modResolveFullPath(source);
  if (!path) return false;
  Node *node = modParseFileAst(path);
  free(path);
  if (!node) return false;
  return enumFindDeclId(node, modAstProgramRoot(node), name) >= 0;
}

InterpreterResult interpretEnumImport(Node *n, int id, RuntimeEnv *e, Error *x) {
  if (!n || id < 0 || id >= n->length) return resultNormal(valueNull());
  AstMod *mod = &n->ast[id].mod;
  int line = n->ast[id].line, row = n->ast[id].row;
  const char *source = mod->source;
  if (!source || !*source) {
    if (x)
      addError(x, (ErrorInfo){.code = "ImportError",
                              .message = "import:enum needs a source, e.g. "
                                         "`import:enum EType from ./a`",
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
               "Cannot import enum from '%s' — file not found or failed to parse", source);
      addError(x, (ErrorInfo){.code = "ImportError",
                              .message = message,
                              .line = line,
                              .row = row,
                              .type = ERR});
    }
    return resultFlow(FLOW_ERROR, valueNull());
  }

  int root = modAstProgramRoot(node);
  bool failed = false;
  for (int i = 0; i < mod->entryCount; i++) {
    AstModEntry *en = &mod->entries[i];
    if (!en->name) continue;
    int did = enumFindDeclId(node, root, en->name);
    if (did < 0) {
      if (x) {
        static char message[MAX_MESSAGE_LENGTH];
        snprintf(message, sizeof(message), "'%s' is not an enum in '%s'", en->name, source);
        addError(x, (ErrorInfo){.code = "ImportError",
                                .message = message,
                                .line = line,
                                .row = row,
                                .type = ERR});
      }
      failed = true;
      continue;
    }
    InterpreterResult r = interpretEnumImported(node, &node->ast[did], e, x);
    if (r.flow == FLOW_ERROR) {
      failed = true;
      continue;
    }
    const char *bindName = en->key ? en->key : en->name;
    if (e && bindName && strcmp(bindName, en->name) != 0) {
      RuntimeValue val = valueNull();
      if (semGet(e, en->name, &val)) semSet(e, bindName, val);
    }
  }
  return failed ? resultFlow(FLOW_ERROR, valueNull()) : resultNormal(valueNull());
}
