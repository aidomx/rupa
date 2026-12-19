#include "graphic.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

struct GraphicImage {
  int width;
  int height;
  std::vector<uint8_t> pixels; /* RGBA, row-major */
};

namespace {

constexpr long long kMaxPixels = 64LL * 1024 * 1024;

inline void splitRgba(uint32_t rgba, uint8_t *r, uint8_t *g, uint8_t *b, uint8_t *a) {
  *r = (uint8_t)((rgba >> 24) & 0xFF);
  *g = (uint8_t)((rgba >> 16) & 0xFF);
  *b = (uint8_t)((rgba >> 8) & 0xFF);
  *a = (uint8_t)(rgba & 0xFF);
}

inline void putPixel(GraphicImage *img, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  if (!img || x < 0 || y < 0 || x >= img->width || y >= img->height) return;
  size_t off = ((size_t)y * (size_t)img->width + (size_t)x) * 4;
  img->pixels[off + 0] = r;
  img->pixels[off + 1] = g;
  img->pixels[off + 2] = b;
  img->pixels[off + 3] = a;
}

inline void hline(GraphicImage *img, int x0, int x1, int y, uint8_t r, uint8_t g, uint8_t b,
                  uint8_t a) {
  if (y < 0 || y >= img->height) return;
  if (x0 > x1) std::swap(x0, x1);
  x0 = std::max(x0, 0);
  x1 = std::min(x1, img->width - 1);
  for (int x = x0; x <= x1; x++) putPixel(img, x, y, r, g, b, a);
}

void pushBe32(std::vector<uint8_t> &out, uint32_t v) {
  out.push_back((uint8_t)((v >> 24) & 0xFF));
  out.push_back((uint8_t)((v >> 16) & 0xFF));
  out.push_back((uint8_t)((v >> 8) & 0xFF));
  out.push_back((uint8_t)(v & 0xFF));
}

uint32_t crc32Update(uint32_t crc, const uint8_t *data, size_t len) {
  static uint32_t table[256];
  static bool ready = false;
  if (!ready) {
    for (uint32_t n = 0; n < 256; n++) {
      uint32_t c = n;
      for (int k = 0; k < 8; k++) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
      table[n] = c;
    }
    ready = true;
  }
  crc = ~crc;
  for (size_t i = 0; i < len; i++) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
  return ~crc;
}

void pushChunk(std::vector<uint8_t> &out, const char type[4], const std::vector<uint8_t> &data) {
  pushBe32(out, (uint32_t)data.size());
  size_t start = out.size();
  out.insert(out.end(), type, type + 4);
  out.insert(out.end(), data.begin(), data.end());
  uint32_t crc = crc32Update(0, out.data() + start, out.size() - start);
  pushBe32(out, crc);
}

uint32_t adler32(const uint8_t *data, size_t len) {
  uint32_t a = 1, b = 0;
  for (size_t i = 0; i < len; i++) {
    a = (a + data[i]) % 65521u;
    b = (b + a) % 65521u;
  }
  return (b << 16) | a;
}

/* zlib stream with stored (uncompressed) deflate blocks. */
std::vector<uint8_t> zlibStore(const std::vector<uint8_t> &raw) {
  std::vector<uint8_t> out;
  out.push_back(0x78);
  out.push_back(0x01);
  size_t off = 0;
  if (raw.empty()) {
    out.push_back(0x01);
    out.push_back(0x00);
    out.push_back(0x00);
    out.push_back(0xFF);
    out.push_back(0xFF);
  }
  while (off < raw.size()) {
    size_t chunk = std::min<size_t>(65535, raw.size() - off);
    bool last = off + chunk == raw.size();
    out.push_back(last ? 0x01 : 0x00);
    out.push_back((uint8_t)(chunk & 0xFF));
    out.push_back((uint8_t)((chunk >> 8) & 0xFF));
    uint16_t nlen = (uint16_t)~chunk;
    out.push_back((uint8_t)(nlen & 0xFF));
    out.push_back((uint8_t)((nlen >> 8) & 0xFF));
    out.insert(out.end(), raw.begin() + (long)off, raw.begin() + (long)(off + chunk));
    off += chunk;
  }
  uint32_t ad = adler32(raw.data(), raw.size());
  pushBe32(out, ad);
  return out;
}

bool writeAll(const char *path, const std::vector<uint8_t> &bytes) {
  if (!path || !*path) return false;
  FILE *fp = std::fopen(path, "wb");
  if (!fp) return false;
  bool ok = bytes.empty() || std::fwrite(bytes.data(), 1, bytes.size(), fp) == bytes.size();
  if (std::fclose(fp) != 0) ok = false;
  return ok;
}

} /* namespace */

GraphicImage *graphic_image_new(int width, int height) {
  if (width <= 0 || height <= 0) return nullptr;
  if ((long long)width * (long long)height > kMaxPixels) return nullptr;
  GraphicImage *img = nullptr;
  try {
    img = new GraphicImage();
    img->width = width;
    img->height = height;
    img->pixels.assign((size_t)width * (size_t)height * 4, 0);
  } catch (...) {
    delete img;
    return nullptr;
  }
  return img;
}

void graphic_image_free(GraphicImage *img) { delete img; }

int graphic_width(const GraphicImage *img) { return img ? img->width : 0; }
int graphic_height(const GraphicImage *img) { return img ? img->height : 0; }

void graphic_fill(GraphicImage *img, uint32_t rgba) {
  if (!img) return;
  uint8_t r, g, b, a;
  splitRgba(rgba, &r, &g, &b, &a);
  for (size_t i = 0; i + 3 < img->pixels.size(); i += 4) {
    img->pixels[i + 0] = r;
    img->pixels[i + 1] = g;
    img->pixels[i + 2] = b;
    img->pixels[i + 3] = a;
  }
}

