/* wasm_runtime_data.c — helper data: object/array/member/index/render + layout string. */
#include "wasm_backend_internal.h"

uint32_t rtAppendString(RtLayout *rt, const char *s, uint32_t *lenOut) {
  uint32_t addr = RUNTIME_BASE + (uint32_t)rt->buffer.len;
  uint32_t len = s ? (uint32_t)strlen(s) : 0;
  if (len) wbBytes(&rt->buffer, s, len);
  if (lenOut) *lenOut = len;
  return addr;
}

void rtInit(RtLayout *rt);
void rtInternKey(RtLayout *rt, const char *name) {
  if (!name) return;
  for (size_t i = 0; i < rt->keyCount; i++)
    if (!strcmp(rt->keys[i].name, name)) return;
  if (rt->keyCount == rt->keyCap) {
    size_t next = rt->keyCap ? rt->keyCap * 2 : 8;
    RtKey *grown = realloc(rt->keys, next * sizeof(*grown));
    if (!grown) return;
    rt->keys = grown;
    rt->keyCap = next;
  }
  RtKey *k = &rt->keys[rt->keyCount++];
  k->name = name;
  k->len = 0;
  k->addr = rtAppendString(rt, name, &k->len);
}

RtKey *rtFindKey(RtLayout *rt, const char *name) {
  if (!name) return NULL;
  for (size_t i = 0; i < rt->keyCount; i++)
    if (!strcmp(rt->keys[i].name, name)) return &rt->keys[i];
  return NULL;
}

void rtInit(RtLayout *rt) {
  memset(rt, 0, sizeof(*rt));
  rt->addrTrue = rtAppendString(rt, "true", NULL);
  rt->addrFalse = rtAppendString(rt, "false", NULL);
  rt->addrNull = rtAppendString(rt, "null", NULL);
  rt->addrUndef = rtAppendString(rt, "undefined", NULL);
  rt->addrNl = rtAppendString(rt, "\n", NULL);
  rt->addrSpace = rtAppendString(rt, " ", NULL);
  rt->addrLength = rtAppendString(rt, "length", NULL);
  rt->addrLBracket = rtAppendString(rt, "[", NULL);
  rt->addrRBracket = rtAppendString(rt, "]", NULL);
  rt->addrCommaSpace = rtAppendString(rt, ", ", NULL);
  rt->addrLBrace = rtAppendString(rt, "{", NULL);
  rt->addrRBrace = rtAppendString(rt, "}", NULL);
  rt->addrColonSpace = rtAppendString(rt, ": ", NULL);
  rt->addrErrNumber =
      rtAppendString(rt, "TypeError: expected number\n", &rt->lenErrNumber);
  rt->addrErrBoolean =
      rtAppendString(rt, "TypeError: expected boolean\n", &rt->lenErrBoolean);
  rt->addrErrString =
      rtAppendString(rt, "TypeError: expected string\n", &rt->lenErrString);
  rt->addrErrNull =
      rtAppendString(rt, "TypeError: expected null\n", &rt->lenErrNull);
  rt->addrErrArray =
      rtAppendString(rt, "TypeError: expected array\n", &rt->lenErrArray);
  rt->addrConstErr = rtAppendString(
      rt, "ConstError: cannot reassign const variable\n", &rt->lenConstErr);
  rt->addrConstRedeclErr = rtAppendString(
      rt, "ConstError: cannot redeclare const variable\n",
      &rt->lenConstRedeclErr);
  rt->addrAliasErr = rtAppendString(
      rt, "MemoryError: cannot borrow memory handle implicitly; use 'borrow'\n",
      &rt->lenAliasErr);
  rt->addrErrCount = rtAppendString(
      rt, "TypeError: count must be a positive number\n", &rt->lenErrCount);
  rt->addrErrBounds = rtAppendString(
      rt, "RangeError: index out of bounds\n", &rt->lenErrBounds);
  rt->addrErrPointer = rtAppendString(
      rt, "MemoryError: pointer not owned by GC\n", &rt->lenErrPointer);
  rt->addrErrIndex = rtAppendString(
      rt, "TypeError: index must be a number\n", &rt->lenErrIndex);
  rt->addrErrExpectsNumber = rtAppendString(
      rt, "TypeError: expects a number\n", &rt->lenErrExpectsNumber);
  rt->addrErrExpectsBool = rtAppendString(
      rt, "TypeError: expects a boolean\n", &rt->lenErrExpectsBool);
  rt->addrErrExpectsStruct = rtAppendString(
      rt, "TypeError: expects a struct\n", &rt->lenErrExpectsStruct);
  rt->addrErrUnknownField = rtAppendString(
      rt, "TypeError: unknown field\n", &rt->lenErrUnknownField);
  rt->addrErrOutOfMemory = rtAppendString(
      rt, "MemoryError: out of memory\n", &rt->lenErrOutOfMemory);
  rt->addrStatusSuccess =
      rtAppendString(rt, "SUCCESS", &rt->lenStatusSuccess);
  rt->addrStatusError = rtAppendString(rt, "ERROR", &rt->lenStatusError);
  rt->addrStatusAwait = rtAppendString(rt, "AWAIT", &rt->lenStatusAwait);
  rtInternKey(rt, "status");
  RtKey *ks = rtFindKey(rt, "status");
  if (ks) { rt->addrKeyStatus = ks->addr; rt->lenKeyStatus = ks->len; }
  rtInternKey(rt, "data");
  RtKey *kd = rtFindKey(rt, "data");
  if (kd) { rt->addrKeyData = kd->addr; rt->lenKeyData = kd->len; }
  rtInternKey(rt, "error");
  RtKey *ke = rtFindKey(rt, "error");
  if (ke) { rt->addrKeyError = ke->addr; rt->lenKeyError = ke->len; }
}


/* H_AWAIT: (dst, val)->() — buka handle async/promise. */
void buildAwait(WBuf *b, RtLayout *rt) {
  uint32_t tag = 2, slen = 3, sptr = 4;
  opLocalGet(b, 1); opLoadI32(b, 0); opLocalSet(b, tag);
  opLocalGet(b, tag); opI32Const(b, TAG_OBJ); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLocalGet(b, 1);
  opI32Const(b, (int32_t)rt->addrKeyStatus);
  opI32Const(b, (int32_t)rt->lenKeyStatus);
  opCall(b, H_MEMBER_GET);
  opLocalGet(b, 0); opLoadI32(b, 0); opI32Const(b, TAG_STR); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLoadI32(b, 4); opLocalSet(b, slen);
  opLocalGet(b, 0); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, sptr);
  /* ERROR -> field error */
  opLocalGet(b, slen); opI32Const(b, 5); opI32Eq(b);
  opLocalGet(b, sptr); opI32Const(b, (int32_t)rt->addrStatusError);
  opI32Const(b, 5); opCall(b, H_MEMEQ);
  opI32And(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLocalGet(b, 1);
  opI32Const(b, (int32_t)rt->addrKeyError);
  opI32Const(b, (int32_t)rt->lenKeyError);
  opCall(b, H_MEMBER_GET);
  opReturn(b);
  opEnd(b);
  /* SUCCESS -> field data */
  opLocalGet(b, slen); opI32Const(b, 7); opI32Eq(b);
  opLocalGet(b, sptr); opI32Const(b, (int32_t)rt->addrStatusSuccess);
  opI32Const(b, 7); opCall(b, H_MEMEQ);
  opI32And(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLocalGet(b, 1);
  opI32Const(b, (int32_t)rt->addrKeyData);
  opI32Const(b, (int32_t)rt->lenKeyData);
  opCall(b, H_MEMBER_GET);
  opReturn(b);
  opEnd(b);
  /* AWAIT -> field data */
  opLocalGet(b, slen); opI32Const(b, 5); opI32Eq(b);
  opLocalGet(b, sptr); opI32Const(b, (int32_t)rt->addrStatusAwait);
  opI32Const(b, 5); opCall(b, H_MEMEQ);
  opI32And(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLocalGet(b, 1);
  opI32Const(b, (int32_t)rt->addrKeyData);
  opI32Const(b, (int32_t)rt->lenKeyData);
  opCall(b, H_MEMBER_GET);
  opReturn(b);
  opEnd(b);
  opEnd(b);
  opEnd(b);
  opLocalGet(b, 0); opLocalGet(b, 1); opCall(b, H_COPY);
}

/* H_PROMISE: (dst, ok, dataPtr, errPtr)->() — bangun handle
 * {status, data, error}; dataPtr/errPtr boleh 0 (= null). */
void buildPromise(WBuf *b, RtLayout *rt) {
  uint32_t obj = 4, sc = 5, dc = 6, ec = 7;
  opLocalGet(b, 0); opCall(b, H_OBJ_NEW);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, sc);
  opLocalGet(b, sc); opI32Const(b, TAG_STR); opStoreI32(b, 0);
  opLocalGet(b, 1);
  opIf(b, 0x40);
  opLocalGet(b, sc); opI32Const(b, (int32_t)rt->lenStatusSuccess);
  opStoreI32(b, 4);
  opLocalGet(b, sc); opI32Const(b, (int32_t)rt->addrStatusSuccess);
  opI64ExtendI32U(b); opStoreI64(b, 8);
  opElse(b);
  opLocalGet(b, sc); opI32Const(b, (int32_t)rt->lenStatusError);
  opStoreI32(b, 4);
  opLocalGet(b, sc); opI32Const(b, (int32_t)rt->addrStatusError);
  opI64ExtendI32U(b); opStoreI64(b, 8);
  opEnd(b);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, dc);
  opLocalGet(b, 1); opI32Const(b, 0); opI32Ne(b);
  opLocalGet(b, 2); opI32Const(b, 0); opI32Ne(b);
  opI32And(b);
  opIf(b, 0x40);
  opLocalGet(b, dc); opLocalGet(b, 2); opCall(b, H_COPY);
  opElse(b);
  emitNullCell(b, dc);
  opEnd(b);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, ec);
  opLocalGet(b, 1); opI32Eqz(b);
  opLocalGet(b, 3); opI32Const(b, 0); opI32Ne(b);
  opI32And(b);
  opIf(b, 0x40);
  opLocalGet(b, ec); opLocalGet(b, 3); opCall(b, H_COPY);
  opElse(b);
  emitNullCell(b, ec);
  opEnd(b);
  opLocalGet(b, 0); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, obj);
  opLocalGet(b, obj);
  opI32Const(b, (int32_t)rt->addrKeyStatus);
  opI32Const(b, (int32_t)rt->lenKeyStatus);
  opLocalGet(b, sc);
  opCall(b, H_OBJ_SET);
  opLocalGet(b, obj);
  opI32Const(b, (int32_t)rt->addrKeyData);
  opI32Const(b, (int32_t)rt->lenKeyData);
  opLocalGet(b, dc);
  opCall(b, H_OBJ_SET);
  opLocalGet(b, obj);
  opI32Const(b, (int32_t)rt->addrKeyError);
  opI32Const(b, (int32_t)rt->lenKeyError);
  opLocalGet(b, ec);
  opCall(b, H_OBJ_SET);
}

