#pragma once

#include "keyword/keyword.h"

#if defined(RUPA_PACKAGE_H)

extern void *process(State *state);
extern int processConstruct(State *state, int start, int end, bool *waiting);
extern int processKeyword(State *state, KeywordType type, int start, int next, int end,
                          bool *waiting);
extern bool scanKeyword(const char *source, int start, int end, KeywordType *type, int *next);

/* Offset awal pragma @unsafe:html di bagian atas sumber (-1 bila tidak
 * ada). Pragma hanya sah sebelum kode: baris kosong, komentar //, dan
 * baris import boleh mendahuluinya. Ejaan: @unsafe:html, `unsafe html`,
 * 'unsafe html'. Dipakai lexer (mode literal HTML) dan runtime render. */
extern int findUnsafeHtmlPragma(const char *src, int len);

/* construct handlers */
extern int processIdentifier(State *state, int start, int end, bool literal, int *next);
extern int processString(State *state, int start, int end, int *next, bool *waiting);
/* Bentuk literal HTML utuh mulai `start`; *next = offset setelah tag.
 * Tidak menambah token: dipakai processHtmlLiteral (file @unsafe:html) dan
 * deteksi warning di file tanpa pragma. Return 1 bila tag utuh, 0 bila
 * bukan (mis. `a < b`) — lexer lalu memakai operator '<'. */
extern int scanHtmlLiteral(const char *s, int start, int end, int *next);
/* Literal HTML mentah `<h1>...</h1>` (hanya file @unsafe:html). Return 1
 * bila token HTML diemit, 0 bila bukan tag utuh (lexer pakai operator '<'). */
extern int processHtmlLiteral(State *state, int start, int end, int *next);
extern int processNumber(State *state, int start, int end, int *next, bool *waiting);
extern int processOperator(State *state, int start, int end, int *next, bool *waiting);
/* True bila operator infix masih menunggu operand — NEWLINE setelahnya
 * adalah line continuation, bukan batas statement. */
extern bool tokenTypeContinuesLine(TokenType type);
extern int processDelimiter(State *state, int start, int end, int *next, int *brace, int *bracket,
                            int *paren, bool *expectValue);
#endif
