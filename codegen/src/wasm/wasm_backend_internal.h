#ifndef RUPA_WASM_BACKEND_INTERNAL_H
#define RUPA_WASM_BACKEND_INTERNAL_H

/*
 * wasm_backend_internal.h — kontrak internal backend WASM Track B.
 * Tipe, konstanta, dan prototipe lintas unit:
 *   wasm_emit.c            WBuf + encoder instruction
 *   wasm_runtime_data.c    object/array/member/index/render + layout string
 *   wasm_runtime_core.c    helper nilai/aritmetika/print/dasar
 *   wasm_runtime_format.c  helper format/decimal
 *   wasm_frames.c          konstanta, frame map, global modul
 *   wasm_codegen.c         codegen fungsi + closure/environment
 *   wasm_backend.c         perakitan module + compileIRWasm
 */

#include "rupa.h"

#include <math.h>
#include <stdint.h>
#include <stdarg.h>

#define PAGE_SIZE 65536
#define INITIAL_PAGES 16
#define STACK_BASE 65536
#define HEAP_BASE 262144
#define SCRATCH_IOVEC 0
#define SCRATCH_NWRITTEN 8
#define SCRATCH_DISCARD 64
#define SCRATCH_PAIR 80
#define RUNTIME_BASE 1024

#define TAG_NULL 0
#define TAG_NUM 1
#define TAG_BOOL 2
#define TAG_STR 3
#define TAG_ARR 4
#define TAG_OBJ 5
#define TAG_DEC 6
/* Closure: payload i64 = ((uint64_t)envPtr << 32) | tableIndex. tableIndex
 * adalah indeks entri tabel funcref (= USER_BASE + k), envPtr 0 bila tanpa capture. */
#define TAG_FN 7
/* Blok memori `new T(n)`: payload i64 = alamat header RBlock di linear
 * memory (kind/elemSize/count/typeId/isView/freed/data). */
#define TAG_PTR 8

/* Imported function indices. */
#define IMP_FD_WRITE 0
#define IMP_PROC_EXIT 1
#define IMP_DOM_QUERY 2
#define IMP_DOM_CREATE 3
#define IMP_DOM_CREATE_TEXT 4
#define IMP_DOM_SET_TEXT 5
#define IMP_DOM_SET_ATTR 6
#define IMP_DOM_REMOVE_ATTR 7
#define IMP_DOM_APPEND 8
#define IMP_DOM_ADD_EVENT 9
#define IMP_DOM_SET_PROP 10
#define IMP_DOM_INSERT_BEFORE 11
#define IMP_DOM_REMOVE 12
#define IMP_DOM_MOVE 13
#define IMP_DOM_REMOVE_EVENT 14
#define IMP_DOM_FOCUS 15
#define IMP_DOM_SCROLL_INTO_VIEW 16
#define IMP_DOM_BATCH_BEGIN 17
#define IMP_DOM_BATCH_END 18
#define IMP_LOG_WRITE 19
#define IMP_STORAGE_GET 20
#define IMP_STORAGE_SET 21
#define IMP_NAV_PUSH 22
#define IMP_NAV_REPLACE 23
#define IMP_NAV_CURRENT 24
#define IMP_ENV_NOW_MS 25
#define IMP_ENV_RANDOM 26
#define IMP_TIMER_SET 27
#define IMP_TIMER_CLEAR 28
#define IMP_QUEUE_MICROTASK 29
#define IMP_NET_FETCH 30
#define IMP_NET_ABORT 31
#define IMP_DOM_GET_VALUE 32
#define IMP_AUDIO_PLAY 33
#define IMP_AUDIO_LOOP 34
#define IMP_AUDIO_STOP_LOOP 35
#define IMP_DOM_GET_CHECKED 36
#define IMP_DOM_TOGGLE_CLASS 37
#define IMP_EVENT_TYPE 38
#define IMP_EVENT_ID 39
#define IMP_EVENT_VALUE 40
#define IMP_EVENT_CHECKED 41
/* Import DOM/platform hanya ditambahkan bila program memakai builtin host*;
 * modul WASI murni tetap bisa dijalankan wasmtime tanpa stub host. Offset
 * hanya diimpor yang dipakai; total import = 2 WASI + jumlah host terpakai,
 * dan indeks helper ikut bergeser sebesar total import itu. */
