#pragma once

#if defined(RUPA_PACKAGE_H)
// ==================== STRUCT DEFINITIONS ====================

struct AstArray {
  int *elements;
  int length;
};

struct AstArrayType {
  int elementType;
};

/**
 * @brief Representasi AST untuk assignment statement.
 *
 * Menyimpan target dan value dari suatu assignment operation.
 */
struct AstAssignment {
  int target;
  int type; // -1 jika tidak ada explicit type annotation
  int value;
  bool isConst; /* `const x: number = 1` — binding immutable (ConstError saat reassign) */
  bool isBorrow; /* `borrow x = y` — binding alias handle tanpa penolakan alias */
  bool isPub; /* `pub x = 10` — binding publik (design namespace: export
                 surface dari member pub saja) */
};

/* Comment */
struct AstComment {
  int type; // NODE_INLINE_COMMENT OR NODE_BLOCK_COMMENT
  char *value;
};

/**
 * @brief Representasi AST untuk binary operation.
 *
 * Menyimpan operator dan operand kiri/kanan dari binary expression.
 */

struct AstConditionalAssignment {
  int target;
  int value;
};

struct AstThen {
  int condition;
  int result;
};

struct AstFallback {
  int primary;
  int fallback;
};

struct AstAsync {
  int request;
  int handler;   // -1 jika tidak ada handler (legacy block)
  int timeout;   // -1 jika tidak ada timeout value node (legacy)
  int loaderId;  // -1 jika tidak ada loader (identifier reference)
  int timeoutId; // -1 jika tidak ada timeout (identifier reference)
};

struct AstAwait {
  int expression;
  /* Opsi `(await expr){loader, timeout}`. loader = -1 tanpa opsi;
   * berupa node IDENTIFIER (referensi fungsi) atau NODE_FUNCTION_DECL
   * (loader inline `loader() { ... }`). timeout = -1, node NUMBER,
   * atau node IDENTIFIER. */
  int loader;
  int timeout;
};

struct AstMember {
  int object;
  int member;
};

struct AstBinary {
  enum BinaryType type;
  char *op;
  int left;
  int right;
};

/**
 * @brief Representasi AST untuk binary expression.
 *
 * Digunakan untuk menyimpan informasi operator dalam expression.
 */
struct AstBinaryExpression {
  enum BinaryType type;
  char *op;
};

/**
 * @brief Representasi AST untuk boolean literal.
 *
 * Menyimpan nilai boolean (true/false).
 */
struct AstBoolean {
  bool value;
};

/**
 * @brief Linked list untuk deklarasi dalam program.
 *
 * Menyimpan daftar node ID deklarasi dalam bentuk linked list.
 */
struct AstDeclaration {
  int nodeId;
  struct AstDeclaration *next;
};

/**
 * @brief Representasi AST untuk double precision number.
 *
 * Menyimpan nilai floating-point dengan presisi ganda.
 */
struct AstDouble {
  double value;
};

/**
 * @brief Representasi literal decimal tanpa menentukan precision runtime.
 */
struct AstDecimal {
  char *lexeme;
  double value; // cache numerik; float/double runtime ditentukan kemudian
};

/**
 * @brief Representasi AST untuk identifier.
 *
 * Menyimpan nama identifier (variabel, fungsi, dll).
 */
struct AstIdentifier {
  char *name;
};

/**
 * @brief Representasi AST untuk integer number.
 *
 * Menyimpan nilai integer.
 */
struct AstNumber {
  long long value; /* number rupa 64-bit */
};

/**
 * @brief Representasi AST untuk program root.
 *
 * Menyimpan linked list deklarasi yang membentuk suatu program.
 */
struct AstProgram {
  struct AstDeclaration *declarations;
};

/**
 * @brief Representasi AST untuk return statement.
 *
 * Menyimpan expression yang akan dikembalikan oleh fungsi.
 */
struct AstReturn {
  int expression;
  bool explicitReturn; /* true for `return ...`, false for implicit expression statements */
};

/**
 * @brief Representasi AST untuk string literal.
 *
 * Menyimpan tipe token dan nilai string.
 */
struct AstString {
  enum TokenType type;
  char *value;
};

/**
 * @brief Representasi AST untuk array subscript.
 *
 * Digunakan untuk operasi indexing pada array (e.g., arr[index]).
 */
struct AstSubscript {
  int posId;
  int index;
};

/**
 * @brief Representasi AST untuk variable declaration.
 *
 * Menyimpan tipe variable, nama, dan pointer ke next declaration.
 */
struct AstVariable {
  enum VariableType type;
  struct AstNode *name;
  struct AstNode *next;
};

struct AstList {
  int *items;
  int length;
};

struct AstCall {
  int callee;
  int *args;
  int length;
};

struct AstPrint {
  int *args;
  int length;
};

struct AstBlock {
  int *statements;
  int length;
};

struct AstIf {
  int condition;
  int thenBlock;
  int elseBlock;
  bool isBlock;
};

