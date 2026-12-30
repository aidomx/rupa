/* wasm_runtime_memory.c — helper blok memori Track B (`new T(n)`, `del`,
 * `sizeof(handle)`, field layout struct, view).
 *
 * Header blok 32 byte di linear memory:
 *   +0  kind i32      (0 number, 1 decimal, 2 boolean, 3 string, 4 struct)
 *   +4  elemSize i32
 *   +8  count i32     (view = 1)
 *   +12 typeId i32    (-1 untuk scalar)
 *   +16 isView i32
 *   +20 freed i32
 *   +24 data i32      (alamat data elemen)
 *   +28 pad
 * Sel nilai TAG_PTR menyimpan alamat header di payload i64.
 */
#include "wasm_backend_internal.h"

/* Salin `len` byte dari alamat di local `src` ke alamat di local `dst`;
 * `i` lokal scratch i32 (mulai 0). */
void emitByteCopy(WBuf *b, uint32_t dst, uint32_t src, uint32_t len,
                  uint32_t i) {
  opI32Const(b, 0);
  opLocalSet(b, i);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
  opLocalGet(b, i);
  opLocalGet(b, len);
  opI32GeU(b);
  opBrIf(b, 1);
  opLocalGet(b, dst);
  opLocalGet(b, i);
  opI32Add(b);
  opLocalGet(b, src);
  opLocalGet(b, i);
  opI32Add(b);
  opLoad8U(b, 0);
  opStore8(b, 0);
  opLocalGet(b, i);
  opI32Const(b, 1);
  opI32Add(b);
  opLocalSet(b, i);
  opBr(b, 0);
  opEnd(b);
  opEnd(b);
}

static void emitDie(WBuf *b, uint32_t addr, uint32_t len) {
  opI32Const(b, (int32_t)addr);
  opI32Const(b, (int32_t)len);
  opCall(b, H_DIE);
  opUnreachable(b);
}

