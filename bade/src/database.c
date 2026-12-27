#include <bade.h>

#if __has_include(<postgresql/libpq-fe.h>)
#include <postgresql/libpq-fe.h>
#else
#include <libpq-fe.h>
#endif

#if __has_include(<mariadb/mysql.h>)
#include <mariadb/mysql.h>
#else
#include <mysql.h>
#endif

#include <pthread.h>

/* ==========================================================================
 * database — driver native PostgreSQL dan MariaDB/MySQL.
 *
 * Backend untuk `db.open("psql://...")`, `db.open("mariadb://...")`, dan
 * `db.open("mysql://...")`. Pola sama dengan sqlite.c: object koneksi
 * membawa receiver berisi parameter DSN, lalu method `exec`, `query`, dan
 * `ping` memanggil fungsi native.
 *
 * Koneksi jaringan dipakai ulang lewat pool kecil. Setiap entri pool punya
 * mutex sendiri: beberapa request server boleh memakai koneksi berbeda,
 * tetapi satu koneksi tidak dipakai bersamaan. Koneksi dibuka saat operasi
 * pertama, bukan saat `db.open`, jadi DSN yang valid tetap `ok: true`
 * walau server sedang mati.
 *
 * Semua fungsi mengembalikan object { ok, ... } dan tidak melempar
 * exception — kegagalan SQL dilaporkan lewat field `error`.
 * ========================================================================== */

typedef enum { DB_KIND_PSQL = 1, DB_KIND_MARIADB = 2 } DbKind;

#define DB_POOL_MAX 8

typedef struct {
  bool used;
  DbKind kind;
  char *host;
  int port;
  char *user;
  char *pass;
  char *database;
  void *conn; /* PGconn* atau MYSQL* */
  int inUse;
  pthread_mutex_t lock;
} DbPoolEntry;

static DbPoolEntry g_db_pool[DB_POOL_MAX];
static pthread_mutex_t g_db_pool_lock = PTHREAD_MUTEX_INITIALIZER;
static bool g_db_pool_ready = false;

static InterpreterResult dbExecNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                      Error *error);
static InterpreterResult dbQueryNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                       Error *error);
static InterpreterResult dbPingNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                      Error *error);
static InterpreterResult dbConnectPsqlNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                             Error *error);
static InterpreterResult dbConnectMariaNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                              Error *error);

/* --------------------------------------------------------------------------
 * Helper nilai runtime
 * -------------------------------------------------------------------------- */

static RuntimeValue dbError(const char *message) {
  RuntimeValue obj = valueObject(NULL);
  valueObjectSet(&obj, "ok", valueBoolean(false));
  valueObjectSet(&obj, "error", valueString(message ? message : "database error"));
  return obj;
}

static RuntimeValue dbExecResult(bool ok, long long changes, long long lastId,
                                 const char *err) {
  RuntimeValue obj = valueObject(NULL);
  valueObjectSet(&obj, "ok", valueBoolean(ok));
  valueObjectSet(&obj, "changes", valueNumber(changes));
  valueObjectSet(&obj, "lastId", valueNumber(lastId));
  valueObjectSet(&obj, "error", ok ? valueNull() : valueString(err ? err : "database error"));
  return obj;
}

static RuntimeValue dbQueryResult(bool ok, RuntimeValue *rows, int count, const char *err) {
  RuntimeValue obj = valueObject(NULL);
  valueObjectSet(&obj, "ok", valueBoolean(ok));
  valueObjectSet(&obj, "rows", valueArray(rows, count));
  valueObjectSet(&obj, "error", ok ? valueNull() : valueString(err ? err : "database error"));
  return obj;
}

static RuntimeValue dbPingResult(bool ok, const char *err) {
  RuntimeValue obj = valueObject(NULL);
  valueObjectSet(&obj, "ok", valueBoolean(ok));
  valueObjectSet(&obj, "error", ok ? valueNull() : valueString(err ? err : "database error"));
  return obj;
}

static bool dbFieldString(RuntimeValue receiver, const char *key, const char **out) {
  if (receiver.type != VALUE_OBJECT) return false;
  for (struct RuntimeObjectEntry *e = receiver.as.object.entries; e; e = e->next) {
    if (!e->key || strcmp(e->key, key) != 0) continue;
    if (e->value.type != VALUE_STRING || !e->value.as.string) return false;
    *out = e->value.as.string;
    return true;
  }
  return false;
}

static int dbFieldNumber(RuntimeValue receiver, const char *key, int fallback) {
  if (receiver.type != VALUE_OBJECT) return fallback;
  for (struct RuntimeObjectEntry *e = receiver.as.object.entries; e; e = e->next) {
    if (!e->key || strcmp(e->key, key) != 0) continue;
    if (e->value.type == VALUE_NUMBER) return (int)e->value.as.number;
    if (e->value.type == VALUE_DECIMAL) return (int)e->value.as.decimal;
    return fallback;
  }
  return fallback;
}

