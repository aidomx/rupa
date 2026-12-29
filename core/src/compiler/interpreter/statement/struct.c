#include <rupa.h>

/* Body struct direpresentasikan sebagai block berisi NODE_ANNOTATION
 * (name: type). Ekstrak pasangan (nama, tipe) dari block itu. */
static int extractFields(Node *node, int bodyId, struct StructField **out) {
  *out = NULL;
  if (!node || bodyId < 0 || bodyId >= node->length) return 0;

  AstNode *body = &node->ast[bodyId];
  if (body->type != NODE_BLOCK) return 0;

  int count = 0;
  struct StructField *fields = gcmall(sizeof(*fields) * (size_t)body->block.length);
  if (!fields) return 0;

  for (int i = 0; i < body->block.length; i++) {
    int sid = body->block.statements[i];
    if (sid < 0 || sid >= node->length) continue;

    AstNode *s = &node->ast[sid];
    if (s->type != NODE_ANNOTATION || s->annotation.value >= 0) continue;

    const char *fname = NULL;
    AstNode *fn = &node->ast[s->annotation.name];
    if (fn->type == NODE_IDENTIFIER)
      fname = fn->identifier.name;
    else if (fn->type == NODE_LITERAL_ID)
      fname = fn->string.value;
    if (!fname) continue;

    /* Tipe field sebagai string ("number", "Circuit[]", ...). */
    char typeName[256];
    if (!formatAstTypeName(node, s->annotation.type, typeName, sizeof(typeName)))
      continue;

    fields[count].name = gcstrdup(fname);
    fields[count].type = gcstrdup(typeName);
    count++;
  }

  *out = fields;
  return count;
}

/* =====================================================================
 * Enum runtime (design/enum.txt).
 *
 * Enum declaration meng-bind konstanta ke environment:
 *   enum Color { RED, GREEN = 5, BLUE, NAME: string = "red" }
 *   - member tanpa nilai → auto-increment (0, 1, ...) dari counter
 *     yang berlanjut setelah member bernilai eksplisit.
 *   - member bertipe + nilai → nilai dievaluasi (number/string/bool).
 * Nama enum itu sendiri juga di-bind sebagai object berisi seluruh
 * member (plus marker "__enum" = nama enum), sehingga `Color.RED` bisa
 * dibaca lewat member access dan member tak dikenal ditolak eksplisit.
 * ===================================================================== */
static bool enumMemberName(Node *node, int id, const char **out) {
  if (id < 0 || id >= node->length) return false;
  AstNode *m = &node->ast[id];
  /* Member bentuk baru (grammar_enum.c): Annotation(Name, Type, Value)
   * atau Identifier bare (auto-increment). */
  if (m->type == NODE_ANNOTATION && m->annotation.name >= 0) {
    AstNode *t = &node->ast[m->annotation.name];
    if (t->type == NODE_IDENTIFIER) {
      *out = t->identifier.name;
      return true;
    }
    if (t->type == NODE_LITERAL_ID) {
      *out = t->string.value;
      return true;
    }
  }
  if (m->type == NODE_IDENTIFIER) {
    *out = m->identifier.name;
    return true;
  }
  if (m->type == NODE_LITERAL_ID) {
    *out = m->string.value;
    return true;
  }
  return false;
}

static void enumAppendEntry(struct RuntimeObjectEntry **entries, const char *key,
                            RuntimeValue value) {
  struct RuntimeObjectEntry *e = gccalloc(1, sizeof(*e));
  if (!e) return;
  e->key = gcstrdup(key);
  e->value = value;
  e->next = NULL;
  if (!*entries) {
    *entries = e;
    return;
  }
  struct RuntimeObjectEntry *tail = *entries;
  while (tail->next)
    tail = tail->next;
  tail->next = e;
}

/* Bangun enum: bind member + object enum ke env. `imported` = enum ini
 * datang lewat `import:enum` dari file lain: member private tidak di-bind
 * flat ke env pengimpor dan aksesnya ditolak (lihat enumMemberReadable). */
