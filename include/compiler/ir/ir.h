#pragma once
/* IR is deliberately independent from AST NodeType and RuntimeValue. */

#if defined(RUPA_PACKAGE_H)
struct IRType {
  IRTypeKind kind;
  char *name;
  IRType *element;
  size_t size;
};

struct IRValue {
  IRValueKind kind;
  IRType *type;
  uint32_t id;
  /* Cache nama kanonik (symbol.c): hanya untuk kind pembawa data.name
   * (PARAM/LOCAL/GLOBAL/FUNCTION). Diisi sekali oleh namedValue; mesin
   * IR memakainya untuk semGet/semSet tanpa intern + hash string di
   * setiap iterasi loop panas. */
  const char *canon;    /* hasil semIntern(data.name); NULL bila gagal */
  unsigned long nameHash; /* semNameHashOf(canon) */
  union {
    struct {
      IRConstantKind kind;
      union {
        int64_t number;
        double decimal;
        int boolean;
        char *string;
      } as;
    } constant;
    char *name;
  } data;
};

struct IRInstruction {
  IROpcode op;
  IRValue *result;
  union {
    struct {
      IRValue *value;
    } unary;
    struct {
      IRValue *left;
      IRValue *right;
    } binary;
    struct {
      IRValue *target;
      IRValue *value;
      bool isConst; /* `const x = v` — store deklarasi mengunci slot setelah write */
      bool isBorrow; /* `borrow x = y` — store alias handle tanpa penolakan */
      bool rejectAlias; /* tolak store VALUE_PTR tanpa borrow (RHS non-call) */
      int nodeId;   /* AST id assignment — lokasi ConstError/MemoryError */
    } store;
    struct {
      IRValue *object;
      char *member;
    } member_get;
    struct {
      IRValue *object;
      char *member;
      IRValue *value;
    } member_set;
    struct {
      IRValue *array;
      IRValue *index;
    } index_get;
    struct {
      IRValue *array;
      IRValue *index;
      IRValue *value;
    } index_set;
    struct {
      IRValue *callee;
      IRValue **args;
      size_t count;
    } call;
    struct {
      IRValue *value;
    } return_value;
    struct {
      IRBlock *target;
    } jump;
    struct {
      IRValue *condition;
      IRBlock *then_block;
      IRBlock *else_block;
    } branch;
    struct {
      IRType *type;
      IRValue *count;
      int zeroed;
      int elemSize; /* > 0: alokasi pointer khusus (legacy) */
    } alloc;
    struct {
      IRValue *pointer;
      IRValue *size;
    } realloc;
    struct {
      IRValue *pointer;
    } free;
    struct {
      char *typeName; /* nama tipe untuk pesan error */
      int elemSize;   /* ukuran satu elemen (byte) */
      int elemKind;   /* IRFieldKind */
      int typeId;     /* id struct untuk IR_FIELD_STRUCT, else -1 */
      IRValue *count; /* NULL = 1 */
      IRValue *src;   /* NULL = blok baru zeroed */
    } mem_new;
    struct {
      IRValue *pointer;
    } mem_size;
    /* String slot (design/str_memory.txt): baca/tulis char* di dalam
     * handle string — read/write-through pada variable. */
    struct {
      IRValue *pointer;
    } strslot_get;
    struct {
      IRValue *pointer;
      IRValue *value;
    } strslot_set;
    struct {
      IRValue *value;
      IRType *type;
    } cast;
    struct {
      IRValue *result; /* temp bool penerima hasil probe */
      IRValue *target; /* named value yang diperiksa */
    } probe;
    struct {
      IRValue *target;    /* named value (LOCAL/GLOBAL) yang di-unbind */
      IRValue *condition; /* NULL = unbind tanpa syarat */
    } unbind;
    struct {
      IRValue *target; /* named value yang di-mark pub */
    } mark_pub;
    struct {
      IRBlock *target; /* blok catch tujuan bila body try error */
    } try_start;
    struct {
      char *name; /* variabel catch (NULL = catch tanpa parameter) */
    } try_catch;
    struct {
      IRValue *value;
      char *type;
      int nodeId; /* AST id assignment/annotation — view check pin family */
      /* Return-type contract: nama fungsi pemilik return — pesan error
       * menyebut `function 'X' declared to return ...` (NULL = check
       * biasa/assignment). */
      char *funcName;
    } check;
  } data;
  /* Nama fungsi closure untuk IR_INTERP hasil lowering arrow/anon
   * (`__closure_<prefix><id>`). Node id AST tetap di data.call.count
   * untuk trampoline interpreter; backend memakai nama ini agar closure
   * dari modul berbeda tidak bertabrakan. NULL untuk IR_INTERP biasa. */
  char *closure_name;
  /* Peephole optimize.c: operasi biner yang hasilnya langsung di-store
   * menulis ke target store itu (instruksi IR_STORE terpisah dibuang).
   * checkedStore = target non-temp, jadi mesin tetap wajib cek const +
   * memakai storeNodeId sebagai lokasi ConstError. */
  bool checkedStore;
  int storeNodeId;
  IRInstruction *next;
};

struct IRBlock {
  uint32_t id;
  char *name;
  IRInstruction *first;
  IRInstruction *last;
  IRBlock *next;
};

struct IRFunction {
  uint32_t id;
  char *name;
  IRType *return_type;

  IRValue **params;
  bool *param_const; /* sejajar params: true = parameter `const` */
  size_t param_count;

  /* Nama variabel scope luar yang di-capture body closure (IR_INTERP).
   * Backend WASM memakainya untuk environment closure; interpreter tetap
   * memakai jalur IR_INTERP/AST. */
  char **captures;
  size_t capture_count;