void emitNullCell(WBuf *b, uint32_t cell) {
  opLocalGet(b, cell); opI32Const(b, TAG_NULL); opStoreI32(b, 0);
  opLocalGet(b, cell); opI32Const(b, 0); opStoreI32(b, 4);
  opLocalGet(b, cell); opI64Const(b, 0); opStoreI64(b, 8);
}

/* H_MEMEQ: (ptrA, ptrB, len)->i32 */
void buildMemEq(WBuf *b) {
  uint32_t i = 3;
  opI32Const(b, 0); opLocalSet(b, i);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
  opLocalGet(b, i); opLocalGet(b, 2); opI32GeU(b); opBrIf(b, 1);
  opLocalGet(b, 0); opLocalGet(b, i); opI32Add(b); opLoad8U(b, 0);
  opLocalGet(b, 1); opLocalGet(b, i); opI32Add(b); opLoad8U(b, 0);
  opI32Ne(b);
  opIf(b, 0x40); opI32Const(b, 0); opReturn(b); opEnd(b);
  opLocalGet(b, i); opI32Const(b, 1); opI32Add(b); opLocalSet(b, i);
  opBr(b, 0);
  opEnd(b);
  opEnd(b);
  opI32Const(b, 1);
}

/* H_OBJ_FIND: (objHdr, keyPtr, keyLen)->nodePtr (0 = tidak ada) */
void buildObjFind(WBuf *b) {
  uint32_t node = 3;
  opLocalGet(b, 0); opLoadI32(b, 0); opLocalSet(b, node);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
  opLocalGet(b, node); opI32Eqz(b); opBrIf(b, 1);
  opLocalGet(b, node); opLoadI32(b, 8);
  opLocalGet(b, 2); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 1); opLocalGet(b, node); opLoadI32(b, 4);
  opLocalGet(b, 2); opCall(b, H_MEMEQ);
  opIf(b, 0x40);
  opLocalGet(b, node); opReturn(b);
  opEnd(b);
  opEnd(b);
  opLocalGet(b, node); opLoadI32(b, 0); opLocalSet(b, node);
  opBr(b, 0);
  opEnd(b);
  opEnd(b);
  opI32Const(b, 0);
}

/* H_OBJ_GET: (dst, objHdr, keyPtr, keyLen)->() */
void buildObjGet(WBuf *b) {
  uint32_t node = 4;
  opLocalGet(b, 1); opLocalGet(b, 2); opLocalGet(b, 3);
  opCall(b, H_OBJ_FIND); opLocalSet(b, node);
  opLocalGet(b, node);
  opIf(b, 0x40);
  opLocalGet(b, 0);
  opLocalGet(b, node); opI32Const(b, 16); opI32Add(b);
  opCall(b, H_COPY);
  opElse(b);
  emitNullCell(b, 0);
  opEnd(b);
}

/* H_OBJ_SET: (objHdr, keyPtr, keyLen, valPtr)->() */
void buildObjSet(WBuf *b) {
  uint32_t node = 4, newnode = 5, tail = 6;
  opLocalGet(b, 0); opLocalGet(b, 1); opLocalGet(b, 2);
  opCall(b, H_OBJ_FIND); opLocalTee(b, node);
  opIf(b, 0x40);
  opLocalGet(b, node); opI32Const(b, 16); opI32Add(b);
  opLocalGet(b, 3); opCall(b, H_COPY);
  opReturn(b);
  opEnd(b);
  opI32Const(b, 32); opCall(b, H_ALLOC); opLocalSet(b, newnode);
  opLocalGet(b, newnode); opI32Const(b, 0); opStoreI32(b, 0);
  opLocalGet(b, newnode); opLocalGet(b, 1); opStoreI32(b, 4);
  opLocalGet(b, newnode); opLocalGet(b, 2); opStoreI32(b, 8);
  opLocalGet(b, newnode); opI32Const(b, 16); opI32Add(b);
  opLocalGet(b, 3); opCall(b, H_COPY);
  opLocalGet(b, 0); opLoadI32(b, 4); opLocalSet(b, tail);
  opLocalGet(b, tail); opI32Eqz(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLocalGet(b, newnode); opStoreI32(b, 0);
  opLocalGet(b, 0); opLocalGet(b, newnode); opStoreI32(b, 4);
  opElse(b);
  opLocalGet(b, tail); opLocalGet(b, newnode); opStoreI32(b, 0);
  opLocalGet(b, 0); opLocalGet(b, newnode); opStoreI32(b, 4);
  opEnd(b);
}

/* H_ARR_NEW: (dst, countCellPtr)->() */
void buildArrNew(WBuf *b) {
  uint32_t n = 2, arr = 3, items = 4;
  opI32Const(b, 0); opLocalSet(b, n);
  opLocalGet(b, 1);
  opIf(b, 0x40);
  opLocalGet(b, 1); opLoadI32(b, 0); opI32Const(b, TAG_NUM); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, n);
  opLocalGet(b, n); opI32Const(b, 0); opI32GtS(b); opI32Eqz(b);
  opIf(b, 0x40); opI32Const(b, 0); opLocalSet(b, n); opEnd(b);
  opEnd(b);
  opEnd(b);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, arr);
  opLocalGet(b, arr); opLocalGet(b, n); opStoreI32(b, 0);
  opLocalGet(b, arr); opLocalGet(b, n); opStoreI32(b, 4);
  opLocalGet(b, n);
  opIf(b, 0x40);
  opLocalGet(b, n); opI32Const(b, 16); opI32Mul(b);
  opCall(b, H_ALLOC); opLocalSet(b, items);
  opEnd(b);
  opLocalGet(b, arr); opLocalGet(b, items); opStoreI32(b, 8);
  opLocalGet(b, 0); opI32Const(b, TAG_ARR); opStoreI32(b, 0);
  opLocalGet(b, 0); opI32Const(b, 0); opStoreI32(b, 4);
  opLocalGet(b, 0); opLocalGet(b, arr); opI64ExtendI32U(b); opStoreI64(b, 8);
}

/* H_OBJ_NEW: (dst)->() */
void buildObjNew(WBuf *b) {
  uint32_t o = 1;
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, o);
  opLocalGet(b, o); opI32Const(b, 0); opStoreI32(b, 0);
  opLocalGet(b, o); opI32Const(b, 0); opStoreI32(b, 4);
  opLocalGet(b, 0); opI32Const(b, TAG_OBJ); opStoreI32(b, 0);
  opLocalGet(b, 0); opI32Const(b, 0); opStoreI32(b, 4);
  opLocalGet(b, 0); opLocalGet(b, o); opI64ExtendI32U(b); opStoreI64(b, 8);
}