static InterpreterResult enumInterpret(Node *node, AstNode *ast, RuntimeEnv *env,
                                       Error *error, bool imported) {
  if (!node || !ast || ast->type != NODE_ENUM_DECL)
    return resultNormal(valueNull());

  const char *name = NULL;
  if (ast->asEnum.name >= 0 && ast->asEnum.name < node->length) {
    AstNode *n = &node->ast[ast->asEnum.name];
    if (n->type == NODE_IDENTIFIER)
      name = n->identifier.name;
    else if (n->type == NODE_LITERAL_ID)
      name = n->string.value;
  }

  long long next = 0; /* counter auto-increment member tanpa nilai */
  struct RuntimeObjectEntry *entries = NULL;
  RuntimeValue decl = valueObject(NULL);
  RuntimeValue pub = valueObject(NULL);
  bool anyPublic = false;
  bool anyDecl = false;

  if (ast->asEnum.body >= 0 && ast->asEnum.body < node->length) {
    AstNode *body = &node->ast[ast->asEnum.body];
    if (body->type == NODE_BLOCK) {
      for (int i = 0; i < body->block.length; i++) {
        int sid = body->block.statements[i];
        if (sid < 0 || sid >= node->length) continue;
        AstNode *m = &node->ast[sid];

        const char *mname = NULL;
        if (!enumMemberName(node, sid, &mname)) continue;

        /* Value: NODE_ANNOTATION membawa .value (-1 = tanpa nilai →
         * auto). Nilai eksplisit dievaluasi sebagai expression biasa
         * (number, string, bool, ...). */
        int valueId = -1;
        int typeId = -1;
        bool isPublic = false;
        if (m->type == NODE_ANNOTATION) {
          valueId = m->annotation.value;
          typeId = m->annotation.type;
          isPublic = m->annotation.isPublic;
        }

        RuntimeValue bound = valueNull();
        if (valueId >= 0) {
          InterpreterResult r = interpretNode(node, valueId, env, error);
          if (r.flow == FLOW_ERROR) return r;
          if (r.value.type == VALUE_NUMBER) {
            next = r.value.as.number + 1;
          } else {
            next = 0; /* non-number: counter kembali ke 0 untuk member berikutnya */
          }

          /* Color print (design/next_print.txt): member bertipe color
           * (mis. `BLACK: color = #000000`) — nilai hex sudah dievaluasi
           * lexer jadi NUMBER 24-bit; bungkus jadi color value supaya
           * print() mengenalinya dan menerapkan ANSI truecolor. */
          bound = r.value;
          if (typeId >= 0 && r.value.type == VALUE_NUMBER) {
            char typeName[256];
            if (formatAstTypeName(node, typeId, typeName, sizeof(typeName)) &&
                !strcmp(typeName, "color"))
              bound = valueColor(r.value.as.number);
          }
        } else {
          /* Member tanpa nilai eksplisit → konstanta numerik auto. */
          bound = valueNumber(next);
          next++;
        }

        /* Member enum default private; `public` membuatnya bisa diakses
         * dari file pengimpor. Metadata `_decl`/`_pub` meniru class. */
        valueObjectSet(&decl, mname, valueBoolean(true));
        anyDecl = true;
        if (isPublic) {
          valueObjectSet(&pub, mname, valueBoolean(true));
          anyPublic = true;
        }
        enumAppendEntry(&entries, mname, bound);
        if (!imported)
          semSet(env, mname, bound);
      }
    }
  }

  if (name) {
    semDeclare(env, name, "enum");
    /* Marker metadata enum: dipakai interpretMember/interpretMemberAssign
     * untuk error eksplisit (member tak dikenal / member write) yang
     * menyebut nama enum. Value = nama enum (VALUE_STRING). Marker
     * disembunyikan dari print, equality, dan salinan modul. */
    RuntimeValue enumVal = valueObject(entries);
    valueObjectSet(&enumVal, "__enum", valueString(name));
    if (anyDecl) valueObjectSet(&enumVal, "_decl", decl);
    if (anyPublic) valueObjectSet(&enumVal, "_pub", pub);
    if (imported) valueObjectSet(&enumVal, "_imported", valueBoolean(true));
    semSet(env, name, enumVal);
  }

  return resultNormal(valueNull());
}

InterpreterResult interpretEnum(Node *node, AstNode *ast, RuntimeEnv *env,
                                Error *error) {
  return enumInterpret(node, ast, env, error, false);
}

