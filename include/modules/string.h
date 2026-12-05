#pragma once
#if defined(RUPA_PACKAGE_H)

/* Native string methods used by primitive member access. */
InterpreterResult stdStringCharCount(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                     Error *error);

InterpreterResult stdStringUpper(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                 Error *error);
InterpreterResult stdStringLower(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                 Error *error);
InterpreterResult stdStringTrim(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                Error *error);
InterpreterResult stdStringContains(int argc, RuntimeValue *argv,
                                    RuntimeEnv *env, Error *error);
InterpreterResult stdStringStartsWith(int argc, RuntimeValue *argv,
                                      RuntimeEnv *env, Error *error);
InterpreterResult stdStringEndsWith(int argc, RuntimeValue *argv,
                                    RuntimeEnv *env, Error *error);
InterpreterResult stdStringReplace(int argc, RuntimeValue *argv,
                                   RuntimeEnv *env, Error *error);
InterpreterResult stdStringSplit(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                 Error *error);
InterpreterResult stdStringIndexOf(int argc, RuntimeValue *argv,
                                   RuntimeEnv *env, Error *error);
InterpreterResult stdStringJoin(int argc, RuntimeValue *argv,
                                RuntimeEnv *env, Error *error);
InterpreterResult stdStringSlice(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                 Error *error);
InterpreterResult stdStringRepeat(int argc, RuntimeValue *argv, RuntimeEnv *env,
                                  Error *error);
InterpreterResult stdStringReverse(int argc, RuntimeValue *argv,
                                   RuntimeEnv *env, Error *error);

#endif