/* ==================== blok memori TAG_PTR ==================== */

/* Kondisi di stack; bila benar -> H_DIE(msg) lalu unreachable. */
static void emitFailIf(WBuf *b, uint32_t addr, uint32_t len) {
  opIf(b, 0x40);
  opI32Const(b, (int32_t)addr);
  opI32Const(b, (int32_t)len);
  opCall(b, H_DIE);
  opUnreachable(b);
  opEnd(b);
}

/* Blok tidak valid bila 0, freed != 0, atau data == 0. */
static void emitPtrAlive(WBuf *b, RtLayout *rt, uint32_t block) {
  opLocalGet(b, block);
  opI32Eqz(b);
  emitFailIf(b, rt->addrErrPointer, rt->lenErrPointer);
  opLocalGet(b, block);
  opLoadI32(b, 20);
  emitFailIf(b, rt->addrErrPointer, rt->lenErrPointer);
  opLocalGet(b, block);
  opLoadI32(b, 24);
  opI32Eqz(b);
  emitFailIf(b, rt->addrErrPointer, rt->lenErrPointer);
}

static void emitStoreCellHeader(WBuf *b, uint32_t dst, int tag) {
  opLocalGet(b, dst);
  opI32Const(b, tag);
  opStoreI32(b, 0);
  opLocalGet(b, dst);
  opI32Const(b, 0);
  opStoreI32(b, 4);
}

/* Simpan elemen pointer ke dst dari alamat lokal `p` sesuai kind blok. */
static void emitPtrReadAt(WBuf *b, RtLayout *rt, uint32_t dst,
                          uint32_t block, uint32_t p) {
  /* kind 0 number */
  opLocalGet(b, block);
  opLoadI32(b, 0);
  opI32Const(b, 0);
  opI32Eq(b);
  opIf(b, 0x40);
  emitStoreCellHeader(b, dst, TAG_NUM);
  opLocalGet(b, dst);
  opLocalGet(b, p);
  opLoadI64(b, 0);
  opStoreI64(b, 8);
  opReturn(b);
  opEnd(b);
  /* kind 1 decimal */
  opLocalGet(b, block);
  opLoadI32(b, 0);
  opI32Const(b, 1);
  opI32Eq(b);
  opIf(b, 0x40);
  emitStoreCellHeader(b, dst, TAG_DEC);
  opLocalGet(b, dst);
  opLocalGet(b, p);
  opLoadI64(b, 0);
  opStoreI64(b, 8);
  opReturn(b);
  opEnd(b);
  /* kind 2 boolean */
  opLocalGet(b, block);
  opLoadI32(b, 0);
  opI32Const(b, 2);
  opI32Eq(b);
  opIf(b, 0x40);
  emitStoreCellHeader(b, dst, TAG_BOOL);
  opLocalGet(b, dst);
  opLocalGet(b, p);
  opLoad8U(b, 0);
  opI64ExtendI32U(b);
  opStoreI64(b, 8);
  opReturn(b);
  opEnd(b);
  /* kind 4 struct -> view */
  opLocalGet(b, block);
  opLoadI32(b, 0);
  opI32Const(b, 4);
  opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, dst);
  opLocalGet(b, p);
  opLocalGet(b, block);
  opLoadI32(b, 12);
  opLocalGet(b, block);
  opLoadI32(b, 4);
  opCall(b, H_MEM_VIEW);
  opReturn(b);
  opEnd(b);
  emitNullCell(b, dst);
  (void)rt;
}

/* Validasi val numerik (NUM/DEC); kondisi gagal memanggil emitFailIf. */
static void emitRequireNumber(WBuf *b, RtLayout *rt, uint32_t val) {
  opLocalGet(b, val);
  opLoadI32(b, 0);
  opI32Const(b, TAG_NUM);
  opI32Eq(b);
  opLocalGet(b, val);
  opLoadI32(b, 0);
  opI32Const(b, TAG_DEC);
  opI32Eq(b);
  opI32Or(b);
  opI32Eqz(b);
  emitFailIf(b, rt->addrErrExpectsNumber, rt->lenErrExpectsNumber);
}

/* Push nilai val (NUM/DEC) sebagai i64 (desimal ditruncate). */
static void emitNumberToI64(WBuf *b, uint32_t val) {
  opLocalGet(b, val);
  opLoadI32(b, 0);
  opI32Const(b, TAG_DEC);
  opI32Eq(b);
  opIf(b, 0x7e);
  opLocalGet(b, val);
  opLoadI64(b, 8);
  opF64ReinterpretI64(b);
  opI64TruncF64S(b);
  opElse(b);
  opLocalGet(b, val);
  opLoadI64(b, 8);
  opEnd(b);
}

/* Push nilai val (NUM/DEC) sebagai bit i64 f64. */
static void emitNumberToF64Bits(WBuf *b, uint32_t val) {
  opLocalGet(b, val);
  opLoadI32(b, 0);
  opI32Const(b, TAG_DEC);
  opI32Eq(b);
  opIf(b, 0x7e);
  opLocalGet(b, val);
  opLoadI64(b, 8);
  opElse(b);
  opLocalGet(b, val);
  opLoadI64(b, 8);
  opF64ConvertI64S(b);
  opI64ReinterpretF64(b);
  opEnd(b);
}

/* H_INDEX_GET: (dst, base, idx)->() */
void buildIndexGet(WBuf *b, RtLayout *rt) {
  /* param 0..2; i32 lokal 3..10; i64 lokal 11 */
  uint32_t baseTag = 3, n = 4, arr = 5, items = 6, addr = 7;
  uint32_t block = 8, p = 9;
  uint32_t idx64 = 11;
  opLocalGet(b, 1); opLoadI32(b, 0); opLocalSet(b, baseTag);
  opLocalGet(b, baseTag); opI32Const(b, TAG_ARR); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 2); opLoadI32(b, 0); opI32Const(b, TAG_NUM); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 2); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, n);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, arr);
  opLocalGet(b, n); opI32Const(b, 0); opI32LtS(b);
  opIf(b, 0x40);
  opElse(b);
  opLocalGet(b, n); opLocalGet(b, arr); opLoadI32(b, 0); opI32LtS(b);
  opIf(b, 0x40);
  opLocalGet(b, arr); opLoadI32(b, 8); opLocalSet(b, items);
  opLocalGet(b, items); opLocalGet(b, n); opI32Const(b, 16); opI32Mul(b);
  opI32Add(b); opLocalSet(b, addr);
  opLocalGet(b, 0); opLocalGet(b, addr); opCall(b, H_COPY);
  opReturn(b);
  opEnd(b);
  opEnd(b);
  opEnd(b);
  opEnd(b);
  opLocalGet(b, baseTag); opI32Const(b, TAG_OBJ); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 2); opLoadI32(b, 0); opI32Const(b, TAG_STR); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b);
  opLocalGet(b, 2); opLoadI64(b, 8); opI32WrapI64(b);
  opLocalGet(b, 2); opLoadI32(b, 4);
  opCall(b, H_OBJ_GET);
  opReturn(b);
  opEnd(b);
  opEnd(b);
  /* TAG_PTR: blok memori new T(n) */
  opLocalGet(b, baseTag); opI32Const(b, TAG_PTR); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, block);
  emitPtrAlive(b, rt, block);
  opLocalGet(b, 2); opLoadI32(b, 0); opI32Const(b, TAG_NUM); opI32Ne(b);
  emitFailIf(b, rt->addrErrIndex, rt->lenErrIndex);
  opLocalGet(b, 2); opLoadI64(b, 8); opLocalSet(b, idx64);
  opLocalGet(b, idx64); opI64Const(b, 0); opI64LtS(b);
  emitFailIf(b, rt->addrErrBounds, rt->lenErrBounds);
  opLocalGet(b, idx64);
  opLocalGet(b, block); opLoadI32(b, 8); opI64ExtendI32U(b);
  opI64GeS(b);
  emitFailIf(b, rt->addrErrBounds, rt->lenErrBounds);
  opLocalGet(b, block); opLoadI32(b, 24);
  opLocalGet(b, idx64); opI32WrapI64(b);
  opLocalGet(b, block); opLoadI32(b, 4);
  opI32Mul(b);
  opI32Add(b);
  opLocalSet(b, p);
  emitPtrReadAt(b, rt, 0, block, p);
  opReturn(b);
  opEnd(b);
  emitNullCell(b, 0);
}

/* Tulis elemen pointer pada alamat p sesuai kind blok; srcBlock/srcData/
 * len/i lokal scratch. */
