#pragma once

#include "crypto.h"
#include "datetime.h"
#include "io.h"
#include "net.h"
#include "os.h"
#include "regex.h"
#include "string.h"
#include "test_helper.h"

/* ---- HTTP Module (shared between http_server.c and http_client.c) ---- */
#define MAX_SERVERS 8
#define MAX_REQUEST_SIZE 8192
#define MAX_RESPONSE_SIZE 65536
#define _XOPEN_SOURCE 700

#if defined(RUPA_PACKAGE_H)

typedef struct {
  int server_fd;
  int port;
  bool running;
  pthread_t thread;
  RuntimeValue handler;
  bool has_handler;
  bool bound;  /* listen() sudah sukses — dipakai app.listen() menunggu siap */
  bool is_app; /* server dari http.createServer(): request lewat route table */
  bool default_dev; /* dev server default tanpa serve.rp (pageRun + static) */
  char default_entry[PATH_MAX]; /* entry untuk rute "/" */
  char default_root[PATH_MAX]; /* akar project untuk cache/res scan */
  bool thread_started; /* pthread_create sukses — aman di-join saat stop-all */
} ServerEntry;

extern ServerEntry serverTable[MAX_SERVERS];
extern int serverCount;
extern pthread_mutex_t serverMutex;

/* Runner dev: app.listen() tidak memblokir supaya serve.c bisa reload. */
void httpSetAppListenBlocking(bool block);
/* Mode dev: endpoint stamp dan browser reload untuk app-style serve.rp. */
void httpSetDevReload(const char *root, bool enabled);
/* Mode build (`rupa go build`): app.listen() tidak bind — app hanya
 * mengisi route table untuk emisi statis. */
void httpSetBuildMode(bool on);
/* True bila serve.rp membuat app lewat http.createServer(). */
bool httpHasApp(void);
/* Emisi statis: crawl route app dari "/" dan tulis hasilnya ke `dest`.
 * `base404` adalah prefix absolut untuk 404.html (mis. "/rupadocs/").
 * Mengisi jumlah halaman HTML dan aset yang ditulis. */
bool httpBuildStatic(const char *dest, const char *base404, int *pages, int *assets);
/* Hentikan semua server app/http.server + reset route & id app. */
void httpStopAllServers(void);

InterpreterResult httpRequest(int argc, RuntimeValue *argv, RuntimeEnv *env, Error *error);
InterpreterResult httpServer(int argc, RuntimeValue *argv, RuntimeEnv *env, Error *error);
InterpreterResult httpStop(int argc, RuntimeValue *argv, RuntimeEnv *env, Error *error);

/* ---- http.createServer() — app + route table (http_server.c) ---- */
InterpreterResult httpCreateServer(int argc, RuntimeValue *argv, RuntimeEnv *env, Error *error);
/* http.METHODS / http.STATUS_CODES / http.maxHeaderSize (http_server.c) */
RuntimeValue httpMethodsValue(void);
RuntimeValue httpStatusCodesValue(void);
InterpreterResult httpValidateHeaderName(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                         Error *error);
InterpreterResult httpValidateHeaderValue(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                          Error *error);

/* ---- Rute halaman otomatis: app.get('/', _) → app/main.rp ----
 * Diimplementasi di core (src/prompt/page.c) karena butuh lexer/parser.
 * Menjalankan file halaman lalu main(req, res); true bila file ditemukan.
 * Body respons dibaca pemanggil dari `res` (field ditulis balik in-place). */
bool pageRun(const char *route, RuntimeValue req, RuntimeValue res, Error *error);
/* Jalankan file halaman eksplisit (entry `app/main.rp` / `main.rp`). */
bool pageRunPath(const char *path, RuntimeValue req, RuntimeValue res, Error *error);
/* Akar project untuk resolusi path halaman relatif `app/...`. */
void pageSetRoot(const char *root);
/* Siapkan cache modul untuk satu request dev server default: buang modul
 * project + state, pertahankan modul stdlib; reset penuh bila res/ berubah. */
void pageDevPrepare(const char *root);

/* Dev server default tanpa serve.rp: halaman otomatis app/<route>.rp
 * (entry untuk "/"), fallback file statis root, hot reload per request.
 * Memblokir sampai proses berhenti. Return 0/1. */
