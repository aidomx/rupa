#include <bade.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef RUPA_POSIX
#include <unistd.h>

#define MKTEMP_MAX_REPEAT 1000

static InterpreterResult mktempError(Error *error, const char *code,
                                     const char *message) {
  if (error)
    addError(error, (ErrorInfo){.code = (char *)code,
                                .message = (char *)message,
                                .line = 0,
                                .row = 0,
                                .type = !strcmp(code, "TypeError")
                                            ? ERR_TYPE_MISMATCH
                                            : ERR_INTERNAL});
  return resultFlow(FLOW_ERROR, valueNull());
}

static bool mktempPathTemplate(const char *base, char **out) {
  if (base) {
    size_t len = strlen(base);
    bool slash = len > 0 && base[len - 1] == '/';
    size_t extra = slash ? 7 : 8;
    if (len > SIZE_MAX - extra) return false;
    size_t size = len + extra;
    char *path = malloc(size);
    if (!path) return false;
    memcpy(path, base, len);
    size_t pos = len;
    if (!slash) path[pos++] = '-';
    memcpy(path + pos, "XXXXXX", 7);
    *out = path;
    return true;
  }

  const char *tmpdir = getenv("TMPDIR");
  if (!tmpdir || !*tmpdir) tmpdir = "/tmp";
  size_t len = strlen(tmpdir);
  while (len > 1 && tmpdir[len - 1] == '/') len--;
  bool slash = len == 0 || tmpdir[len - 1] != '/';
  const char *suffix = slash ? "/rupa-XXXXXX" : "rupa-XXXXXX";
  size_t suffix_len = strlen(suffix) + 1;
  if (len > SIZE_MAX - suffix_len) return false;
  size_t size = len + suffix_len;
  char *path = malloc(size);
  if (!path) return false;
  memcpy(path, tmpdir, len);
  memcpy(path + len, suffix, suffix_len);
  *out = path;
  return true;
}

static bool mktempCreate(char *path, bool dir) {
  if (dir) return mkdtemp(path) != NULL;
  int fd = mkstemp(path);
  if (fd < 0) return false;
  if (close(fd) != 0) {
    int saved_errno = errno;
    unlink(path);
    errno = saved_errno;
    return false;
  }
  return true;
}

static void mktempRemoveCreated(RuntimeValue *items, int count, bool dir) {
  for (int i = 0; i < count; i++) {
    if (items[i].type != VALUE_STRING || !items[i].as.string) continue;
    if (dir)
      rmdir(items[i].as.string);
    else
      unlink(items[i].as.string);
  }
}

InterpreterResult builtinMktemp(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                Error *error) {
  (void)env;

  bool dir = false;
  const char *base = NULL;
  long long repeat = 1;
  if (argc > 0 && argv[0].type != VALUE_OBJECT)
    return mktempError(error, "TypeError",
                       "mktemp() expects an options object");

  if (argc > 0) {
    RuntimeValue option;
    if (valueObjectGet(argv[0], "dir", &option)) {
      if (option.type != VALUE_BOOLEAN)
        return mktempError(error, "TypeError",
                           "mktemp() option 'dir' must be boolean");
      dir = option.as.boolean;
    }
    if (valueObjectGet(argv[0], "base", &option)) {
      if (option.type != VALUE_STRING || !option.as.string ||
          option.as.string[0] == '\0')
        return mktempError(error, "TypeError",
                           "mktemp() option 'base' must be a non-empty string");
      base = option.as.string;
    }
    if (valueObjectGet(argv[0], "repeat", &option)) {
      if (option.type != VALUE_NUMBER || option.as.number < 1 ||
          option.as.number > MKTEMP_MAX_REPEAT)
        return mktempError(
            error, "TypeError",
            "mktemp() option 'repeat' must be an integer from 1 to 1000");
      repeat = option.as.number;
    }
  }

  RuntimeValue *items = NULL;
  if (repeat > 1) {
    items = gccalloc((size_t)repeat, sizeof(*items));
    if (!items)
      return mktempError(error, "IOError", "mktemp(): out of memory");
  }

  int created = 0;
  for (int i = 0; i < (int)repeat; i++) {
    char *path = NULL;
    if (!mktempPathTemplate(base, &path)) {
      mktempRemoveCreated(items, created, dir);
      return mktempError(error, "IOError", "mktemp(): out of memory creating path");
    }
    if (!mktempCreate(path, dir)) {
      int saved_errno = errno;
      char message[256];
      snprintf(message, sizeof(message), "mktemp(): cannot create %s: %s",
               dir ? "directory" : "file", strerror(saved_errno));
      free(path);
      mktempRemoveCreated(items, created, dir);
      return mktempError(error, "IOError", message);
    }

    RuntimeValue result = valueString(path);
    if (!result.as.string) {
      if (dir)
        rmdir(path);
      else
        unlink(path);
      free(path);
      mktempRemoveCreated(items, created, dir);
      return mktempError(error, "IOError", "mktemp(): out of memory");
    }
    free(path);
    if (repeat == 1) return resultNormal(result);
    items[created++] = result;
  }

  return resultNormal(valueArray(items, created));
}
#else
InterpreterResult builtinMktemp(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                Error *error) {
  (void)argc;
  (void)argv;
  (void)env;
  if (error)
    addError(error, (ErrorInfo){.code = "UnsupportedError",
                                .message = "mktemp() is not supported on this platform",
                                .line = 0,
                                .row = 0,
                                .type = ERR_INTERNAL});
  return resultFlow(FLOW_ERROR, valueNull());
}
#endif