#define IMP_COUNT 42
#define IMP_WASI_COUNT 2

extern uint32_t gWasmImportBase;
/* Peta id IMP_* -> indeks import aktual; 0 untuk host yang tidak dipakai
 * (indeks 0/1 milik WASI fd_write/proc_exit). */
extern uint32_t gWasmImportMap[IMP_COUNT];
#define WASM_HOST_USED(imp) (gWasmImportMap[(imp)] != 0)

/* Helper function indices (setelah import). */
#define H_TRUTHY (gWasmImportBase + 0)
#define H_EQ (gWasmImportBase + 1)
#define H_CMP (gWasmImportBase + 2)
#define H_ALLOC (gWasmImportBase + 3)
#define H_TEXT (gWasmImportBase + 4)
#define H_ADD (gWasmImportBase + 5)
#define H_WRITE (gWasmImportBase + 6)
#define H_DIE (gWasmImportBase + 7)
#define H_PUTVAL (gWasmImportBase + 8)
#define H_PRINT (gWasmImportBase + 9)
#define H_SUB (gWasmImportBase + 10)
#define H_MUL (gWasmImportBase + 11)
#define H_NEG (gWasmImportBase + 12)
#define H_NOT (gWasmImportBase + 13)
#define H_SETBOOL (gWasmImportBase + 14)
#define H_ARR_NEW (gWasmImportBase + 15)
#define H_OBJ_NEW (gWasmImportBase + 16)
#define H_MEMEQ (gWasmImportBase + 17)
#define H_OBJ_FIND (gWasmImportBase + 18)
#define H_OBJ_GET (gWasmImportBase + 19)
#define H_OBJ_SET (gWasmImportBase + 20)
#define H_INDEX_GET (gWasmImportBase + 21)
#define H_INDEX_SET (gWasmImportBase + 22)
#define H_MEMBER_GET (gWasmImportBase + 23)
#define H_MEMBER_SET (gWasmImportBase + 24)
#define H_RENDER (gWasmImportBase + 25)
#define H_COPY (gWasmImportBase + 26)
#define H_SETSTR (gWasmImportBase + 27)
#define H_NUMRES (gWasmImportBase + 28)
#define H_DIV (gWasmImportBase + 29)
#define H_MOD (gWasmImportBase + 30)
#define H_DECTEXT (gWasmImportBase + 31)
#define H_FMTSTR (gWasmImportBase + 32)
#define H_FMTINT (gWasmImportBase + 33)
#define H_FMTFLT (gWasmImportBase + 34)
#define H_TOTEXT (gWasmImportBase + 35)
#define H_DOM_QUERY (gWasmImportBase + 36)
#define H_DOM_CREATE (gWasmImportBase + 37)
#define H_DOM_TEXT (gWasmImportBase + 38)
#define H_DOM_SET_TEXT (gWasmImportBase + 39)
#define H_DOM_SET_ATTR (gWasmImportBase + 40)
#define H_DOM_APPEND (gWasmImportBase + 41)
#define H_DOM_ON (gWasmImportBase + 42)
#define H_LOG_WRITE (gWasmImportBase + 43)
#define H_STORAGE_GET (gWasmImportBase + 44)
#define H_STORAGE_SET (gWasmImportBase + 45)
#define H_NAV_PUSH (gWasmImportBase + 46)
#define H_NAV_REPLACE (gWasmImportBase + 47)
#define H_NAV_CURRENT (gWasmImportBase + 48)
#define H_NOW_MS (gWasmImportBase + 49)
#define H_RANDOM (gWasmImportBase + 50)
#define H_TIMER_SET (gWasmImportBase + 51)
#define H_TIMER_CLEAR (gWasmImportBase + 52)
#define H_QUEUE_MICROTASK (gWasmImportBase + 53)
#define H_DOM_SET_PROP (gWasmImportBase + 54)
#define H_DOM_INSERT_BEFORE (gWasmImportBase + 55)
#define H_DOM_REMOVE (gWasmImportBase + 56)
#define H_DOM_MOVE (gWasmImportBase + 57)
#define H_DOM_OFF (gWasmImportBase + 58)
#define H_DOM_FOCUS (gWasmImportBase + 59)
#define H_DOM_SCROLL (gWasmImportBase + 60)
#define H_DOM_BATCH_BEGIN (gWasmImportBase + 61)
#define H_DOM_BATCH_END (gWasmImportBase + 62)
#define H_NET_FETCH (gWasmImportBase + 63)
#define H_NET_ABORT (gWasmImportBase + 64)
#define H_TONUM (gWasmImportBase + 65)
#define H_TOSTR (gWasmImportBase + 66)
#define H_DOM_VALUE (gWasmImportBase + 67)
/* Metode string/array di luar subset method interpreter. Diturunkan IR
 * menjadi panggilan builtin ini (lihat rewrite_expr.c). */