static DbKind dbReceiverKind(RuntimeValue receiver) {
  const char *driver = NULL;
  if (!dbFieldString(receiver, "driver", &driver)) return 0;
  if (strcmp(driver, "psql") == 0) return DB_KIND_PSQL;
  if (strcmp(driver, "mariadb") == 0 || strcmp(driver, "mysql") == 0)
    return DB_KIND_MARIADB;
  return 0;
}

static void dbCopyError(char *err, size_t cap, const char *message) {
  if (!err || cap == 0) return;
  snprintf(err, cap, "%s", message && *message ? message : "database error");
}

/* --------------------------------------------------------------------------
 * Pool koneksi
 * -------------------------------------------------------------------------- */

static bool dbEntryMatches(DbPoolEntry *e, DbKind kind, const char *host, int port,
                           const char *user, const char *pass, const char *database) {
  return e->used && e->kind == kind && e->port == port &&
         strcmp(e->host, host) == 0 && strcmp(e->user, user) == 0 &&
         strcmp(e->pass, pass) == 0 && strcmp(e->database, database) == 0;
}

static void dbEntryClose(DbPoolEntry *e) {
  if (!e) return;
  if (e->conn) {
    if (e->kind == DB_KIND_PSQL)
      PQfinish((PGconn *)e->conn);
    else
      mysql_close((MYSQL *)e->conn);
  }
  e->conn = NULL;
  free(e->host);
  free(e->user);
  free(e->pass);
  free(e->database);
  e->host = e->user = e->pass = e->database = NULL;
  e->used = false;
  e->inUse = 0;
}

/* Buka koneksi baru untuk entri. Return false + pesan error bila gagal. */
static bool dbEntryOpen(DbPoolEntry *e, char *err, size_t errcap) {
  if (e->kind == DB_KIND_PSQL) {
    char portText[16];
    snprintf(portText, sizeof(portText), "%d", e->port);

    const char *keys[] = {"host", "port", "user", "password", "dbname",
                          "connect_timeout", "application_name", NULL};
    const char *values[] = {e->host, portText, e->user, e->pass, e->database,
                            "5", "rupa", NULL};

    PGconn *conn = PQconnectdbParams(keys, values, 0);
    if (!conn) {
      dbCopyError(err, errcap, "out of memory");
      return false;
    }
    if (PQstatus(conn) != CONNECTION_OK) {
      dbCopyError(err, errcap, PQerrorMessage(conn));
      PQfinish(conn);
      return false;
    }
    e->conn = conn;
    return true;
  }

  MYSQL *conn = mysql_init(NULL);
  if (!conn) {
    dbCopyError(err, errcap, "out of memory");
    return false;
  }
  unsigned int timeout = 5;
  mysql_options(conn, MYSQL_OPT_CONNECT_TIMEOUT, &timeout);
  if (!mysql_real_connect(conn, e->host, e->user, e->pass, e->database,
                          (unsigned int)e->port, NULL, 0)) {
    dbCopyError(err, errcap, mysql_error(conn));
    mysql_close(conn);
    return false;
  }
  mysql_set_character_set(conn, "utf8mb4");
  e->conn = conn;
  return true;
}

/* Ambil entri pool yang cocok, kunci mutex-nya, dan pastikan koneksi hidup.
 * Koneksi dibuka di sini (bukan di connect) agar db.open tetap murah. */
