#pragma once

#if defined(RUPA_PACKAGE_H)

struct Flags {
  /* Return-type annotation setelah ')' — set oleh construct lexer saat
   * menemukan `: void` / `: Type` di posisi return-type. */
  bool isReturnType;
  bool isArgument;
  bool isArray;
  bool isAssignment;
  bool isAnnotionType;
  bool isFunction;
  bool isFunctionDecl;
  bool isFunctionCall;
  bool isIdentifier;
  bool isBlockIf;
  bool isBlockElseIf;
  bool isBlockElse;
  bool isBlockProgram;
  bool isBroken;
  bool isCase;
  bool isImport;
  bool isInvalid;
  bool isExport;
  bool isExceptIdentifier;
  bool isExtends;
  bool isFor;
  bool isRev;
  bool isStringLiteral;
  bool isStructDecl;
  bool isSubs;
  bool isWhile;
  bool isPrint;
  bool isReturn;
  bool isAsync;
  bool isAwait;
  bool isConst; /* const — keyword sebelum declaration/assignment */
  /* File diawali pragma @unsafe:html (atau `unsafe html` / 'unsafe html').
   * Hanya file yang memilih ini boleh memakai literal HTML dan
   * menyuntikkan HTML mentah lewat render(). */
  bool unsafeHtml;
  /* Peringatan "HTML literal requires @unsafe:html" sudah dicetak untuk
   * input ini, supaya tidak berulang tiap baris/tag. */
  bool warnedUnsafeHtml;
  bool isComplete;
  bool isWaiting;
  ExceptType except;
};

#endif