static void emitPtrWriteAt(WBuf *b, RtLayout *rt, uint32_t block,
                           uint32_t p, uint32_t val, uint32_t srcBlock,
                           uint32_t srcData, uint32_t len, uint32_t i) {
  /* kind 0 number */
  opLocalGet(b, block);
  opLoadI32(b, 0);
  opI32Const(b, 0);
  opI32Eq(b);
  opIf(b, 0x40);
  emitRequireNumber(b, rt, val);
  opLocalGet(b, p);
  emitNumberToI64(b, val);
  opStoreI64(b, 0);
  opReturn(b);
  opEnd(b);
  /* kind 1 decimal */
  opLocalGet(b, block);
  opLoadI32(b, 0);
  opI32Const(b, 1);
  opI32Eq(b);
  opIf(b, 0x40);
  emitRequireNumber(b, rt, val);
  opLocalGet(b, p);
  emitNumberToF64Bits(b, val);
  opStoreI64(b, 0);
  opReturn(b);
  opEnd(b);
  /* kind 2 boolean */
  opLocalGet(b, block);
  opLoadI32(b, 0);
  opI32Const(b, 2);
  opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, val);
  opLoadI32(b, 0);
  opI32Const(b, TAG_BOOL);
  opI32Ne(b);
  emitFailIf(b, rt->addrErrExpectsBool, rt->lenErrExpectsBool);
  opLocalGet(b, p);
  opLocalGet(b, val);
  opLoadI64(b, 8);
  opI32WrapI64(b);
  opStore8(b, 0);
  opReturn(b);
  opEnd(b);
  /* kind 4 struct */
  opLocalGet(b, block);
  opLoadI32(b, 0);
  opI32Const(b, 4);
  opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, val);
  opLoadI32(b, 0);
  opI32Const(b, TAG_PTR);
  opI32Ne(b);
  emitFailIf(b, rt->addrErrExpectsStruct, rt->lenErrExpectsStruct);
  opLocalGet(b, val);
  opLoadI64(b, 8);
  opI32WrapI64(b);
  opLocalSet(b, srcBlock);
  opLocalGet(b, srcBlock);
  opI32Eqz(b);
  emitFailIf(b, rt->addrErrExpectsStruct, rt->lenErrExpectsStruct);
  opLocalGet(b, srcBlock);
  opLoadI32(b, 20);
  emitFailIf(b, rt->addrErrExpectsStruct, rt->lenErrExpectsStruct);
  opLocalGet(b, srcBlock);
  opLoadI32(b, 24);
  opI32Eqz(b);
  emitFailIf(b, rt->addrErrExpectsStruct, rt->lenErrExpectsStruct);
  opLocalGet(b, srcBlock);
  opLoadI32(b, 12);
  opLocalGet(b, block);
  opLoadI32(b, 12);
  opI32Ne(b);
  emitFailIf(b, rt->addrErrExpectsStruct, rt->lenErrExpectsStruct);
  opLocalGet(b, srcBlock);
  opLoadI32(b, 24);
  opLocalSet(b, srcData);
  opLocalGet(b, block);
  opLoadI32(b, 4);
  opLocalSet(b, len);
  emitByteCopy(b, p, srcData, len, i);
  opReturn(b);
  opEnd(b);
  opReturn(b);
}

/* H_INDEX_SET: (base, idx, val)->() */
void buildIndexSet(WBuf *b, RtLayout *rt) {
  /* param 0..2; i32 lokal 3..17; i64 lokal 18 */
  uint32_t baseTag = 3, n = 4, arr = 5, len = 6, cap = 7, items = 8,
           newcap = 9, newitems = 10, i = 11;
  uint32_t block = 12, p = 13, srcBlock = 14, srcData = 15;
  uint32_t idx64 = 18;
  opLocalGet(b, 0); opLoadI32(b, 0); opLocalSet(b, baseTag);
  opLocalGet(b, baseTag); opI32Const(b, TAG_ARR); opI32Eq(b);
  opLocalGet(b, 1); opLoadI32(b, 0); opI32Const(b, TAG_NUM); opI32Eq(b);
  opI32And(b);
  opIf(b, 0x40);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, n);
  opLocalGet(b, n); opI32Const(b, 0); opI32LtS(b);
  opIf(b, 0x40);
  opElse(b);
  opLocalGet(b, 0); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, arr);
  opLocalGet(b, arr); opLoadI32(b, 0); opLocalSet(b, len);
  opLocalGet(b, n); opLocalGet(b, len); opI32LtS(b);
  opIf(b, 0x40);
  opLocalGet(b, arr); opLoadI32(b, 8); opLocalSet(b, items);
  opLocalGet(b, items); opLocalGet(b, n); opI32Const(b, 16); opI32Mul(b);
  opI32Add(b); opLocalGet(b, 2); opCall(b, H_COPY);
  opReturn(b);
  opEnd(b);
  opLocalGet(b, n); opLocalGet(b, len); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, arr); opLoadI32(b, 4); opLocalSet(b, cap);
  opLocalGet(b, len); opLocalGet(b, cap); opI32Eq(b);
  opIf(b, 0x40);
  opI32Const(b, 4); opLocalSet(b, newcap);
  opLocalGet(b, cap);
  opIf(b, 0x40);
  opLocalGet(b, cap); opI32Const(b, 2); opI32Mul(b); opLocalSet(b, newcap);
  opEnd(b);
  opLocalGet(b, newcap); opI32Const(b, 16); opI32Mul(b);
  opCall(b, H_ALLOC); opLocalSet(b, newitems);
  opLocalGet(b, arr); opLoadI32(b, 8); opLocalSet(b, items);
  opI32Const(b, 0); opLocalSet(b, i);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
  opLocalGet(b, i); opLocalGet(b, len); opI32GeU(b); opBrIf(b, 1);
  opLocalGet(b, newitems); opLocalGet(b, i); opI32Const(b, 16); opI32Mul(b);
  opI32Add(b);
  opLocalGet(b, items); opLocalGet(b, i); opI32Const(b, 16); opI32Mul(b);
  opI32Add(b);
  opCall(b, H_COPY);
  opLocalGet(b, i); opI32Const(b, 1); opI32Add(b); opLocalSet(b, i);
  opBr(b, 0);
  opEnd(b);
  opEnd(b);
  opLocalGet(b, arr); opLocalGet(b, newcap); opStoreI32(b, 4);
  opLocalGet(b, arr); opLocalGet(b, newitems); opStoreI32(b, 8);
  opEnd(b);
  opLocalGet(b, arr); opLoadI32(b, 8); opLocalSet(b, items);
  opLocalGet(b, items); opLocalGet(b, n); opI32Const(b, 16); opI32Mul(b);
  opI32Add(b); opLocalGet(b, 2); opCall(b, H_COPY);
  opLocalGet(b, arr); opLocalGet(b, n); opI32Const(b, 1); opI32Add(b);
  opStoreI32(b, 0);
  opEnd(b);
  opEnd(b);
  opEnd(b);
  /* TAG_PTR */
  opLocalGet(b, baseTag); opI32Const(b, TAG_PTR); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, block);
  emitPtrAlive(b, rt, block);
  opLocalGet(b, 1); opLoadI32(b, 0); opI32Const(b, TAG_NUM); opI32Ne(b);
  emitFailIf(b, rt->addrErrIndex, rt->lenErrIndex);
  opLocalGet(b, 1); opLoadI64(b, 8); opLocalSet(b, idx64);
  opLocalGet(b, idx64); opI64Const(b, 0); opI64LtS(b);
  emitFailIf(b, rt->addrErrBounds, rt->lenErrBounds);
  opLocalGet(b, idx64);
  opLocalGet(b, block); opLoadI32(b, 8); opI64ExtendI32U(b);
  opI64GeS(b);
  emitFailIf(b, rt->addrErrBounds, rt->lenErrBounds);
  opLocalGet(b, block); opLoadI32(b, 24);
  opLocalGet(b, idx64); opI32WrapI64(b);
  opLocalGet(b, block); opLoadI32(b, 4);
  opI32Mul(b);
  opI32Add(b);
  opLocalSet(b, p);
  emitPtrWriteAt(b, rt, block, p, 2, srcBlock, srcData, len, i);
  opReturn(b);
  opEnd(b);
  opLocalGet(b, baseTag); opI32Const(b, TAG_OBJ); opI32Eq(b);
  opLocalGet(b, 1); opLoadI32(b, 0); opI32Const(b, TAG_STR); opI32Eq(b);
  opI32And(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLoadI64(b, 8); opI32WrapI64(b);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b);
  opLocalGet(b, 1); opLoadI32(b, 4);
  opLocalGet(b, 2);
  opCall(b, H_OBJ_SET);
  opEnd(b);
}

