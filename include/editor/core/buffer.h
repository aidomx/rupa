#pragma once

#if defined(RUPA_PACKAGE_H)

Buffer *createBuffer(int capacity);
/* Pastikan buffer muat `need` byte (termasuk NUL). Tumbuh via gcrealloc. */
bool bufferReserve(Buffer *buffer, size_t need);
void deleteChar(ReplState *repl);
void insertChar(ReplState *repl, char c);

#endif