static DbPoolEntry *dbAcquire(DbKind kind, const char *host, int port, const char *user,
                              const char *pass, const char *database, char *err,
                              size_t errcap) {
  DbPoolEntry *found = NULL;

  pthread_mutex_lock(&g_db_pool_lock);
  if (!g_db_pool_ready) {
    for (int i = 0; i < DB_POOL_MAX; i++) pthread_mutex_init(&g_db_pool[i].lock, NULL);
    g_db_pool_ready = true;
  }
  for (int i = 0; i < DB_POOL_MAX; i++) {
    if (dbEntryMatches(&g_db_pool[i], kind, host, port, user, pass, database)) {
      found = &g_db_pool[i];
      found->inUse++;
      break;
    }
  }

  if (!found) {
    int slot = -1;
    for (int i = 0; i < DB_POOL_MAX; i++) {
      if (!g_db_pool[i].used) {
        slot = i;
        break;
      }
    }
    if (slot < 0) {
      /* Semua slot terpakai: buang entri yang sedang tidak dipakai. */
      for (int i = 0; i < DB_POOL_MAX; i++) {
        if (g_db_pool[i].inUse == 0) {
          slot = i;
          dbEntryClose(&g_db_pool[i]);
          break;
        }
      }
    }
    if (slot < 0) {
      pthread_mutex_unlock(&g_db_pool_lock);
      dbCopyError(err, errcap, "database connection pool is busy");
      return NULL;
    }

    DbPoolEntry *e = &g_db_pool[slot];
    e->host = strdup(host);
    e->user = strdup(user);
    e->pass = strdup(pass);
    e->database = strdup(database);
    if (!e->host || !e->user || !e->pass || !e->database) {
      dbEntryClose(e);
      pthread_mutex_unlock(&g_db_pool_lock);
      dbCopyError(err, errcap, "out of memory");
      return NULL;
    }
    e->kind = kind;
    e->port = port;
    e->used = true;
    e->inUse = 1;
    e->conn = NULL;
    found = e;
  }
  pthread_mutex_unlock(&g_db_pool_lock);

  pthread_mutex_lock(&found->lock);

  if (!found->conn) {
    if (!dbEntryOpen(found, err, errcap)) {
      pthread_mutex_unlock(&found->lock);
      pthread_mutex_lock(&g_db_pool_lock);
      found->inUse--;
      if (found->inUse == 0) dbEntryClose(found);
      pthread_mutex_unlock(&g_db_pool_lock);
      return NULL;
    }
  } else if (found->kind == DB_KIND_PSQL) {
    PGconn *conn = (PGconn *)found->conn;
    if (PQstatus(conn) != CONNECTION_OK) {
      PQreset(conn);
      if (PQstatus(conn) != CONNECTION_OK) {
        dbCopyError(err, errcap, PQerrorMessage(conn));
        PQfinish(conn);
        found->conn = NULL;
        pthread_mutex_unlock(&found->lock);
        pthread_mutex_lock(&g_db_pool_lock);
        found->inUse--;
        if (found->inUse == 0) dbEntryClose(found);
        pthread_mutex_unlock(&g_db_pool_lock);
        return NULL;
      }
    }
  } else {
    MYSQL *conn = (MYSQL *)found->conn;
    if (mysql_ping(conn) != 0) {
      mysql_close(conn);
      found->conn = NULL;
      if (!dbEntryOpen(found, err, errcap)) {
        pthread_mutex_unlock(&found->lock);
        pthread_mutex_lock(&g_db_pool_lock);
        found->inUse--;
        if (found->inUse == 0) dbEntryClose(found);
        pthread_mutex_unlock(&g_db_pool_lock);
        return NULL;
      }
    }
  }

  return found;
}

static void dbRelease(DbPoolEntry *entry) {
  if (!entry) return;
  pthread_mutex_unlock(&entry->lock);
  pthread_mutex_lock(&g_db_pool_lock);
  entry->inUse--;
  pthread_mutex_unlock(&g_db_pool_lock);
}

/* Apakah nilai cocok untuk parameter query. */
static bool dbParamOk(RuntimeValue v) {
  switch (v.type) {
    case VALUE_NULL:
    case VALUE_NUMBER:
    case VALUE_DECIMAL:
    case VALUE_BOOLEAN:
    case VALUE_STRING:
      return true;
    default:
      return false;
  }
}

/* --------------------------------------------------------------------------
 * PostgreSQL
 * -------------------------------------------------------------------------- */

/* Siapkan nilai parameter sebagai teks (format default libpq). */
static char **dbPsqlParamValues(RuntimeValue params, int *outCount) {
  int count = 0;
  if (params.type == VALUE_ARRAY) count = params.as.array.length;
  *outCount = count;
  if (count == 0) return NULL;

  char **values = gccalloc((size_t)count, sizeof(char *));
  if (!values) return NULL;

  for (int i = 0; i < count; i++) {
    RuntimeValue v = params.as.array.items[i];
    if (!dbParamOk(v)) {
      values[i] = NULL;
      continue;
    }
    switch (v.type) {
      case VALUE_NULL:
        values[i] = NULL;
        break;
      case VALUE_NUMBER: {
        char *buf = gccalloc(32, 1);
        if (buf) snprintf(buf, 32, "%lld", v.as.number);
        values[i] = buf;
        break;
      }
      case VALUE_DECIMAL: {
        char *buf = gccalloc(64, 1);
        if (buf) snprintf(buf, 64, "%.17g", v.as.decimal);
        values[i] = buf;
        break;
      }
      case VALUE_BOOLEAN:
        values[i] = (char *)(v.as.boolean ? "true" : "false");
        break;
      case VALUE_STRING:
      default:
        values[i] = v.as.string ? v.as.string : "";
        break;
    }
  }
  return values;
}