#define H_STR_SLICE (gWasmImportBase + 68)
#define H_STR_LOWER (gWasmImportBase + 69)
#define H_STR_UPPER (gWasmImportBase + 70)
#define H_STR_TRIM (gWasmImportBase + 71)
#define H_STR_CONTAINS (gWasmImportBase + 72)
#define H_STR_STARTS (gWasmImportBase + 73)
#define H_STR_ENDS (gWasmImportBase + 74)
#define H_ARR_PUSH (gWasmImportBase + 75)
#define H_ARR_POP (gWasmImportBase + 76)
/* Error-state (maps/wasm-runtime-abi.md): global g_err = 0 (tidak ada error)
 * atau pointer ke sel pesan yang disalin ke cell persisten. */
#define G_ERR 6
/* G_TRY (indeks 7): indeks blok catch + 1 saat region try aktif, 0 bila tidak. */
#define G_TRY 7
#define H_ERR_SET (gWasmImportBase + 77)
#define H_ERR_TAKE (gWasmImportBase + 78)
/* Async/await: H_AWAIT (dst, val)->() membuka handle status/data/error;
 * H_PROMISE (dst, ok, dataPtr, errPtr)->() membangun handle promise. */
#define H_AWAIT (gWasmImportBase + 79)
#define H_PROMISE (gWasmImportBase + 80)
/* Audio: H_AUDIO_PLAY (dst, path)->() memutar efek suara di host;
 * H_AUDIO_LOOP (dst, path)->() musik latar; H_AUDIO_STOP_LOOP (dst)->(). */
#define H_AUDIO_PLAY (gWasmImportBase + 81)
#define H_AUDIO_LOOP (gWasmImportBase + 82)
#define H_AUDIO_STOP_LOOP (gWasmImportBase + 83)
/* Form binding template: H_DOM_CHECKED (dst, vNode)->() status checked;
 * H_DOM_TOGGLE_CLASS (dst, vNode, vName, vOn)->() classList.toggle. */
#define H_DOM_CHECKED (gWasmImportBase + 84)
#define H_DOM_TOGGLE_CLASS (gWasmImportBase + 85)
/* Blok memori Track B: H_MEM_NEW (dst, kind, elemSize, typeId, countCell,
 * srcCell)->(); H_MEM_SIZE (dst, ptrCell)->(); H_MEM_FREE (ptrCell)->();
 * H_FIELD_FIND (typeId, keyPtr, keyLen)->fieldEntryPtr (0 = tidak ada). */
#define H_MEM_NEW (gWasmImportBase + 86)
#define H_MEM_SIZE (gWasmImportBase + 87)
#define H_MEM_FREE (gWasmImportBase + 88)
#define H_FIELD_FIND (gWasmImportBase + 89)
#define H_MEM_VIEW (gWasmImportBase + 90)
#define H_EVENT_TYPE (gWasmImportBase + 91)
#define H_EVENT_ID (gWasmImportBase + 92)
#define H_EVENT_VALUE (gWasmImportBase + 93)
#define H_EVENT_CHECKED (gWasmImportBase + 94)
#define HELPER_COUNT 95
#define USER_BASE (gWasmImportBase + HELPER_COUNT)

