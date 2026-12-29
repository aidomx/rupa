#pragma once
#if defined(RUPA_PACKAGE_H)
struct RuntimeFunction {
  Node *node;
  int name;
  int *params;
  bool *paramConst; /* sejajar params: true = parameter `const` */
  int paramLength;
  int body;
  int returnType; /* node id return-type annotation — -1 jika tanpa */
  bool hasYield; /* fungsi generator gula array */
  const char *ownerClass; /* nama class pemilik method (design class §2.2);
                             NULL = fungsi biasa. Scope class dipasang saat
                             body method berjalan. */
  RuntimeEnv *closure;
};
#endif