static RuntimeValue dbPsqlColumnValue(PGresult *res, int row, int column) {
  if (PQgetisnull(res, row, column)) return valueNull();
  const char *text = PQgetvalue(res, row, column);
  if (!text) return valueNull();

  switch (PQftype(res, column)) {
    case 16: /* bool */
      return valueBoolean(text[0] == 't' || text[0] == 'T');
    case 20: /* int8 */
    case 21: /* int2 */
    case 23: /* int4 */
    case 26: /* oid */
      return valueNumber(strtoll(text, NULL, 10));
    case 700: /* float4 */
    case 701: /* float8 */
    case 1700: /* numeric */
      return valueDecimal(strtod(text, NULL));
    default:
      return valueString(text);
  }
}

static long long dbPsqlChanges(PGresult *res) {
  const char *tuples = PQcmdTuples(res);
  if (!tuples || !*tuples) return 0;
  return strtoll(tuples, NULL, 10);
}

/* --------------------------------------------------------------------------
 * MariaDB / MySQL
 * -------------------------------------------------------------------------- */

typedef struct {
  MYSQL_BIND *binds;
  long long *ints;
  double *doubles;
  signed char *tinies;
  unsigned long *lengths;
  my_bool *nulls;
} DbMariaParams;

static bool dbMariaBindParams(MYSQL_STMT *stmt, RuntimeValue params, DbMariaParams *out) {
  unsigned long count = mysql_stmt_param_count(stmt);
  memset(out, 0, sizeof(*out));
  if (count == 0) return true;

  out->binds = gccalloc((size_t)count, sizeof(MYSQL_BIND));
  out->ints = gccalloc((size_t)count, sizeof(long long));
  out->doubles = gccalloc((size_t)count, sizeof(double));
  out->tinies = gccalloc((size_t)count, sizeof(signed char));
  out->lengths = gccalloc((size_t)count, sizeof(unsigned long));
  out->nulls = gccalloc((size_t)count, sizeof(my_bool));
  if (!out->binds || !out->ints || !out->doubles || !out->tinies || !out->lengths ||
      !out->nulls)
    return false;

  for (unsigned long i = 0; i < count; i++) {
    MYSQL_BIND *b = &out->binds[i];
    RuntimeValue v = valueNull();
    if (params.type == VALUE_ARRAY && (int)i < params.as.array.length)
      v = params.as.array.items[i];

    if (!dbParamOk(v) || v.type == VALUE_NULL) {
      b->buffer_type = MYSQL_TYPE_NULL;
      out->nulls[i] = 1;
      b->is_null = &out->nulls[i];
      continue;
    }

    switch (v.type) {
      case VALUE_NUMBER:
        out->ints[i] = v.as.number;
        b->buffer_type = MYSQL_TYPE_LONGLONG;
        b->buffer = &out->ints[i];
        break;
      case VALUE_DECIMAL:
        out->doubles[i] = v.as.decimal;
        b->buffer_type = MYSQL_TYPE_DOUBLE;
        b->buffer = &out->doubles[i];
        break;
      case VALUE_BOOLEAN:
        out->tinies[i] = v.as.boolean ? 1 : 0;
        b->buffer_type = MYSQL_TYPE_TINY;
        b->buffer = &out->tinies[i];
        break;
      case VALUE_STRING:
      default: {
        const char *text = v.as.string ? v.as.string : "";
        out->lengths[i] = (unsigned long)strlen(text);
        b->buffer_type = MYSQL_TYPE_STRING;
        b->buffer = (void *)text;
        b->buffer_length = out->lengths[i];
        b->length = &out->lengths[i];
        break;
      }
    }
  }

  return mysql_stmt_bind_param(stmt, out->binds) == 0;
}

static RuntimeValue dbMariaColumnValue(const char *buffer, unsigned long length,
                                       my_bool isNull, enum enum_field_types type) {
  if (isNull) return valueNull();
  if (!buffer) return valueNull();

  char *text = gccalloc((size_t)length + 1, 1);
  if (!text) return valueString("");
  memcpy(text, buffer, (size_t)length);
  text[length] = '\0';

  switch (type) {
    case MYSQL_TYPE_TINY:
    case MYSQL_TYPE_SHORT:
    case MYSQL_TYPE_LONG:
    case MYSQL_TYPE_INT24:
    case MYSQL_TYPE_LONGLONG:
    case MYSQL_TYPE_YEAR:
      return valueNumber(strtoll(text, NULL, 10));
    case MYSQL_TYPE_FLOAT:
    case MYSQL_TYPE_DOUBLE:
    case MYSQL_TYPE_DECIMAL:
#if defined(MYSQL_TYPE_NEWDECIMAL)
    case MYSQL_TYPE_NEWDECIMAL:
#endif
      return valueDecimal(strtod(text, NULL));
    default:
      return valueString(text);
  }
}