/* Tabel handler event di heap: dialokasikan saat domOn pertama. */
#define HANDLER_POOL_BYTES 262144

#define TY_FD_WRITE 0
#define TY_PROC_EXIT 1
#define TY_ONE_I32_RET 2
#define TY_TWO_I32_RET 3
#define TY_THREE_I32_RET 4
#define TY_TWO_I32_VOID 5
#define TY_THREE_I32_VOID 6
#define TY_ONE_I32_VOID 7
#define TY_VOID_VOID 8
#define TY_VOID_RET_I32 9
#define TY_FOUR_I32_VOID 10
#define TY_SIX_I32_VOID 11
#define TY_VOID_RET_F64 12
#define TY_FIXED_COUNT 13

typedef struct WBuf {
  unsigned char *data;
  size_t len;
  size_t cap;
  bool oom;
} WBuf;

typedef struct RtKey {
  const char *name;
  uint32_t addr;
  uint32_t len;
} RtKey;

typedef struct RtLayout {
  uint32_t addrTrue, addrFalse, addrNull, addrUndef, addrNl, addrSpace;
  uint32_t addrLength, addrLBracket, addrRBracket, addrCommaSpace;
  uint32_t addrLBrace, addrRBrace, addrColonSpace;
  RtKey *keys;
  size_t keyCount, keyCap;
  uint32_t addrErrNumber, lenErrNumber;
  uint32_t addrErrBoolean, lenErrBoolean;
  uint32_t addrErrString, lenErrString;
  uint32_t addrErrNull, lenErrNull;
  uint32_t addrErrArray, lenErrArray;
  uint32_t addrConstErr, lenConstErr;
  uint32_t addrConstRedeclErr, lenConstRedeclErr;
  uint32_t addrAliasErr, lenAliasErr;
  uint32_t addrKeyStatus, lenKeyStatus;
  uint32_t addrKeyData, lenKeyData;
  uint32_t addrKeyError, lenKeyError;
  uint32_t addrStatusSuccess, lenStatusSuccess;
  uint32_t addrStatusError, lenStatusError;
  uint32_t addrStatusAwait, lenStatusAwait;
  uint32_t addrErrCount, lenErrCount;
  uint32_t addrErrBounds, lenErrBounds;
  uint32_t addrErrPointer, lenErrPointer;
  uint32_t addrErrIndex, lenErrIndex;
  uint32_t addrErrExpectsNumber, lenErrExpectsNumber;
  uint32_t addrErrExpectsBool, lenErrExpectsBool;
  uint32_t addrErrExpectsStruct, lenErrExpectsStruct;
  uint32_t addrErrUnknownField, lenErrUnknownField;
  uint32_t addrErrOutOfMemory, lenErrOutOfMemory;
  WBuf buffer; /* data mulai RUNTIME_BASE */
} RtLayout;

typedef struct Const {
  IRValue *v;
  uint32_t cell;
  uint32_t ptr;
  uint32_t len;
  char *bytes;
} Const;

typedef struct ConstList {
  Const *items;
  size_t count;
  size_t cap;
} ConstList;

typedef struct Var {
  IRValue *v;
  uint32_t off;
  bool isParam;
  int envIdx;       /* >=0: slot environment closure (capture lokal) */
  bool envGlobal;   /* true: env lewat g_env (body closure), false: env lokal */
  bool forceGlobal; /* capture top-level: akses sel global langsung */
} Var;

typedef struct PresVar {
  const char *name;
  bool isParam;
} PresVar;

typedef struct FrameMap {
  Var *vars;
  size_t count;
  size_t cap;
  PresVar *pres;
  size_t presCount;
  size_t presCap;
  uint32_t maxCallArgs;
  uint32_t lockBase;
  uint32_t presBase;
  uint32_t siteBase;
  bool isEntry;
} FrameMap;