struct AstTry {
  int body;      /* NODE_BLOCK isi try */
  int handler;   /* NODE_BLOCK isi catch, -1 bila tidak ada */
  char *errorVar; /* nama binding pesan error, NULL bila tidak ada */
};

/* Destructuring: `[a, b] = expr` (isObject=false) atau
 * `{name, age} = expr` (isObject=true). Entry array untuk pola array
 * memakai index posisional; untuk pola object memakai key (dengan
 * name = nama variable tujuan, boleh beda untuk `key: name`). Entry
 * rest menampung sisa item/field ke variable name. */
struct AstDestructureEntry {
  char *key;
  char *name;
  int index;
  bool rest;
};

struct AstDestructure {
  bool isObject;
  bool isConst;
  bool isPub;
  int value;
  struct AstDestructureEntry *entries;
  int length;
};

struct AstYield {
  int expression; /* -1 untuk yield telanjang (nilai null) */
};

struct AstLoop {
  char *kind;
  int condition;
  int body;
  /* design/next_loop.txt old_loop/mixed: `for i=0; i < 10: ...` /
   * `rev i=10; i > 0: ...` — init dieksekusi sekali sebelum loop.
   * -1 bila tidak ada. */
  int init;
  /* Segmen ketiga header: `for i = 0; i < 5; i += 2 { ... }` — step
   * dijalankan tiap iterasi GANTI increment/decrement bawaan (+1/-1).
   * -1 bila tidak ada (loop tetap naik/turun 1). */
  int step;
  /* `for c in chars: ...` (kind "forin"): iterName = binding per
   * elemen, condition = ekspresi iterable (array). NULL bila bukan
   * for-in. `for k, v of chars` / `rev k, v of chars` memakai kind
   * "forin"/"forinrev": iterIndexName = binding indeks, iterName =
   * binding nilai. */
  char *iterName;
  char *iterIndexName;
};

struct AstFunctionDecl {
  int name;
  int *params;
  bool *paramConst; /* sejajar params: true = parameter `const` (immutable).
                       NULL bila tidak ada parameter const. */
  int paramLength;
  int body;
  int returnType; /* node id tipe kembalian (`foo(): void`) — -1 jika tanpa anotasi */
  bool isPub; /* `pub a() {}` — deklarasi publik (design fn: default private);
                 tanpa pub = private (tidak ikut export otomatis) */
  bool isPublic; /* `public a() {}` di body class — member publik (design
                    class §2.2). Hanya berarti di dalam class. */
  bool hasYield; /* body memakai `yield` — call mengembalikan array */
};

struct AstStructDecl {
  int name;
  int body;
};

/* Enum decl (design/enum.txt):
 *   enum TokenType {
 *     IDENTIFIER: string = "id"
 *     ASSIGN = 0
 *   }
 * Member = daftar node id di body block, dibangun eksplisit oleh
 * grammar_enum.c: NODE_ANNOTATION (Name, Type, Value) atau NODE_IDENTIFIER
 * bare (tanpa nilai -> auto-increment 0, 1, 2, ...). Tipe opsional per
 * member; nilai eksplisit dievaluasi saat runtime. */
struct AstEnumDecl {
  int name;
  int body;
};

/* Class decl (design/new_class.txt): `Monster: MonsterType {}` — tanpa
 * keyword, penanda class adalah `: Type` (atau `extends`). TypeNode
 * kini terekam di AST (sebelumnya dibuang parser struct).
 * Keyword `class` opsional: `class Monster: MonsterType {}` sama sahnya
 * dengan bentuk tanpa keyword (default). `pub` = export surface module. */
struct AstClassDecl {
  int name;
  int type;  /* -1 tanpa `: Type` (class via extends) */
  int body;
  int parent; /* -1 tanpa extends; else parent class name node */
  bool isPub; /* `pub Monster: MonsterType {}` — binding publik */
  bool hasKeyword; /* `class` ditulis eksplisit (dipertahankan formatter) */
};

struct AstAnnotation {
  int name;
  int type;
  int value;
  bool isPublic; /* `public name: Type` di body class — field publik
                    (design class §2.2). Default private. */
};

/**
 * Entry serbaguna module: daftar import/export, alias, dan policy.
 *
 * Semua string via gcstrdup, array via gccalloc — dikelola GC,
 * tidak ada free manual.
 *
 * import x from Y            → { MOD_ID, name:"x" }
 * import x as y from Y       → { MOD_ID, name:"x", key:"y" }
 * import a.create from Y     → { MOD_MEMBER, name:"a", childrens:{name:"create"} }
 * import d.* from Y          → { MOD_WILD, name:"d" }
 * export c from Y -> { a: private }
 *   policies: { name:"a", value:"private" }
 */
struct AstModEntry {
  enum ModEntryKind type;
  char *name;
  char *key;                     /* binding lokal `x as y` → "y"; NULL = pakai name */
  char *value;                   /* policy `{ a: private }` → "private"; selain itu NULL */
  struct AstModEntry *childrens; /* sub-path a.create → rantai entry */
};