/* H_MEMBER_GET: (dst, base, keyPtr, keyLen)->() */
void buildMemberGet(WBuf *b, RtLayout *rt) {
  uint32_t baseTag = 4, arr = 5, block = 6, entry = 7, p = 8, kind = 9;
  opLocalGet(b, 1); opLoadI32(b, 0); opLocalSet(b, baseTag);
  opLocalGet(b, baseTag); opI32Const(b, TAG_OBJ); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b);
  opLocalGet(b, 2); opLocalGet(b, 3);
  opCall(b, H_OBJ_GET);
  opReturn(b);
  opEnd(b);
  /* TAG_PTR: field struct pada blok kind 4. */
  opLocalGet(b, baseTag); opI32Const(b, TAG_PTR); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, block);
  emitPtrAlive(b, rt, block);
  opLocalGet(b, block); opLoadI32(b, 0); opI32Const(b, 4); opI32Ne(b);
  opIf(b, 0x40);
  emitNullCell(b, 0);
  opReturn(b);
  opEnd(b);
  opLocalGet(b, block); opLoadI32(b, 12);
  opLocalGet(b, 2); opLocalGet(b, 3);
  opCall(b, H_FIELD_FIND);
  opLocalTee(b, entry);
  opI32Eqz(b);
  emitFailIf(b, rt->addrErrUnknownField, rt->lenErrUnknownField);
  opLocalGet(b, block); opLoadI32(b, 24);
  opLocalGet(b, entry); opLoadI32(b, 12);
  opI32Add(b);
  opLocalSet(b, p);
  opLocalGet(b, entry); opLoadI32(b, 16); opLocalSet(b, kind);
  /* kind 0: number */
  opLocalGet(b, kind); opI32Const(b, 0); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opI32Const(b, TAG_NUM); opStoreI32(b, 0);
  opLocalGet(b, 0); opI32Const(b, 0); opStoreI32(b, 4);
  opLocalGet(b, 0); opLocalGet(b, p); opLoadI64(b, 0); opStoreI64(b, 8);
  opReturn(b);
  opEnd(b);
  /* kind 1: decimal */
  opLocalGet(b, kind); opI32Const(b, 1); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opI32Const(b, TAG_DEC); opStoreI32(b, 0);
  opLocalGet(b, 0); opI32Const(b, 0); opStoreI32(b, 4);
  opLocalGet(b, 0); opLocalGet(b, p); opLoadI64(b, 0); opStoreI64(b, 8);
  opReturn(b);
  opEnd(b);
  /* kind 2: boolean */
  opLocalGet(b, kind); opI32Const(b, 2); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opI32Const(b, TAG_BOOL); opStoreI32(b, 0);
  opLocalGet(b, 0); opI32Const(b, 0); opStoreI32(b, 4);
  opLocalGet(b, 0);
  opLocalGet(b, p); opLoad8U(b, 0); opI64ExtendI32U(b);
  opStoreI64(b, 8);
  opReturn(b);
  opEnd(b);
  /* kind 4: struct -> view */
  opLocalGet(b, kind); opI32Const(b, 4); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0);
  opLocalGet(b, p);
  opLocalGet(b, entry); opLoadI32(b, 24);
  opLocalGet(b, entry); opLoadI32(b, 20);
  opCall(b, H_MEM_VIEW);
  opReturn(b);
  opEnd(b);
  emitNullCell(b, 0);
  opReturn(b);
  opEnd(b);
  opLocalGet(b, baseTag); opI32Const(b, TAG_ARR); opI32Eq(b);
  opLocalGet(b, 3); opI32Const(b, 6); opI32Eq(b);
  opI32And(b);
  opIf(b, 0x40);
  opLocalGet(b, 2); opI32Const(b, (int32_t)rt->addrLength); opI32Const(b, 6);
  opCall(b, H_MEMEQ);
  opIf(b, 0x40);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, arr);
  opLocalGet(b, 0); opI32Const(b, TAG_NUM); opStoreI32(b, 0);
  opLocalGet(b, 0); opI32Const(b, 0); opStoreI32(b, 4);
  opLocalGet(b, 0);
  opLocalGet(b, arr); opLoadI32(b, 0); opI64ExtendI32U(b);
  opStoreI64(b, 8);
  opReturn(b);
  opEnd(b);
  opEnd(b);
  emitNullCell(b, 0);
}

/* H_MEMBER_SET: (base, keyPtr, keyLen, val)->() */
void buildMemberSet(WBuf *b, RtLayout *rt) {
  uint32_t baseTag = 4, block = 5, entry = 6, p = 7, kind = 8,
           srcBlock = 9, srcData = 10, len = 11, i = 12;
  opLocalGet(b, 0); opLoadI32(b, 0); opLocalSet(b, baseTag);
  opLocalGet(b, baseTag); opI32Const(b, TAG_OBJ); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLoadI64(b, 8); opI32WrapI64(b);
  opLocalGet(b, 1); opLocalGet(b, 2); opLocalGet(b, 3);
  opCall(b, H_OBJ_SET);
  opReturn(b);
  opEnd(b);
  opLocalGet(b, baseTag); opI32Const(b, TAG_PTR); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, block);
  emitPtrAlive(b, rt, block);
  opLocalGet(b, block); opLoadI32(b, 0); opI32Const(b, 4); opI32Ne(b);
  opIf(b, 0x40);
  opReturn(b);
  opEnd(b);
  opLocalGet(b, block); opLoadI32(b, 12);
  opLocalGet(b, 1); opLocalGet(b, 2);
  opCall(b, H_FIELD_FIND);
  opLocalTee(b, entry);
  opI32Eqz(b);
  emitFailIf(b, rt->addrErrUnknownField, rt->lenErrUnknownField);
  opLocalGet(b, block); opLoadI32(b, 24);
  opLocalGet(b, entry); opLoadI32(b, 12);
  opI32Add(b);
  opLocalSet(b, p);
  opLocalGet(b, entry); opLoadI32(b, 16); opLocalSet(b, kind);
  /* kind 0: number */
  opLocalGet(b, kind); opI32Const(b, 0); opI32Eq(b);
  opIf(b, 0x40);
  emitRequireNumber(b, rt, 3);
  opLocalGet(b, p);
  emitNumberToI64(b, 3);
  opStoreI64(b, 0);
  opReturn(b);
  opEnd(b);
  /* kind 1: decimal */
  opLocalGet(b, kind); opI32Const(b, 1); opI32Eq(b);
  opIf(b, 0x40);
  emitRequireNumber(b, rt, 3);
  opLocalGet(b, p);
  emitNumberToF64Bits(b, 3);
  opStoreI64(b, 0);
  opReturn(b);
  opEnd(b);
  /* kind 2: boolean */
  opLocalGet(b, kind); opI32Const(b, 2); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 3); opLoadI32(b, 0); opI32Const(b, TAG_BOOL); opI32Ne(b);
  emitFailIf(b, rt->addrErrExpectsBool, rt->lenErrExpectsBool);
  opLocalGet(b, p);
  opLocalGet(b, 3); opLoadI64(b, 8); opI32WrapI64(b);
  opStore8(b, 0);
  opReturn(b);
  opEnd(b);
  /* kind 4: struct */
  opLocalGet(b, kind); opI32Const(b, 4); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 3); opLoadI32(b, 0); opI32Const(b, TAG_PTR); opI32Ne(b);
  emitFailIf(b, rt->addrErrExpectsStruct, rt->lenErrExpectsStruct);
  opLocalGet(b, 3); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, srcBlock);
  opLocalGet(b, srcBlock); opI32Eqz(b);
  emitFailIf(b, rt->addrErrExpectsStruct, rt->lenErrExpectsStruct);
  opLocalGet(b, srcBlock); opLoadI32(b, 20);
  emitFailIf(b, rt->addrErrExpectsStruct, rt->lenErrExpectsStruct);
  opLocalGet(b, srcBlock); opLoadI32(b, 24); opI32Eqz(b);
  emitFailIf(b, rt->addrErrExpectsStruct, rt->lenErrExpectsStruct);
  opLocalGet(b, srcBlock); opLoadI32(b, 12);
  opLocalGet(b, entry); opLoadI32(b, 24);
  opI32Ne(b);
  emitFailIf(b, rt->addrErrExpectsStruct, rt->lenErrExpectsStruct);
  opLocalGet(b, srcBlock); opLoadI32(b, 24); opLocalSet(b, srcData);
  opLocalGet(b, entry); opLoadI32(b, 20); opLocalSet(b, len);
  emitByteCopy(b, p, srcData, len, i);
  opReturn(b);
  opEnd(b);
  opReturn(b);
  opEnd(b);
}