typedef struct NameList {
  const char **items;
  size_t count;
  size_t cap;
} NameList;

typedef struct GlobalVar {
  const char *name;
  uint32_t off;
} GlobalVar;

typedef struct Cg {
  IRModule *ir;
  uint32_t userTypes[17]; /* indeks tipe per jumlah param; UINT32_MAX = tidak ada */
  WBuf out;       /* module output */
  WBuf code;      /* kumpulan body fungsi */
  uint32_t funcCount;
  ConstList consts;
  RtLayout rt;
  uint32_t staticBase;
  uint32_t structTableAddr;
  uint32_t structTableCount;
  GlobalVar *globals;
  size_t globalCount;
  size_t globalCap;
} Cg;

typedef struct CgErr {
  char *msg;
  size_t cap;
} CgErr;

typedef struct CapSet {
  const char **names;
  size_t count;
  size_t cap;
} CapSet;

/* ==================== Prototipe lintas unit ==================== */

void wbInit(WBuf *b);
void wbFree(WBuf *b);
bool wbReserve(WBuf *b, size_t extra);
void wbByte(WBuf *b, unsigned char c);
void wbBytes(WBuf *b, const void *data, size_t len);
void wbU32(WBuf *b, uint32_t v);
void wbI32(WBuf *b, int32_t v);
void wbI64(WBuf *b, int64_t v);
void wbStr(WBuf *b, const char *s);
void op(WBuf *b, unsigned char code);
void opBlock(WBuf *b, unsigned char resultType);
void opLoop(WBuf *b, unsigned char resultType);
void buildToNum(WBuf *b);
void buildToStr(WBuf *b);
void opIf(WBuf *b, unsigned char resultType);
void opElse(WBuf *b);
void opEnd(WBuf *b);
void opReturn(WBuf *b);
void opDrop(WBuf *b);
void opUnreachable(WBuf *b);
void opBr(WBuf *b, uint32_t depth);
void opBrIf(WBuf *b, uint32_t depth);
void opCall(WBuf *b, uint32_t idx);
void opCallIndirect(WBuf *b, uint32_t typeIdx);
void opLocalGet(WBuf *b, uint32_t idx);
void opLocalSet(WBuf *b, uint32_t idx);
void opLocalTee(WBuf *b, uint32_t idx);
void opGlobalGet(WBuf *b, uint32_t idx);
void opGlobalSet(WBuf *b, uint32_t idx);
void opI32Const(WBuf *b, int32_t v);
void opI64Const(WBuf *b, int64_t v);
void opF64Const(WBuf *b, double v);
void opMem(WBuf *b, unsigned char code, unsigned alignLog2, uint32_t off);
void opLoadI32(WBuf *b, uint32_t off);
void opLoadI64(WBuf *b, uint32_t off);
void opLoad8U(WBuf *b, uint32_t off);
void opStoreI32(WBuf *b, uint32_t off);
void opStoreI64(WBuf *b, uint32_t off);
void opStore8(WBuf *b, uint32_t off);
void opI32Eqz(WBuf *b);
void opI32Eq(WBuf *b);
void opI32Ne(WBuf *b);
void opI32LtS(WBuf *b);
void opI32LtU(WBuf *b);
void opI32GtS(WBuf *b);
void opI32GtU(WBuf *b);
void opI32LeS(WBuf *b);
void opI32LeU(WBuf *b);
void opI32GeS(WBuf *b);
void opI32GeU(WBuf *b);
void opI64Eq(WBuf *b);
void opI64Ne(WBuf *b);
void opI64LtS(WBuf *b);
void opI64GtS(WBuf *b);
void opI64LeS(WBuf *b);
void opI64GeS(WBuf *b);
void opI32Add(WBuf *b);
void opI32Sub(WBuf *b);
void opI32Mul(WBuf *b);
void opI32DivS(WBuf *b);
void opI32RemS(WBuf *b);
void opI32And(WBuf *b);
void opI32Or(WBuf *b);
void opI32Shl(WBuf *b);
void opI32ShrU(WBuf *b);
void opI64Eqz(WBuf *b);
void opI64Add(WBuf *b);
void opI64Sub(WBuf *b);
void opI64Mul(WBuf *b);
void opI64DivS(WBuf *b);
void opI64Or(WBuf *b);
void opI64Shl(WBuf *b);
void opI64ShrU(WBuf *b);
void opI64DivU(WBuf *b);
void opI64RemS(WBuf *b);
void opI64RemU(WBuf *b);
void opF64Eq(WBuf *b);
void opF64Ne(WBuf *b);
void opF64Lt(WBuf *b);
void opF64Gt(WBuf *b);
void opF64Le(WBuf *b);
void opF64Ge(WBuf *b);
void opF64Abs(WBuf *b);
void opF64Neg(WBuf *b);
void opF64Floor(WBuf *b);
void opF64Trunc(WBuf *b);
void opF64Nearest(WBuf *b);
void opF64Add(WBuf *b);
void opF64Sub(WBuf *b);
void opF64Mul(WBuf *b);
void opF64Div(WBuf *b);
void opI32WrapI64(WBuf *b);
void opI32TruncF64S(WBuf *b);
void opI64ExtendI32U(WBuf *b);
void opI64TruncF64S(WBuf *b);
void opF64ConvertI64S(WBuf *b);
void opF64ConvertI32S(WBuf *b);
void opI64ReinterpretF64(WBuf *b);
void opF64ReinterpretI64(WBuf *b);
void opSelect(WBuf *b);
void opMemorySize(WBuf *b);
void opMemoryGrow(WBuf *b);
uint32_t rtAppendString(RtLayout *rt, const char *s, uint32_t *lenOut);
void rtInit(RtLayout *rt);
void rtInternKey(RtLayout *rt, const char *name);
RtKey *rtFindKey(RtLayout *rt, const char *name);
void emitNullCell(WBuf *b, uint32_t cell);
void buildMemEq(WBuf *b);
void buildObjFind(WBuf *b);
void buildObjGet(WBuf *b);
void buildObjSet(WBuf *b);
void buildArrNew(WBuf *b);
void buildObjNew(WBuf *b);
void buildIndexGet(WBuf *b, RtLayout *rt);
void buildIndexSet(WBuf *b, RtLayout *rt);
void buildMemberGet(WBuf *b, RtLayout *rt);
void buildMemberSet(WBuf *b, RtLayout *rt);
/* Metode string/array (helper murni, tanpa import host baru). */
void buildStrSlice(WBuf *b);
void buildStrCase(WBuf *b, bool lower);
void buildStrTrim(WBuf *b);
void buildStrMatch(WBuf *b, int mode);
void buildArrPush(WBuf *b);
void buildArrPop(WBuf *b);
void buildMemNew(WBuf *b, RtLayout *rt);
void buildMemSize(WBuf *b);
void buildMemFree(WBuf *b);
void buildMemView(WBuf *b);
void buildFieldFind(WBuf *b, uint32_t tableAddr, uint32_t tableCount);
void emitByteCopy(WBuf *b, uint32_t dst, uint32_t src, uint32_t len,
                  uint32_t i);