  /* Nama class pemilik bila fungsi ini method class (design class §2.2):
   * scope class dipasang saat fungsi dipanggil. NULL = fungsi biasa. */
  char *owner_class;

  IRBlock *first_block;
  IRBlock *last_block;
  IRBlock *current_block;

  IRFunction *next;
};

/* Layout struct/class untuk blok memori (new T(n), akses field lewat
 * handle pointer). Diisi saat rewrite dari registry analyzer; dibaca
 * backend (WASM) untuk mengemit tabel layout. */
struct IRStructField {
  char *name;
  int offset;
  int size;
  int kind;   /* IRFieldKind */
  int typeId; /* id struct untuk IR_FIELD_STRUCT, selain itu -1 */
};

struct IRStructInfo {
  char *name;
  int size;
  int typeId;
  int fieldCount;
  IRStructField *fields;
};

struct IRModule {
  IRType **types;
  size_t type_count;

  IRStructInfo *structs;
  int structCount;

  IRFunction *first_function;
  IRFunction *last_function;
};

/* module */
IRModule *createIR(void);
void irModuleFree(IRModule *module);
IRType *irTypeCreate(IRTypeKind kind, const char *name, size_t size);
IRType *irTypeArray(IRType *element);
void irModuleAddType(IRModule *module, IRType *type);

/* values */
IRValue *irTemp(IRType *type);
IRValue *irParam(IRType *type, const char *name);
IRValue *irLocal(IRType *type, const char *name);
IRValue *irGlobal(IRType *type, const char *name);
IRValue *irFunctionValue(IRType *type, const char *name);
IRValue *irNumber(int64_t value, IRType *type);
IRValue *irDecimal(double value, IRType *type);
IRValue *irBoolean(int value, IRType *type);
IRValue *irString(const char *value, IRType *type);
IRValue *irNull(IRType *type);
void irValueFree(IRValue *value);

/* functions / blocks */
IRFunction *irFunctionCreate(IRModule *module, const char *name, IRType *return_type);
IRBlock *irBlockCreate(IRFunction *function, const char *name);
void irSetBlock(IRFunction *function, IRBlock *block);
void irEmit(IRBlock *block, IRInstruction *instruction);

/* instructions */
IRInstruction *irConst(IRValue *result, IRValue *value);
IRInstruction *irLoad(IRValue *result, IRValue *source);
IRInstruction *irStore(IRValue *target, IRValue *value);
IRInstruction *irStoreAt(IRValue *target, IRValue *value, bool isConst, int nodeId);
IRInstruction *irStoreFull(IRValue *target, IRValue *value, bool isConst, bool isBorrow,
                           bool rejectAlias, int nodeId);
IRInstruction *irBinary(IROpcode op, IRValue *result, IRValue *left, IRValue *right);
IRInstruction *irUnary(IROpcode op, IRValue *result, IRValue *value);
IRInstruction *irMemberGet(IRValue *result, IRValue *object, const char *member);
IRInstruction *irMemberSet(IRValue *object, const char *member, IRValue *value);
IRInstruction *irIndexGet(IRValue *result, IRValue *array, IRValue *index);
IRInstruction *irIndexSet(IRValue *array, IRValue *index, IRValue *value);
IRInstruction *irCall(IRValue *result, IRValue *callee, IRValue **args, size_t count);
IRInstruction *irInterp(int nodeId, IRType *resultType);
IRInstruction *irReturn(IRValue *value);
IRInstruction *irJump(IRBlock *target);
IRInstruction *irBranch(IRValue *condition, IRBlock *then_block, IRBlock *else_block);
IRInstruction *irAlloc(IRValue *result, IRType *type, IRValue *count, int zeroed,
                       int elemSize);
IRInstruction *irRealloc(IRValue *result, IRValue *pointer, IRValue *size);
IRInstruction *irFree(IRValue *pointer);
IRInstruction *irMemNew(IRValue *result, const char *typeName, int elemKind, int elemSize,
                        int typeId, IRValue *count, IRValue *src);
IRInstruction *irMemSize(IRValue *result, IRValue *pointer);
/* Layout struct untuk backend memori (WASM): id stabil per nama. */
int irStructTypeId(IRModule *module, const char *name);
IRStructInfo *irModuleEnsureStruct(IRModule *module, const char *name, int size);
void irStructAddField(IRModule *module, const char *structName, const char *fieldName,
                      int offset, int size, int kind, int fieldTypeId);
IRInstruction *irStrSlotGet(IRValue *result, IRValue *pointer);
IRInstruction *irStrSlotSet(IRValue *pointer, IRValue *value);
IRInstruction *irUnbind(IRValue *target, IRValue *condition);
IRInstruction *irProbeAbsent(IRValue *result, IRValue *target);
IRInstruction *irMarkPub(IRValue *target);
IRInstruction *irCast(IRValue *result, IRValue *value, IRType *type);
IRInstruction *irTryStart(IRBlock *catch_block);
IRInstruction *irTryEnd(void);
IRInstruction *irTryCatch(const char *name);
IRInstruction *irAwait(IRValue *result, IRValue *value);
IRInstruction *irCheck(IRValue *value, const char *type);
IRInstruction *irCheckAt(IRValue *value, const char *type, int nodeId);

/* Varian return-type contract: funcName (gcstrdup) menghasilkan pesan
 * error `function 'X' declared to return ...` di handler IR_CHECK. */
IRInstruction *irCheckFunctionAt(IRValue *value, const char *type, int nodeId,
                                 const char *funcName);
IRInstruction *irInterpCheck(int nodeId);
void irInstructionFree(IRInstruction *instruction);

#endif