/* H_RENDER: (dst, vptr, printMode)->() */
void buildRender(WBuf *b, RtLayout *rt) {
  uint32_t tag = 3, ptrObj = 4, acc = 5, tmp = 6, next = 7, i = 8,
           len = 9, items = 10, elem = 11, node = 12, first = 13,
           pair = 14, valstr = 15;
  opLocalGet(b, 1); opLoadI32(b, 0); opLocalSet(b, tag);

  /* string */
  opLocalGet(b, tag); opI32Const(b, TAG_STR); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0); opLocalGet(b, 1); opCall(b, H_COPY);
  opReturn(b);
  opEnd(b);

  /* null */
  opLocalGet(b, tag); opI32Eqz(b);
  opIf(b, 0x40);
  opLocalGet(b, 2);
  opIf(b, 0x40);
  opLocalGet(b, 0); opI32Const(b, (int32_t)rt->addrNull); opI32Const(b, 4);
  opCall(b, H_SETSTR);
  opElse(b);
  opLocalGet(b, 0); opI32Const(b, (int32_t)rt->addrNull); opI32Const(b, 4);
  opCall(b, H_SETSTR);
  opEnd(b);
  opReturn(b);
  opEnd(b);

  /* number / decimal / boolean */
  opLocalGet(b, tag); opI32Const(b, TAG_NUM); opI32Eq(b);
  opLocalGet(b, tag); opI32Const(b, TAG_DEC); opI32Eq(b);
  opI32Or(b);
  opLocalGet(b, tag); opI32Const(b, TAG_BOOL); opI32Eq(b);
  opI32Or(b);
  opIf(b, 0x40);
  opI32Const(b, 8); opCall(b, H_ALLOC); opLocalSet(b, pair);
  opLocalGet(b, 1); opLocalGet(b, pair); opCall(b, H_TEXT);
  opLocalGet(b, 0); opI32Const(b, TAG_STR); opStoreI32(b, 0);
  opLocalGet(b, 0); opLocalGet(b, pair); opLoadI32(b, 4); opStoreI32(b, 4);
  opLocalGet(b, 0);
  opLocalGet(b, pair); opLoadI32(b, 0); opI64ExtendI32U(b);
  opStoreI64(b, 8);
  opReturn(b);
  opEnd(b);

  /* array */
  opLocalGet(b, tag); opI32Const(b, TAG_ARR); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, ptrObj);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, acc);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, tmp);
  opLocalGet(b, acc); opI32Const(b, (int32_t)rt->addrLBracket); opI32Const(b, 1);
  opCall(b, H_SETSTR);
  opLocalGet(b, ptrObj); opLoadI32(b, 0); opLocalSet(b, len);
  opLocalGet(b, ptrObj); opLoadI32(b, 8); opLocalSet(b, items);
  opI32Const(b, 0); opLocalSet(b, i);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
  opLocalGet(b, i); opLocalGet(b, len); opI32GeU(b); opBrIf(b, 1);
  opLocalGet(b, i); opI32Const(b, 0); opI32GtS(b);
  opIf(b, 0x40);
  opLocalGet(b, tmp); opI32Const(b, (int32_t)rt->addrCommaSpace); opI32Const(b, 2);
  opCall(b, H_SETSTR);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, next);
  opLocalGet(b, next); opLocalGet(b, acc); opLocalGet(b, tmp); opCall(b, H_ADD);
  opLocalGet(b, next); opLocalSet(b, acc);
  opEnd(b);
  opLocalGet(b, items); opLocalGet(b, i); opI32Const(b, 16); opI32Mul(b);
  opI32Add(b); opLocalSet(b, elem);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, valstr);
  opLocalGet(b, valstr); opLocalGet(b, elem); opLocalGet(b, 2);
  opCall(b, H_RENDER);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, next);
  opLocalGet(b, next); opLocalGet(b, acc); opLocalGet(b, valstr); opCall(b, H_ADD);
  opLocalGet(b, next); opLocalSet(b, acc);
  opLocalGet(b, i); opI32Const(b, 1); opI32Add(b); opLocalSet(b, i);
  opBr(b, 0);
  opEnd(b);
  opEnd(b);
  opLocalGet(b, tmp); opI32Const(b, (int32_t)rt->addrRBracket); opI32Const(b, 1);
  opCall(b, H_SETSTR);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, next);
  opLocalGet(b, next); opLocalGet(b, acc); opLocalGet(b, tmp); opCall(b, H_ADD);
  opLocalGet(b, next); opLocalSet(b, acc);
  opLocalGet(b, 0); opLocalGet(b, acc); opCall(b, H_COPY);
  opReturn(b);
  opEnd(b);

  /* object */
  opLocalGet(b, tag); opI32Const(b, TAG_OBJ); opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, ptrObj);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, acc);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, tmp);
  opLocalGet(b, acc); opI32Const(b, (int32_t)rt->addrLBrace); opI32Const(b, 1);
  opCall(b, H_SETSTR);
  opLocalGet(b, ptrObj); opLoadI32(b, 0); opLocalSet(b, node);
  opI32Const(b, 1); opLocalSet(b, first);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
  opLocalGet(b, node); opI32Eqz(b); opBrIf(b, 1);
  opLocalGet(b, first); opI32Eqz(b);
  opIf(b, 0x40);
  opLocalGet(b, tmp); opI32Const(b, (int32_t)rt->addrCommaSpace); opI32Const(b, 2);
  opCall(b, H_SETSTR);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, next);
  opLocalGet(b, next); opLocalGet(b, acc); opLocalGet(b, tmp); opCall(b, H_ADD);
  opLocalGet(b, next); opLocalSet(b, acc);
  opEnd(b);
  opI32Const(b, 0); opLocalSet(b, first);
  opLocalGet(b, tmp);
  opLocalGet(b, node); opLoadI32(b, 4);
  opLocalGet(b, node); opLoadI32(b, 8);
  opCall(b, H_SETSTR);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, next);
  opLocalGet(b, next); opLocalGet(b, acc); opLocalGet(b, tmp); opCall(b, H_ADD);
  opLocalGet(b, next); opLocalSet(b, acc);
  opLocalGet(b, tmp); opI32Const(b, (int32_t)rt->addrColonSpace); opI32Const(b, 2);
  opCall(b, H_SETSTR);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, next);
  opLocalGet(b, next); opLocalGet(b, acc); opLocalGet(b, tmp); opCall(b, H_ADD);
  opLocalGet(b, next); opLocalSet(b, acc);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, valstr);
  opLocalGet(b, valstr);
  opLocalGet(b, node); opI32Const(b, 16); opI32Add(b);
  opLocalGet(b, 2);
  opCall(b, H_RENDER);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, next);
  opLocalGet(b, next); opLocalGet(b, acc); opLocalGet(b, valstr); opCall(b, H_ADD);
  opLocalGet(b, next); opLocalSet(b, acc);
  opLocalGet(b, node); opLoadI32(b, 0); opLocalSet(b, node);
  opBr(b, 0);
  opEnd(b);
  opEnd(b);
  opLocalGet(b, tmp); opI32Const(b, (int32_t)rt->addrRBrace); opI32Const(b, 1);
  opCall(b, H_SETSTR);
  opI32Const(b, 16); opCall(b, H_ALLOC); opLocalSet(b, next);
  opLocalGet(b, next); opLocalGet(b, acc); opLocalGet(b, tmp); opCall(b, H_ADD);
  opLocalGet(b, next); opLocalSet(b, acc);
  opLocalGet(b, 0); opLocalGet(b, acc); opCall(b, H_COPY);
  opReturn(b);
  opEnd(b);

  /* fallback */
  opLocalGet(b, 0); opI32Const(b, (int32_t)rt->addrUndef); opI32Const(b, 9);
  opCall(b, H_SETSTR);
}

/* ==================== metode string/array ==================== */
/* Sel nilai 16 byte: tag@0, len@4, payload@8 (string: ptr byte; array:
 * pointer header [len, cap, items]). Helper di bawah mengikuti semantik
 * interpreter untuk ASCII, tanpa import host baru. */

static void emitSetBoolCell(WBuf *b, uint32_t cellLocal, bool value) {
  opLocalGet(b, cellLocal); opI32Const(b, TAG_BOOL); opStoreI32(b, 0);
  opLocalGet(b, cellLocal); opI32Const(b, 0); opStoreI32(b, 4);
  opLocalGet(b, cellLocal); opI64Const(b, value ? 1 : 0); opStoreI64(b, 8);
}

static void emitByteAt(WBuf *b, uint32_t ptrLocal, uint32_t idxLocal) {
  opLocalGet(b, ptrLocal); opLocalGet(b, idxLocal); opI32Add(b);
  opLoad8U(b, 0);
}

/* H_STR_SLICE: (dst, s, from, to)->(). `to` non-number = akhir string.
 * Indeks negatif dihitung dari belakang, lalu di-clamp (sama dengan
 * interpreter string.slice). */