/* --------------------------------------------------------------------------
 * Native: connect(host, port, user, pass, database)
 * -------------------------------------------------------------------------- */

static void dbAddEntry(struct RuntimeObjectEntry **head, const char *name, NativeFn fn,
                       int paramCount) {
  struct RuntimeObjectEntry *entry = gccalloc(1, sizeof(*entry));
  if (!entry) return;
  entry->key = gcstrdup(name);
  entry->value = valueNativeFunction(name, fn, paramCount);
  entry->next = *head;
  *head = entry;
}

/* Receiver object berisi parameter koneksi; native function baru dibuat per
 * koneksi agar receiver tidak menunjuk ke fungsi modul bersama. */
static RuntimeValue dbBoundFn(const char *name, NativeFn fn, int paramCount,
                              RuntimeValue receiver) {
  RuntimeValue value = valueNativeFunction(name, fn, paramCount);
  if (value.type == VALUE_NATIVE_FUNCTION && value.as.nativeFunc) {
    value.as.nativeFunc->hasReceiver = true;
    value.as.nativeFunc->receiver = gcmall(sizeof(RuntimeValue));
    if (value.as.nativeFunc->receiver) *value.as.nativeFunc->receiver = receiver;
  }
  return value;
}

static RuntimeValue dbConnectValue(DbKind kind, int argc, RuntimeValue *argv) {
  const char *host = NULL;
  const char *user = NULL;
  const char *pass = NULL;
  const char *database = NULL;

  if (argc < 5 || argv[0].type != VALUE_STRING || !argv[0].as.string ||
      argv[1].type != VALUE_NUMBER || argv[2].type != VALUE_STRING ||
      !argv[2].as.string || argv[3].type != VALUE_STRING || !argv[3].as.string ||
      argv[4].type != VALUE_STRING || !argv[4].as.string)
    return dbError("connect(host, port, user, pass, database) expects strings");

  host = argv[0].as.string;
  user = argv[2].as.string;
  pass = argv[3].as.string;
  database = argv[4].as.string;

  RuntimeValue receiver = valueObject(NULL);
  valueObjectSet(&receiver, "driver",
                 valueString(kind == DB_KIND_PSQL ? "psql" : "mariadb"));
  valueObjectSet(&receiver, "host", valueString(host));
  valueObjectSet(&receiver, "port", valueNumber(argv[1].as.number));
  valueObjectSet(&receiver, "user", valueString(user));
  valueObjectSet(&receiver, "pass", valueString(pass));
  valueObjectSet(&receiver, "database", valueString(database));

  RuntimeValue conn = valueObject(NULL);
  valueObjectSet(&conn, "ok", valueBoolean(true));
  valueObjectSet(&conn, "driver",
                 valueString(kind == DB_KIND_PSQL ? "psql" : "mariadb"));
  valueObjectSet(&conn, "exec", dbBoundFn("exec", dbExecNative, 2, receiver));
  valueObjectSet(&conn, "query", dbBoundFn("query", dbQueryNative, 2, receiver));
  valueObjectSet(&conn, "ping", dbBoundFn("ping", dbPingNative, 1, receiver));
  return conn;
}

/* --------------------------------------------------------------------------
 * Native: exec(conn, sql, params?)
 * -------------------------------------------------------------------------- */

static RuntimeValue dbPsqlExec(DbPoolEntry *entry, const char *sql, RuntimeValue params,
                               char *err, size_t errcap) {
  int count = 0;
  char **values = dbPsqlParamValues(params, &count);
  if (count > 0 && !values) {
    dbCopyError(err, errcap, "out of memory");
    return dbExecResult(false, 0, 0, err);
  }
  PGresult *res = PQexecParams((PGconn *)entry->conn, sql, count, NULL,
                               (const char *const *)values, NULL, NULL, 0);
  if (!res) {
    dbCopyError(err, errcap, PQerrorMessage((PGconn *)entry->conn));
    return dbExecResult(false, 0, 0, err);
  }

  ExecStatusType status = PQresultStatus(res);
  bool ok = status == PGRES_COMMAND_OK || status == PGRES_TUPLES_OK;
  long long changes = dbPsqlChanges(res);
  if (!ok) dbCopyError(err, errcap, PQresultErrorMessage(res));
  PQclear(res);
  return dbExecResult(ok, changes, 0, err);
}