InterpreterResult interpretEnumImported(Node *node, AstNode *ast, RuntimeEnv *env,
                                        Error *error) {
  return enumInterpret(node, ast, env, error, true);
}

/* Render enum (`println(Address)`): hanya member public yang tampil bila
 * metadata `_decl` ada; member default private disembunyikan. */
bool enumMemberPrintable(RuntimeValue obj, const char *key) {
  if (obj.type != VALUE_OBJECT || !key || !*key) return true;
  RuntimeValue marker = valueNull();
  if (!valueObjectGet(obj, "__enum", &marker) || marker.type != VALUE_STRING)
    return true;
  RuntimeValue decl = valueNull();
  if (!valueObjectGet(obj, "_decl", &decl) || decl.type != VALUE_OBJECT)
    return true;
  RuntimeValue pub = valueNull();
  if (valueObjectGet(obj, "_pub", &pub) && pub.type == VALUE_OBJECT &&
      valueObjectGet(pub, key, &marker))
    return true;
  return false;
}

/* Accessor enum untuk import: member private pada enum yang diimpor
 * (`_imported`) ditolak dari luar; enum lokal file sendiri tetap bebas
 * (backward compat). Nama tak dikenal tetap ditangani pemanggil sebagai
 * EnumError. */
bool enumMemberReadable(RuntimeValue obj, const char *key, Error *error,
                        int line, int row) {
  if (obj.type != VALUE_OBJECT || !key || !*key)
    return true;
  if (key[0] == '_')
    return true;
  RuntimeValue marker = valueNull();
  if (!valueObjectGet(obj, "__enum", &marker) || marker.type != VALUE_STRING)
    return true;
  RuntimeValue imported = valueNull();
  if (!valueObjectGet(obj, "_imported", &imported) || imported.type != VALUE_BOOLEAN ||
      !imported.as.boolean)
    return true;
  RuntimeValue pub = valueNull();
  if (valueObjectGet(obj, "_pub", &pub) && pub.type == VALUE_OBJECT &&
      valueObjectGet(pub, key, &marker))
    return true;
  RuntimeValue decl = valueNull();
  if (valueObjectGet(obj, "_decl", &decl) && decl.type == VALUE_OBJECT &&
      valueObjectGet(decl, key, &marker)) {
    RuntimeValue nm = valueNull();
    valueObjectGet(obj, "__enum", &nm);
    static char message[256];
    snprintf(message, sizeof(message),
             "'%s' is private in enum '%s' and cannot be accessed from outside",
             key, nm.as.string ? nm.as.string : "?");
    if (error)
      addError(error, (ErrorInfo){.code = "PrivateError",
                                  .message = message,
                                  .line = line,
                                  .row = row,
                                  .type = ERR_UNDEFINED_VAR});
    return false;
  }
  return true;
}

int structExtractFields(Node *node, int bodyId, struct StructField **out) {
  return extractFields(node, bodyId, out);
}

InterpreterResult interpretStruct(Node *node, AstNode *ast, RuntimeEnv *env,
                                  Error *error) {
  (void)error;
  if (!node || !ast || ast->type != NODE_STRUCT_DECL)
    return resultNormal(valueNull());

  /* Struct declaration registers a type name in the environment.
   * The actual field layout is described by the body block's annotations,
   * but at runtime we only need to know the type exists so that
   * annotation validation can accept it. */
  const char *name = NULL;
  if (ast->asStruct.name >= 0 && ast->asStruct.name < node->length) {
    AstNode *n = &node->ast[ast->asStruct.name];
    if (n->type == NODE_IDENTIFIER)
      name = n->identifier.name;
    else if (n->type == NODE_LITERAL_ID)
      name = n->string.value;
  }

  if (name) {
    semDeclare(env, name, "struct");

    /* Daftarkan layout field ke analyzer — kontrak untuk validasi
     * annotation struct-first (design/next_struct.txt). */
    struct StructField *fields = NULL;
    int count = extractFields(node, ast->asStruct.body, &fields);
    analyzerDeclareStruct(name, fields, count);

    /* Referensi type tak dikenal di field (typo, belum dideklarasi)
     * ditolak — dilakukan SETELAH deklarasi agar self-reference
     * (`Node { next: Node[] }`) dan urutan bebas tetap valid. */
    for (int i = 0; i < count; i++) {
      if (!analyzerIsKnownType(fields[i].type)) {
        if (error) {
          setRuntimeErrorLocation(0, 0);
          char buffer[256];
          snprintf(buffer, sizeof(buffer), "unknown type '%s' for field %s",
                   fields[i].type, fields[i].name);
          addRuntimeError(error, ERR_TYPE_MISMATCH, name, buffer);
        }
        return resultFlow(FLOW_ERROR, valueNull());
      }
    }
  }

  return resultNormal(valueNull());
}

