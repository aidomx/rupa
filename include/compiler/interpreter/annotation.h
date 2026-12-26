#pragma once
#if defined(RUPA_PACKAGE_H)

const char *annotationParamName(Node *node, int paramId);
const char *paramTypeName(Node *node, int paramId);
bool validateParamType(Node *node, int paramId, RuntimeValue value, Error *error);
bool bindTypedParam(RuntimeEnv *env, Node *node, int paramId, RuntimeValue value,
                    bool isConst, Error *error);
bool bindMissingParams(RuntimeEnv *env, Node *node, const int *params, int paramLength,
                       int provided, const bool *paramConst, Error *error);

bool validateAnnotation(Node *node, int typeId, RuntimeValue value,
                        Error *error);
bool validateTypeName(const char *type, RuntimeValue value, Error *error);

/* Kontrak type permanen: validasi value terhadap type yang dideklarasikan
 * pada binding variable (semType) — berlaku untuk SEMUA assignment,
 * termasuk yang tanpa anotasi. Handle pin family (VALUE_PTR) lewat view
 * check via provenance sizeof pada node value. Return false + error
 * bila melanggar. */
bool validateDeclaredType(Node *node, int valueId, RuntimeEnv *env,
                          const char *name, RuntimeValue value, Error *error);

#endif