static RuntimeValue dbMariaExec(DbPoolEntry *entry, const char *sql, RuntimeValue params,
                                char *err, size_t errcap) {
  MYSQL *conn = (MYSQL *)entry->conn;
  MYSQL_STMT *stmt = mysql_stmt_init(conn);
  if (!stmt) {
    dbCopyError(err, errcap, mysql_error(conn));
    return dbExecResult(false, 0, 0, err);
  }

  bool ok = false;
  long long changes = 0;
  long long lastId = 0;

  if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
    dbCopyError(err, errcap, mysql_stmt_error(stmt));
  } else {
    DbMariaParams binds;
    if (!dbMariaBindParams(stmt, params, &binds)) {
      dbCopyError(err, errcap, mysql_stmt_error(stmt));
    } else if (mysql_stmt_execute(stmt) != 0) {
      dbCopyError(err, errcap, mysql_stmt_error(stmt));
    } else {
      ok = true;
      changes = (long long)mysql_stmt_affected_rows(stmt);
      lastId = (long long)mysql_stmt_insert_id(stmt);
      /* Buang result set bila statement mengembalikan baris. */
      if (mysql_stmt_field_count(stmt) > 0) {
        mysql_stmt_store_result(stmt);
        mysql_stmt_free_result(stmt);
      }
    }
  }

  mysql_stmt_close(stmt);
  return dbExecResult(ok, changes, lastId, err);
}

static InterpreterResult dbExecNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                      Error *error) {
  (void)env;
  (void)error;

  if (argc < 2 || argv[1].type != VALUE_STRING || !argv[1].as.string)
    return resultNormal(dbError("exec(sql, params?) expects a string"));

  const char *sql = argv[1].as.string;
  RuntimeValue params = argc >= 3 ? argv[2] : valueNull();
  DbKind kind = dbReceiverKind(argv[0]);
  if (kind == 0) return resultNormal(dbError("connection receiver is invalid"));

  const char *host = NULL, *user = NULL, *pass = NULL, *database = NULL;
  if (!dbFieldString(argv[0], "host", &host) ||
      !dbFieldString(argv[0], "user", &user) ||
      !dbFieldString(argv[0], "pass", &pass) ||
      !dbFieldString(argv[0], "database", &database))
    return resultNormal(dbError("connection receiver is incomplete"));
  int port = dbFieldNumber(argv[0], "port", 0);

  char errbuf[512] = {0};
  DbPoolEntry *entry = dbAcquire(kind, host, port, user, pass, database, errbuf,
                                 sizeof(errbuf));
  if (!entry) return resultNormal(dbError(errbuf));

  RuntimeValue result = kind == DB_KIND_PSQL
                            ? dbPsqlExec(entry, sql, params, errbuf, sizeof(errbuf))
                            : dbMariaExec(entry, sql, params, errbuf, sizeof(errbuf));
  dbRelease(entry);
  return resultNormal(result);
}

/* --------------------------------------------------------------------------
 * Native: query(conn, sql, params?)
 * -------------------------------------------------------------------------- */

static void dbPushRow(RuntimeValue **rows, int *count, int *capacity, RuntimeValue row,
                      bool *ok) {
  if (*count == *capacity) {
    int next = *capacity * 2;
    RuntimeValue *grown = gcrealloc(*rows, (size_t)next * sizeof(**rows));
    if (!grown) {
      *ok = false;
      return;
    }
    *rows = grown;
    *capacity = next;
  }
  (*rows)[(*count)++] = row;
}

static RuntimeValue dbPsqlQuery(DbPoolEntry *entry, const char *sql, RuntimeValue params,
                                char *err, size_t errcap) {
  int count = 0;
  char **values = dbPsqlParamValues(params, &count);
  if (count > 0 && !values) {
    dbCopyError(err, errcap, "out of memory");
    return dbQueryResult(false, NULL, 0, err);
  }
  PGresult *res = PQexecParams((PGconn *)entry->conn, sql, count, NULL,
                               (const char *const *)values, NULL, NULL, 0);
  if (!res) {
    dbCopyError(err, errcap, PQerrorMessage((PGconn *)entry->conn));
    return dbQueryResult(false, NULL, 0, err);
  }

  if (PQresultStatus(res) != PGRES_TUPLES_OK) {
    dbCopyError(err, errcap, PQresultErrorMessage(res));
    PQclear(res);
    return dbQueryResult(false, NULL, 0, err);
  }

  int capacity = 16;
  int rowsCount = 0;
  bool ok = true;
  RuntimeValue *rows = gccalloc((size_t)capacity, sizeof(*rows));
  if (!rows) {
    PQclear(res);
    dbCopyError(err, errcap, "out of memory");
    return dbQueryResult(false, NULL, 0, err);
  }

  int columns = PQnfields(res);
  int tuples = PQntuples(res);
  for (int r = 0; r < tuples && ok; r++) {
    RuntimeValue row = valueObject(NULL);
    for (int c = 0; c < columns; c++) {
      const char *name = PQfname(res, c);
      valueObjectSet(&row, name ? name : "column", dbPsqlColumnValue(res, r, c));
    }
    dbPushRow(&rows, &rowsCount, &capacity, row, &ok);
  }

  if (!ok) dbCopyError(err, errcap, "out of memory");
  PQclear(res);
  return dbQueryResult(ok, rows, rowsCount, err);
}