/* Class (design/new_class.txt): registrasi runtime sama dengan struct —
 * type name dikenal analyzer, layout = field di body. Method (function
 * decl) dalam body tidak dieksekusi di sini; binding terjadi saat dipakai. */
/* =====================================================================
 * Class runtime (design/new_class.txt langkah 2: this/closure).
 *
 * FILOSOFI: object TIDAK di-instantiate pada deklarasi — instance
 * "default" SUDAH ADA sejak class dideklarasikan, di-bind ke nama class.
 * interpretClass membangun RuntimeObject instance:
 *   - method di body → VALUE_FUNCTION (closure env deklarasi) disimpan
 *     sebagai entry object, dikenali member call `Monster.method()`.
 *   - field annotation di body → field instance (nilai awal null).
 * Method menerima `this` = instance object tsb (di-bind di call frame
 * oleh interpretCall). Instantiation `c = Counter({...})` (opsional)
 * membuat instance BARU dengan construct(args) — lihat interpretCall.
 * ===================================================================== */
static RuntimeValue classBuildInstance(Node *node, AstNode *ast, RuntimeEnv *env,
                                       Error *error);
static const char *classMethodName(Node *node, AstNode *method);
static RuntimeValue classBuildMethodValue(Node *node, AstNode *classAst, AstNode *method,
                                          RuntimeEnv *env, Error *error, bool classVoid);

/* Panggil method construct() otomatis — constructor ditetapkan
 * (design/new_class.txt poin 3). `this` = instance. args optional:
 * dipakai saat instantiation `Counter({value: 1})` (args array object);
 * tanpa args (deklarasi class), construct tetap dipanggil tanpa argumen. */
void classRunConstruct(Node *node, RuntimeValue instance, RuntimeEnv *env,
                       Error *error, RuntimeValue args) {
  classRunConstructExt(node, instance, env, error, args, true);
}

/* Varian dengan kontrol @input: allowInput=false dipakai auto-construct
 * deklarasi class — construct yang butuh `input` (param Input) TIDAK
 * dijalankan saat deklarasi (input hanya aktif saat instantiation/
 * program jalan). */
