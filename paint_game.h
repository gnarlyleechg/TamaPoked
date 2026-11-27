#pragma once
#include <stdint.h>

extern bool paintOpen;
void paintLoadAtEntry();
void renderPaint();
void paintTouch(int16_t x, int16_t y, bool pressed, bool wasPressed);
void paintTap(int16_t x, int16_t y);