/* H_MEM_NEW: (dst, kind, elemSize, typeId, countCell, srcCell)->() */
void buildMemNew(WBuf *b, RtLayout *rt) {
  /* param 0..5; i32 lokal: n=6, block=7, data=8, srcBlock=9, srcData=10,
   * oldBytes=11, newBytes=12, cp=13, i=14. */
  uint32_t n = 6, block = 7, data = 8, srcBlock = 9, srcData = 10,
           oldBytes = 11, newBytes = 12, cp = 13, i = 14;

  /* n = 1; countCell bukan 0 -> harus TAG_NUM positif atau null. */
  opI32Const(b, 1);
  opLocalSet(b, n);
  opLocalGet(b, 4);
  opIf(b, 0x40);
  opLocalGet(b, 4);
  opLoadI32(b, 0);
  opI32Const(b, TAG_NUM);
  opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 4);
  opLoadI64(b, 8);
  opI64Const(b, 0);
  opI64LeS(b);
  opIf(b, 0x40);
  emitDie(b, rt->addrErrCount, rt->lenErrCount);
  opEnd(b);
  opLocalGet(b, 4);
  opLoadI64(b, 8);
  opI64Const(b, 100000000);
  opI64GtS(b);
  opIf(b, 0x40);
  emitDie(b, rt->addrErrOutOfMemory, rt->lenErrOutOfMemory);
  opEnd(b);
  opLocalGet(b, 4);
  opLoadI64(b, 8);
  opI32WrapI64(b);
  opLocalSet(b, n);
  opElse(b);
  opLocalGet(b, 4);
  opLoadI32(b, 0);
  opI32Const(b, TAG_NULL);
  opI32Ne(b);
  opIf(b, 0x40);
  emitDie(b, rt->addrErrCount, rt->lenErrCount);
  opEnd(b);
  opEnd(b);
  opEnd(b);

  /* elemSize <= 0 -> 1 */
  opLocalGet(b, 2);
  opI32Const(b, 0);
  opI32LeS(b);
  opIf(b, 0x40);
  opI32Const(b, 1);
  opLocalSet(b, 2);
  opEnd(b);

  /* Alokasi header blok. */
  opI32Const(b, 32);
  opCall(b, H_ALLOC);
  opLocalSet(b, block);
  opLocalGet(b, block);
  opLocalGet(b, 1);
  opStoreI32(b, 0);
  opLocalGet(b, block);
  opLocalGet(b, 2);
  opStoreI32(b, 4);
  opLocalGet(b, block);
  opLocalGet(b, n);
  opStoreI32(b, 8);
  opLocalGet(b, block);
  opLocalGet(b, 3);
  opStoreI32(b, 12);
  opLocalGet(b, block);
  opI32Const(b, 0);
  opStoreI32(b, 16);
  opLocalGet(b, block);
  opI32Const(b, 0);
  opStoreI32(b, 20);

  /* Alokasi data elemen: n * elemSize (zero dari memori baru). */
  opLocalGet(b, n);
  opLocalGet(b, 2);
  opI32Mul(b);
  opCall(b, H_ALLOC);
  opLocalSet(b, data);
  opLocalGet(b, block);
  opLocalGet(b, data);
  opStoreI32(b, 24);

  /* Salin dari srcCell bila TAG_PTR valid (new T(src, n)). */
  opLocalGet(b, 5);
  opIf(b, 0x40);
  opLocalGet(b, 5);
  opLoadI32(b, 0);
  opI32Const(b, TAG_PTR);
  opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 5);
  opLoadI64(b, 8);
  opI32WrapI64(b);
  opLocalSet(b, srcBlock);
  opLocalGet(b, srcBlock);
  opIf(b, 0x40);
  /* Valid hanya bila belum freed dan data != 0. */
  opLocalGet(b, srcBlock);
  opLoadI32(b, 20);
  opI32Eqz(b);
  opLocalGet(b, srcBlock);
  opLoadI32(b, 24);
  opI32Const(b, 0);
  opI32Ne(b);
  opI32And(b);
  opIf(b, 0x40);
  opLocalGet(b, srcBlock);
  opLoadI32(b, 24);
  opLocalSet(b, srcData);
  opLocalGet(b, srcBlock);
  opLoadI32(b, 4);
  opLocalGet(b, srcBlock);
  opLoadI32(b, 8);
  opI32Mul(b);
  opLocalSet(b, oldBytes);
  opLocalGet(b, 2);
  opLocalGet(b, n);
  opI32Mul(b);
  opLocalSet(b, newBytes);
  opLocalGet(b, oldBytes);
  opLocalGet(b, newBytes);
  opI32LtU(b);
  opIf(b, 0x7f);
  opLocalGet(b, oldBytes);
  opElse(b);
  opLocalGet(b, newBytes);
  opEnd(b);
  opLocalSet(b, cp);
  emitByteCopy(b, data, srcData, cp, i);
  /* Warisi typeId bila blok baru -1. */
  opLocalGet(b, block);
  opLoadI32(b, 12);
  opI32Const(b, 0);
  opI32LtS(b);
  opIf(b, 0x40);
  opLocalGet(b, block);
  opLocalGet(b, srcBlock);
  opLoadI32(b, 12);
  opStoreI32(b, 12);
  opEnd(b);
  opEnd(b);
  opEnd(b);
  opEnd(b);
  opEnd(b);

  /* dst = TAG_PTR(block) */
  opLocalGet(b, 0);
  opI32Const(b, TAG_PTR);
  opStoreI32(b, 0);
  opLocalGet(b, 0);
  opI32Const(b, 0);
  opStoreI32(b, 4);
  opLocalGet(b, 0);
  opLocalGet(b, block);
  opI64ExtendI32U(b);
  opStoreI64(b, 8);
}

/* H_MEM_SIZE: (dst, ptrCell)->() */
void buildMemSize(WBuf *b) {
  /* param 0,1; lokal block=2 */
  uint32_t block = 2;
  opLocalGet(b, 1);
  opIf(b, 0x40);
  opLocalGet(b, 1);
  opLoadI32(b, 0);
  opI32Const(b, TAG_PTR);
  opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 1);
  opLoadI64(b, 8);
  opI32WrapI64(b);
  opLocalTee(b, block);
  opIf(b, 0x40);
  opLocalGet(b, 0);
  opI32Const(b, TAG_NUM);
  opStoreI32(b, 0);
  opLocalGet(b, 0);
  opI32Const(b, 0);
  opStoreI32(b, 4);
  opLocalGet(b, 0);
  opLocalGet(b, block);
  opLoadI32(b, 4);
  opI64ExtendI32U(b);
  opLocalGet(b, block);
  opLoadI32(b, 8);
  opI64ExtendI32U(b);
  opI64Mul(b);
  opStoreI64(b, 8);
  opReturn(b);
  opEnd(b);
  opEnd(b);
  opEnd(b);
  emitNullCell(b, 0);
}

