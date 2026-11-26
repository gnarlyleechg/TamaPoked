#pragma once
#include <stdint.h>

struct PaintStroke { uint16_t first, count; };
struct PaintSegment {
  int16_t x0, y0, x1, y1;
  uint16_t color;
  uint8_t width, tool;
};
