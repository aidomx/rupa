#pragma once
#include "ast_type.h"
/**
 * @brief Paket Node
 *
 * Untuk membangun Abstract Syntax Tree
 */
#if defined(RUPA_PACKAGE_H)
/**
 * @brief Entry point parser: generate AST dari token list.
 *
 * @param tokens Pointer ke Token list.
 */
/* 0 = sukses, 1 = SyntaxError (sudah dicetak). */
int generateAst(struct Token *tokens);
bool hasAstDeclarations(struct Token *tokens);

extern struct Response generateHandler(struct Request *req, struct Token *t, int init);

extern void handleUnexpectedToken(struct Request *req, struct DataToken *data, int init);

#endif
