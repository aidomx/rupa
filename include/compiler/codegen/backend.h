#pragma once
#if defined(RUPA_PACKAGE_H)

/* Target backend untuk IR. Satu IR, banyak backend: interpreter, C
 * native, ASM native, dan WASM. */
typedef enum BackendKind {
  BACKEND_C = 0,
  BACKEND_ASM,
  BACKEND_WASM,    /* Track B: IR -> binary .wasm langsung */
  BACKEND_WASM_C,  /* Track A: IR -> C standalone -> clang wasm32-wasi */
} BackendKind;

/* Compile IR ke output dengan backend tertentu. Mengembalikan 0 sukses. */
int compileIRWithBackend(IRModule *ir, Node *ast, const char *sourcePath,
                         const char *output, BackendKind kind);

const char *backendKindName(BackendKind kind);

/* Nama target CLI ("wasm32" -> BACKEND_WASM). ok=false bila tidak dikenal. */
BackendKind backendKindFromTarget(const char *target, bool *ok);

#endif
