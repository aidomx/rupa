#pragma once

#if defined(RUPA_PACKAGE_H)
/**
 * @brief Satu binding variabel dalam scope environment.
 * Menyimpan nama, tipe, dan nilai runtime dari sebuah variabel.
 */
struct RuntimeBinding {
  char *name;
  char *type;
  RuntimeValue value;
  bool isConst;  /* `const x = 1` — semSet setelah init ditolak (ConstError) */
  int constSite; /* statement node id deklarasi const; -1 = non-site (param) */
  bool isImport; /* binding hasil `import` — hidden di whole-env export kecuali
                    opt-in via policy `-> { import: public }` */
  bool isPub;    /* `pub x = 10` / `pub a() {}` — binding publik (design fn
                    & namespace: export surface dari member pub saja) */
  bool dead;     /* unbind variabel loop implisit (design loop): semGet
                    melewati binding mati — baca ulang = undefined */
  struct RuntimeBinding *next;
};

/**
 * @brief Environment scope — linked list ke parent scope.
 * Digunakan oleh semantic layer untuk mengelola deklarasi dan
 * pencarian variabel selama interpretasi.
 */
struct RuntimeEnv {
  struct RuntimeEnv *parent;
  struct RuntimeBinding *bindings;
  /* Hash index bindings (insert-only, open addressing tanpa tombstone;
  * entries[i] = binding+1, 0 = kosong). Nama binding di-intern ke instance
  * kanonik (symbol.c) sehingga perbandingan cukup pointer. Hash dihitung
  * sekali saat declare — lookup O(1) tanpa strcmp. */
  unsigned long *hash;  /* anggota: nilai = binding + 1; 0 = kosong */
  unsigned long hashMask; /* hashCap - 1, hashCap power of two */
  int hashCount;
  /* Naik setiap struktur binding berubah (declare/unbind). Dipakai cache
   * binding mesin IR: pointer binding stabil selama versi sama. */
  unsigned long version;
  bool isRepl;
  bool hasPub; /* file/env punya binding `pub` — export surface = pub saja
                  (design fn/namespace; tanpa pub = perilaku lama) */
};

/**
 * @brief Membuat environment scope baru.
 *
 * @param parent Parent scope (NULL untuk global scope).
 * @return Pointer ke RuntimeEnv yang baru, atau NULL jika gagal.
 */
RuntimeEnv *semCreateEnv(RuntimeEnv *parent);

/**
 * @brief Mencari binding lokal dalam satu scope.
 *
 * @param env Environment scope.
 * @param name Nama variabel.
 * @return Pointer ke RuntimeBinding, atau NULL jika tidak ditemukan.
 */
RuntimeBinding *semFindLocal(RuntimeEnv *env, const char *name);

/**
 * @brief Mendeklarasikan variabel baru dalam scope.
 *
 * Jika variabel sudah ada di scope lokal, update tipenya saja.
 *
 * @param env Environment scope.
 * @param name Nama variabel.
 * @param type Tipe variabel (opsional, bisa NULL).
 * @return true jika berhasil.
 */
bool semDeclare(RuntimeEnv *env, const char *name, const char *type);

/**
 * @brief Mengatur nilai variabel dalam scope.
 *
 * Jika variabel belum ada, mendeklarasikannya terlebih dahulu.
 *
 * @param env Environment scope.
 * @param name Nama variabel.
 * @param value Nilai runtime.
 */
void semSet(RuntimeEnv *env, const char *name, RuntimeValue value);
void semMarkImport(RuntimeEnv *env, const char *name);
bool semIsImport(const RuntimeEnv *env, const char *name);

/**
 * @brief Menulis nilai + mengunci binding sebagai const (deklarasi).
 *
 * Untuk `const x = 1` — selalu menulis dan mengunci ulang slot (re-init
 * sah di setiap iterasi loop / call fungsi). Penolakan reassignment
 * terjadi di semSet / IR_STORE (semIsConst), bukan di sini.
 *
 * @return true jika write berhasil.
 */
bool semSetConst(RuntimeEnv *env, const char *name, RuntimeValue value);

typedef enum {
  SEM_CONST_OK = 0,
  SEM_CONST_REDECLARED = 1,
  SEM_CONST_FAILED = 2
} SemConstStatus;

/*
 * @brief Deklarasi const dengan pelacakan site statement.
 *
 * Re-init hanya sah bila binding berasal dari site const yang sama
 * (loop/function call) atau binding sudah dead. Binding mutable atau
 * const dari site lain yang masih hidup = SEM_CONST_REDECLARED.
 */