static RuntimeValue dbMariaQuery(DbPoolEntry *entry, const char *sql, RuntimeValue params,
                                 char *err, size_t errcap) {
  MYSQL *conn = (MYSQL *)entry->conn;
  MYSQL_STMT *stmt = mysql_stmt_init(conn);
  if (!stmt) {
    dbCopyError(err, errcap, mysql_error(conn));
    return dbQueryResult(false, NULL, 0, err);
  }

  RuntimeValue *rows = NULL;
  MYSQL_RES *meta = NULL;
  int rowsCount = 0;
  int capacity = 16;
  bool ok = true;

  do {
    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql)) != 0) {
      dbCopyError(err, errcap, mysql_stmt_error(stmt));
      ok = false;
      break;
    }

    DbMariaParams binds;
    if (!dbMariaBindParams(stmt, params, &binds)) {
      dbCopyError(err, errcap, mysql_stmt_error(stmt));
      ok = false;
      break;
    }
    if (mysql_stmt_execute(stmt) != 0) {
      dbCopyError(err, errcap, mysql_stmt_error(stmt));
      ok = false;
      break;
    }
    if (mysql_stmt_store_result(stmt) != 0) {
      dbCopyError(err, errcap, mysql_stmt_error(stmt));
      ok = false;
      break;
    }

    meta = mysql_stmt_result_metadata(stmt);
    if (!meta) {
      /* Statement tanpa result set (mis. UPDATE) dianggap sukses, tanpa baris. */
      break;
    }

    unsigned int columns = mysql_num_fields(meta);
    MYSQL_FIELD *fields = mysql_fetch_fields(meta);
    if (columns == 0) break;

    MYSQL_BIND *rbinds = gccalloc(columns, sizeof(MYSQL_BIND));
    char **buffers = gccalloc(columns, sizeof(char *));
    unsigned long *lengths = gccalloc(columns, sizeof(unsigned long));
    my_bool *nulls = gccalloc(columns, sizeof(my_bool));
    my_bool *errors = gccalloc(columns, sizeof(my_bool));
    if (!rbinds || !buffers || !lengths || !nulls || !errors) {
      dbCopyError(err, errcap, "out of memory");
      ok = false;
      break;
    }

    for (unsigned int c = 0; c < columns; c++) {
      unsigned long size = fields[c].max_length + 1;
      if (size < 2) size = 2;
      buffers[c] = gccalloc(size, 1);
      if (!buffers[c]) {
        dbCopyError(err, errcap, "out of memory");
        ok = false;
        break;
      }
      rbinds[c].buffer_type = MYSQL_TYPE_STRING;
      rbinds[c].buffer = buffers[c];
      rbinds[c].buffer_length = size;
      rbinds[c].length = &lengths[c];
      rbinds[c].is_null = &nulls[c];
      rbinds[c].error = &errors[c];
    }
    if (!ok) break;

    if (mysql_stmt_bind_result(stmt, rbinds) != 0) {
      dbCopyError(err, errcap, mysql_stmt_error(stmt));
      ok = false;
      break;
    }

    rows = gccalloc((size_t)capacity, sizeof(*rows));
    if (!rows) {
      dbCopyError(err, errcap, "out of memory");
      ok = false;
      break;
    }

    int rc;
    while ((rc = mysql_stmt_fetch(stmt)) == 0 || rc == MYSQL_DATA_TRUNCATED) {
      RuntimeValue row = valueObject(NULL);
      for (unsigned int c = 0; c < columns; c++) {
        valueObjectSet(&row, fields[c].name ? fields[c].name : "column",
                       dbMariaColumnValue(buffers[c], lengths[c], nulls[c],
                                          fields[c].type));
      }
      dbPushRow(&rows, &rowsCount, &capacity, row, &ok);
      if (!ok) break;
    }
    if (rc != MYSQL_NO_DATA && ok) {
      dbCopyError(err, errcap, mysql_stmt_error(stmt));
      ok = false;
    }
  } while (0);

  if (meta) mysql_free_result(meta);
  mysql_stmt_close(stmt);
  return dbQueryResult(ok, rows, rowsCount, err);
}