void buildStrSlice(WBuf *b) {
  uint32_t start = 4, end = 5, len = 6, src = 7, out = 8, i = 9, n = 10;
  opLocalGet(b, 1); opLoadI32(b, 0); opI32Const(b, TAG_STR); opI32Ne(b);
  opIf(b, 0x40); emitNullCell(b, 0); opReturn(b); opEnd(b);

  opLocalGet(b, 1); opLoadI32(b, 4); opLocalSet(b, len);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, src);

  opI32Const(b, 0); opLocalSet(b, start);
  opLocalGet(b, 2); opLoadI32(b, 0); opI32Const(b, TAG_NUM); opI32Eq(b);
  opIf(b, 0x40);
    opLocalGet(b, 2); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, start);
  opEnd(b);
  opLocalGet(b, len); opLocalSet(b, end);
  opLocalGet(b, 3); opLoadI32(b, 0); opI32Const(b, TAG_NUM); opI32Eq(b);
  opIf(b, 0x40);
    opLocalGet(b, 3); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, end);
  opEnd(b);

  opLocalGet(b, start); opI32Const(b, 0); opI32LtS(b);
  opIf(b, 0x40);
    opLocalGet(b, len); opLocalGet(b, start); opI32Add(b); opLocalSet(b, start);
  opEnd(b);
  opLocalGet(b, end); opI32Const(b, 0); opI32LtS(b);
  opIf(b, 0x40);
    opLocalGet(b, len); opLocalGet(b, end); opI32Add(b); opLocalSet(b, end);
  opEnd(b);

  opLocalGet(b, start); opI32Const(b, 0); opI32LtS(b);
  opIf(b, 0x40); opI32Const(b, 0); opLocalSet(b, start); opEnd(b);
  opLocalGet(b, end); opLocalGet(b, len); opI32GtS(b);
  opIf(b, 0x40); opLocalGet(b, len); opLocalSet(b, end); opEnd(b);
  opLocalGet(b, start); opLocalGet(b, len); opI32GtS(b);
  opIf(b, 0x40); opLocalGet(b, len); opLocalSet(b, start); opEnd(b);

  /* start >= end -> string kosong */
  opLocalGet(b, start); opLocalGet(b, end); opI32GeS(b);
  opIf(b, 0x40);
    opI32Const(b, 1); opCall(b, H_ALLOC); opLocalSet(b, out);
    opLocalGet(b, out); opI32Const(b, 0); opStore8(b, 0);
    opLocalGet(b, 0); opI32Const(b, TAG_STR); opStoreI32(b, 0);
    opLocalGet(b, 0); opI32Const(b, 0); opStoreI32(b, 4);
    opLocalGet(b, 0); opLocalGet(b, out); opI64ExtendI32U(b); opStoreI64(b, 8);
    opReturn(b);
  opEnd(b);

  opLocalGet(b, end); opLocalGet(b, start); opI32Sub(b); opLocalSet(b, n);
  opLocalGet(b, n); opCall(b, H_ALLOC); opLocalSet(b, out);
  opI32Const(b, 0); opLocalSet(b, i);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
    opLocalGet(b, i); opLocalGet(b, n); opI32GeS(b); opBrIf(b, 1);
    opLocalGet(b, out); opLocalGet(b, i); opI32Add(b);
    opLocalGet(b, src); opLocalGet(b, start); opI32Add(b);
    opLocalGet(b, i); opI32Add(b); opLoad8U(b, 0);
    opStore8(b, 0);
    opLocalGet(b, i); opI32Const(b, 1); opI32Add(b); opLocalSet(b, i);
    opBr(b, 0);
  opEnd(b);
  opEnd(b);

  opLocalGet(b, 0); opI32Const(b, TAG_STR); opStoreI32(b, 0);
  opLocalGet(b, 0); opLocalGet(b, n); opStoreI32(b, 4);
  opLocalGet(b, 0); opLocalGet(b, out); opI64ExtendI32U(b); opStoreI64(b, 8);
}

/* H_STR_LOWER/upper: (dst, s)->(). ASCII saja. */
void buildStrCase(WBuf *b, bool lower) {
  uint32_t len = 2, src = 3, out = 4, i = 5, c = 6;
  opLocalGet(b, 1); opLoadI32(b, 0); opI32Const(b, TAG_STR); opI32Ne(b);
  opIf(b, 0x40); emitNullCell(b, 0); opReturn(b); opEnd(b);

  opLocalGet(b, 1); opLoadI32(b, 4); opLocalSet(b, len);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, src);
  opLocalGet(b, len); opI32Const(b, 1); opI32Add(b); opCall(b, H_ALLOC);
  opLocalSet(b, out);

  opI32Const(b, 0); opLocalSet(b, i);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
    opLocalGet(b, i); opLocalGet(b, len); opI32GeS(b); opBrIf(b, 1);
    emitByteAt(b, src, i); opLocalSet(b, c);
    if (lower) {
      opLocalGet(b, c); opI32Const(b, 65); opI32GeS(b);
      opLocalGet(b, c); opI32Const(b, 90); opI32LeS(b);
      opI32And(b);
      opIf(b, 0x40);
        opLocalGet(b, c); opI32Const(b, 32); opI32Add(b); opLocalSet(b, c);
      opEnd(b);
    } else {
      opLocalGet(b, c); opI32Const(b, 97); opI32GeS(b);
      opLocalGet(b, c); opI32Const(b, 122); opI32LeS(b);
      opI32And(b);
      opIf(b, 0x40);
        opLocalGet(b, c); opI32Const(b, 32); opI32Sub(b); opLocalSet(b, c);
      opEnd(b);
    }
    opLocalGet(b, out); opLocalGet(b, i); opI32Add(b);
    opLocalGet(b, c); opStore8(b, 0);
    opLocalGet(b, i); opI32Const(b, 1); opI32Add(b); opLocalSet(b, i);
    opBr(b, 0);
  opEnd(b);
  opEnd(b);
  opLocalGet(b, out); opLocalGet(b, len); opI32Add(b); opI32Const(b, 0);
  opStore8(b, 0);

  opLocalGet(b, 0); opI32Const(b, TAG_STR); opStoreI32(b, 0);
  opLocalGet(b, 0); opLocalGet(b, len); opStoreI32(b, 4);
  opLocalGet(b, 0); opLocalGet(b, out); opI64ExtendI32U(b); opStoreI64(b, 8);
}

/* H_STR_TRIM: (dst, s)->(). Buang spasi/tab/newline di kedua ujung. */
void buildStrTrim(WBuf *b) {
  uint32_t len = 2, src = 3, start = 4, end = 5, out = 6, i = 7, n = 8;
  opLocalGet(b, 1); opLoadI32(b, 0); opI32Const(b, TAG_STR); opI32Ne(b);
  opIf(b, 0x40); emitNullCell(b, 0); opReturn(b); opEnd(b);

  opLocalGet(b, 1); opLoadI32(b, 4); opLocalSet(b, len);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, src);

  opI32Const(b, 0); opLocalSet(b, start);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
    opLocalGet(b, start); opLocalGet(b, len); opI32GeS(b); opBrIf(b, 1);
    emitByteAt(b, src, start); opI32Const(b, 32); opI32GtU(b); opBrIf(b, 1);
    opLocalGet(b, start); opI32Const(b, 1); opI32Add(b); opLocalSet(b, start);
    opBr(b, 0);
  opEnd(b);
  opEnd(b);

  opLocalGet(b, len); opLocalSet(b, end);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
    opLocalGet(b, end); opLocalGet(b, start); opI32LeS(b); opBrIf(b, 1);
    /* src[end-1] <= 32 -> trim */
    opLocalGet(b, src); opLocalGet(b, end); opI32Add(b); opI32Const(b, 1);
    opI32Sub(b); opLoad8U(b, 0); opI32Const(b, 32); opI32GtU(b); opBrIf(b, 1);
    opLocalGet(b, end); opI32Const(b, 1); opI32Sub(b); opLocalSet(b, end);
    opBr(b, 0);
  opEnd(b);
  opEnd(b);

  opLocalGet(b, end); opLocalGet(b, start); opI32Sub(b); opLocalSet(b, n);
  opLocalGet(b, n); opI32Const(b, 1); opI32Add(b); opCall(b, H_ALLOC);
  opLocalSet(b, out);
  opI32Const(b, 0); opLocalSet(b, i);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
    opLocalGet(b, i); opLocalGet(b, n); opI32GeS(b); opBrIf(b, 1);
    opLocalGet(b, out); opLocalGet(b, i); opI32Add(b);
    opLocalGet(b, src); opLocalGet(b, start); opI32Add(b);
    opLocalGet(b, i); opI32Add(b); opLoad8U(b, 0);
    opStore8(b, 0);
    opLocalGet(b, i); opI32Const(b, 1); opI32Add(b); opLocalSet(b, i);
    opBr(b, 0);
  opEnd(b);
  opEnd(b);
  opLocalGet(b, out); opLocalGet(b, n); opI32Add(b); opI32Const(b, 0);
  opStore8(b, 0);

  opLocalGet(b, 0); opI32Const(b, TAG_STR); opStoreI32(b, 0);
  opLocalGet(b, 0); opLocalGet(b, n); opStoreI32(b, 4);
  opLocalGet(b, 0); opLocalGet(b, out); opI64ExtendI32U(b); opStoreI64(b, 8);
}

