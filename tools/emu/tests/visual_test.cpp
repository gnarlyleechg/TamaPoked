#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "pet.h"
#include "species.h"
#include <cstdio>

uint32_t g_seed = 7;
FakeSerial Serial;
FakeESP ESP;
FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0;
volatile bool g_touchDown = false;

void setup();
void render();
extern Arduino_Canvas *gfx;
extern Pet pet;
extern bool gymOpen, gymHard, galleryOpen, galleryPick, galleryDirty;
extern uint8_t gymPage, gymRegion, galleryPage, galleryRegion;

void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }

static unsigned countColor(int left, int top, int right, int bottom, uint16_t color) {
  const uint16_t *pixels = gfx->buffer();
  unsigned count = 0;
  for (int y = top; y < bottom; ++y)
    for (int x = left; x < right; ++x)
      if (pixels[(size_t)y * 466 + x] == color) ++count;
  return count;
}

int main() {
  setup();
  for (int i = 0; i < 4; ++i) render();
  if (pet.awaitingStarter()) pet.chooseStarter(4);
  if (pet.isEgg()) pet.dbgHatchAs(4, false);
  pet.ceremony = CER_NONE;
  while (pet.hasLearnOffer()) pet.declineLearn();

  gymOpen = true;
  gymHard = false;
  gymPage = 0;
  gymRegion = 0;
  render();
  const unsigned lockedLabel = countColor(82, 186, 132, 201, UI_TEXT_MUTED);
  const unsigned lockedLevel = countColor(328, 186, 386, 201, UI_TEXT_MUTED);
  if (!lockedLabel || !lockedLevel) {
    printf("FAIL  gym secondary labels use the approved readable muted color (label=%u level=%u)\n",
           lockedLabel, lockedLevel);
    return 1;
  }
  puts("PASS  Gym locked subtitle and level use readable muted text");

  gymOpen = false;
  galleryOpen = true;
  galleryPick = false;
  galleryDirty = true;
  galleryRegion = 0;
  galleryPage = 0;
  render();
  const unsigned pageLabel = countColor(198, 425, 268, 445, UI_TEXT_MUTED);
  if (!pageLabel) {
    puts("FAIL  Pokédex page count uses the approved readable muted color");
    return 1;
  }
  puts("PASS  Pokédex page count uses readable muted text");
  return 0;
}
