#pragma once
#include <rupa.h>

/* Segmen client untuk kompilasi WASM (design/clientssr.md §3.2).
 * Satu segmen = potongan source mandiri dengan lokasi asal file + baris. */
typedef struct ClientSegment {
  char *path;
  int startLine;
  char *source;
} ClientSegment;

typedef struct ClientEventMarker {
  char *event;
  char *target;
  char *handler;
  bool css;
} ClientEventMarker;

typedef struct ClientSegmentList {
  ClientSegment *items;
  int count;
  int capacity;
  ClientEventMarker *markers;
  int markerCount;
  int markerCapacity;
} ClientSegmentList;

/* Tambah segmen (source disalin). 0 = sukses, 1 = gagal alokasi. */
int clientSegmentsAdd(ClientSegmentList *list, const char *path, int startLine,
                      const char *source);

void clientSegmentsFree(ClientSegmentList *list);

/* Pecah file menjadi segmen client:
 * - file dengan marker @on<event>: handler + closure deklarasi/import client;
 * - tanpa marker: seluruh file menjadi satu segmen.
 * Selalu menambah minimal satu segmen; source yang gagal diparse menjadi
 * satu segmen utuh supaya error sintaks dilaporkan oleh jalur kompilasi. */
int clientSegmentsFromFile(const char *path, ClientSegmentList *out);
