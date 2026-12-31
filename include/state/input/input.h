#pragma once

#if defined(RUPA_PACKAGE_H)

extern Input *addToInput(State *state);
/* Pastikan content muat `need` byte (termasuk NUL). Tumbuh via gcrealloc. */
extern bool inputReserve(Input *input, size_t need);
extern Input *createInput(int capacity);
extern StateInput *createStateInput(void);
extern void clearInput(Input *input);
/* 0 = sukses, 1 = error lexer/parser (sudah dicetak). */
extern int processInput(State *state);

#endif
