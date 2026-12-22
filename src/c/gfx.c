#include "gfx.h"

static GBitmap *s_fb;
static uint8_t *s_row[H];
static int16_t s_min[H], s_max[H];

int32_t isqrt(int32_t v) {
  if (v <= 0) return 0;
  int32_t r = 0, bit = 1 << 28;
  while (bit > v) bit >>= 2;
  while (bit) {
    if (v >= r + bit) {
      v -= r + bit;
      r = (r >> 1) + bit;
    } else {
      r >>= 1;
    }
    bit >>= 2;
  }
  return r;
}

int rnd(int n) { return n > 0 ? rand() % n : 0; }
int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
int sin_s(int32_t a, int amp) { return sin_lookup(a & 0xFFFF) * amp / TRIG_MAX_RATIO; }
int cos_s(int32_t a, int amp) { return cos_lookup(a & 0xFFFF) * amp / TRIG_MAX_RATIO; }

// ---------------------------------------------------------------------------
// Bitmaps
// ---------------------------------------------------------------------------
void bmp_load(Bmp *b, uint32_t res) {
  bmp_free(b);
  b->bmp = gbitmap_create_with_resource(res);
  if (!b->bmp) return;
  b->data = gbitmap_get_data(b->bmp);
  b->stride = gbitmap_get_bytes_per_row(b->bmp);
  GRect r = gbitmap_get_bounds(b->bmp);
  b->w = r.size.w;
  b->h = r.size.h;
  switch (gbitmap_get_format(b->bmp)) {
    case GBitmapFormat1BitPalette: b->bpp = 1; break;
    case GBitmapFormat2BitPalette: b->bpp = 2; break;
    case GBitmapFormat4BitPalette: b->bpp = 4; break;
    default: b->bpp = 8; break;
  }
  if (b->bpp < 8) {
    GColor *p = gbitmap_get_palette(b->bmp);
    for (int i = 0; i < 1 << b->bpp; i++) b->pal[i] = p[i].argb;
  }
}

void bmp_free(Bmp *b) {
  if (b->bmp) gbitmap_destroy(b->bmp);
  memset(b, 0, sizeof(*b));
}

// ---------------------------------------------------------------------------
// Frame buffer
// ---------------------------------------------------------------------------
bool gfx_begin(GContext *ctx) {
  s_fb = graphics_capture_frame_buffer(ctx);
  if (!s_fb) return false;
  for (int y = 0; y < H; y++) {
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(s_fb, y);
    s_row[y] = r.data;
    s_min[y] = r.min_x;
    s_max[y] = r.max_x;
  }
  return true;
}

void gfx_end(GContext *ctx) {
  graphics_release_frame_buffer(ctx, s_fb);
  s_fb = NULL;
}

void px(int x, int y, col c) {
  if (y >= 0 && y < H && x >= s_min[y] && x <= s_max[y]) s_row[y][x] = c;
}

void hline(int x0, int x1, int y, col c) {
  if (y < 0 || y >= H) return;
  if (x0 < s_min[y]) x0 = s_min[y];
  if (x1 > s_max[y]) x1 = s_max[y];
  if (x1 >= x0) memset(s_row[y] + x0, c, x1 - x0 + 1);
}

void hdither(int x0, int x1, int y, col c) {
  if (y < 0 || y >= H) return;
  if (x0 < s_min[y]) x0 = s_min[y];
  if (x1 > s_max[y]) x1 = s_max[y];
  for (int x = x0 + ((x0 + y) & 1); x <= x1; x += 2) s_row[y][x] = c;
}

void rect(int x, int y, int w, int h, col c) {
  for (int i = 0; i < h; i++) hline(x, x + w - 1, y + i, c);
}

void ell(int cx, int cy, int rx, int ry, col c) {
  if (rx <= 0 || ry <= 0) return;
  for (int y = -ry; y <= ry; y++) {
    int w = isqrt((int32_t)(ry * ry - y * y) * 64) * rx / (ry * 8);
    hline(cx - w, cx + w, cy + y, c);
  }
}

void ell_o(int cx, int cy, int rx, int ry, col c, col outline) {
  ell(cx, cy, rx, ry, outline);
  ell(cx, cy, rx - 2, ry - 2, c);
}

void tri(GPoint a, GPoint b, GPoint c, col color) {
  GPoint t;
  if (b.y < a.y) { t = a; a = b; b = t; }
  if (c.y < a.y) { t = a; a = c; c = t; }
  if (c.y < b.y) { t = b; b = c; c = t; }
  for (int y = a.y; y <= c.y; y++) {
    int xl = c.y == a.y ? a.x : a.x + (c.x - a.x) * (y - a.y) / (c.y - a.y);
    int xr = y < b.y ? a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y)
           : c.y == b.y ? b.x : b.x + (c.x - b.x) * (y - b.y) / (c.y - b.y);
    if (xl > xr) { int s = xl; xl = xr; xr = s; }
    hline(xl, xr, y, color);
  }
}