void buildRender(WBuf *b, RtLayout *rt);
void buildTruthy(WBuf *b);
void buildEq(WBuf *b);
void emitCellToF64(WBuf *b, uint32_t ptrLocal);
void buildCmp(WBuf *b);
void buildAlloc(WBuf *b);
void buildErrSet(WBuf *b);
void buildErrTake(WBuf *b);
void buildAwait(WBuf *b, RtLayout *rt);
void buildPromise(WBuf *b, RtLayout *rt);
void buildAudioPlay(WBuf *b);
void buildAudioLoop(WBuf *b);
void buildAudioStopLoop(WBuf *b);
void buildText(WBuf *b, RtLayout *rt);
void emitIsNumericLocal(WBuf *b, uint32_t local);
void buildAdd(WBuf *b);
void buildWrite(WBuf *b);
void buildDie(WBuf *b);
void buildPutVal(WBuf *b, RtLayout *rt);
void emitPrintConstChar(WBuf *b, int32_t c);
void emitPrintCharLocal(WBuf *b, uint32_t chLocal);
void emitIsSpecChar(WBuf *b, uint32_t specLocal);
void buildPrintFn(WBuf *b, RtLayout *rt);
void buildSubMul(WBuf *b, bool isMul);
void buildDivMod(WBuf *b, bool isMod);
void buildNeg(WBuf *b);
void buildNot(WBuf *b);
void buildSetBool(WBuf *b);
void buildCopy(WBuf *b);
void buildSetStr(WBuf *b);
void buildNumRes(WBuf *b);
void dtPutConst(WBuf *b, uint32_t buf, uint32_t pos, int32_t ch);
void dtPutDbuf(WBuf *b, uint32_t buf, uint32_t pos, uint32_t dbuf,
                      uint32_t idx);