/**
 * 1 container untuk 2 job (import & export).
 *
 * import x from Y            → type=ImportDecl, entries=[x], source="Y"
 * import x as y from Y       → entries=[{name:"x", key:"y"}]
 * import a.create from Y     → entries=[{MOD_MEMBER, name:"a", childrens:[create]}]
 * import d.* from Y as m     → entries=[{MOD_WILD, name:"d"}], sourceAlias="m"
 * export x                   → type=ExportDecl, entries=[x], source=NULL (kontrak)
 * export c from Y -> { a: private }
 *                            → policies=[{name:"a", value:"private"}]
 */
struct AstMod {
  enum ModType type;           /* ImportDecl / ExportDecl */
  struct AstModEntry *entries; /* gccalloc(entryCount * sizeof(AstModEntry)) */
  int entryCount;
  char *source;                /* "../modules", "rupa.os"; NULL = export lokal */
  char *sourceAlias;           /* `from X as m` → "m"; NULL */
  struct AstModEntry *policies;/* `-> { a: private }`; NULL */
  int policyCount;
  int body; /* NamespaceDecl only: NODE_BLOCK id holding nested ExportDecl
             * statements (`namespace db { export ...; export ...; }`).
             * -1 for ImportDecl/ExportDecl. */
  bool bare; /* NamespaceDecl file-level (design namespace): `namespace user`
              * TANPA `{ }` — seluruh export surface file dibungkus nama
              * namespace ini (`user.x`, `user.add`). */
  bool importStruct; /* `import:struct AType from ./a` — impor deklarasi
                      * struct (type), bukan nilai runtime. Import biasa
                      * yang mencoba mengambil struct = error. */
  bool importEnum;   /* `import:enum AType from ./a` — impor deklarasi enum
                      * (nilai runtime + type). Import biasa yang mencoba
                      * mengambil enum = error. */
};

struct AstModule {
  int value;
  int name; // submodule index (-1 if not used, e.g. import X from rupa)
};

struct AstUpdate {
  int target;
  char *op;
  bool prefix;
  int value; /* node id operand kanan untuk compound (+=, -=, ...); -1 untuk ++/-- */
};

struct AstObjectEntry {
  int key;
  int value;
};

struct AstObject {
  struct AstObjectEntry *entries;
  int length;
};

struct AstCaseEntry {
  int pattern; /* -1 means wildcard */
  int body;
  bool wildcard;
};

struct AstCase {
  int subject;
  struct AstCaseEntry *entries;
  int length;
};

struct AstMemberAssign {
  int target; /* NODE_MEMBER or NODE_SUBSCRIPT node id */
  int value;  /* expression node id */
};

/**
 * String interpolation: "Hello {{name}}, you have {{count}} items\n"
 * Parts array alternates between NODE_STRING (literal) and expression nodes.
 */
struct AstStringInterp {
  int *parts; /* array of node IDs */
  int length; /* number of parts */
};

/**
 * @brief Abstract Syntax Tree node.
 *
 * Union yang dapat menyimpan berbagai jenis AST node types.
 */
struct AstNode {
  enum NodeType type;
  int line;
  int row;
  struct DataToken *token;
  union {
    struct AstArray array;
    struct AstArrayType arrayType;
    struct AstAssignment assign; ///< Assignment operation
    struct AstConditionalAssignment conditionalAssign;
    struct AstThen then;
    struct AstFallback fallback;
    struct AstAsync async;
    struct AstAwait await;
    struct AstMember member;
    struct AstBinary binary;                     ///< Binary operation
    struct AstBinaryExpression binaryExpression; ///< Binary expression
    struct AstBoolean boolean;                   ///< Boolean literal
    struct AstComment asComment;                 // comment
    struct AstDouble asDouble;                   ///< Double precision number
    struct AstDecimal decimal;                   ///< Decimal literal; runtime type resolved later
    struct AstIdentifier identifier;             ///< Identifier reference
    struct AstNumber number;                     ///< Integer number
    struct AstProgram program;                   ///< Program root node
    struct AstReturn asReturn;                   ///< Return statement
    struct AstString string;                     ///< String literal
    struct AstSubscript subscript;               ///< Array subscript
    struct AstVariable variable;                 ///< Variable declaration
    struct AstCall call;
    struct AstPrint print;
    struct AstBlock block;
    struct AstIf asIf;
    struct AstTry asTry;
    struct AstDestructure asDestructure;
    struct AstYield asYield;
    struct AstLoop loop;
    struct AstFunctionDecl function;
    struct AstStructDecl asStruct;
    struct AstClassDecl asClass;
    struct AstEnumDecl asEnum;
    struct AstAnnotation annotation;
    struct AstMod mod;
    struct AstModule module;
    struct AstObject object;
    struct AstCase asCase;
    struct AstUpdate update;
    struct AstMemberAssign memberAssign;
    struct AstStringInterp stringInterp;
  };
};

#endif