SemConstStatus semSetConstAt(RuntimeEnv *env, const char *name,
                             RuntimeValue value, int site);

/**
 * @brief Cek apakah binding bernama ini const.
 */
bool semIsConst(RuntimeEnv *env, const char *name);

/**
 * @brief Mendapatkan nilai variabel dari scope atau parent scope.
 *
 * @param env Environment scope (akan traverse ke parent jika perlu).
 * @param name Nama variabel.
 * @param out Pointer ke RuntimeValue untuk menyimpan hasil.
 * @return true jika variabel ditemukan.
 */
bool semGet(RuntimeEnv *env, const char *name, RuntimeValue *out);

/**
 * @brief Mendapatkan tipe variabel dari scope atau parent scope.
 *
 * @param env Environment scope.
 * @param name Nama variabel.
 * @return String tipe, atau NULL jika tidak ditemukan.
 */
const char *semType(RuntimeEnv *env, const char *name);

/**
 * @brief Mencari binding di seluruh scope chain (termasuk parent).
 *
 * @param env Environment scope.
 * @param name Nama variabel.
 * @return Pointer ke RuntimeBinding, atau NULL jika tidak ditemukan.
 */
RuntimeBinding *semFind(RuntimeEnv *env, const char *name);

/* Unbind variabel di scope LOKAL (design loop): binding tidak dihapus
 * (hash index insert-only, simpul list milik arena) — ditandai dead.
 * semGet/semFind melewatinya; semSet berikutnya menghidupkan kembali. */
void semUnsetLocal(RuntimeEnv *env, const char *name);

/* Tandai binding lokal sebagai `pub` (design fn/namespace) + set flag
 * hasPub di env. Dipanggil saat deklarasi fungsi/assignment pub. */
void semMarkPub(RuntimeEnv *env, const char *name);
/* Cek flag hasPub env (export surface = pub saja bila true). */
bool semHasPub(const RuntimeEnv *env);

/* ===== Jalur cepat berbasis nama kanonik =====
 * Nama di-intern ke instance pointer kanonik (lifetime proses). Pemanggil
 * yang men-cache (canon, hash) — mis. field IRValue — melompati interning
 * + hash string di setiap lookup loop panas. */

/**
 * @brief Pointer kanonik sebuah nama (intern; idempoten).
 */
const char *semNameCanonical(const char *name);

/**
 * @brief Hash dari pointer kanonik (bukan dari isi string).
 */
unsigned long semNameHashOf(const void *canon);

/**
 * @brief semFindLocal untuk nama kanonik + hash precomputed.
 */
RuntimeBinding *semFindLocalCanon(RuntimeEnv *env, const char *canon, unsigned long canonHash);

/**
 * @brief semFind untuk nama kanonik + hash precomputed.
 */
RuntimeBinding *semFindCanon(RuntimeEnv *env, const char *canon, unsigned long canonHash);

/**
 * @brief semGet untuk nama kanonik + hash precomputed.
 */
bool semGetCanon(RuntimeEnv *env, const char *canon, unsigned long canonHash, RuntimeValue *out);

/**
 * @brief semSet untuk nama kanonik + hash precomputed.
 */
void semSetCanon(RuntimeEnv *env, const char *canon, unsigned long canonHash, RuntimeValue value);

/**
 * @brief semIsConst untuk nama kanonik + hash precomputed.
 */
bool semIsConstCanon(RuntimeEnv *env, const char *canon, unsigned long canonHash);

/**
 * @brief semSetConst untuk nama kanonik + hash precomputed.
 *
 * @return true jika write berhasil.
 */
bool semSetConstCanon(RuntimeEnv *env, const char *canon, unsigned long canonHash,
                      RuntimeValue value);

SemConstStatus semSetConstAtCanon(RuntimeEnv *env, const char *canon,
                                  unsigned long canonHash, RuntimeValue value,
                                  int site);

/* ====================== Async Event Loop ==================== */

struct EventLoop *eventLoopCreate(void);
void eventLoopPush(struct EventLoop *loop, int handleId, int requestId, int handlerId,
                   int timeoutMs, int loaderId, int timeoutId);
void eventLoopRun(Node *node, struct EventLoop *loop, RuntimeEnv *env, Error *error);
void eventLoopRunUntil(struct EventLoop *loop, int handleId, Node *node, RuntimeEnv *env,
                       Error *error);
bool eventLoopGetResult(struct EventLoop *loop, int handleId, RuntimeValue *out);
void eventLoopDestroy(struct EventLoop *loop);
void eventLoopCleanDone(struct EventLoop *loop);
bool eventLoopHasPending(struct EventLoop *loop);

#endif
