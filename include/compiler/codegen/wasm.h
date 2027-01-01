#pragma once
#if defined(RUPA_PACKAGE_H)

/* Backend WASM (Track B): IR -> binary .wasm. Subset awal: fungsi
 * __program berisi print/println dengan satu argumen konstanta. Fitur
 * lain ditolak dengan error yang jelas. */
int compileIRWasm(IRModule *ir, Node *ast, const char *sourcePath,
                  const char *output);

typedef struct WasmRpxEventMarker {
  const char *event;
  const char *target;
  const char *handler;
  bool css;
} WasmRpxEventMarker;

/* Expand project templates in res/view into Rupa renderer functions. The
 * returned source is malloc-owned by the caller; errorMessage is optional
 * and, on failure, receives a malloc-owned diagnostic. */
char *wasmRpxExpandSource(const char *projectRoot,
                          const WasmRpxEventMarker *markers,
                          size_t markerCount, char **errorMessage);

/* Track A: IR subset -> C standalone -> clang --target=wasm32-wasi ->
 * .wasm. Dipakai sebagai bootstrap/differential terhadap Track B. */
int compileIRWasmC(IRModule *ir, Node *ast, const char *sourcePath,
                   const char *output);

#endif
