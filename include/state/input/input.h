#pragma once

#if defined(RUPA_PACKAGE_H)

extern Input *addToInput(State *state);
/* Pastikan content muat `need` byte (termasuk NUL). Tumbuh via gcrealloc. */
extern bool inputReserve(Input *input, size_t need);
extern Input *createInput(int capacity);
extern StateInput *createStateInput(void);
extern void clearInput(Input *input);
extern void processInput(State *state);

#endif
