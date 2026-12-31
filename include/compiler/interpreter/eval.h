#pragma once
#if defined(RUPA_PACKAGE_H)
InterpreterResult interpretNode(Node *node, int id, RuntimeEnv *env,
                                Error *error);
InterpreterResult interpretExpression(Node *node, int id, RuntimeEnv *env,
                                      Error *error);
InterpreterResult interpretStatement(Node *node, int id, RuntimeEnv *env,
                                     Error *error);

InterpreterResult interpretFunction(Node *node, AstNode *ast, RuntimeEnv *env,
                                    Error *error);
InterpreterResult interpretCall(Node *node, AstNode *ast, RuntimeEnv *env,
                                Error *error);
/* Validasi hasil eksekusi function yang dipanggil langsung (construct
 * deklarasi/new, lifecycle, page entry) terhadap return-type. */
bool interpretCheckReturn(RuntimeFunction *fn, InterpreterResult r, Error *error);
/* Panggil function value dari C (native module / callback). Function
 * Rupa dijalankan di frame baru dari closure-nya; FLOW_RETURN
 * dinormalkan menjadi nilai biasa. */
InterpreterResult interpretCallValue(RuntimeValue fn, RuntimeValue *args, int argc,
                                     RuntimeEnv *env, Error *error);
InterpreterResult interpretUpdate(Node *node, AstNode *ast, RuntimeEnv *env,
                                  Error *error);
InterpreterResult interpretSubscript(Node *node, AstNode *ast, RuntimeEnv *env,
                                     Error *error);
InterpreterResult interpretLoop(Node *node, AstNode *ast, RuntimeEnv *env,
                                Error *error);
InterpreterResult interpretCase(Node *node, AstNode *ast, RuntimeEnv *env,
                                Error *error);
InterpreterResult interpretObject(Node *node, AstNode *ast, RuntimeEnv *env,
                                  Error *error);
InterpreterResult interpretMember(Node *node, AstNode *ast, RuntimeEnv *env,
                                  Error *error);
InterpreterResult interpretMemberEx(Node *node, AstNode *ast, RuntimeEnv *env,
                                    Error *error, RuntimeValue *baseOut,
                                    const char **keyOut);
InterpreterResult interpretSubscriptEx(Node *node, AstNode *ast, RuntimeEnv *env,
                                       Error *error, RuntimeValue *targetOut,
                                       RuntimeValue *indexOut);
/* Kontaks penulisan balik untuk lvalue: identifier, member, atau subscript.
 * Array disalin by value (items+length inline), jadi mutasi yang
 * mengalokasi ulang buffer/panjang harus disimpan kembali ke pemilik. */
typedef struct InterpreterWriteBack {
  RuntimeValue parent;
  RuntimeValue index;
  const char *key;
} InterpreterWriteBack;
InterpreterResult interpretLValue(Node *node, int id, RuntimeEnv *env, Error *error,
                                  InterpreterWriteBack *wb);
void interpretLValueStore(Node *node, int id, RuntimeValue value,
                          const InterpreterWriteBack *wb, RuntimeEnv *env, Error *error);
InterpreterResult interpretAsync(Node *node, int id, AstNode *ast, RuntimeEnv *env,
                                  Error *error);
InterpreterResult interpretAwait(Node *node, AstNode *ast, RuntimeEnv *env,
                                  Error *error);
/* Handle async/promise `{status, data, error}`. Dipakai interpretAsync
 * dan pembungkus hasil fungsi `: promise` (interpreter + IR). */
RuntimeValue valueAsyncHandle(const char *status, RuntimeValue data, RuntimeValue errVal);
/* Method `value.promise(handler, timeout?)`: panggil handler dengan
 * `this` = handle dan parameter resolve/reject. Dipakai member.c. */
InterpreterResult promiseMethodNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                      Error *error);
InterpreterResult interpretStruct(Node *node, AstNode *ast, RuntimeEnv *env,
                                   Error *error);
/* Ekstrak layout field struct dari body block — dipakai interpretStruct
 * dan import:struct (registrasi type tanpa mengeksekusi node). Return
 * jumlah field; *out = array GC (NULL bila kosong). */
struct StructField;
int structExtractFields(Node *node, int bodyId, struct StructField **out);
InterpreterResult interpretEnum(Node *node, AstNode *ast, RuntimeEnv *env,
                                 Error *error);
/* Enum lewat `import:enum`: member private tidak di-bind flat ke env
 * pengimpor dan aksesnya ditolak (enumMemberReadable). */
InterpreterResult interpretEnumImported(Node *node, AstNode *ast, RuntimeEnv *env,
                                        Error *error);
/* Cek akses `enumObj.member`: private pada enum hasil import ditolak
 * dengan PrivateError; nama publik / enum lokal / nama tak dikenal lolos. */
bool enumMemberReadable(RuntimeValue obj, const char *key, Error *error,
                        int line, int row);
/* Render enum hanya member public (metadata _decl/_pub). */
bool enumMemberPrintable(RuntimeValue obj, const char *key);
InterpreterResult interpretClass(Node *node, AstNode *ast, RuntimeEnv *env,
                                  Error *error);

/* Panggil construct(args) pada instance class — args optional (null =
 * tanpa args). Dipakai interpretClass (deklarasi) dan interpretCall
 * (instantiation `Counter({...})`). */
void classRunLifecycle(Node *node, RuntimeValue instance, RuntimeEnv *env,
                       Error *error, RuntimeValue args);
void classRunConstructExt(Node *node, RuntimeValue instance, RuntimeEnv *env,
                          Error *error, RuntimeValue args, bool allowInput);
void classRunConstruct(Node *node, RuntimeValue instance, RuntimeEnv *env,
                       Error *error, RuntimeValue args);

/* Visibility member class (design/class.md §2.2): scope class aktif selama
 * body method berjalan + cek akses member. `_decl`/`_pub` = metadata hidden
 * instance yang dibangun classBuildInstance. */
void classScopeEnter(const char *name);
void classScopeLeave(void);
const char *classScopeCurrent(void);
const char *classObjectName(RuntimeValue obj);
bool classIsInstance(RuntimeValue obj);
bool classMemberIsPublic(RuntimeValue obj, const char *name);
bool classMemberIsDeclared(RuntimeValue obj, const char *name);
bool classMemberReadable(RuntimeValue obj, const char *name, Error *error, int line,
                         int row);
bool classMemberWritable(RuntimeValue obj, const char *name, Error *error, int line,
                         int row);
InterpreterResult interpretMemberAssign(Node *node, AstNode *ast,
                                        RuntimeEnv *env, Error *error);

#endif
