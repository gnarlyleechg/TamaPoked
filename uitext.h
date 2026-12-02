// Smooth text for the whole game. The canvas below replaces the classic blocky
// 5x7 glyphs with anti-aliased ones (uifont.h) for text sizes 2..7, on the same
// 6x8 grid: every existing setCursor/strlen*6*size layout stays exactly where it
// was, it just reads better. Size 1 keeps the crisp pixel font (a smoothed font
// that small is mush). Pixels are blended straight into the RGB565 framebuffer,
// the same way the premium artwork is drawn.
#pragma once
#include <Arduino_GFX_Library.h>
#include "uifont.h"

class UiCanvas : public Arduino_Canvas {
public:
  using Arduino_Canvas::Arduino_Canvas;
  bool smoothText = true;   // tests can switch back to compare

  size_t write(uint8_t c) override {
    const uint8_t s = textsize_x;
    if (!smoothText || s < 2 || s > 7 || c < 32 || c > 126) return Arduino_Canvas::write(c);
    if (c != ' ') glyph(UI_FONT[s].g[c - 32], UI_FONT[s].data, cursor_x + 3 * s, cursor_y, textcolor);
    cursor_x += 6 * s;
    return 1;
  }

  static inline uint16_t blend565(uint16_t bg, uint16_t fg, uint8_t a /*0..15*/) {
    const uint32_t ia = 15 - a;
    const uint32_t r = (((fg >> 11) & 31) * a + ((bg >> 11) & 31) * ia) / 15;
    const uint32_t g = (((fg >> 5) & 63) * a + ((bg >> 5) & 63) * ia) / 15;
    const uint32_t b = ((fg & 31) * a + (bg & 31) * ia) / 15;
    return (uint16_t)((r << 11) | (g << 5) | b);
  }

private:
  void glyph(const UiGlyph &g, const uint8_t *data, int cx, int y0, uint16_t col) {
    if (!g.w) return;
    uint16_t *fb = getFramebuffer();
    const int W = width(), H = height();
    const uint8_t *p = data + g.off;
    const int rowBytes = (g.w + 1) / 2;
    for (int j = 0; j < g.h; j++) {
      const int y = y0 + g.y + j;
      if (y < 0 || y >= H) continue;
      uint16_t *row = fb + (size_t)y * W;
      const uint8_t *src = p + j * rowBytes;
      for (int i = 0; i < g.w; i++) {
        const int x = cx + g.x + i;
        if (x < 0 || x >= W) continue;
        const uint8_t a = (i & 1) ? (src[i >> 1] & 15) : (src[i >> 1] >> 4);
        if (!a) continue;
        row[x] = (a == 15) ? col : blend565(row[x], col, a);
      }
    }
  }
};
