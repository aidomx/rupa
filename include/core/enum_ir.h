#pragma once

enum IRConstantKind {
  IR_CONST_NONE = 0,
  IR_CONST_NULL,
  IR_CONST_NUMBER,
  IR_CONST_DECIMAL,
  IR_CONST_BOOLEAN,
  IR_CONST_STRING,
};

enum IROpcode {
  IR_NOP = 0,

  /* Values */
  IR_CONST,
  IR_LOAD,
  IR_STORE,
  /* Arithmetic */
  IR_ADD,
  IR_SUB,
  IR_MUL,
  IR_DIV,
  IR_MOD,
  IR_NEG,

  /* Comparison */
  IR_EQ,
  IR_NE,
  IR_LT,
  IR_LE,
  IR_GT,
  IR_GE,
  /* Logical */
  IR_NOT,
  IR_AND,
  IR_OR,
  /* Aggregate */
  IR_MEMBER_GET,
  IR_MEMBER_SET,
  IR_INDEX_GET,
  IR_INDEX_SET,
  /* Calls / functions */
  IR_CALL,
  IR_RETURN,
  /* Trampoline: evaluasi AST node via interpreter (module loading,
   * export policy, namespace — runtime di luar cakupan IR murni). */
  IR_INTERP,
  /* Semantic check: validasi value terhadap nama tipe (analyzer,
   * struct-first typing). Error ditempel ke machine->error. */
  IR_CHECK,
  /* Control flow */
  IR_JUMP,
  IR_BRANCH,
  /* Memory */
  IR_ALLOC,
  IR_REALLOC,
  IR_FREE,
  /* new T()/new T(n)/new T(src,n): blok memori ber-elemen bertipe
   * (elemSize/elemKind/typeId dari layout compile-time). Hanya diturunkan
   * untuk target WASM; backend lain memakai trampoline IR_INTERP. */
  IR_MEM_NEW,
  /* sizeof(handle): ukuran byte blok pointer (runtime). */
  IR_MEM_SIZE,
  IR_STRSLOT_GET,
  IR_STRSLOT_SET,
  /* Binding loop implisit (design loop): probe = "nama belum ter-bind
   * di env?" (result <- bool); unbind = lepas binding bila condition
   * (opsional) truthy. Dipasangkan: probe sebelum loop, unbind sesudah
   * — variable yang dibuat loop sendiri hilang setelah loop, variable
   * milik user tetap. */
  IR_PROBE_ABSENT,
  IR_UNBIND,
  /* Tandai binding sebagai `pub` (design fn/namespace): export surface
   * module = binding pub saja bila file punya `pub`. */
  IR_MARK_PUB,
  /* Conversion */
  IR_CAST,
  /* Try/catch. TRY_START = awal body (payload blok catch tujuan error),
   * TRY_END = akhir body, TRY_CATCH = awal handler + bind pesan error
   * ke variabel catch (payload nama, NULL = catch tanpa parameter). */
  IR_TRY_START,
  IR_TRY_END,
  IR_TRY_CATCH,
  /* Await handle async/promise: nilai = field data/error handle bila objek
   * ber-field status SUCCESS/AWAIT/ERROR, selain itu nilai asli. */
  IR_AWAIT
};

enum IRValueKind {
  IR_VALUE_NONE = 0,
  IR_VALUE_TEMP,
  IR_VALUE_PARAM,
  IR_VALUE_LOCAL,
  IR_VALUE_GLOBAL,
  IR_VALUE_CONSTANT,
  IR_VALUE_FUNCTION
};

/* Jenis elemen/field blok memori (new T(n) / struct). */
enum IRFieldKind {
  IR_FIELD_NUMBER = 0,
  IR_FIELD_DECIMAL,
  IR_FIELD_BOOLEAN,
  IR_FIELD_STRING,
  IR_FIELD_STRUCT,
  IR_FIELD_OTHER
};

enum IRTypeKind {
  IR_TYPE_VOID = 0,
  IR_TYPE_NULL,
  IR_TYPE_BOOLEAN,
  IR_TYPE_NUMBER,
  IR_TYPE_DECIMAL,
  IR_TYPE_STRING,
  IR_TYPE_OBJECT,
  IR_TYPE_ARRAY,
  IR_TYPE_FUNCTION,
  IR_TYPE_POINTER,
  IR_TYPE_STRUCT
};