void classRunConstructExt(Node *node, RuntimeValue instance, RuntimeEnv *env,
                          Error *error, RuntimeValue args, bool allowInput) {
  (void)node;
  RuntimeValue ctor;
  if (!valueObjectGet(instance, "construct", &ctor) ||
      ctor.type != VALUE_FUNCTION || !ctor.as.function)
    return;

  if (!allowInput && ctor.as.function->paramLength > 0 &&
      ctor.as.function->params) {
    for (int pi = 0; pi < ctor.as.function->paramLength && pi < 8; pi++) {
      const char *pn = annotationParamName(ctor.as.function->node,
                                           ctor.as.function->params[pi]);
      if (pn && !strcmp(pn, "input"))
        return; /* butuh input program — jangan jalan saat deklarasi. */
    }
  }

  RuntimeFunction *fn = ctor.as.function;
  RuntimeEnv *local = semCreateEnv(fn->closure ? fn->closure : env);
  if (!local) return;
  semSet(local, "this", instance);

  /* @input (design/new_class.txt poin 5): construct dengan param
   * `input` menerima object Input AKTIF hanya bila class punya handler
   * @input — evaluasi handler di sini (return value = spec field:
   * prompt), lalu bind object Input ke param. Tanpa handler @input,
   * `input.get()` ReferenceError (inputSpecActive() false). */
  RuntimeValue inputfn = valueNull();
  if (valueObjectGet(instance, "_inputfn", &inputfn) &&
      inputfn.type == VALUE_FUNCTION && inputfn.as.function) {
    RuntimeFunction *hf = inputfn.as.function;
    RuntimeEnv *hlocal = semCreateEnv(hf->closure ? hf->closure : env);
    if (hlocal) {
      semSet(hlocal, "this", instance);
      const char *hscope = hf->ownerClass;
      if (hscope) classScopeEnter(hscope);
      InterpreterResult hr =
          interpretNode(hf->node, hf->body, hlocal, error);
      if (hscope) classScopeLeave();
      if (hr.flow == FLOW_RETURN || hr.flow == FLOW_NORMAL)
        inputSpecRegister(hr.value);
    }
  }
  if (fn->paramLength > 0 && fn->params) {
    for (int pi = 0; pi < fn->paramLength && pi < 8; pi++) {
      const char *pname = annotationParamName(fn->node, fn->params[pi]);
      if (pname && !strcmp(pname, "input")) {
        bool isConst = fn->paramConst && fn->paramConst[pi];
        if (!bindTypedParam(local, fn->node, fn->params[pi], inputCreateObject(), isConst,
                            error))
          return;
      }
    }
  }

  /* Bind param pertama (mis. `args: unknown[]`) bila construct punya
   * parameter. SELALU di-bind: instantiation meneruskan args dari call;
   * construct otomatis dari deklarasi class mendapat array kosong
   * (args.length == 0) — bukan ReferenceError. Param `input` di-skip:
   * sudah di-bind object Input di atas (atau sengaja tak di-bind). */
  if (fn->paramLength > 0 && fn->params) {
    const char *pname = annotationParamName(fn->node, fn->params[0]);
    if (pname && strcmp(pname, "input") != 0) {
      bool isConst = fn->paramConst && fn->paramConst[0];
      RuntimeValue av = args.type == VALUE_NULL ? valueArray(NULL, 0) : args;
      if (!bindTypedParam(local, fn->node, fn->params[0], av, isConst, error))
        return;
    }
  }

  const char *scope = fn->ownerClass;
  if (scope) classScopeEnter(scope);
  InterpreterResult r = interpretNode(fn->node, fn->body, local, error);
  if (scope) classScopeLeave();
  if (!interpretCheckReturn(fn, r, error)) return;
}

InterpreterResult interpretClass(Node *node, AstNode *ast, RuntimeEnv *env,
                                 Error *error) {
  if (!node || !ast || ast->type != NODE_CLASS_DECL)
    return resultNormal(valueNull());

  const char *name = NULL;
  if (ast->asClass.name >= 0 && ast->asClass.name < node->length) {
    AstNode *n = &node->ast[ast->asClass.name];
    if (n->type == NODE_IDENTIFIER)
      name = n->identifier.name;
    else if (n->type == NODE_LITERAL_ID)
      name = n->string.value;
  }

  if (name) {
    const char *parentName = NULL;
    if (ast->asClass.parent >= 0 && ast->asClass.parent < node->length) {
      AstNode *pn = &node->ast[ast->asClass.parent];
      if (pn->type == NODE_IDENTIFIER)
        parentName = pn->identifier.name;
      else if (pn->type == NODE_LITERAL_ID)
        parentName = pn->string.value;
      else if (pn->type == NODE_ARRAY_TYPE && pn->arrayType.elementType >= 0)
        parentName = NULL;
    }

    semDeclare(env, name, "class");

    /* Layout field dari body (annotation tanpa value) — declareClass:
     * menandai sebagai class + parent (extends) untuk super dispatch. */
    struct StructField *fields = NULL;
    int count = extractFields(node, ast->asClass.body, &fields);
    analyzerDeclareClassExt(name, fields, count, parentName);

    /* Instance object (langkah 2 this/closure): object sudah ada
     * sejak deklarasi — tanpa `new`, tanpa instantiation. */
    RuntimeValue instance = classBuildInstance(node, ast, env, error);
    if (instance.type == VALUE_OBJECT) {
      semSet(env, name, instance);
      /* `pub class ...` / `pub Name: Type {}`: binding publik — ikut
       * export surface module (sejajar `pub a() {}`). */
      if (ast->asClass.isPub)
        semMarkPub(env, name);
      /* construct() otomatis — memanggil sebelum binding supaya mutasi
       * field via append (valueObjectSet) tetap terlihat di instance.
       * allowInput=false: construct ber-param `input` tidak jalan saat
       * deklarasi (belum ada program yang memakai class ini).
       *
       * Pengecualian: class bernama `main` adalah entry point. construct-nya
       * dipanggil runner (page.c / main interpreter), bukan saat deklarasi,
       * supaya tidak jalan dua kali dan return value-nya bisa dipakai
       * sebagai body halaman. */
      if (strcmp(name, "main") != 0)
        classRunConstructExt(node, instance, env, error, valueNull(), false);
    }
  }

  return resultNormal(valueNull());
}

