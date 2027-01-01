#include "wasm_backend_internal.h"

/* Offset import aktif untuk build ini: 2 (WASI saja) atau 2 + jumlah
 * helper host yang benar-benar dipakai (minimal). Diset di awal
 * emitWholeModule bersama gWasmImportMap. */
uint32_t gWasmImportBase = IMP_WASI_COUNT;
uint32_t gWasmImportMap[IMP_COUNT];

typedef struct HostImportSpec {
  uint32_t imp;
  const char *name;
  uint32_t type;
} HostImportSpec;

static const HostImportSpec kHostImports[] = {
    {IMP_DOM_QUERY, "dom_query", TY_TWO_I32_RET},
    {IMP_DOM_CREATE, "dom_create", TY_TWO_I32_RET},
    {IMP_DOM_CREATE_TEXT, "dom_create_text", TY_TWO_I32_RET},
    {IMP_DOM_SET_TEXT, "dom_set_text", TY_THREE_I32_VOID},
    {IMP_DOM_SET_ATTR, "dom_set_attr", TY_FOUR_I32_VOID},
    {IMP_DOM_REMOVE_ATTR, "dom_remove_attr", TY_THREE_I32_VOID},
    {IMP_DOM_APPEND, "dom_append", TY_TWO_I32_VOID},
    {IMP_DOM_ADD_EVENT, "dom_add_event", TY_FOUR_I32_VOID},
    {IMP_DOM_SET_PROP, "dom_set_prop", TY_FOUR_I32_VOID},
    {IMP_DOM_INSERT_BEFORE, "dom_insert_before", TY_THREE_I32_VOID},
    {IMP_DOM_REMOVE, "dom_remove", TY_ONE_I32_VOID},
    {IMP_DOM_MOVE, "dom_move", TY_THREE_I32_VOID},
    {IMP_DOM_REMOVE_EVENT, "dom_remove_event", TY_THREE_I32_VOID},
    {IMP_DOM_FOCUS, "dom_focus", TY_ONE_I32_VOID},
    {IMP_DOM_SCROLL_INTO_VIEW, "dom_scroll_into_view", TY_ONE_I32_VOID},
    {IMP_DOM_BATCH_BEGIN, "dom_batch_begin", TY_VOID_VOID},
    {IMP_DOM_BATCH_END, "dom_batch_end", TY_VOID_VOID},
    {IMP_LOG_WRITE, "log_write", TY_THREE_I32_VOID},
    {IMP_STORAGE_GET, "storage_get", TY_FD_WRITE},
    {IMP_STORAGE_SET, "storage_set", TY_FOUR_I32_VOID},
    {IMP_NAV_PUSH, "nav_push", TY_TWO_I32_VOID},
    {IMP_NAV_REPLACE, "nav_replace", TY_TWO_I32_VOID},
    {IMP_NAV_CURRENT, "nav_current", TY_TWO_I32_RET},
    {IMP_ENV_NOW_MS, "env_now_ms", TY_VOID_RET_F64},
    {IMP_ENV_RANDOM, "env_random", TY_VOID_RET_F64},
    {IMP_TIMER_SET, "timer_set", TY_TWO_I32_RET},
    {IMP_TIMER_CLEAR, "timer_clear", TY_ONE_I32_VOID},
    {IMP_QUEUE_MICROTASK, "queue_microtask", TY_ONE_I32_VOID},
    {IMP_NET_FETCH, "net_fetch", TY_THREE_I32_RET},
    {IMP_NET_ABORT, "net_abort", TY_ONE_I32_VOID},
    {IMP_DOM_GET_VALUE, "dom_get_value", TY_THREE_I32_RET},
    {IMP_AUDIO_PLAY, "audio_play", TY_TWO_I32_VOID},
    {IMP_AUDIO_LOOP, "audio_loop", TY_TWO_I32_VOID},
    {IMP_AUDIO_STOP_LOOP, "audio_stop_loop", TY_VOID_VOID},
    {IMP_DOM_GET_CHECKED, "dom_get_checked", TY_ONE_I32_RET},
    {IMP_DOM_TOGGLE_CLASS, "dom_toggle_class", TY_FOUR_I32_VOID},
    {IMP_EVENT_TYPE, "event_type", TY_THREE_I32_RET},
    {IMP_EVENT_ID, "event_id", TY_THREE_I32_RET},
    {IMP_EVENT_VALUE, "event_value", TY_THREE_I32_RET},
    {IMP_EVENT_CHECKED, "event_checked", TY_ONE_I32_RET},
};

static int hostImportId(const char *n) {
  if (!n) return -1;
  static const struct {
    const char *name;
    uint32_t imp;
  } map[] = {
      {"domQuery", IMP_DOM_QUERY},
      {"domCreate", IMP_DOM_CREATE},
      {"domText", IMP_DOM_CREATE_TEXT},
      {"domSetText", IMP_DOM_SET_TEXT},
      {"domSetAttr", IMP_DOM_SET_ATTR},
      {"domAppend", IMP_DOM_APPEND},
      {"domOn", IMP_DOM_ADD_EVENT},
      {"domSetProp", IMP_DOM_SET_PROP},
      {"domInsertBefore", IMP_DOM_INSERT_BEFORE},
      {"domRemove", IMP_DOM_REMOVE},
      {"domMove", IMP_DOM_MOVE},
      {"domOff", IMP_DOM_REMOVE_EVENT},
      {"domFocus", IMP_DOM_FOCUS},
      {"domScrollIntoView", IMP_DOM_SCROLL_INTO_VIEW},
      {"domBatchBegin", IMP_DOM_BATCH_BEGIN},
      {"domBatchEnd", IMP_DOM_BATCH_END},
      {"logWrite", IMP_LOG_WRITE},
      {"storageGet", IMP_STORAGE_GET},
      {"storageSet", IMP_STORAGE_SET},
      {"navPush", IMP_NAV_PUSH},
      {"navReplace", IMP_NAV_REPLACE},
      {"navCurrent", IMP_NAV_CURRENT},
      {"nowMs", IMP_ENV_NOW_MS},
      {"random", IMP_ENV_RANDOM},
      {"timerSet", IMP_TIMER_SET},
      {"timerClear", IMP_TIMER_CLEAR},
      {"queueMicrotask", IMP_QUEUE_MICROTASK},
      {"netFetch", IMP_NET_FETCH},
      {"netAbort", IMP_NET_ABORT},
      {"domValue", IMP_DOM_GET_VALUE},
      {"audioPlay", IMP_AUDIO_PLAY},
      {"audioLoop", IMP_AUDIO_LOOP},
      {"audioStopLoop", IMP_AUDIO_STOP_LOOP},
      {"domChecked", IMP_DOM_GET_CHECKED},
      {"domToggleClass", IMP_DOM_TOGGLE_CLASS},
      {"eventType", IMP_EVENT_TYPE},
      {"eventId", IMP_EVENT_ID},
      {"eventValue", IMP_EVENT_VALUE},
      {"eventChecked", IMP_EVENT_CHECKED},
  };
  for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++)
    if (!strcmp(n, map[i].name)) return (int)map[i].imp;
  return -1;
}