/* H_MEM_FREE: (ptrCell)->() — mirip Track A: tandai freed, kosongkan data. */
void buildMemFree(WBuf *b) {
  /* param 0; lokal block=1 */
  uint32_t block = 1;
  opLocalGet(b, 0);
  opIf(b, 0x40);
  opLocalGet(b, 0);
  opLoadI32(b, 0);
  opI32Const(b, TAG_PTR);
  opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, 0);
  opLoadI64(b, 8);
  opI32WrapI64(b);
  opLocalTee(b, block);
  opIf(b, 0x40);
  opLocalGet(b, block);
  opI32Const(b, 1);
  opStoreI32(b, 20);
  opLocalGet(b, block);
  opI32Const(b, 0);
  opStoreI32(b, 8);
  opLocalGet(b, block);
  opI32Const(b, 0);
  opStoreI32(b, 24);
  opEnd(b);
  opEnd(b);
  opEnd(b);
}

/* H_MEM_VIEW: (dst, dataPtr, typeId, elemSize)->() */
void buildMemView(WBuf *b) {
  /* param 0..3; lokal block=4 */
  uint32_t block = 4;
  opI32Const(b, 32);
  opCall(b, H_ALLOC);
  opLocalSet(b, block);
  opLocalGet(b, block);
  opI32Const(b, 4);
  opStoreI32(b, 0);
  opLocalGet(b, block);
  opLocalGet(b, 3);
  opStoreI32(b, 4);
  opLocalGet(b, block);
  opI32Const(b, 1);
  opStoreI32(b, 8);
  opLocalGet(b, block);
  opLocalGet(b, 2);
  opStoreI32(b, 12);
  opLocalGet(b, block);
  opI32Const(b, 1);
  opStoreI32(b, 16);
  opLocalGet(b, block);
  opI32Const(b, 0);
  opStoreI32(b, 20);
  opLocalGet(b, block);
  opLocalGet(b, 1);
  opStoreI32(b, 24);
  opLocalGet(b, 0);
  opI32Const(b, TAG_PTR);
  opStoreI32(b, 0);
  opLocalGet(b, 0);
  opI32Const(b, 0);
  opStoreI32(b, 4);
  opLocalGet(b, 0);
  opLocalGet(b, block);
  opI64ExtendI32U(b);
  opStoreI64(b, 8);
}

/* H_FIELD_FIND: (typeId, keyPtr, keyLen)->entryPtr (0 = tidak ada).
 * Tabel entri 32 byte: typeId@0, namePtr@4, nameLen@8, offset@12,
 * kind@16, size@20, fieldTypeId@24, pad@28. */
void buildFieldFind(WBuf *b, uint32_t tableAddr, uint32_t tableCount) {
  /* param 0..2; lokal i=3, entry=4 */
  uint32_t i = 3, entry = 4;
  opI32Const(b, 0);
  opLocalSet(b, i);
  opBlock(b, 0x40);
  opLoop(b, 0x40);
  opLocalGet(b, i);
  opI32Const(b, (int32_t)tableCount);
  opI32GeU(b);
  opBrIf(b, 1);
  opI32Const(b, (int32_t)tableAddr);
  opLocalGet(b, i);
  opI32Const(b, 32);
  opI32Mul(b);
  opI32Add(b);
  opLocalTee(b, entry);
  opLoadI32(b, 0);
  opLocalGet(b, 0);
  opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, entry);
  opLoadI32(b, 8);
  opLocalGet(b, 2);
  opI32Eq(b);
  opIf(b, 0x40);
  opLocalGet(b, entry);
  opLoadI32(b, 4);
  opLocalGet(b, 1);
  opLocalGet(b, 2);
  opCall(b, H_MEMEQ);
  opIf(b, 0x40);
  opLocalGet(b, entry);
  opReturn(b);
  opEnd(b);
  opEnd(b);
  opEnd(b);
  opLocalGet(b, i);
  opI32Const(b, 1);
  opI32Add(b);
  opLocalSet(b, i);
  opBr(b, 0);
  opEnd(b);
  opEnd(b);
  opI32Const(b, 0);
}