/* Bangun instance object dari body class:
 * - NODE_FUNCTION_DECL di body → method (VALUE_FUNCTION, closure env
 *   deklarasi) sebagai entry object.
 * - NODE_ANNOTATION tanpa value → field instance (null).
 * Entry APPEND (bukan prepend) supaya urutan stabil dan mutasi via
 * valueObjectSet terlihat di semua salinan RuntimeValue. */
static void classAppendEntry(struct RuntimeObjectEntry **entries, const char *key,
                             RuntimeValue value) {
  struct RuntimeObjectEntry *e = gccalloc(1, sizeof(*e));
  if (!e) return;
  e->key = gcstrdup(key);
  e->value = value;
  e->next = NULL;
  if (!*entries) {
    *entries = e;
    return;
  }
  struct RuntimeObjectEntry *tail = *entries;
  while (tail->next)
    tail = tail->next;
  tail->next = e;
}

static const char *classMethodName(Node *node, AstNode *method) {
  if (!node || !method || method->type != NODE_FUNCTION_DECL) return NULL;
  int nid = method->function.name;
  if (nid < 0 || nid >= node->length) return NULL;
  AstNode *fn = &node->ast[nid];
  if (fn->type == NODE_IDENTIFIER) return fn->identifier.name;
  if (fn->type == NODE_LITERAL_ID) return fn->string.value;
  return NULL;
}

/* Bangun RuntimeFunction method + terapkan aturan implisit class :
 * `Name: void` — `construct()` tanpa anotasi return diperlakukan void
 * (return nilai = TypeError); method lain tetap bebas (Moment/Greeter). */
static RuntimeValue classBuildMethodValue(Node *node, AstNode *classAst, AstNode *method,
                                          RuntimeEnv *env, Error *error, bool classVoid) {
  InterpreterResult fr = interpretFunction(node, method, env, error);
  if (fr.value.type != VALUE_FUNCTION || !fr.value.as.function)
    return valueNull();
  /* Pemilik method (design class §2.2): scope class dipasang saat body
   * berjalan, supaya member private bisa diakses dari method mana pun di
   * class yang sama (termasuk super ke method induk). */
  if (classAst && classAst->asClass.name >= 0 &&
      classAst->asClass.name < node->length) {
    AstNode *cn = &node->ast[classAst->asClass.name];
    const char *cname = cn->type == NODE_IDENTIFIER       ? cn->identifier.name
                        : cn->type == NODE_LITERAL_ID ? cn->string.value
                                                      : NULL;
    if (cname) fr.value.as.function->ownerClass = gcstrdup(cname);
  }
  if (classVoid && method->function.returnType < 0 &&
      classAst && classAst->asClass.type >= 0) {
    const char *mname = classMethodName(node, method);
    if (mname && !strcmp(mname, "construct"))
      fr.value.as.function->returnType = classAst->asClass.type;
  }
  return fr.value;
}

/* Catat nama member ke set metadata { nama: true } (design class §2.2).
 * `set` wajib pointer: object kosong mendapat anchor baru, dan anchor
 * hanya terlihat di salinan pemanggil bila dimutasi lewat pointer. */
static void classMarkName(RuntimeValue *set, const char *name) {
  if (!set || !name) return;
  valueObjectSet(set, name, valueBoolean(true));
}

