#pragma once
#if defined(RUPA_PACKAGE_H)

/* Compile an IR module through C and the host C compiler.
 *
 * ast/sourcePath optional untuk modul tanpa IR_INTERP; wajib bila IR
 * memuat trampoline IR_INTERP (class/struct/enum/mod/async) karena
 * binary hasil compile mengevaluasi node AST lewat interpretNode(). */
int compileIR(IRModule *ir, Node *ast, const char *sourcePath,
              const char *output);

#endif