int httpRunDefaultDev(const char *entry, const char *root, int port, bool hotReload);

/* Build statis default tanpa serve.rp app/build.rp: crawl halaman dari
 * server default yang sama dengan httpRunDefaultDev, lalu tulis HTML/aset
 * ke `dest` (base absolut untuk 404.html). Tidak membuka listener. */
int httpRunDefaultBuild(const char *entry, const char *root, const char *dest,
                        const char *base, int *pages, int *assets);

/* Route handler string: `Login` → app/login.rp (main/construct), dan
 * `Login.handlerSubmit` → method/fungsi handlerSubmit di file yang sama.
 * true bila file ditemukan; handler yang hilang menghasilkan res 500. */
bool pageRunSpec(const char *spec, RuntimeValue req, RuntimeValue res, Error *error);

/* ---- AST Factory (shared between factory.c and factory_nodes.c) ---- */
int *copyIds(const int *ids, int length);

/* ---- JSON Parser (shared between json.c and json_parser.c) ---- */
InterpreterResult jsonStringify(int argc, RuntimeValue *argv, RuntimeEnv *env, Error *error);

typedef struct {
  const char *text;
  size_t position;
} JsonParser;

void skipJsonWhitespace(JsonParser *parser);
bool consume(JsonParser *parser, char expected);
RuntimeValue parseJsonValue(JsonParser *parser, bool *ok);
RuntimeValue parseJsonString(JsonParser *parser, bool *ok);
RuntimeValue parseJsonNumber(JsonParser *parser, bool *ok);
RuntimeValue parseJsonArray(JsonParser *parser, bool *ok);
RuntimeValue parseJsonObject(JsonParser *parser, bool *ok);

/* Initialize all standard modules and register them in the environment */
void stdlibInit(RuntimeEnv *env);

/* ---- spec module (src/stdlib/spec.c) — .spec config untuk user code ----
 * rupa go menyediakan konfigurasi via specModuleProvide(); object
 * bertag __spec (print ditolak — provenance, lihat value.c). */
void specModuleProvide(RuntimeValue module);
void specModuleClear(void);
void specTagObject(RuntimeValue *obj);
RuntimeValue specModuleBuild(const char *host, const char *port, const char *protocol,
                             const char *dbhost, const char *dbport, const char *dbname,
                             const char *dbuser, const char *secretKey,
                             const char *googleVerifyName, const char *googleVerifyContent,
                             const char *settingsGoogleVerifyName,
                             const char *settingsGoogleVerifyContent, const char *domain,
                             const char *root, const char *viewEngine, const char *buildDest,
                             const char *buildBase);

/* Initialize built-in functions (type, len, isNull, toNumber, toString) */
void builtinsInit(RuntimeEnv *env);

/* Embedded asset dari satria (bade/manager/embedded.c, Satriafile
 * `bade.embedded.*`). Return true + pointer/ukuran bila key ada; false
 * bila build tanpa embedded.h atau key tidak dikenal. */
bool badeEmbeddedAsset(const char *key, const unsigned char **data, size_t *size);

/* print engine: println(...) — print + newline otomatis (print_format.c) */
void printBuiltinsInit(RuntimeEnv *env);

/* ===== print engine (print_format.c — design/next_print.txt) =====
 * Pola 3 printf-style: print("%s\n", "hello")
 * Pola 4 stream target: print(stderr, format, ...)
 * Satu pintu render untuk interpreter (statement.c), mesin IR
 * (execute.c), dan REPL. */
FILE *printStreamOf(RuntimeValue v);
int printRenderArgs(RuntimeValue *args, int argc, RuntimeEnv *env, Error *error,
                    FILE *fallback, bool interp, bool *streamed);
/* Capture output print stdout selama request dev agar access log bisa
 * dicetak sebelum output handler. */
void printCaptureBegin(void);
char *printCaptureEnd(size_t *lenOut);

/* Initialize blok ops contract (ccpy, cmove, cset) */
void rupaMemoryInit(RuntimeEnv *env);

/* sizeof: ukuran representasi tipe (scalar/struct/array "T[]").
 * Return false bila tipe tidak dikenal. */
