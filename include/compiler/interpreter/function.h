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
  RuntimeEnv *closure;
};
#endif
