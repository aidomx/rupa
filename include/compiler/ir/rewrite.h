#pragma once
// Dari AstNode ke IR
#if defined(RUPA_PACKAGE_H)

/**
 * Menurunkan AST menjadi IRModule.
 *
 * @param node Pool AST sumber.
 * @param root Id node NODE_PROGRAM; <0 berarti dicari otomatis.
 * @param ir   Modul IR tujuan (dari createIR()).
 * @return Modul IR yang sama, atau NULL bila gagal.
 */
IRModule *rewrite(Node *n, int root, IRModule *ir);

/* Peephole setelah rewrite: fusi biner + store (optimize.c). */
void irOptimize(IRModule *module);

/* Aktifkan resolusi modul stdlib `rupa.*` ke adapter WASM
 * (`rupamod/<pkg>/wasm.rp`) selama rewrite. Thread-local: aman dipakai
 * bersamaan dengan server SSR di thread lain. */
void rewriteSetWasmStdlib(bool enabled);

#endif