void line(int x0, int y0, int x1, int y1, int thick, col c) {
  int dx = abs(x1 - x0), dy = abs(y1 - y0), n = dx > dy ? dx : dy;
  for (int i = 0; i <= n; i++) {
    int x = n ? x0 + (x1 - x0) * i / n : x0, y = n ? y0 + (y1 - y0) * i / n : y0;
    rect(x - thick / 2, y - thick / 2, thick, thick, c);
  }
}

// Rows of a 4-bit picture, its left edge at x0.
void bmp_row(const Bmp *b, int by, int x0, int y) {
  if (y < 0 || y >= H || !b->data || b->bpp != 4) return;
  const uint8_t *r = b->data + by * b->stride;
  uint8_t *d = s_row[y];
  int i = s_min[y] - x0, e = s_max[y] - x0;
  if (i < 0) i = 0;
  if (e > b->w - 1) e = b->w - 1;
  d += x0;
  if (i & 1) { d[i] = b->pal[r[i >> 1] & 15]; i++; }
  for (; i < e; i += 2) {
    uint8_t v = r[i >> 1];
    d[i] = b->pal[v >> 4];
    d[i + 1] = b->pal[v & 15];
  }
  if (i == e) d[i] = b->pal[r[i >> 1] >> 4];
}

void darken(int y0, int y1) {
  for (int y = y0 < 0 ? 0 : y0; y < y1 && y < H; y++) {
    uint8_t *d = s_row[y];
    for (int x = s_min[y]; x <= s_max[y]; x++) d[x] = 0xC0 | ((d[x] >> 1) & 0x15);
  }
}

// ---------------------------------------------------------------------------
// The 5x7 letters of a dot-matrix display, one byte per column.
// ---------------------------------------------------------------------------
static const uint8_t FONT[][5] = {
  {0, 0, 0, 0, 0}, {0, 0, 0x5F, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0x23, 0x13, 8, 0x64, 0x62},
  {0, 0, 0, 0, 0}, {0, 5, 3, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0x14, 8, 0x3E, 8, 0x14}, {8, 8, 0x3E, 8, 8},
  {0, 0x50, 0x30, 0, 0}, {8, 8, 8, 8, 8}, {0, 0x60, 0x60, 0, 0}, {0x20, 0x10, 8, 4, 2},
  {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0, 0x42, 0x7F, 0x40, 0}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31},
  {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {1, 0x71, 9, 5, 3},
  {0x36, 0x49, 0x49, 0x49, 0x36}, {6, 0x49, 0x49, 0x29, 0x1E}, {0, 0x36, 0x36, 0, 0}, {0, 0, 0, 0, 0},
  {8, 0x14, 0x22, 0x41, 0}, {0x14, 0x14, 0x14, 0x14, 0x14}, {0, 0x41, 0x22, 0x14, 8}, {2, 1, 0x51, 9, 6}, {0, 0, 0, 0, 0},
  {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x41, 0x41, 0x22, 0x1C},
  {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 9, 9, 9, 1}, {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 8, 8, 8, 0x7F},
  {0, 0x41, 0x7F, 0x41, 0}, {0x20, 0x40, 0x41, 0x3F, 1}, {0x7F, 8, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
  {0x7F, 2, 0x0C, 2, 0x7F}, {0x7F, 4, 8, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 9, 9, 9, 6},
  {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 9, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {1, 1, 0x7F, 1, 1},
  {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 8, 0x14, 0x63},
  {7, 8, 0x70, 8, 7}, {0x61, 0x51, 0x49, 0x45, 0x43},
};

int dots_width(const char *s, int dot) { return (int)strlen(s) * 6 * dot - dot; }

void dots(const char *s, int x, int y, int dot, col c) {
  for (; *s; s++, x += 6 * dot) {
    if (*s < ' ' || *s > 'Z' || x > W || x < -6 * dot) continue;
    for (int i = 0; i < 5; i++) {
      uint8_t v = FONT[*s - ' '][i];
      for (int j = 0; v; j++, v >>= 1) if (v & 1) rect(x + i * dot, y + j * dot, dot, dot, c);
    }
  }
}
void dots_mid(const char *s, int cx, int y, int dot, col c) { dots(s, cx - dots_width(s, dot) / 2, y, dot, c); }