/* Kumpulkan capability host yang benar-benar dipanggil IR. domSetAttr
 * bercabang ke set_attr/remove_attr saat runtime, jadi keduanya ditandai. */
static void irCollectHostImports(IRModule *ir, bool used[IMP_COUNT]) {
  memset(used, 0, sizeof(bool) * IMP_COUNT);
  for (IRFunction *f = ir->first_function; f; f = f->next) {
    for (IRBlock *bl = f->first_block; bl; bl = bl->next) {
      for (IRInstruction *i = bl->first; i; i = i->next) {
        if (i->op != IR_CALL) continue;
        IRValue *c = i->data.call.callee;
        if (!c) continue;
        if (!(c->kind == IR_VALUE_FUNCTION || c->kind == IR_VALUE_GLOBAL ||
              c->kind == IR_VALUE_LOCAL || c->kind == IR_VALUE_PARAM))
          continue;
        int imp = hostImportId(c->data.name);
        if (imp < IMP_WASI_COUNT || imp >= IMP_COUNT) continue;
        used[imp] = true;
        if (imp == IMP_DOM_SET_ATTR) used[IMP_DOM_REMOVE_ATTR] = true;
      }
    }
  }
}

/* ==================== Module assembly ==================== */

static void addFixedTypes(WBuf *s) {
  /* type 0: fd_write (i32,i32,i32,i32)->i32 */
  wbByte(s, 0x60); wbU32(s, 4);
  for (int i = 0; i < 4; i++) wbByte(s, 0x7f);
  wbU32(s, 1); wbByte(s, 0x7f);
  /* type 1: proc_exit (i32)->() */
  wbByte(s, 0x60); wbU32(s, 1); wbByte(s, 0x7f); wbU32(s, 0);
  /* type 2: (i32)->i32 */
  wbByte(s, 0x60); wbU32(s, 1); wbByte(s, 0x7f);
  wbU32(s, 1); wbByte(s, 0x7f);
  /* type 3: (i32,i32)->i32 */
  wbByte(s, 0x60); wbU32(s, 2); wbByte(s, 0x7f); wbByte(s, 0x7f);
  wbU32(s, 1); wbByte(s, 0x7f);
  /* type 4: (i32,i32,i32)->i32 */
  wbByte(s, 0x60); wbU32(s, 3);
  wbByte(s, 0x7f); wbByte(s, 0x7f); wbByte(s, 0x7f);
  wbU32(s, 1); wbByte(s, 0x7f);
  /* type 5: (i32,i32)->() */
  wbByte(s, 0x60); wbU32(s, 2); wbByte(s, 0x7f); wbByte(s, 0x7f);
  wbU32(s, 0);
  /* type 6: (i32,i32,i32)->() */
  wbByte(s, 0x60); wbU32(s, 3);
  wbByte(s, 0x7f); wbByte(s, 0x7f); wbByte(s, 0x7f);
  wbU32(s, 0);
  /* type 7: (i32)->() */
  wbByte(s, 0x60); wbU32(s, 1); wbByte(s, 0x7f); wbU32(s, 0);
  /* type 8: ()->() */
  wbByte(s, 0x60); wbU32(s, 0); wbU32(s, 0);
  /* type 9: ()->i32 */
  wbByte(s, 0x60); wbU32(s, 0); wbU32(s, 1); wbByte(s, 0x7f);
  /* type 10: (i32,i32,i32,i32)->() */
  wbByte(s, 0x60); wbU32(s, 4);
  for (int i = 0; i < 4; i++) wbByte(s, 0x7f);
  wbU32(s, 0);
  /* type 11: (i32,i32,i32,i32,i32,i32)->() */
  wbByte(s, 0x60); wbU32(s, 6);
  for (int i = 0; i < 6; i++) wbByte(s, 0x7f);
  wbU32(s, 0);
  /* type 12: ()->f64 */
  wbByte(s, 0x60); wbU32(s, 0);
  wbU32(s, 1); wbByte(s, 0x7c);
}

static void wbSection(WBuf *out, uint8_t id, WBuf *content) {
  wbByte(out, id);
  wbU32(out, (uint32_t)content->len);
  wbBytes(out, content->data, content->len);
  wbFree(content);
}

static void addCodeBodyF(WBuf *code, WBuf *body, uint32_t nI32Locals,
                         uint32_t nI64Locals, uint32_t nF64Locals) {
  WBuf full;
  wbInit(&full);
  uint32_t groups = (nI32Locals ? 1 : 0) + (nI64Locals ? 1 : 0) +
                    (nF64Locals ? 1 : 0);
  wbU32(&full, groups);
  if (nI32Locals) { wbU32(&full, nI32Locals); wbByte(&full, 0x7f); }
  if (nI64Locals) { wbU32(&full, nI64Locals); wbByte(&full, 0x7e); }
  if (nF64Locals) { wbU32(&full, nF64Locals); wbByte(&full, 0x7c); }
  if (body->len) wbBytes(&full, body->data, body->len);
  opEnd(&full);
  wbU32(code, (uint32_t)full.len);
  wbBytes(code, full.data, full.len);
  wbFree(&full);
}

static void addCodeBody(WBuf *code, WBuf *body, uint32_t nI32Locals,
                        uint32_t nI64Locals) {
  addCodeBodyF(code, body, nI32Locals, nI64Locals, 0);
}