/* H_STR_CONTAINS/startsWith/endsWith: (dst, s, sub)->().
 * mode 0 = contains, 1 = startsWith, 2 = endsWith. */
void buildStrMatch(WBuf *b, int mode) {
  uint32_t len = 3, src = 4, slen = 5, sub = 6, i = 7, j = 8, ok = 9,
           found = 10;
  opLocalGet(b, 1); opLoadI32(b, 0); opI32Const(b, TAG_STR); opI32Ne(b);
  opLocalGet(b, 2); opLoadI32(b, 0); opI32Const(b, TAG_STR); opI32Ne(b);
  opI32Or(b);
  opIf(b, 0x40);
    emitSetBoolCell(b, 0, false);
    opReturn(b);
  opEnd(b);

  opLocalGet(b, 1); opLoadI32(b, 4); opLocalSet(b, len);
  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, src);
  opLocalGet(b, 2); opLoadI32(b, 4); opLocalSet(b, slen);
  opLocalGet(b, 2); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, sub);
  opI32Const(b, 0); opLocalSet(b, found);

  /* sub lebih panjang dari s -> tidak mungkin cocok */
  opLocalGet(b, slen); opLocalGet(b, len); opI32GtS(b);
  opIf(b, 0x40);
    emitSetBoolCell(b, 0, false);
    opReturn(b);
  opEnd(b);

  if (mode == 0) {
    /* scan tiap offset sampai sisa cukup */
    opI32Const(b, 0); opLocalSet(b, i);
    opBlock(b, 0x40);
    opLoop(b, 0x40);
      opLocalGet(b, i); opLocalGet(b, slen); opI32Add(b);
      opLocalGet(b, len); opI32GtS(b); opBrIf(b, 1);
      opI32Const(b, 0); opLocalSet(b, j);
      opI32Const(b, 1); opLocalSet(b, ok);
      opBlock(b, 0x40);
      opLoop(b, 0x40);
        opLocalGet(b, j); opLocalGet(b, slen); opI32GeS(b); opBrIf(b, 1);
        opLocalGet(b, src); opLocalGet(b, i); opI32Add(b);
        opLocalGet(b, j); opI32Add(b); opLoad8U(b, 0);
        opLocalGet(b, sub); opLocalGet(b, j); opI32Add(b); opLoad8U(b, 0);
        opI32Ne(b);
        opIf(b, 0x40);
          opI32Const(b, 0); opLocalSet(b, ok); opBr(b, 2);
        opEnd(b);
        opLocalGet(b, j); opI32Const(b, 1); opI32Add(b); opLocalSet(b, j);
        opBr(b, 0);
      opEnd(b);
      opEnd(b);
      opLocalGet(b, ok);
      opIf(b, 0x40);
        opI32Const(b, 1); opLocalSet(b, found); opBr(b, 2);
      opEnd(b);
      opLocalGet(b, i); opI32Const(b, 1); opI32Add(b); opLocalSet(b, i);
      opBr(b, 0);
    opEnd(b);
    opEnd(b);
  } else {
    /* i = offset awal (0 atau len-slen), bandingkan sekali */
    opI32Const(b, 0); opLocalSet(b, i);
    if (mode == 2) {
      opLocalGet(b, len); opLocalGet(b, slen); opI32Sub(b); opLocalSet(b, i);
    }
    opI32Const(b, 0); opLocalSet(b, j);
    opI32Const(b, 1); opLocalSet(b, ok);
    opBlock(b, 0x40);
    opLoop(b, 0x40);
      opLocalGet(b, j); opLocalGet(b, slen); opI32GeS(b); opBrIf(b, 1);
      opLocalGet(b, src); opLocalGet(b, i); opI32Add(b);
      opLocalGet(b, j); opI32Add(b); opLoad8U(b, 0);
      opLocalGet(b, sub); opLocalGet(b, j); opI32Add(b); opLoad8U(b, 0);
      opI32Ne(b);
      opIf(b, 0x40);
        opI32Const(b, 0); opLocalSet(b, ok); opBr(b, 2);
      opEnd(b);
      opLocalGet(b, j); opI32Const(b, 1); opI32Add(b); opLocalSet(b, j);
      opBr(b, 0);
    opEnd(b);
    opEnd(b);
    opLocalGet(b, ok); opLocalSet(b, found);
  }

  emitSetBoolCell(b, 0, false);
  opLocalGet(b, found);
  opIf(b, 0x40);
    emitSetBoolCell(b, 0, true);
  opEnd(b);
}

/* H_ARR_PUSH: (dst, arr, val)->() — tambah satu nilai, dst = arr. */
void buildArrPush(WBuf *b) {
  uint32_t hdr = 3, len = 4, cap = 5, items = 6, newcap = 7, newitems = 8,
           i = 9;
  opLocalGet(b, 1); opLoadI32(b, 0); opI32Const(b, TAG_ARR); opI32Ne(b);
  opIf(b, 0x40); emitNullCell(b, 0); opReturn(b); opEnd(b);

  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, hdr);
  opLocalGet(b, hdr); opLoadI32(b, 0); opLocalSet(b, len);
  opLocalGet(b, hdr); opLoadI32(b, 4); opLocalSet(b, cap);
  opLocalGet(b, len); opLocalGet(b, cap); opI32Eq(b);
  opIf(b, 0x40);
    opI32Const(b, 4); opLocalSet(b, newcap);
    opLocalGet(b, cap);
    opIf(b, 0x40);
      opLocalGet(b, cap); opI32Const(b, 2); opI32Mul(b); opLocalSet(b, newcap);
    opEnd(b);
    opLocalGet(b, newcap); opI32Const(b, 16); opI32Mul(b); opCall(b, H_ALLOC);
    opLocalSet(b, newitems);
    opLocalGet(b, hdr); opLoadI32(b, 8); opLocalSet(b, items);
    opI32Const(b, 0); opLocalSet(b, i);
    opBlock(b, 0x40);
    opLoop(b, 0x40);
      opLocalGet(b, i); opLocalGet(b, len); opI32GeS(b); opBrIf(b, 1);
      opLocalGet(b, newitems); opLocalGet(b, i); opI32Const(b, 16); opI32Mul(b);
      opI32Add(b);
      opLocalGet(b, items); opLocalGet(b, i); opI32Const(b, 16); opI32Mul(b);
      opI32Add(b);
      opCall(b, H_COPY);
      opLocalGet(b, i); opI32Const(b, 1); opI32Add(b); opLocalSet(b, i);
      opBr(b, 0);
    opEnd(b);
    opEnd(b);
    opLocalGet(b, hdr); opLocalGet(b, newcap); opStoreI32(b, 4);
    opLocalGet(b, hdr); opLocalGet(b, newitems); opStoreI32(b, 8);
  opEnd(b);

  opLocalGet(b, hdr); opLoadI32(b, 8); opLocalSet(b, items);
  opLocalGet(b, items); opLocalGet(b, len); opI32Const(b, 16); opI32Mul(b);
  opI32Add(b);
  opLocalGet(b, 2);
  opCall(b, H_COPY);
  opLocalGet(b, hdr); opLocalGet(b, len); opI32Const(b, 1); opI32Add(b);
  opStoreI32(b, 0);
  opLocalGet(b, 0); opLocalGet(b, 1); opCall(b, H_COPY);
}

/* H_ARR_POP: (dst, arr)->() — ambil nilai terakhir (null bila kosong). */
void buildArrPop(WBuf *b) {
  uint32_t hdr = 2, len = 3;
  opLocalGet(b, 1); opLoadI32(b, 0); opI32Const(b, TAG_ARR); opI32Ne(b);
  opIf(b, 0x40); emitNullCell(b, 0); opReturn(b); opEnd(b);

  opLocalGet(b, 1); opLoadI64(b, 8); opI32WrapI64(b); opLocalSet(b, hdr);
  opLocalGet(b, hdr); opLoadI32(b, 0); opLocalSet(b, len);
  opLocalGet(b, len); opI32Eqz(b);
  opIf(b, 0x40); emitNullCell(b, 0); opReturn(b); opEnd(b);

  opLocalGet(b, hdr); opLocalGet(b, len); opI32Const(b, 1); opI32Sub(b);
  opStoreI32(b, 0);
  opLocalGet(b, 0);
  opLocalGet(b, hdr); opLoadI32(b, 8);
  opLocalGet(b, len); opI32Const(b, 1); opI32Sub(b); opI32Const(b, 16);
  opI32Mul(b); opI32Add(b);
  opCall(b, H_COPY);
}