static RuntimeValue classBuildInstance(Node *node, AstNode *ast, RuntimeEnv *env,
                                       Error *error) {
  struct RuntimeObjectEntry *entries = NULL;
  /* Metadata visibility: semua member terdeklarasi (_decl) dan yang
   * `public` (_pub). Dibaca oleh class_visibility.c. */
  RuntimeValue declSet = valueObject(NULL);
  RuntimeValue pubSet = valueObject(NULL);

  const char *createdName = NULL;
  const char *selfName = NULL;
  int inputHandlerId = -1; /* body node method ber-marker @input */
  bool classVoid = false;
  if (ast->asClass.type >= 0) {
    char typeName[256];
    if (formatAstTypeName(node, ast->asClass.type, typeName, sizeof(typeName)) &&
        !strcmp(typeName, "void"))
      classVoid = true;
  }
  if (ast->asClass.name >= 0 && ast->asClass.name < node->length) {
    AstNode *n = &node->ast[ast->asClass.name];
    if (n->type == NODE_IDENTIFIER)
      selfName = n->identifier.name;
    else if (n->type == NODE_LITERAL_ID)
      selfName = n->string.value;
  }

  if (ast->asClass.body >= 0 && ast->asClass.body < node->length) {
    AstNode *body = &node->ast[ast->asClass.body];
    if (body->type == NODE_BLOCK) {
      for (int i = 0; i < body->block.length; i++) {
        int sid = body->block.statements[i];
        if (sid < 0 || sid >= node->length) continue;
        AstNode *s = &node->ast[sid];

        if (s->type == NODE_FUNCTION_DECL) {
          /* Method: closure = env deklarasi class (sejajar interpretFunction). */
          RuntimeValue mv = classBuildMethodValue(node, ast, s, env, error, classVoid);
          if (mv.type != VALUE_FUNCTION) continue;
          const char *mname = classMethodName(node, s);
          classAppendEntry(&entries, mname ? mname : "anonymous", mv);
          classMarkName(&declSet, mname);
          if (s->function.isPublic) classMarkName(&pubSet, mname);
        } else if (s->type == NODE_MARKER && s->asClass.body >= 0) {
          /* @created (design/new_class.txt poin 4): method ber-marker —
           * method tetap di-build sebagai entry biasa; body marker
           * (function decl) di-telusuri. Registry created diisi oleh
           * interpretClass (butuh nama class). */
          AstNode *inner = &node->ast[s->asClass.body];
          if (inner->type == NODE_FUNCTION_DECL) {
            RuntimeValue mv =
                classBuildMethodValue(node, ast, inner, env, error, classVoid);
            if (mv.type == VALUE_FUNCTION) {
              const char *mname = classMethodName(node, inner);
              classAppendEntry(&entries, mname ? mname : "anonymous", mv);
              classMarkName(&declSet, mname);
              if (inner->function.isPublic) classMarkName(&pubSet, mname);
              /* Marker @created: catat nama method untuk lifecycle. */
              if (s->asClass.name >= 0 && s->asClass.name < node->length) {
                AstNode *mn = &node->ast[s->asClass.name];
                const char *mark = mn->type == NODE_IDENTIFIER   ? mn->identifier.name
                                   : mn->type == NODE_LITERAL_ID ? mn->string.value
                                                                 : NULL;
                if (mark && !strcmp(mark, "created"))
                  createdName = mname;
              }
              /* Marker @input: catat method handler (design poin 5). */
              if (s->asClass.name >= 0 && s->asClass.name < node->length) {
                AstNode *mn2 = &node->ast[s->asClass.name];
                const char *mark2 =
                    mn2->type == NODE_IDENTIFIER     ? mn2->identifier.name
                    : mn2->type == NODE_LITERAL_ID ? mn2->string.value
                                                   : NULL;
                if (mark2 && !strcmp(mark2, "input"))
                  inputHandlerId = s->asClass.body;
              }
            }
          }
        } else if (s->type == NODE_ANNOTATION && s->annotation.value < 0) {
          /* Field instance: nilai awal null. */
          AstNode *fn = &node->ast[s->annotation.name];
          const char *fname =
              fn && fn->type == NODE_IDENTIFIER     ? fn->identifier.name
              : (fn && fn->type == NODE_LITERAL_ID) ? fn->string.value
                                                    : "field";
          classAppendEntry(&entries, fname, valueNull());
          classMarkName(&declSet, fname);
          if (s->annotation.isPublic) classMarkName(&pubSet, fname);
        }
      }
    }
  }

  /* extends (design/new_class.txt): method induk yang TIDAK dioverride
   * diwarisi ke instance (orientasi presentation). Method anak menang.
   * super dispatch tetap bisa menembus ke prototype induk via
   * analyzerClassParent. */
  if (selfName) {
    const char *pn = analyzerClassParent(selfName);
    for (int depth = 0; pn && depth < 16; depth++) {
      RuntimeValue pinst = valueNull();
      if (!semGet(env, pn, &pinst) || pinst.type != VALUE_OBJECT) break;
      /* Member public induk ikut terlihat di anak (design §2.3). Member
       * private induk TIDAK di-merge — tidak terlihat dari anak. */
      RuntimeValue ppub = valueNull();
      if (valueObjectGet(pinst, "_pub", &ppub) && ppub.type == VALUE_OBJECT) {
        for (struct RuntimeObjectEntry *pe = ppub.as.object.entries; pe; pe = pe->next) {
          if (!pe->key || !*pe->key || !pe->value.as.boolean) continue;
          classMarkName(&declSet, pe->key);
          classMarkName(&pubSet, pe->key);
        }
      }
      for (struct RuntimeObjectEntry *e = pinst.as.object.entries; e; e = e->next) {
        /* @created induk terwarisi bila anak tidak punya marker sendiri. */
        if (e->key && !strcmp(e->key, "_created") && !createdName) {
          if (e->value.type == VALUE_STRING)
            createdName = e->value.as.string;
          continue;
        }
        if (e->value.type != VALUE_FUNCTION) continue;
        bool overridden = false;
        for (struct RuntimeObjectEntry *m = entries; m; m = m->next) {
          if (!strcmp(m->key, e->key)) {
            overridden = true;
            break;
          }
        }
        if (!overridden)
          classAppendEntry(&entries, e->key, e->value);
      }
      pn = analyzerClassParent(pn);
    }
  }

  /* Registry internal instance: nama class + method @created + handler
   * @input (bila ada). */
  classAppendEntry(&entries, "_decl", declSet);
  classAppendEntry(&entries, "_pub", pubSet);
  if (selfName)
    classAppendEntry(&entries, "_class", valueString(selfName));
  if (createdName)
    classAppendEntry(&entries, "_created", valueString(createdName));
  if (inputHandlerId >= 0) {
    RuntimeValue mv =
        classBuildMethodValue(node, ast, &node->ast[inputHandlerId], env, error, classVoid);
    if (mv.type == VALUE_FUNCTION)
      classAppendEntry(&entries, "_inputfn", mv);
  }

  return valueObject(entries);
}

