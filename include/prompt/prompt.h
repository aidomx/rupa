#pragma once

#if defined(RUPA_PACKAGE_H)

/* prompt.c — UI (help per-section dari src/prompt/cmd.txt) */
extern void welcomeMessage(void);
extern void help(bool prepend);
extern bool helpShowSection(const char *name);
extern void showModuleHelp(void);
extern void showTestHelp(void);
extern void showFmtHelp(void);
extern void version(void);

/* compile class */
extern int goCompile(const char *paths[], int length);

/* spec.c — .spec config generate + encrypt */
extern int specCommand(const char *paths[], int length);
extern bool specPromptPassword(const char *prompt, char *buf, int n);
extern char *specDecryptText(const char *algo, const char *pass, const char *checkHex,
                             const char *hex);

/* serve.c — serve.rp runner dengan hot reload (mode dev).
 * hotPaths = null/kosong → default serve.rp + watchExtra. */
extern int serveRun(const char *path, const char *watchExtra, int portFallback, bool detail,
                    bool hotReload, const char *const *hotPaths, int hotCount);
/* serve.c — build statis dari serve.rp (mode `rupa go build`).
 * Return 0 sukses, 1 gagal, 2 serve.rp bukan app (fallback ke build.rp). */
extern int serveBuild(const char *path, const char *dest, const char *base, bool detail);
/* Buang module cache global (loader.c) — lihat module.h di
 * src/compiler/interpreter/modules/ untuk detail; dideklarasikan ulang
 * di sini supaya serve.c tak perlu include header internal modules/. */
extern void moduleCacheReset(void);
/* Reset cache selektif untuk dev server default (lihat loader_state.c). */
extern void moduleCacheResetDev(const char *root, bool full);
/* Jumlah entri module cache saat ini (profile_stats.c). */
extern int moduleCacheCount(void);
/* Path utilitas loader (loader_path.c) — dideklarasikan ulang untuk
 * profile_optimizer.c (rekursi direktori scan .rp). */
extern char *modJoinPath(const char *dir, const char *rel);

/* runner.c — file & code execution */
extern int run(const char *paths[], int length);
extern int profileRun(const char *paths[], int length);
extern void execute(const char *code);
/* Sama seperti execute(), tetapi mengembalikan status: 0 sukses, 1 error. */
extern int executeSource(const char *code);
/* `rupa -e --`: baca source dari stdin (heredoc/pipe) lalu execute(). */
extern int executeStdin(void);
/* Jalankan run() dengan stdout dialihkan ke file (dipakai test_codegen
 * membandingkan output interpreter vs binary hasil backend C). */
extern int runnerCaptureStdoutTo(const char *outPath, const char *paths[], int length);

/* Argumen program (`rupa file.rp x y`) — dipakai runway RUPA_ARGC /
 * RUPA_ARGS. runnerBindArgs dipanggil setiap env eksekusi dibuat. */
extern void runnerSetProgramArgs(const char *const *args, int count);
extern void runnerBindArgs(RuntimeEnv *env);
extern int runnerProgramArgCount(void);
extern const char *runnerProgramArg(int index);

/* test.c — syntax, exec, and REPL tests */
extern void test(const char *paths[], int length);
extern void testAst(const char *paths[], int length);
extern void testIR(const char *paths[], int length);
extern void testIRExec(const char *paths[], int length);
extern void testExec(const char *paths[], int length);
extern void testFmt(const char *paths[], int length);
extern void testRepl(const char *paths[], int length);
extern int testDispatch(const char *args[], int length);

/* formatter.c — code formatting */
extern int formatFile(const char *path);
extern int formatString(const char *source);
extern int formatStdin(void);

#endif