void dtPutDigit(WBuf *b, uint32_t buf, uint32_t pos, uint32_t digit);
void buildDecText(WBuf *b);
void buildFmtStr(WBuf *b);
void buildToText(WBuf *b);
void buildDomQuery(WBuf *b);
void buildDomCreate(WBuf *b);
void buildDomText(WBuf *b);
void buildDomSetText(WBuf *b);
void buildDomSetAttr(WBuf *b);
void buildDomAppend(WBuf *b);
void buildDomOn(WBuf *b);
void buildDomSetProp(WBuf *b);
void buildDomValue(WBuf *b);
void buildDomChecked(WBuf *b);
void buildEventText(WBuf *b, uint32_t impIdx);
void buildEventChecked(WBuf *b);
void buildDomToggleClass(WBuf *b);
void buildDomInsertBefore(WBuf *b);
void buildDomRemove(WBuf *b);
void buildDomMove(WBuf *b);
void buildDomOff(WBuf *b);
void buildDomFocus(WBuf *b);
void buildDomScrollIntoView(WBuf *b);
void buildDomBatchBegin(WBuf *b);
void buildDomBatchEnd(WBuf *b);
void buildLogWrite(WBuf *b);
void buildStorageGet(WBuf *b);
void buildStorageSet(WBuf *b);
void buildNavPush(WBuf *b);
void buildNavReplace(WBuf *b);
void buildNavCurrent(WBuf *b);
void buildNowMs(WBuf *b);
void buildRandom(WBuf *b);
void buildTimerSet(WBuf *b);
void buildTimerClear(WBuf *b);
void buildQueueMicrotask(WBuf *b);
void buildNetFetch(WBuf *b);
void buildNetAbort(WBuf *b);
void buildFmtInt(WBuf *b);
void emitStoreChosenChar(WBuf *b, uint32_t bufLocal, uint32_t idxLocal,
                                uint32_t upperLocal, int32_t lower,
                                int32_t upperCh);
void buildFmtFlt(WBuf *b);
void constAdd(ConstList *cl, IRValue *v);
void collectConstsValue(ConstList *cl, IRValue *v);
void fmInit(FrameMap *m);
void fmFree(FrameMap *m);
int fmAddPres(FrameMap *m, const char *name, bool isParam);
int fmPresIdx(FrameMap *m, const char *name);
int fmIndexByName(FrameMap *m, const char *name);
int fmEnvIdx(FrameMap *m, IRValue *v);
IRValue *fmValueByName(FrameMap *m, const char *name);
uint32_t fmAdd(FrameMap *m, IRValue *v, bool isParam, bool *ok);
uint32_t fmOff(FrameMap *m, IRValue *v);
uint32_t fmLockOff(FrameMap *m, IRValue *v);
uint32_t fmSiteOff(FrameMap *m, IRValue *v);
void collectFrameValue(FrameMap *m, IRValue *v, bool *ok);
void collectFrameFunc(FrameMap *m, IRFunction *fn, bool *ok);
void collectConstsFunc(ConstList *cl, IRFunction *fn);
Const *constFind(ConstList *cl, IRValue *v);
void nlAdd(NameList *l, const char *name);
bool nlHas(const NameList *l, const char *name);
void addNamedValue(NameList *l, IRValue *v);
void scanInstructionNames(IRInstruction *i, NameList *names,
                                 NameList *loopNames);
