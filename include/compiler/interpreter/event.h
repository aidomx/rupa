#pragma once

#if defined(RUPA_PACKAGE_H)

/*
 * Registry handler untuk marker event view:
 *
 *   @onclick:abc
 *   handleClick(e: Event) { ... }
 *
 * Marker mendaftar `marker = "abc"`, `event = "click"`, dan function value
 * handler-nya ke registry proses. Target berkutip (`@onclick: ".abc"`)
 * ditandai `css = true`, artinya `marker` adalah selector CSS apa adanya;
 * target tanpa kutip tetap kompatibel dengan marker id lama (`id="@abc"`).
 * `rupa.dom` membaca registry lewat builtin `_events()` lalu mencocokkan
 * selector dengan elemen view. Registry menggantikan entry dengan
 * marker+event yang sama, jadi import ulang modul tidak menumpuk handler.
 *
 * Reset dipanggil di awal tiap program/halaman (sejajar analyzerReset):
 * handler menyimpan closure RuntimeEnv yang hidup di arena program itu.
 */
void eventRegistryReset(void);
bool eventRegistryAdd(const char *marker, const char *event, RuntimeValue handler,
                      bool css);
int eventRegistryCount(void);
bool eventRegistryGet(int index, const char **marker, const char **event,
                      RuntimeValue *handler, bool *css);

#endif