bool rupaMemorySizeOf(const char *type, int *outSize);

/* View type check handle VALUE_PTR (registry v3 — design/new_memory.txt
 * C4): tipe handle dari gcregtype dicocokkan ke type anotasi; handle
 * tanpa tipe (dupl) hanya masuk "string"/"ptr". Return false +
 * error bila view type tidak cocok. */
bool memoryHandleTypeCheck(RuntimeValue value, const char *type, Error *error);

/* ===== new/del — sistem memori type-driven (design/new_memory.txt) =====
 * memory.c — di-intercept di interpretCall/interpretSubscript:
 * arg pertama `new` adalah NAMA TIPE (tidak dievaluasi), jadi tidak
 * bisa jadi native function biasa. `new Number()` kapital = tipe;
 * `new number()` lowercase bentrok dengan `x: number`. */
InterpreterResult memoryNewCall(Node *node, AstNode *ast, RuntimeEnv *env, Error *error,
                                bool *handled);
/* instance.c — instantiation class `new ClassName(args)` (design/new_class.txt):
 * hook di interpretCall SEBELUM memoryNewCall; mengambil alih hanya bila
 * arg[0] new adalah nama CLASS terdaftar (NODE_CLASS_DECL). Tanpa kaitan
 * manajemen memori — class adalah object runtime, bukan blok memori. */
InterpreterResult instanceNewCall(Node *node, AstNode *ast, RuntimeEnv *env,
                                  Error *error, bool *handled);
/* object.c — new Object(ref?, init?) (design/object.txt): hook di
 * interpretCall SEBELUM memory/instance hook (callee "new", arg pertama
 * literal "Object"). Instance punya member has/get/set/delete/update/
 * json/text; strict bila kontrak struct (stamp __type / ref distamp). */
InterpreterResult objectNewCall(Node *node, AstNode *ast, RuntimeEnv *env,
                                Error *error, bool *handled);
InterpreterResult objectMemberCall(Node *node, AstNode *ast, RuntimeEnv *env,
                                   Error *error, bool *handled);
bool objectIsInstance(RuntimeValue obj);
NativeFn objectMemberFn(const char *name);
bool objectMemberWrite(RuntimeValue inst, const char *key, RuntimeValue val,
                       RuntimeEnv *env, Error *error);

/* fsbase.c — handle file (object bertag "__file") juga punya method:
 * f.read()/f.readLine()/f.seek(n)/f.write(text)/f.close(), alias
 * terikat receiver dari fungsi fsbase (bentuk `open(path).read()`). */
bool fsIsFileHandle(RuntimeValue value);
NativeFn fsFileMethodFn(const char *name);

/* fetch.c — global fetch(url, config?) + handle response/headers:
 * res.text()/res.json(), res.headers.get(name)/has(name). */
InterpreterResult builtinFetch(int argc, RuntimeValue *argv, RuntimeEnv *env, Error *error);
bool fetchIsHandle(RuntimeValue value);
bool fetchHeadersLookup(RuntimeValue headers, const char *key, RuntimeValue *out);
NativeFn fetchHandleMethodFn(const char *name);

/* input.c — sistem @input class (design/new_class.txt poin 5):
 * marker @input mengaktifkan main.input: Input; handler @input
 * mendeklarasikan strict field yang boleh diinput via input.get(). */
void inputSpecReset(void);
void inputSpecRegister(RuntimeValue spec);
bool inputSpecActive(void);
RuntimeValue inputCreateObject(void);
InterpreterResult memoryDelCall(Node *node, AstNode *ast, RuntimeEnv *env, Error *error,
                                bool *handled);
/* x[i] baca/tulis elemen handle (scalar = blok 1 elemen). *handled
 * false bila target bukan VALUE_PTR (biarkan jalur lama). */
InterpreterResult memoryIndexGet(Node *node, int targetId, int indexId, RuntimeEnv *env,
                                 Error *error, bool *handled);
InterpreterResult memoryIndexSet(Node *node, int targetId, int indexId, RuntimeValue val,
                                 RuntimeEnv *env, Error *error, bool *handled);
/* Versi value-based untuk IR machine — lihat deklarasi lanjutan di bawah. */

