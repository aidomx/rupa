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
InterpreterResult interpretStruct(Node *node, AstNode *ast, RuntimeEnv *env,
                                   Error *error);
InterpreterResult interpretEnum(Node *node, AstNode *ast, RuntimeEnv *env,
                                 Error *error);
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
InterpreterResult interpretMemberAssign(Node *node, AstNode *ast,
                                        RuntimeEnv *env, Error *error);

#endif