void graphic_pixel(GraphicImage *img, int x, int y, uint32_t rgba) {
  uint8_t r, g, b, a;
  splitRgba(rgba, &r, &g, &b, &a);
  putPixel(img, x, y, r, g, b, a);
}

void graphic_line(GraphicImage *img, int x0, int y0, int x1, int y1, uint32_t rgba) {
  if (!img) return;
  uint8_t r, g, b, a;
  splitRgba(rgba, &r, &g, &b, &a);
  int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    putPixel(img, x0, y0, r, g, b, a);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void graphic_rect(GraphicImage *img, int x, int y, int width, int height, uint32_t rgba,
                  int filled) {
  if (!img || width <= 0 || height <= 0) return;
  uint8_t r, g, b, a;
  splitRgba(rgba, &r, &g, &b, &a);
  int x0 = std::max(x, 0);
  int y0 = std::max(y, 0);
  int x1 = std::min(x + width - 1, img->width - 1);
  int y1 = std::min(y + height - 1, img->height - 1);
  if (x0 > x1 || y0 > y1) return;
  if (filled) {
    for (int yy = y0; yy <= y1; yy++) hline(img, x0, x1, yy, r, g, b, a);
    return;
  }
  hline(img, x0, x1, y, r, g, b, a);
  hline(img, x0, x1, y + height - 1, r, g, b, a);
  for (int yy = y0; yy <= y1; yy++) {
    putPixel(img, x, yy, r, g, b, a);
    putPixel(img, x + width - 1, yy, r, g, b, a);
  }
}

void graphic_circle(GraphicImage *img, int cx, int cy, int radius, uint32_t rgba, int filled) {
  if (!img || radius < 0) return;
  uint8_t r, g, b, a;
  splitRgba(rgba, &r, &g, &b, &a);
  int rr = radius * radius;
  for (int dy = -radius; dy <= radius; dy++) {
    int remain = rr - dy * dy;
    if (remain < 0) continue;
    int dx = (int)std::floor(std::sqrt((double)remain));
    int y = cy + dy;
    if (filled) {
      hline(img, cx - dx, cx + dx, y, r, g, b, a);
    } else {
      putPixel(img, cx - dx, y, r, g, b, a);
      putPixel(img, cx + dx, y, r, g, b, a);
    }
  }
}

int graphic_save_png(const GraphicImage *img, const char *path) {
  if (!img || img->width <= 0 || img->height <= 0) return 0;
  std::vector<uint8_t> raw;
  size_t stride = (size_t)img->width * 4;
  raw.reserve((stride + 1) * (size_t)img->height);
  for (int y = 0; y < img->height; y++) {
    raw.push_back(0); /* filter: none */
    const uint8_t *row = img->pixels.data() + (size_t)y * stride;
    raw.insert(raw.end(), row, row + stride);
  }

  std::vector<uint8_t> out;
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  out.insert(out.end(), sig, sig + 8);

  std::vector<uint8_t> ihdr;
  pushBe32(ihdr, (uint32_t)img->width);
  pushBe32(ihdr, (uint32_t)img->height);
  ihdr.push_back(8); /* bit depth */
  ihdr.push_back(6); /* RGBA */
  ihdr.push_back(0);
  ihdr.push_back(0);
  ihdr.push_back(0);
  pushChunk(out, "IHDR", ihdr);
  pushChunk(out, "IDAT", zlibStore(raw));
  pushChunk(out, "IEND", {});

  return writeAll(path, out) ? 1 : 0;
}

int graphic_save_bmp(const GraphicImage *img, const char *path) {
  if (!img || img->width <= 0 || img->height <= 0) return 0;
  uint32_t rowBytes = ((uint32_t)img->width * 3 + 3) & ~3u;
  uint32_t dataSize = rowBytes * (uint32_t)img->height;
  uint32_t fileSize = 54 + dataSize;
  std::vector<uint8_t> out;
  out.reserve(fileSize);

  out.push_back('B');
  out.push_back('M');
  auto putLe32 = [&out](uint32_t v) {
    out.push_back((uint8_t)(v & 0xFF));
    out.push_back((uint8_t)((v >> 8) & 0xFF));
    out.push_back((uint8_t)((v >> 16) & 0xFF));
    out.push_back((uint8_t)((v >> 24) & 0xFF));
  };
  auto putLe16 = [&out](uint16_t v) {
    out.push_back((uint8_t)(v & 0xFF));
    out.push_back((uint8_t)((v >> 8) & 0xFF));
  };
  putLe32(fileSize);
  putLe32(0);
  putLe32(54);
  putLe32(40);
  putLe32((uint32_t)img->width);
  putLe32((uint32_t)img->height);
  putLe16(1);
  putLe16(24);
  putLe32(0);
  putLe32(dataSize);
  putLe32(2835);
  putLe32(2835);
  putLe32(0);
  putLe32(0);

  std::vector<uint8_t> row(rowBytes, 0);
  for (int y = img->height - 1; y >= 0; y--) {
    const uint8_t *src = img->pixels.data() + (size_t)y * (size_t)img->width * 4;
    for (int x = 0; x < img->width; x++) {
      row[(size_t)x * 3 + 0] = src[(size_t)x * 4 + 2]; /* B */
      row[(size_t)x * 3 + 1] = src[(size_t)x * 4 + 1]; /* G */
      row[(size_t)x * 3 + 2] = src[(size_t)x * 4 + 0]; /* R */
    }
    out.insert(out.end(), row.begin(), row.end());
  }
  return writeAll(path, out) ? 1 : 0;
}