/* Nama tipe bila node adalah panggilan `new T(...)` (kontrak type
 * permanen: `x = new Number()` mencatat declared type `number`). */
bool memoryNewTypeName(Node *node, int valueId, char *buffer, size_t capacity);

/* Versi value-based untuk IR machine (nilai sudah di register).
 * memoryPtrGet return null + *fatal bila akses tidak valid. */
RuntimeValue memoryPtrGet(RuntimeValue ptr, RuntimeValue idx, Error *error, bool *fatal);
bool memoryPtrSet(RuntimeValue ptr, RuntimeValue idx, RuntimeValue val, Error *error,
                  bool *fatal);

/* Member access struct pada handle ptr (C3 — design/new_memory.txt):
 * offset dari layout analyzer + tipe field; struct handle di-resolve
 * dari registry v3. Return false bila handle bukan struct (jalur lama). */
bool memoryMemberGet(void *ptr, const char *field, RuntimeValue *out, Error *error,
                     bool *fatal);
bool memoryMemberSet(void *ptr, const char *field, RuntimeValue val, Error *error,
                     bool *fatal);

/* Write-through string slot (design/str_memory.txt): value string /
 * handle dupl DITULIS ke slot handle Contract string (bukan rebind).
 * Return false bila bukan kasus write-through. */
bool memoryStringSlotWrite(const char *name, void *ptr, RuntimeValue val, Error *error);

/* Read-through string slot: handle Contract string DIBACA sebagai
 * VALUE_STRING dari slot. Return false bila bukan string handle. */
bool memoryStringSlotRead(void *ptr, RuntimeValue *out, Error *error);

/* Alias import per-project (`alias_paths` di .spec) — didaftarkan
 * `rupa go` dan dipakai resolver import untuk path berawalan `@`.
 * Nama disimpan lengkap dengan `@` (mis. "@app"). */
void moduleAliasReset(void);
bool moduleAliasAdd(const char *name, const char *dir);

/* Get a standard module by name */
bool stdlibGetModule(const char *name, RuntimeValue *out);

/* Modul stdlib bawaan — dipakai modhelp() untuk daftar nama tanpa
 * menginisialisasi modulnya (hindari efek samping). */
int stdlibBuiltinModuleCount(void);
const char *stdlibBuiltinModuleName(int index);

/* Module management: add, update, delete, list */
int stdlibManage(const char *args[], int length);

/* Cache modul ~/.rupa: status, --clean, --clean --all (lihat cache.c). */
int stdlibCacheCommand(const char *args[], int length);

/* Initialize stdlib loader — scan directories and cache module paths */
void stdlibLoaderInit(void);

/* Find a stdlib module by name (returns file path or NULL) */
const char *stdlibFindModule(const char *name);
const char *stdlibFindNamespace(const char *name);

/* Get the count of cached stdlib modules */
int stdlibModuleCount(void);

/* Nama modul ke-index di cache loader (Rupamod package). NULL bila di
 * luar rentang. Pointer dimiliki cache — jangan di-free pemanggil. */
const char *stdlibModuleName(int index);

/* Muat modul Rupamod package (file .rp hasil scan loader) menjadi object
 * module. Mengembalikan valueNull() bila nama tidak ada di cache. */
RuntimeValue stdlibLoadModule(const char *name, Error *error);

/* Refresh stdlib cache after adding/removing packages */
void stdlibLoaderRefresh(void);

/* Direktori modul pengguna: $HOME/.rupa (Windows: %USERPROFILE%/.rupa).
 * Satu lokasi untuk semua modul Rupa, tanpa global/local. */
bool getModulesDir(char *out, size_t n);

/* Flag tar baca/tulis sesuai ekstensi arsip modul. */
const char *stdlibArchiveReadFlags(const char *path);
const char *stdlibArchiveWriteFlags(const char *path);

/* Get the path to ~/.rupa/rupa_modules<ext> (single module archive)
 * Caller must free() the returned string. */
char *getGlobalArchive(void);

/* Cleanup extracted stdlib directory */
void stdlibLoaderCleanup(void);

/* Manifest operations */
int manifestAddPackage(const char *sourcePath, const char *packageName, const char *version,
                       const char *description);
int manifestRemovePackage(const char *packageName);
int manifestListPackages(void);

#endif
