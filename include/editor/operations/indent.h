#pragma once

#if defined(RUPA_PACKAGE_H)

extern int findLineStart(ReplState *repl);
extern int getCurrentIndent(ReplState *repl);
extern int getOffsetIndent(ReplState *repl);
extern void setIndent(ReplState *repl);
/* Hitung ulang indentLevel dari `{`/`}` yang sudah diketik; baris `}`
 * sejajar dengan pembukanya. Dipanggil dari refreshDisplay. */
extern void updateIndent(ReplState *repl);

#endif