/* Lifecycle @created (design/new_class.txt poin 4): method ber-marker
 * @created dipanggil saat object "dipakai" — untuk sekarang: saat
 * instantiation `new ClassName(args)` (instance baru), di classInstance.
 * Instance default (deklarasi class) TIDAK ikut — object itu sudah ada
 * sejak deklarasi, bukan hasil pemakaian. */
void classRunLifecycle(Node *node, RuntimeValue instance, RuntimeEnv *env,
                       Error *error, RuntimeValue args) {
  (void)node;
  RuntimeValue created;
  if (!valueObjectGet(instance, "_created", &created) ||
      created.type != VALUE_STRING || !created.as.string)
    return;
  RuntimeValue method;
  if (!valueObjectGet(instance, created.as.string, &method) ||
      method.type != VALUE_FUNCTION || !method.as.function)
    return;

  RuntimeFunction *fn = method.as.function;
  RuntimeEnv *local = semCreateEnv(fn->closure ? fn->closure : env);
  if (!local) return;
  semSet(local, "this", instance);
  if (fn->paramLength > 0 && fn->params) {
    const char *pname = annotationParamName(fn->node, fn->params[0]);
    if (pname) {
      bool isConst = fn->paramConst && fn->paramConst[0];
      RuntimeValue av = args.type == VALUE_NULL ? valueArray(NULL, 0) : args;
      if (!bindTypedParam(local, fn->node, fn->params[0], av, isConst, error)) return;
    }
  }
  const char *scope = fn->ownerClass;
  if (scope) classScopeEnter(scope);
  InterpreterResult r = interpretNode(fn->node, fn->body, local, error);
  if (scope) classScopeLeave();
  interpretCheckReturn(fn, r, error);
}
