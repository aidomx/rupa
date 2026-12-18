#pragma once
#if defined(RUPA_PACKAGE_H)

/* Backend WASM (Track B): IR -> binary .wasm. Subset awal: fungsi
 * __program berisi print/println dengan satu argumen konstanta. Fitur
 * lain ditolak dengan error yang jelas. */
int compileIRWasm(IRModule *ir, Node *ast, const char *sourcePath,
                  const char *output);

/* Track A: IR subset -> C standalone -> clang --target=wasm32-wasi ->
 * .wasm. Dipakai sebagai bootstrap/differential terhadap Track B. */
int compileIRWasmC(IRModule *ir, Node *ast, const char *sourcePath,
                   const char *output);

#endif