static bool emitWholeModule(Cg *cg, CgErr *err, const char *sourcePath) {
  (void)sourcePath;
  IRModule *ir = cg->ir;
  memset(gWasmImportMap, 0, sizeof(gWasmImportMap));
  gWasmImportMap[IMP_FD_WRITE] = 0;
  gWasmImportMap[IMP_PROC_EXIT] = 1;
  bool usedHost[IMP_COUNT];
  irCollectHostImports(ir, usedHost);
  uint32_t nextImport = IMP_WASI_COUNT;
  for (uint32_t imp = IMP_WASI_COUNT; imp < IMP_COUNT; imp++)
    if (usedHost[imp]) gWasmImportMap[imp] = nextImport++;
  gWasmImportBase = nextImport;
  /* kumpulkan konstanta & global modul */
  collectGlobals(cg);
  for (IRFunction *f = ir->first_function; f; f = f->next)
    collectConstsFunc(&cg->consts, f);

  /* layout data statis setelah runtime strings */
  rtInit(&cg->rt);
  /* kumpulkan nama member untuk data segment key */
  for (IRFunction *f = ir->first_function; f; f = f->next) {
    for (IRBlock *bl = f->first_block; bl; bl = bl->next) {
      for (IRInstruction *i = bl->first; i; i = i->next) {
        if (i->op == IR_MEMBER_GET)
          rtInternKey(&cg->rt, i->data.member_get.member);
        else if (i->op == IR_MEMBER_SET)
          rtInternKey(&cg->rt, i->data.member_set.member);
      }
    }
  }
  /* Tabel field struct runtime: satu entri 32 byte per field. Nama field
   * ditambahkan ke data runtime lebih dulu, lalu tabel ditempatkan setelah
   * string runtime dan sebelum sel konstanta. */
  uint32_t totalFields = 0;
  for (int s = 0; s < ir->structCount; s++)
    totalFields += (uint32_t)ir->structs[s].fieldCount;
  uint32_t *fNameAddr = NULL, *fNameLen = NULL;
  if (totalFields) {
    fNameAddr = calloc(totalFields, sizeof(uint32_t));
    fNameLen = calloc(totalFields, sizeof(uint32_t));
    if (!fNameAddr || !fNameLen) {
      free(fNameAddr);
      free(fNameLen);
      cgErrSet(err, "wasm backend: kehabisan memori");
      return false;
    }
    uint32_t fi = 0;
    for (int s = 0; s < ir->structCount; s++) {
      IRStructInfo *si = &ir->structs[s];
      for (int f = 0; f < si->fieldCount; f++, fi++) {
        const char *fn = si->fields[f].name ? si->fields[f].name : "";
        fNameAddr[fi] = rtAppendString(&cg->rt, fn, &fNameLen[fi]);
      }
    }
  }
  uint32_t cursor = RUNTIME_BASE + (uint32_t)cg->rt.buffer.len;
  cursor = (cursor + 7u) & ~7u;
  if (totalFields) {
    cg->structTableAddr = cursor;
    cg->structTableCount = totalFields;
    cursor += totalFields * 32u;
    cursor = (cursor + 7u) & ~7u;
  } else {
    cg->structTableAddr = 0;
    cg->structTableCount = 0;
  }
  cg->staticBase = cursor;
  for (size_t i = 0; i < cg->consts.count; i++) {
    cg->consts.items[i].cell = cursor;
    cursor += 16;
  }
  cursor = (cursor + 7u) & ~7u;
  for (size_t i = 0; i < cg->consts.count; i++) {
    Const *c = &cg->consts.items[i];
    if (c->v->data.constant.kind != IR_CONST_STRING) continue;
    c->ptr = cursor;
    cursor += c->len;
  }
  /* sel global modul (16 byte, nol = tag null) */
  cursor = (cursor + 7u) & ~7u;
  for (size_t i = 0; i < cg->globalCount; i++) {
    cg->globals[i].off = cursor;
    cursor += 16;
  }
  uint32_t dataEnd = cursor;
  uint32_t dataLen = dataEnd - RUNTIME_BASE;
  unsigned char *data = calloc(1, dataLen ? dataLen : 1);
  if (!data) {
    cgErrSet(err, "wasm backend: kehabisan memori");
    return false;
  }
  if (cg->rt.buffer.len)
    memcpy(data, cg->rt.buffer.data, cg->rt.buffer.len);
  if (totalFields) {
    uint32_t fi = 0;
    for (int s = 0; s < ir->structCount; s++) {
      IRStructInfo *si = &ir->structs[s];
      for (int f = 0; f < si->fieldCount; f++, fi++) {
        IRStructField *fld = &si->fields[f];
        unsigned char *e = data + (cg->structTableAddr - RUNTIME_BASE) +
                           (size_t)fi * 32u;
        int32_t v0 = si->typeId;
        int32_t v1 = (int32_t)fNameAddr[fi];
        int32_t v2 = (int32_t)fNameLen[fi];
        int32_t v3 = fld->offset;
        int32_t v4 = fld->kind;
        int32_t v5 = fld->size;
        int32_t v6 = fld->typeId;
        int32_t v7 = 0;
        memcpy(e + 0, &v0, 4);
        memcpy(e + 4, &v1, 4);
        memcpy(e + 8, &v2, 4);
        memcpy(e + 12, &v3, 4);
        memcpy(e + 16, &v4, 4);
        memcpy(e + 20, &v5, 4);
        memcpy(e + 24, &v6, 4);
        memcpy(e + 28, &v7, 4);
      }
    }
  }
  free(fNameAddr);
  free(fNameLen);
  for (size_t i = 0; i < cg->consts.count; i++) {
    Const *c = &cg->consts.items[i];
    uint32_t off = c->cell - RUNTIME_BASE;
    uint32_t tag = 0;
    uint32_t len = 0;
    uint64_t payload = 0;
    switch (c->v->data.constant.kind) {
    case IR_CONST_NUMBER:
      tag = TAG_NUM;
      payload = (uint64_t)c->v->data.constant.as.number;
      break;
    case IR_CONST_BOOLEAN:
      tag = TAG_BOOL;
      payload = c->v->data.constant.as.boolean ? 1 : 0;
      break;
    case IR_CONST_DECIMAL: {
      tag = TAG_DEC;
      double dv = c->v->data.constant.as.decimal;
      memcpy(&payload, &dv, sizeof(payload));
      break;
    }
    case IR_CONST_STRING:
      tag = TAG_STR;
      len = c->len;
      payload = c->ptr;
      if (c->len) memcpy(data + (c->ptr - RUNTIME_BASE), c->bytes, c->len);
      break;
    case IR_CONST_NULL:
      tag = TAG_NULL;
      break;
    default:
      cgErrSet(err,
               "wasm backend: konstanta tidak didukung");
      free(data);
      return false;
    }
    data[off + 0] = (unsigned char)(tag & 0xff);
    data[off + 1] = (unsigned char)((tag >> 8) & 0xff);
    data[off + 2] = 0; data[off + 3] = 0;
    data[off + 4] = (unsigned char)(len & 0xff);
    data[off + 5] = (unsigned char)((len >> 8) & 0xff);
    data[off + 6] = 0; data[off + 7] = 0;
    for (int k = 0; k < 8; k++)
      data[off + 8 + k] = (unsigned char)((payload >> (8 * k)) & 0xff);
  }

  /* User function type mapping: satu tipe per jumlah param (0..16). */
  uint32_t userTypes[17];
  for (int i = 0; i < 17; i++) userTypes[i] = UINT32_MAX;
  uint32_t fnCount = 0, entryIdx = UINT32_MAX;
  int scan = 0;
  for (IRFunction *f = ir->first_function; f; f = f->next, scan++) {
    fnCount++;
    if (f->name && !strcmp(f->name, "__program")) entryIdx = (uint32_t)scan;
  }
  if (entryIdx == UINT32_MAX) {
    free(data);
    cgErrSet(err, "wasm backend: fungsi '__program' tidak ditemukan");
    return false;
  }

  /* code bodies helper */
  WBuf code;
  wbInit(&code);
  wbU32(&code, HELPER_COUNT + fnCount + 7);
  {
    WBuf b;
    wbInit(&b); buildTruthy(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildEq(&b);
    addCodeBodyF(&code, &b, 16, 1, 1); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildCmp(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildAlloc(&b);
    addCodeBody(&code, &b, 2, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildText(&b, &cg->rt);
    addCodeBody(&code, &b, 5, 2); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildAdd(&b);
    addCodeBody(&code, &b, 8, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildWrite(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildDie(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildPutVal(&b, &cg->rt);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildPrintFn(&b, &cg->rt);
    addCodeBody(&code, &b, 15, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildSubMul(&b, false);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildSubMul(&b, true);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildNeg(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildNot(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildSetBool(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildArrNew(&b);
    addCodeBody(&code, &b, 3, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildObjNew(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildMemEq(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildObjFind(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildObjGet(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildObjSet(&b);
    addCodeBody(&code, &b, 3, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildIndexGet(&b, &cg->rt);
    addCodeBodyF(&code, &b, 8, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildIndexSet(&b, &cg->rt);
    addCodeBodyF(&code, &b, 15, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildMemberGet(&b, &cg->rt);
    addCodeBody(&code, &b, 6, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildMemberSet(&b, &cg->rt);
    addCodeBody(&code, &b, 9, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildRender(&b, &cg->rt);
    addCodeBody(&code, &b, 13, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildCopy(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildSetStr(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildNumRes(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildDivMod(&b, false);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildDivMod(&b, true);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildDecText(&b);
    addCodeBodyF(&code, &b, 12, 2, 3); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildFmtStr(&b);
    addCodeBody(&code, &b, 9, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildFmtInt(&b);
    addCodeBodyF(&code, &b, 18, 3, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildFmtFlt(&b);
    addCodeBodyF(&code, &b, 21, 0, 4); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildToText(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  /* Helper DOM: hanya berisi call import saat import DOM aktif; selain itu
   * body `unreachable` agar indeks helper tetap dan module WASI valid. */
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_QUERY)) buildDomQuery(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_CREATE)) buildDomCreate(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_CREATE_TEXT)) buildDomText(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_SET_TEXT)) buildDomSetText(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_SET_ATTR)) buildDomSetAttr(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 5, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_APPEND)) buildDomAppend(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_ADD_EVENT)) buildDomOn(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 3, 0); wbFree(&b);
  }
  /* Helper host platform + DOM lanjutan (urutan harus sama dengan macro
   * H_* dan daftar tipe di function section). */
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_LOG_WRITE)) buildLogWrite(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_STORAGE_GET)) buildStorageGet(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 3, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_STORAGE_SET)) buildStorageSet(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 2, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_NAV_PUSH)) buildNavPush(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_NAV_REPLACE)) buildNavReplace(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_NAV_CURRENT)) buildNavCurrent(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 2, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_ENV_NOW_MS)) buildNowMs(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_ENV_RANDOM)) buildRandom(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_TIMER_SET)) buildTimerSet(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 2, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_TIMER_CLEAR)) buildTimerClear(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_QUEUE_MICROTASK)) buildQueueMicrotask(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 2, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_SET_PROP)) buildDomSetProp(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 5, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_INSERT_BEFORE)) buildDomInsertBefore(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_REMOVE)) buildDomRemove(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_MOVE)) buildDomMove(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_REMOVE_EVENT)) buildDomOff(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_FOCUS)) buildDomFocus(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_SCROLL_INTO_VIEW)) buildDomScrollIntoView(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_BATCH_BEGIN)) buildDomBatchBegin(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_BATCH_END)) buildDomBatchEnd(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_NET_FETCH)) buildNetFetch(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 3, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_NET_ABORT)) buildNetAbort(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildToNum(&b);
    addCodeBody(&code, &b, 8, 2); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildToStr(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_GET_VALUE)) buildDomValue(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 2, 0); wbFree(&b);
  }
  /* Metode string/array (urutan sama dengan macro H_*). */
  {
    WBuf b; wbInit(&b); buildStrSlice(&b);
    addCodeBody(&code, &b, 7, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildStrCase(&b, true);
    addCodeBody(&code, &b, 5, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildStrCase(&b, false);
    addCodeBody(&code, &b, 5, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildStrTrim(&b);
    addCodeBody(&code, &b, 7, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildStrMatch(&b, 0);
    addCodeBody(&code, &b, 8, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildStrMatch(&b, 1);
    addCodeBody(&code, &b, 8, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildStrMatch(&b, 2);
    addCodeBody(&code, &b, 8, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildArrPush(&b);
    addCodeBody(&code, &b, 7, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildArrPop(&b);
    addCodeBody(&code, &b, 2, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildErrSet(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildErrTake(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildAwait(&b, &cg->rt);
    addCodeBody(&code, &b, 3, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildPromise(&b, &cg->rt);
    addCodeBody(&code, &b, 4, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_AUDIO_PLAY)) buildAudioPlay(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_AUDIO_LOOP)) buildAudioLoop(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_AUDIO_STOP_LOOP)) buildAudioStopLoop(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_GET_CHECKED)) buildDomChecked(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_DOM_TOGGLE_CLASS)) buildDomToggleClass(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  /* Helper blok memori Track B (urutan sama dengan macro H_MEM_*). */
  {
    WBuf b; wbInit(&b); buildMemNew(&b, &cg->rt);
    addCodeBody(&code, &b, 9, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildMemSize(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildMemFree(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    buildFieldFind(&b, cg->structTableAddr, cg->structTableCount);
    addCodeBody(&code, &b, 2, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b); buildMemView(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }
  /* Helper event handle (langkah 1): baca properti event/target lewat host. */
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_EVENT_TYPE)) buildEventText(&b, gWasmImportMap[IMP_EVENT_TYPE]); else opUnreachable(&b);
    addCodeBody(&code, &b, 3, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_EVENT_ID)) buildEventText(&b, gWasmImportMap[IMP_EVENT_ID]); else opUnreachable(&b);
    addCodeBody(&code, &b, 3, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_EVENT_VALUE)) buildEventText(&b, gWasmImportMap[IMP_EVENT_VALUE]); else opUnreachable(&b);
    addCodeBody(&code, &b, 3, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    if (WASM_HOST_USED(IMP_EVENT_CHECKED)) buildEventChecked(&b); else opUnreachable(&b);
    addCodeBody(&code, &b, 1, 0); wbFree(&b);
  }

  /* Tabel tipe user dihitung di sini (sebelum code) agar call_indirect closure
   * bisa memakai indeks tipe yang sama dengan section type. */
  for (int t = 0; t < 17; t++) cg->userTypes[t] = UINT32_MAX;
  {
    bool usedT[17] = {false};
    for (IRFunction *f = ir->first_function; f; f = f->next)
      if (f->param_count <= 16) usedT[f->param_count] = true;
    uint32_t tc = TY_FIXED_COUNT;
    for (uint32_t np = 0; np <= 16; np++)
      if (usedT[np]) cg->userTypes[np] = tc++;
  }

  /* user functions */
  uint32_t codeBeforeUser = code.len;
  (void)codeBeforeUser;
  uint32_t fidx = 0;
  for (IRFunction *f = ir->first_function; f; f = f->next, fidx++) {
    uint32_t before = code.len;
    size_t beforeLen = code.len;
    (void)before; (void)beforeLen;
    emitFunction(cg, f, fidx, fidx == entryIdx, err);
    if (err->msg && err->msg[0]) {
      wbFree(&code);
      free(data);
      return false;
    }
  }
  /* Catatan: emitFunction menulis langsung body ke cg->code yang belum
   * dipindah; kita salin setelah ini. */
  if (cg->code.len) {
    wbBytes(&code, cg->code.data, cg->code.len);
    wbFree(&cg->code);
  }

  /* wrapper functions */
  uint32_t progWasm = USER_BASE + entryIdx;
  {
    WBuf b; wbInit(&b);
    opI32Const(&b, SCRATCH_DISCARD);
    opCall(&b, progWasm);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    WBuf b; wbInit(&b);
    opI32Const(&b, SCRATCH_DISCARD);
    opCall(&b, progWasm);
    opI32Const(&b, 0);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    /* rupa_alloc(size)->i32 */
    WBuf b; wbInit(&b);
    opLocalGet(&b, 0);
    opCall(&b, H_ALLOC);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    /* rupa_free(ptr)->() */
    WBuf b; wbInit(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    /* rupa_gc()->() */
    WBuf b; wbInit(&b);
    addCodeBody(&code, &b, 0, 0); wbFree(&b);
  }
  {
    /* rupa_dispatch(handler_id, event_handle)->(): panggil handler event
     * dari host. Closure dengan 1 parameter menerima sel event berisi
     * handle (TAG_NUM); closure 0 parameter dipanggil seperti sebelumnya. */
    WBuf b; wbInit(&b);
    uint32_t cell = 2, idx = 3, evcell = 4, arity = 5, pl = 6;
    opLocalGet(&b, 0);
    opGlobalGet(&b, 4);
    opI32GeU(&b);
    opIf(&b, 0x40);
    opReturn(&b);
    opEnd(&b);
    opGlobalGet(&b, 3);
    opLocalGet(&b, 0);
    opI32Const(&b, 16);
    opI32Mul(&b);
    opI32Add(&b);
    opLocalSet(&b, cell);
    opLocalGet(&b, cell);
    opLoadI32(&b, 0);
    opI32Const(&b, TAG_FN);
    opI32Ne(&b);
    opIf(&b, 0x40);
    opReturn(&b);
    opEnd(&b);
    opLocalGet(&b, cell);
    opLoadI32(&b, 4);
    opLocalSet(&b, arity);
    opLocalGet(&b, cell);
    opLoadI64(&b, 8);
    opLocalSet(&b, pl);
    /* g_env = envPtr (32 bit atas) */
    opLocalGet(&b, pl);
    opI64Const(&b, 32);
    opI64ShrU(&b);
    opI32WrapI64(&b);
    opGlobalSet(&b, 2);
    /* indeks tabel (32 bit bawah) */
    opLocalGet(&b, pl);
    opI32WrapI64(&b);
    opLocalSet(&b, idx);
    opLocalGet(&b, arity);
    opI32Const(&b, 0);
    opI32Ne(&b);
    opIf(&b, 0x40);
    /* sel event: {TAG_NUM, 0, eventHandle} */
    opI32Const(&b, 16);
    opCall(&b, H_ALLOC);
    opLocalSet(&b, evcell);
    opLocalGet(&b, evcell);
    opI32Const(&b, TAG_NUM);
    opStoreI32(&b, 0);
    opLocalGet(&b, evcell);
    opI32Const(&b, 0);
    opStoreI32(&b, 4);
    opLocalGet(&b, evcell);
    opLocalGet(&b, 1);
    opI64ExtendI32U(&b);
    opStoreI64(&b, 8);
    opI32Const(&b, SCRATCH_DISCARD);
    opLocalGet(&b, evcell);
    opLocalGet(&b, idx);
    if (cg->userTypes[1] == UINT32_MAX) {
      opUnreachable(&b);
    } else {
      opCallIndirect(&b, cg->userTypes[1]);
    }
    opElse(&b);
    opI32Const(&b, SCRATCH_DISCARD);
    opLocalGet(&b, idx);
    if (cg->userTypes[0] == UINT32_MAX) {
      opUnreachable(&b);
    } else {
      opCallIndirect(&b, cg->userTypes[0]);
    }
    opEnd(&b);
    addCodeBodyF(&code, &b, 4, 1, 0); wbFree(&b);
  }
  {
    /* rupa_resume(handler_id, status, ptr, len)->(): panggil handler fetch
     * dengan dua argumen sel: status (number) dan body (string).
     * Param 0..3; lokal i32: cell=4, idx=5, cells=6; i64: pl=7. */
    WBuf b; wbInit(&b);
    uint32_t cell = 4, idx = 5, cells = 6, pl = 7;
    opLocalGet(&b, 0);
    opGlobalGet(&b, 4);
    opI32GeU(&b);
    opIf(&b, 0x40);
    opReturn(&b);
    opEnd(&b);
    opGlobalGet(&b, 3);
    opLocalGet(&b, 0);
    opI32Const(&b, 16);
    opI32Mul(&b);
    opI32Add(&b);
    opLocalSet(&b, cell);
    opLocalGet(&b, cell);
    opLoadI32(&b, 0);
    opI32Const(&b, TAG_FN);
    opI32Ne(&b);
    opIf(&b, 0x40);
    opReturn(&b);
    opEnd(&b);
    opLocalGet(&b, cell);
    opLoadI64(&b, 8);
    opLocalSet(&b, pl);
    opLocalGet(&b, pl);
    opI64Const(&b, 32);
    opI64ShrU(&b);
    opI32WrapI64(&b);
    opGlobalSet(&b, 2);
    opLocalGet(&b, pl);
    opI32WrapI64(&b);
    opLocalSet(&b, idx);
    /* dua sel argumen di heap: status {TAG_NUM}, body {TAG_STR} */
    opI32Const(&b, 32);
    opCall(&b, H_ALLOC);
    opLocalSet(&b, cells);
    opLocalGet(&b, cells);
    opI32Const(&b, TAG_NUM);
    opStoreI32(&b, 0);
    opLocalGet(&b, cells);
    opI32Const(&b, 0);
    opStoreI32(&b, 4);
    opLocalGet(&b, cells);
    opLocalGet(&b, 1);
    opI64ExtendI32U(&b);
    opStoreI64(&b, 8);
    opLocalGet(&b, cells);
    opI32Const(&b, TAG_STR);
    opStoreI32(&b, 16);
    opLocalGet(&b, cells);
    opLocalGet(&b, 3);
    opStoreI32(&b, 20);
    opLocalGet(&b, cells);
    opLocalGet(&b, 2);
    opI64ExtendI32U(&b);
    opStoreI64(&b, 24);
    opI32Const(&b, SCRATCH_DISCARD);
    opLocalGet(&b, cells);
    opI32Const(&b, 16);
    opLocalGet(&b, cells);
    opI32Add(&b);
    opLocalGet(&b, idx);
    if (cg->userTypes[2] == UINT32_MAX) {
      opUnreachable(&b);
    } else {
      opCallIndirect(&b, cg->userTypes[2]);
    }
    addCodeBodyF(&code, &b, 3, 1, 0); wbFree(&b);
  }

  /* ===== emit sections ===== */
  WBuf *out = &cg->out;
  static const unsigned char header[8] = {0x00, 0x61, 0x73, 0x6d,
                                          0x01, 0x00, 0x00, 0x00};
  wbBytes(out, header, sizeof(header));

  /* type section */
  {
    WBuf s; wbInit(&s);
    uint32_t typeCount = TY_FIXED_COUNT;
    /* assign user type indices menurut urutan emit (np menaik) */
    bool usedType[17] = {false};
    for (IRFunction *f = ir->first_function; f; f = f->next) {
      uint32_t np = (uint32_t)f->param_count;
      if (np > 16) {
        wbFree(&s); wbFree(&code); free(data);
        cgErrSet(err, "wasm backend: fungsi '%s' punya lebih dari 16 parameter",
                 f->name ? f->name : "?");
        return false;
      }
      usedType[np] = true;
    }
    for (uint32_t np = 0; np <= 16; np++)
      if (usedType[np]) userTypes[np] = typeCount++;
    /* build type section: count = typeCount, fixed then user types */
    /* But addUserType writes directly; easier rebuild manually. */
    WBuf ts; wbInit(&ts);
    wbU32(&ts, typeCount);
    addFixedTypes(&ts);
    for (uint32_t np = 0; np <= 16; np++) {
      if (userTypes[np] == UINT32_MAX) continue;
      wbByte(&ts, 0x60);
      wbU32(&ts, np + 1);
      for (uint32_t k = 0; k < np + 1; k++) wbByte(&ts, 0x7f);
      wbU32(&ts, 0);
    }
    wbSection(out, 1, &ts);
    wbFree(&s);
  }

  /* import section: 2 WASI + hanya helper host yang dipakai IR. */
  {
    WBuf s; wbInit(&s);
    wbU32(&s, gWasmImportBase);
    wbStr(&s, "wasi_snapshot_preview1"); wbStr(&s, "fd_write");
    wbByte(&s, 0x00); wbU32(&s, TY_FD_WRITE);
    wbStr(&s, "wasi_snapshot_preview1"); wbStr(&s, "proc_exit");
    wbByte(&s, 0x00); wbU32(&s, TY_PROC_EXIT);
    for (size_t i = 0; i < sizeof(kHostImports) / sizeof(kHostImports[0]);
         i++) {
      if (!WASM_HOST_USED(kHostImports[i].imp)) continue;
      wbStr(&s, "rupa_host"); wbStr(&s, kHostImports[i].name);
      wbByte(&s, 0x00); wbU32(&s, kHostImports[i].type);
    }
    wbSection(out, 2, &s);
  }

  /* function section */
  {
    WBuf s; wbInit(&s);
    wbU32(&s, HELPER_COUNT + fnCount + 7);
    /* helpers */
    wbU32(&s, TY_ONE_I32_RET);   /* truthy */
    wbU32(&s, TY_TWO_I32_RET);   /* eq */
    wbU32(&s, TY_THREE_I32_RET); /* cmp */
    wbU32(&s, TY_ONE_I32_RET);   /* alloc */
    wbU32(&s, TY_TWO_I32_VOID);  /* text */
    wbU32(&s, TY_THREE_I32_VOID);/* add */
    wbU32(&s, TY_TWO_I32_VOID);  /* write */
    wbU32(&s, TY_TWO_I32_VOID);  /* die */
    wbU32(&s, TY_ONE_I32_VOID);  /* putval */
    wbU32(&s, TY_THREE_I32_VOID);/* print */
    wbU32(&s, TY_THREE_I32_VOID);/* sub */
    wbU32(&s, TY_THREE_I32_VOID);/* mul */
    wbU32(&s, TY_TWO_I32_VOID);  /* neg */
    wbU32(&s, TY_TWO_I32_VOID);  /* not */
    wbU32(&s, TY_TWO_I32_VOID);  /* setbool */
    wbU32(&s, TY_TWO_I32_VOID);  /* arr_new */
    wbU32(&s, TY_ONE_I32_VOID);  /* obj_new */
    wbU32(&s, TY_THREE_I32_RET); /* memeq */
    wbU32(&s, TY_THREE_I32_RET); /* obj_find */
    wbU32(&s, TY_FOUR_I32_VOID); /* obj_get */
    wbU32(&s, TY_FOUR_I32_VOID); /* obj_set */
    wbU32(&s, TY_THREE_I32_VOID);/* index_get */
    wbU32(&s, TY_THREE_I32_VOID);/* index_set */
    wbU32(&s, TY_FOUR_I32_VOID); /* member_get */
    wbU32(&s, TY_FOUR_I32_VOID); /* member_set */
    wbU32(&s, TY_THREE_I32_VOID);/* render */
    wbU32(&s, TY_TWO_I32_VOID);  /* copy */
    wbU32(&s, TY_THREE_I32_VOID);/* setstr */
    wbU32(&s, TY_THREE_I32_VOID);/* numres */
    wbU32(&s, TY_THREE_I32_VOID);/* div */
    wbU32(&s, TY_THREE_I32_VOID);/* mod */
    wbU32(&s, TY_TWO_I32_VOID);  /* dectext */
    wbU32(&s, TY_SIX_I32_VOID);  /* fmtstr */
    wbU32(&s, TY_SIX_I32_VOID);  /* fmtint */
    wbU32(&s, TY_SIX_I32_VOID);  /* fmtflt */
    wbU32(&s, TY_TWO_I32_VOID);  /* totext: (dst, v) */
    wbU32(&s, TY_TWO_I32_VOID);  /* dom_query: (dst, sel) */
    wbU32(&s, TY_TWO_I32_VOID);  /* dom_create: (dst, tag) */
    wbU32(&s, TY_TWO_I32_VOID);  /* dom_text: (dst, text) */
    wbU32(&s, TY_THREE_I32_VOID);/* dom_set_text: (dst, node, text) */
    wbU32(&s, TY_FOUR_I32_VOID); /* dom_set_attr: (dst, node, name, val) */
    wbU32(&s, TY_THREE_I32_VOID);/* dom_append: (dst, parent, child) */
    wbU32(&s, TY_FOUR_I32_VOID); /* dom_on: (dst, node, event, handler) */
    wbU32(&s, TY_THREE_I32_VOID);/* log_write: (dst, level, text) */
    wbU32(&s, TY_TWO_I32_VOID);  /* storage_get: (dst, key) */
    wbU32(&s, TY_THREE_I32_VOID);/* storage_set: (dst, key, value) */
    wbU32(&s, TY_TWO_I32_VOID);  /* nav_push: (dst, path) */
    wbU32(&s, TY_TWO_I32_VOID);  /* nav_replace: (dst, path) */
    wbU32(&s, TY_ONE_I32_VOID);  /* nav_current: (dst) */
    wbU32(&s, TY_ONE_I32_VOID);  /* now_ms: (dst) */
    wbU32(&s, TY_ONE_I32_VOID);  /* random: (dst) */
    wbU32(&s, TY_THREE_I32_VOID);/* timer_set: (dst, delay, handler) */
    wbU32(&s, TY_TWO_I32_VOID);  /* timer_clear: (dst, timer) */
    wbU32(&s, TY_TWO_I32_VOID);  /* queue_microtask: (dst, handler) */
    wbU32(&s, TY_FOUR_I32_VOID); /* dom_set_prop: (dst,node,name,value) */
    wbU32(&s, TY_FOUR_I32_VOID); /* dom_insert_before: (dst,p,c,ref) */
    wbU32(&s, TY_TWO_I32_VOID);  /* dom_remove: (dst, node) */
    wbU32(&s, TY_FOUR_I32_VOID); /* dom_move: (dst,parent,node,ref) */
    wbU32(&s, TY_THREE_I32_VOID);/* dom_off: (dst, node, event) */
    wbU32(&s, TY_TWO_I32_VOID);  /* dom_focus: (dst, node) */
    wbU32(&s, TY_TWO_I32_VOID);  /* dom_scroll_into_view: (dst, node) */
    wbU32(&s, TY_ONE_I32_VOID);  /* dom_batch_begin: (dst) */
    wbU32(&s, TY_ONE_I32_VOID);  /* dom_batch_end: (dst) */
    wbU32(&s, TY_THREE_I32_VOID);/* net_fetch: (dst, url, handler) */
    wbU32(&s, TY_ONE_I32_VOID);  /* net_abort: (reqId) */
    wbU32(&s, TY_TWO_I32_VOID);  /* tonum: (v, dst) */
    wbU32(&s, TY_TWO_I32_VOID);  /* tostr: (v, dst) */
    wbU32(&s, TY_TWO_I32_VOID);  /* dom_value: (dst, node) */
    wbU32(&s, TY_FOUR_I32_VOID); /* str_slice: (dst, s, from, to) */
    wbU32(&s, TY_TWO_I32_VOID);  /* str_lower: (dst, s) */
    wbU32(&s, TY_TWO_I32_VOID);  /* str_upper: (dst, s) */
    wbU32(&s, TY_TWO_I32_VOID);  /* str_trim: (dst, s) */
    wbU32(&s, TY_THREE_I32_VOID);/* str_contains: (dst, s, sub) */
    wbU32(&s, TY_THREE_I32_VOID);/* str_starts: (dst, s, sub) */
    wbU32(&s, TY_THREE_I32_VOID);/* str_ends: (dst, s, sub) */
    wbU32(&s, TY_THREE_I32_VOID);/* arr_push: (dst, arr, val) */
    wbU32(&s, TY_TWO_I32_VOID);  /* arr_pop: (dst, arr) */
    wbU32(&s, TY_ONE_I32_VOID);  /* err_set: (msg) */
    wbU32(&s, TY_ONE_I32_VOID);  /* err_take: (dst) */
    wbU32(&s, TY_TWO_I32_VOID);  /* await: (dst, val) */
    wbU32(&s, TY_FOUR_I32_VOID); /* promise: (dst, ok, data, err) */
    wbU32(&s, TY_TWO_I32_VOID);  /* audio_play: (dst, path) */
    wbU32(&s, TY_TWO_I32_VOID);  /* audio_loop: (dst, path) */
    wbU32(&s, TY_ONE_I32_VOID);  /* audio_stop_loop: (dst) */
    wbU32(&s, TY_TWO_I32_VOID);  /* dom_checked: (dst, node) */
    wbU32(&s, TY_FOUR_I32_VOID); /* dom_toggle_class: (dst,node,name,on) */
    wbU32(&s, TY_SIX_I32_VOID);  /* mem_new */
    wbU32(&s, TY_TWO_I32_VOID);  /* mem_size */
    wbU32(&s, TY_ONE_I32_VOID);  /* mem_free */
    wbU32(&s, TY_THREE_I32_RET); /* field_find */
    wbU32(&s, TY_FOUR_I32_VOID); /* mem_view */
    wbU32(&s, TY_TWO_I32_VOID);  /* event_type: (dst, event) */
    wbU32(&s, TY_TWO_I32_VOID);  /* event_id: (dst, event) */
    wbU32(&s, TY_TWO_I32_VOID);  /* event_value: (dst, event) */
    wbU32(&s, TY_TWO_I32_VOID);  /* event_checked: (dst, event) */
    fidx = 0;
    for (IRFunction *f = ir->first_function; f; f = f->next, fidx++)
      wbU32(&s, userTypes[(uint32_t)f->param_count]);
    /* wrappers: _start (()->()), rupa_start (()->i32), rupa_alloc
     * ((i32)->i32), rupa_free ((i32)->()), rupa_gc (()->()) */
    wbU32(&s, TY_VOID_VOID);
    wbU32(&s, TY_VOID_RET_I32);
    wbU32(&s, TY_ONE_I32_RET);
    wbU32(&s, TY_ONE_I32_VOID);
    wbU32(&s, TY_VOID_VOID);
    wbU32(&s, TY_TWO_I32_VOID);  /* rupa_dispatch(handler, event) */
    wbU32(&s, TY_FOUR_I32_VOID); /* rupa_resume */
    wbSection(out, 3, &s);
  }

  /* table section (id 4): satu tabel funcref berisi semua fungsi user.
   * Indeks tabel k = fungsi user ke-k (index wasm = USER_BASE + k). */
  if (fnCount > 0) {
    WBuf s; wbInit(&s);
    wbU32(&s, 1);
    wbByte(&s, 0x70);   /* funcref */
    wbByte(&s, 0x00);   /* limits: min saja */
    wbU32(&s, fnCount);
    wbSection(out, 4, &s);
  }

  /* memory section */
  {
    WBuf s; wbInit(&s);
    wbU32(&s, 1); wbByte(&s, 0x00); wbU32(&s, INITIAL_PAGES);
    wbSection(out, 5, &s);
  }

  /* global section: g_sp, g_heap, g_env (environment closure aktif) */
  {
    WBuf s; wbInit(&s);
    wbU32(&s, 8);
    wbByte(&s, 0x7f); wbByte(&s, 0x01);
    opI32Const(&s, STACK_BASE); opEnd(&s);
    wbByte(&s, 0x7f); wbByte(&s, 0x01);
    opI32Const(&s, HEAP_BASE); opEnd(&s);
    wbByte(&s, 0x7f); wbByte(&s, 0x01);
    opI32Const(&s, 0); opEnd(&s);
    /* 3: tabel handler (0 = belum dialokasikan), 4: jumlah handler */
    wbByte(&s, 0x7f); wbByte(&s, 0x01);
    opI32Const(&s, 0); opEnd(&s);
    wbByte(&s, 0x7f); wbByte(&s, 0x01);
    opI32Const(&s, 0); opEnd(&s);
    /* 5: fd tujuan print (1=stdout, 2=stderr) — di-set sebelum H_PRINT */
    wbByte(&s, 0x7f); wbByte(&s, 0x01);
    opI32Const(&s, 1); opEnd(&s);
    /* 6: g_err — error-state (0 = tidak ada), lihat maps/wasm-runtime-abi.md */
    wbByte(&s, 0x7f); wbByte(&s, 0x01);
    opI32Const(&s, 0); opEnd(&s);
    /* 7: g_try — indeks blok catch + 1 (0 = tidak dalam try) */
    wbByte(&s, 0x7f); wbByte(&s, 0x01);
    opI32Const(&s, 0); opEnd(&s);
    wbSection(out, 6, &s);
  }

  /* export section */
  {
    uint32_t startIdx = USER_BASE + fnCount;
    uint32_t rupaStartIdx = startIdx + 1;
    uint32_t allocIdx = startIdx + 2;
    uint32_t freeIdx = startIdx + 3;
    uint32_t gcIdx = startIdx + 4;
    uint32_t dispatchIdx = startIdx + 5;
    uint32_t resumeIdx = startIdx + 6;
    WBuf s; wbInit(&s);
    wbU32(&s, 8);
    wbStr(&s, "memory"); wbByte(&s, 0x02); wbU32(&s, 0);
    wbStr(&s, "_start"); wbByte(&s, 0x00); wbU32(&s, startIdx);
    wbStr(&s, "rupa_start"); wbByte(&s, 0x00); wbU32(&s, rupaStartIdx);
    wbStr(&s, "rupa_alloc"); wbByte(&s, 0x00); wbU32(&s, allocIdx);
    wbStr(&s, "rupa_free"); wbByte(&s, 0x00); wbU32(&s, freeIdx);
    wbStr(&s, "rupa_gc"); wbByte(&s, 0x00); wbU32(&s, gcIdx);
    wbStr(&s, "rupa_dispatch"); wbByte(&s, 0x00); wbU32(&s, dispatchIdx);
    wbStr(&s, "rupa_resume"); wbByte(&s, 0x00); wbU32(&s, resumeIdx);
    wbSection(out, 7, &s);
  }

  /* element section (id 9): segmen aktif tabel 0 offset 0 -> fungsi user */
  if (fnCount > 0) {
    WBuf s; wbInit(&s);
    wbU32(&s, 1);
    wbU32(&s, 0);       /* flags 0: aktif, tabel 0, offset expr */
    opI32Const(&s, 0); opEnd(&s);
    wbU32(&s, fnCount);
    for (uint32_t k = 0; k < fnCount; k++) wbU32(&s, USER_BASE + k);
    wbSection(out, 9, &s);
  }

  /* code section */
  wbSection(out, 10, &code);

  /* data section: satu segmen di RUNTIME_BASE */
  {
    WBuf s; wbInit(&s);
    wbU32(&s, 1);
    wbU32(&s, 0);
    opI32Const(&s, RUNTIME_BASE);
    opEnd(&s);
    wbU32(&s, dataLen);
    if (dataLen) wbBytes(&s, data, dataLen);
    wbSection(out, 11, &s);
  }

  /* custom section "name": nama fungsi user + wrapper agar stack trace
   * wasmtime/browser menyebut nama Rupa, bukan hanya indeks fungsi. */
  {
    static const char *wrapperNames[7] = {
        "_start", "rupa_start", "rupa_alloc", "rupa_free",
        "rupa_gc", "rupa_dispatch", "rupa_resume"};
    WBuf sub; wbInit(&sub);
    wbU32(&sub, fnCount + 7);
    uint32_t k = 0;
    for (IRFunction *f = ir->first_function; f; f = f->next, k++) {
      wbU32(&sub, USER_BASE + k);
      wbStr(&sub, f->name ? f->name : "__anon");
    }
    for (uint32_t w = 0; w < 7; w++) {
      wbU32(&sub, USER_BASE + fnCount + w);
      wbStr(&sub, wrapperNames[w]);
    }
    WBuf s; wbInit(&s);
    wbStr(&s, "name");
    wbByte(&s, 1); /* subsection: function names */
    wbU32(&s, (uint32_t)sub.len);
    wbBytes(&s, sub.data, sub.len);
    wbFree(&sub);
    wbSection(out, 0, &s);
  }

  free(data);
  return !out->oom;
}

int compileIRWasm(IRModule *ir, Node *ast, const char *sourcePath,
                  const char *output) {
  (void)ast;
  if (!ir || !output || !*output) {
    fprintf(stderr, "rupa: wasm: IR dan output wajib diisi\n");
    return 1;
  }

  Cg cg;
  memset(&cg, 0, sizeof(cg));
  wbInit(&cg.out);
  wbInit(&cg.code);
  cg.ir = ir;

  CgErr err = {0};
  char errBuf[512] = {0};
  err.msg = errBuf;
  err.cap = sizeof(errBuf);

  bool ok = emitWholeModule(&cg, &err, sourcePath);
  for (size_t i = 0; i < cg.consts.count; i++)
    free(cg.consts.items[i].bytes);
  free(cg.consts.items);
  free(cg.globals);
  free(cg.rt.keys);
  wbFree(&cg.rt.buffer);
  wbFree(&cg.code);

  if (!ok || err.msg[0] || cg.out.oom) {
    if (!err.msg[0])
      snprintf(err.msg, err.cap, "wasm backend: gagal membangun module");
    if (sourcePath && *sourcePath)
      fprintf(stderr, "%s: %s\n", sourcePath, err.msg);
    else
      fprintf(stderr, "%s\n", err.msg);
    wbFree(&cg.out);
    return 1;
  }

  FILE *fp = fopen(output, "wb");
  if (!fp) {
    fprintf(stderr, "rupa: wasm: tidak bisa menulis %s\n", output);
    wbFree(&cg.out);
    return 1;
  }
  size_t wrote = cg.out.len ? fwrite(cg.out.data, 1, cg.out.len, fp) : 0;
  bool wroteOk = (wrote == cg.out.len) && (fclose(fp) == 0);
  wbFree(&cg.out);
  if (!wroteOk) {
    fprintf(stderr, "rupa: wasm: gagal menulis %s\n", output);
    return 1;
  }
  return 0;
}