static InterpreterResult dbQueryNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                       Error *error) {
  (void)env;
  (void)error;

  if (argc < 2 || argv[1].type != VALUE_STRING || !argv[1].as.string)
    return resultNormal(dbError("query(sql, params?) expects a string"));

  const char *sql = argv[1].as.string;
  RuntimeValue params = argc >= 3 ? argv[2] : valueNull();
  DbKind kind = dbReceiverKind(argv[0]);
  if (kind == 0) return resultNormal(dbError("connection receiver is invalid"));

  const char *host = NULL, *user = NULL, *pass = NULL, *database = NULL;
  if (!dbFieldString(argv[0], "host", &host) ||
      !dbFieldString(argv[0], "user", &user) ||
      !dbFieldString(argv[0], "pass", &pass) ||
      !dbFieldString(argv[0], "database", &database))
    return resultNormal(dbError("connection receiver is incomplete"));
  int port = dbFieldNumber(argv[0], "port", 0);

  char errbuf[512] = {0};
  DbPoolEntry *entry = dbAcquire(kind, host, port, user, pass, database, errbuf,
                                 sizeof(errbuf));
  if (!entry) return resultNormal(dbError(errbuf));

  RuntimeValue result = kind == DB_KIND_PSQL
                            ? dbPsqlQuery(entry, sql, params, errbuf, sizeof(errbuf))
                            : dbMariaQuery(entry, sql, params, errbuf, sizeof(errbuf));
  dbRelease(entry);
  return resultNormal(result);
}

/* --------------------------------------------------------------------------
 * Native: ping(conn)
 * -------------------------------------------------------------------------- */

static InterpreterResult dbPingNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                      Error *error) {
  (void)env;
  (void)error;

  DbKind kind = dbReceiverKind(argc > 0 ? argv[0] : valueNull());
  if (kind == 0) return resultNormal(dbError("connection receiver is invalid"));

  const char *host = NULL, *user = NULL, *pass = NULL, *database = NULL;
  if (!dbFieldString(argv[0], "host", &host) ||
      !dbFieldString(argv[0], "user", &user) ||
      !dbFieldString(argv[0], "pass", &pass) ||
      !dbFieldString(argv[0], "database", &database))
    return resultNormal(dbError("connection receiver is incomplete"));
  int port = dbFieldNumber(argv[0], "port", 0);

  char errbuf[512] = {0};
  DbPoolEntry *entry = dbAcquire(kind, host, port, user, pass, database, errbuf,
                                 sizeof(errbuf));
  if (!entry) return resultNormal(dbError(errbuf));

  bool ok = true;
  if (kind == DB_KIND_PSQL) {
    PGresult *res = PQexec((PGconn *)entry->conn, "SELECT 1");
    if (!res || PQresultStatus(res) != PGRES_TUPLES_OK) {
      ok = false;
      dbCopyError(errbuf, sizeof(errbuf),
                  res ? PQresultErrorMessage(res) : PQerrorMessage((PGconn *)entry->conn));
    }
    if (res) PQclear(res);
  } else {
    if (mysql_ping((MYSQL *)entry->conn) != 0) {
      ok = false;
      dbCopyError(errbuf, sizeof(errbuf), mysql_error((MYSQL *)entry->conn));
    }
  }

  dbRelease(entry);
  return resultNormal(dbPingResult(ok, errbuf));
}

/* --------------------------------------------------------------------------
 * Init modul
 * -------------------------------------------------------------------------- */

/* Pembungkus NativeFn: connect() menerima 5 argumen string/angka. */
static InterpreterResult dbConnectPsqlNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                             Error *error) {
  (void)env;
  (void)error;
  /* connect() dipanggil tanpa receiver: argv[0] adalah host. */
  return resultNormal(dbConnectValue(DB_KIND_PSQL, argc, argv));
}

static InterpreterResult dbConnectMariaNative(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                              Error *error) {
  (void)env;
  (void)error;
  return resultNormal(dbConnectValue(DB_KIND_MARIADB, argc, argv));
}

InterpreterResult stdPsqlInit(Node *node, int id, RuntimeEnv *env, Error *error) {
  (void)node;
  (void)id;
  (void)env;
  (void)error;
  struct RuntimeObjectEntry *entries = NULL;
  dbAddEntry(&entries, "connect", dbConnectPsqlNative, 5);
  return resultNormal(valueObject(entries));
}

InterpreterResult stdMariadbInit(Node *node, int id, RuntimeEnv *env, Error *error) {
  (void)node;
  (void)id;
  (void)env;
  (void)error;
  struct RuntimeObjectEntry *entries = NULL;
  dbAddEntry(&entries, "connect", dbConnectMariaNative, 5);
  return resultNormal(valueObject(entries));
}
