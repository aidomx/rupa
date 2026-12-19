#ifndef GRAPHIC_H
#define GRAPHIC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque raster canvas handled by the C++ library. */
typedef struct GraphicImage GraphicImage;

/* Lifecycle. graphic_image_new returns NULL on invalid size or OOM. */
GraphicImage *graphic_image_new(int width, int height);
void graphic_image_free(GraphicImage *img);
int graphic_width(const GraphicImage *img);
int graphic_height(const GraphicImage *img);

/* Drawing. RGBA is packed as 0xRRGGBBAA; out-of-bounds pixels are clipped. */
void graphic_fill(GraphicImage *img, uint32_t rgba);
void graphic_pixel(GraphicImage *img, int x, int y, uint32_t rgba);
void graphic_line(GraphicImage *img, int x0, int y0, int x1, int y1, uint32_t rgba);
void graphic_rect(GraphicImage *img, int x, int y, int width, int height, uint32_t rgba,
                  int filled);
void graphic_circle(GraphicImage *img, int cx, int cy, int radius, uint32_t rgba, int filled);

/* Writers. Return 1 on success, 0 on failure. */
int graphic_save_png(const GraphicImage *img, const char *path);
int graphic_save_bmp(const GraphicImage *img, const char *path);

#ifdef __cplusplus
}
#endif

#endif
