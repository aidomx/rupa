#include <rupa.h>

/* Visibility member class (design/class.md §2.2): default private,
 * `public` untuk member yang boleh diakses dari luar body class.
 *
 * Metadata instance dibuat di classBuildInstance (statement/struct.c):
 *   _class : nama class (sudah ada)
 *   _decl  : object { nama: true } — semua member yang dideklarasikan
 *   _pub   : object { nama: true } — member `public`
 *
 * Aturan akses:
 *   - dari body class yang sama (scope aktif): semua member boleh, dan
 *     field baru boleh dibuat (`this.x = 1`).
 *   - dari luar: hanya member `public`. Member terdeklarasi tapi private
 *     = PrivateError. Nama yang tidak terdeklarasi = ReferenceError
 *     ("not a member").
 */

#define CLASS_SCOPE_MAX 64
static const char *g_classScope[CLASS_SCOPE_MAX];
static int g_classScopeDepth = 0;

void classScopeEnter(const char *name) {
  if (!name || g_classScopeDepth >= CLASS_SCOPE_MAX)
    return;
  g_classScope[g_classScopeDepth++] = name;
}

void classScopeLeave(void) {
  if (g_classScopeDepth > 0)
    g_classScopeDepth--;
}

const char *classScopeCurrent(void) {
  return g_classScopeDepth > 0 ? g_classScope[g_classScopeDepth - 1] : NULL;
}

const char *classObjectName(RuntimeValue obj) {
  RuntimeValue cls = valueNull();
  if (!valueObjectGet(obj, "_class", &cls) || cls.type != VALUE_STRING ||
      !cls.as.string)
    return NULL;
  return cls.as.string;
}

bool classIsInstance(RuntimeValue obj) {
  return obj.type == VALUE_OBJECT && classObjectName(obj) != NULL;
}

static bool classFlagged(RuntimeValue obj, const char *setKey, const char *name) {
  RuntimeValue set = valueNull();
  if (!name || !valueObjectGet(obj, setKey, &set) || set.type != VALUE_OBJECT)
    return false;
  RuntimeValue found = valueNull();
  return valueObjectGet(set, name, &found);
}

bool classMemberIsPublic(RuntimeValue obj, const char *name) {
  return classFlagged(obj, "_pub", name);
}

bool classMemberIsDeclared(RuntimeValue obj, const char *name) {
  return classFlagged(obj, "_decl", name);
}

/* Accessor generic `get`/`set` (design/new_class.txt) bukan member class:
 * selalu tersedia lewat fallback object di interpretMemberEx. */
static bool classRuntimeAccessor(const char *name) {
  return name && (!strcmp(name, "get") || !strcmp(name, "set") ||
                  !strcmp(name, "construct"));
}

static bool classInsideScope(RuntimeValue obj) {
  const char *scope = classScopeCurrent();
  const char *cls = classObjectName(obj);
  return scope && cls && !strcmp(scope, cls);
}

static bool classDeny(RuntimeValue obj, const char *name, bool declared, Error *error,
                      int line, int row) {
  const char *cls = classObjectName(obj);
  static char message[256];
  if (declared) {
    snprintf(message, sizeof(message),
             "'%s' is private in class '%s' and cannot be accessed from outside",
             name, cls ? cls : "?");
    if (error)
      addError(error, (ErrorInfo){.code = "PrivateError",
                                  .message = gcdup(message),
                                  .line = line,
                                  .row = row,
                                  .type = ERR_UNDEFINED_VAR});
  } else {
    snprintf(message, sizeof(message), "'%s' is not a member of class '%s'", name,
             cls ? cls : "?");
    if (error)
      addError(error, (ErrorInfo){.code = "ReferenceError",
                                  .message = gcdup(message),
                                  .line = line,
                                  .row = row,
                                  .type = ERR_UNDEFINED_VAR});
  }
  return false;
}

/* Baca `obj.name` (termasuk method, karena method adalah entry fungsi).
 * Return false = akses ditolak dan error sudah diisi. Nama yang bukan
 * member tetap true di sini; pemanggil yang memberi error "not a member"
 * setelah lookup gagal (supaya fallback get/set/fs tetap jalan). */
bool classMemberReadable(RuntimeValue obj, const char *name, Error *error, int line,
                         int row) {
  if (!classIsInstance(obj) || !name || !*name)
    return true;
  if (name[0] == '_' || classRuntimeAccessor(name))
    return true;
  if (classMemberIsPublic(obj, name) || classInsideScope(obj))
    return true;
  if (classMemberIsDeclared(obj, name))
    return classDeny(obj, name, true, error, line, row);
  return true;
}

/* Tulis `obj.name = value`. Berbeda dari baca: nama tak terdeklarasi dari
 * luar = error (user: `p.name = "Ana"` harus error bila `name` tidak ada). */
bool classMemberWritable(RuntimeValue obj, const char *name, Error *error, int line,
                         int row) {
  if (!classIsInstance(obj) || !name || !*name)
    return true;
  /* Metadata internal (`_class`, `_decl`, `_pub`, ...) selalu boleh ditulis
   * oleh runtime; hanya member biasa yang dicek visibilitasnya. */
  if (name[0] == '_')
    return true;
  if (classMemberIsPublic(obj, name) || classInsideScope(obj))
    return true;
  return classDeny(obj, name, classMemberIsDeclared(obj, name), error, line, row);
}
