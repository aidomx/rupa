#pragma once

#if defined(RUPA_PACKAGE_H)

RuntimeValue valueNull(void);
RuntimeValue valueNumber(long long value);
RuntimeValue valueDecimal(double value);
RuntimeValue valueBoolean(bool value);
RuntimeValue valueString(const char *value);
/* Teks LITERAL source (berkutip + escape) → nilai string ter-unescape. */
RuntimeValue valueStringLiteral(const char *raw);
RuntimeValue valueArray(RuntimeValue *items, int length);
/* Tambah satu elemen di ujung `arr` tanpa me-realloc buffer bersama.
 * Buffer array bisa dipakai lebih dari satu nilai (`y = x`, argumen
 * function), jadi gcrealloc di tempat akan membuat pointer milik nilai
 * lain menggantung. Helper ini memakai sisa kapasitas buffer bila ada,
 * atau membuat buffer baru (2x) lalu menyalin isinya. Buffer lama tidak
 * dibebaskan karena mungkin masih dipakai nilai lain.
 * Mengembalikan false bila alokasi gagal. */
bool valueArrayAppend(RuntimeValue *arr, RuntimeValue item);
RuntimeValue valueFunction(RuntimeFunction *function);
RuntimeValue valueObject(struct RuntimeObjectEntry *entries);
RuntimeValue valueNativeFunction(const char *name, NativeFn func, int paramCount);
/* Write-back binding utk member call native (mis. o.set(...)): nama
 * binding receiver di env asal — setelah call, native menulis kembali
 * receiver ke binding ini (object disalin by value saat bind). */
RuntimeValue valuePtr(void *ptr);
/* Color print (design/next_print.txt): value warna dibungkus VALUE_OBJECT
 * bertag "__color" + "__rgb" (24-bit 0xRRGGBB) — bukan ValueType baru. */
RuntimeValue valueColor(long long rgb);
bool valueColorOf(RuntimeValue value, long long *rgbOut);
bool valueObjectGet(RuntimeValue obj, const char *key, RuntimeValue *out);
bool valueObjectSet(RuntimeValue *obj, const char *key, RuntimeValue value);
/* Siapkan object dengan n field kosong (nilai null) sekaligus: entri dan
 * salinan key berada dalam SATU blok GC, jadi object berfield banyak tidak
 * memakan satu alokasi per field. Field diisi sesudahnya dengan
 * valueObjectSet (update in-place, tanpa alokasi). Mengembalikan false bila
 * alokasi gagal (object dibiarkan kosong). */
bool valueObjectInitFields(RuntimeValue *obj, const char *const *keys, int n);
void valuePrint(RuntimeValue value);
void valuePrintInterp(RuntimeValue value, struct RuntimeEnv *env, struct Error *error);
/* Render-to-buffer untuk print engine (print_format.c): pola 1/2/4
 * merender ke buffer, output akhir ditulis printRenderArgs(). */
void valuePrintTo(char **buf, size_t *len, size_t *cap, RuntimeValue value);
/* Format decimal ke teks: digit terpendek yang round-trip (seperti Python
 * repr), notasi tetap untuk eksponen -4..15, tanpa akhiran `.0`. */
void valueDecimalText(double value, char *out, size_t cap);
void printBufAppend(char **buf, size_t *len, size_t *cap, const char *text);
void printStringInterpTo(char **buf, size_t *len, size_t *cap, const char *str,
                         struct RuntimeEnv *env, struct Error *error);
bool valueSpecRejected(RuntimeValue value, struct Error *error);
bool valueTruthy(RuntimeValue value);
bool valueEquals(RuntimeValue left, RuntimeValue right);
/* Variable management is provided by the semantic layer.
 * See lib/compiler/semantic/symbol.h for semCreateEnv, semSet, semGet,
 * semDeclare, semType. */
InterpreterResult resultNormal(RuntimeValue value);
InterpreterResult resultFlow(InterpreterFlow flow, RuntimeValue value);
const char *valueTypeName(ValueType type);

#endif