int globalOffsetOf(Cg *cg, const char *name);
void globalAdd(Cg *cg, const char *name);
void collectGlobals(Cg *cg);
void cgErrSet(CgErr *e, const char *fmt, ...);
const char *irOpName2(IROpcode op);
bool findFn(Cg *cg, const char *name, uint32_t *idxOut);
Var *fmVarOf(FrameMap *m, IRValue *v);
bool emitValPtrMode(Cg *cg, WBuf *b, FrameMap *fm,
                           uint32_t baseLocal, IRValue *v, CgErr *err,
                           const char *fnName, bool dst);
bool emitValPtr(Cg *cg, WBuf *b, FrameMap *fm, uint32_t baseLocal,
                       IRValue *v, CgErr *err, const char *fnName);
bool emitDstPtr(Cg *cg, WBuf *b, FrameMap *fm, uint32_t baseLocal,
                       IRValue *v, CgErr *err, const char *fnName);
void emitSetNullAt(WBuf *b, Cg *cg, FrameMap *fm, uint32_t baseLocal,
                          IRValue *dst, CgErr *err, const char *fnName);
void emitCheckLock(Cg *cg, WBuf *b, FrameMap *fm, uint32_t baseLocal,
                          IRValue *target, CgErr *err, const char *fnName);
void emitSetLock(WBuf *b, FrameMap *fm, uint32_t baseLocal,
                        IRValue *target);
void emitCheckConstDecl(Cg *cg, WBuf *b, FrameMap *fm, uint32_t baseLocal,
                        IRValue *target, int nodeSite);
void emitSetSite(WBuf *b, FrameMap *fm, uint32_t baseLocal,
                 IRValue *target, int nodeSite);
void emitPresenceSet(WBuf *b, FrameMap *fm, uint32_t baseLocal,
                            const char *name, int present);
void emitPresenceMark(WBuf *b, FrameMap *fm, uint32_t baseLocal,
                             IRValue *v);
void emitCopyCell(WBuf *b, Cg *cg, FrameMap *fm, uint32_t baseLocal,
                         IRValue *dst, IRValue *src, CgErr *err,
                         const char *fnName);
uint32_t frameSizeOf(FrameMap *fm);
int blockIdxOf(IRBlock **blocks, size_t n, IRBlock *target);
int32_t closureTableIndex(Cg *cg, const char *name);
IRFunction *functionByTableIndex(Cg *cg, int32_t tableIdx);
int fnCaptureEnvIndex(Cg *cg, IRFunction *fn, const char *name);
IRFunction *findFunctionByName(Cg *cg, const char *name);
void capSetFree(CapSet *cs);
void capSetAdd(CapSet *cs, const char *name);
int capSetIndex(const CapSet *cs, const char *name);
CapSet functionCaptureEnvNames(Cg *cg, IRFunction *fn);
int closureCaptureEnvIndex(Cg *cg, IRFunction *closureFn,
                                  const char *name);
bool fnCaptureIsGlobal(Cg *cg, IRFunction *fn, const char *name);
uint32_t fnCaptureEnvCount(Cg *cg, IRFunction *fn);
void emitSetClosureAt(WBuf *b, Cg *cg, FrameMap *fm, uint32_t baseLocal,
                             IRValue *dst, uint32_t tableIdx,
                             uint32_t envLocal, CgErr *err,
                             const char *fnName);
void emitClosureCall(Cg *cg, WBuf *b, FrameMap *fm, uint32_t baseLocal,
                            IRInstruction *i, CgErr *err, const char *fnName);
void emitFunction(Cg *cg, IRFunction *fn, uint32_t fnIdx, bool isEntry,
                         CgErr *err);

#endif /* RUPA_WASM_BACKEND_INTERNAL_H */

