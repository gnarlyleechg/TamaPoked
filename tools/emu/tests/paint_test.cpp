#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

uint32_t g_seed = 7;
FakeSerial Serial;
FakeESP ESP;
FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0;
volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }

void setup();
void loop();
extern Arduino_Canvas *gfx;
extern Pet pet;
extern bool menuOpen, paintOpen, screenOff, sdReady;

void onTap(int16_t, int16_t);
void onSwipe(int);
void onSwipeV(int);
void paintLoadAtEntry();
void renderPaint();
void paintTouch(int16_t x, int16_t y, bool pressed, bool wasPressed);

static int failures = 0;
#define CHECK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); failures++; } } while (0)

static uint16_t rgb565(uint32_t hex) {
  const uint8_t r = (hex >> 16) & 255, g = (hex >> 8) & 255, b = hex & 255;
  return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}
static const uint32_t COLORS[22] = {
  0xef5b89, 0xff884d, 0xffd45a, 0x58bf82, 0x35b7b1, 0x4d93e6,
  0x9064d7, 0xd56bb8, 0x433649, 0xffffff, 0xffd1dc, 0xe83e5b,
  0xffb38a, 0xe2a400, 0xa6d84a, 0x28724b, 0x83d8ff, 0x254c8c,
  0xb69aff, 0x8b5a3c, 0xa6a1ad, 0x19151f
};
static uint16_t pixel(int x, int y) { return gfx->buffer()[y * 466 + x]; }
static bool exists(const char *p) { FILE *f = fopen(p, "rb"); if (!f) return false; fclose(f); return true; }
static void tap(int x, int y) {
  paintTouch((int16_t)x, (int16_t)y, true, false);
  paintTouch((int16_t)x, (int16_t)y, false, true);
}
static void drawStroke(int x0, int y0, int x1, int y1) {
  paintTouch(x0, y0, true, false);
  const int steps = 8;
  for (int i = 1; i <= steps; ++i)
    paintTouch(x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps, true, true);
  paintTouch(x1, y1, false, true);
}
static void pump(int n) {
  for (int i = 0; i < n; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    loop();
  }
}
static void hardwareTap(int x, int y) {
  g_touchX = x; g_touchY = y; g_touchDown = true; emuFireInterrupt(); pump(5);
  g_touchDown = false; emuFireInterrupt(); pump(3);
}
static void prepareGame() {
  setup();
  if (pet.awaitingStarter()) pet.chooseStarter(4);
  if (pet.isEgg()) pet.dbgHatchAs(25, false);
  while (pet.hasLearnOffer()) pet.declineLearn();
  pet.ceremony = 0;
  pet.sleeping = false;
}
static void enterPaint() {
  menuOpen = true;
  onTap(306, 254);  // Paint is menu item 7 in the last row of the expanded grid.
}
static NvsStore snapshotNvs() { return nvs(); }

static int runSave() {
  prepareGame();
  enterPaint();
  CHECK(paintOpen && !menuOpen, "Paint opens from the existing game menu");
  renderPaint();
  CHECK(gfx->frameReady, "Paint screen renders and flushes");
  const uint16_t centerBefore = pixel(233, 220);
  screenOff = true;
  pet.setScreenOff(true);
  hardwareTap(233, 220);
  renderPaint();
  CHECK(!screenOff && pixel(233, 220) == centerBefore, "the first touch after sleep only wakes the screen");
  const uint8_t joyBefore = pet.joy;
  hardwareTap(180, 220);
  CHECK(pet.joy == joyBefore, "drawing inside the pet zone does not trigger pet care");
  const uint16_t ringBefore = pixel(400, 220);
  drawStroke(400, 220, 400, 220);
  renderPaint();
  CHECK(pixel(400, 220) == ringBefore, "the circular canvas rejects touches outside its edge");

  // A fast sample can move from inside the circle to outside in one frame.
  // The last valid point must be clipped to the circular boundary.
  const uint16_t outsideBefore = pixel(394, 228);
  paintTouch(390, 228, true, false);
  paintTouch(410, 228, true, true);
  paintTouch(410, 228, false, true);
  renderPaint();
  CHECK(pixel(393, 228) == rgb565(0xef5b89), "a fast stroke ending outside reaches the circle edge");
  CHECK(pixel(394, 228) == outsideBefore, "a clipped fast stroke does not bleed outside the circle");

  // The V4 quick palette is 6 columns by 4 rows; verify all supplied colors
  // by their rendered center pixels before choosing the final black swatch.
  tap(233, 50);
  renderPaint();
  bool colorsOk = true;
  for (int i = 0; i < 22; ++i) {
    const int x = 94 + (i % 6) * 56, y = 144 + (i / 6) * 42;
    if (pixel(x, y) != rgb565(COLORS[i])) colorsOk = false;
  }
  CHECK(colorsOk, "the quick palette displays all 22 approved colors in order");
  tap(94 + (21 % 6) * 56, 144 + (21 / 6) * 42);
  drawStroke(220, 220, 250, 220);
  renderPaint();
  CHECK(pixel(233, 220) == rgb565(0x19151f), "a stroke uses the selected palette color");

  const NvsStore before = snapshotNvs();
  onSwipe(1);
  onSwipeV(1);
  CHECK(paintOpen, "swipes cannot bypass Paint controls or its Home confirmation");
  tap(282, 417);  // Undo.
  renderPaint();
  CHECK(pixel(233, 220) == RGB565_WHITE, "Undo removes the last complete stroke");

  // A slow touchscreen can still deliver sparse samples during a long drag.
  // Every pixel along the single long segment should be filled continuously.
  paintTouch(90, 220, true, false);
  paintTouch(376, 220, true, true);
  paintTouch(376, 220, false, true);
  renderPaint();
  bool longStrokeContinuous = true;
  for (int x = 96; x <= 370; x += 6)
    if (pixel(x, 220) != rgb565(0x19151f)) longStrokeContinuous = false;
  CHECK(longStrokeContinuous, "a long fast stroke renders continuously between sparse touch samples");
  CHECK(pixel(394, 228) == outsideBefore, "long strokes remain clipped to the circular canvas boundary");
  tap(282, 417);  // Undo the coverage stroke before saving the review example.
  renderPaint();
  CHECK(pixel(233, 220) == RGB565_WHITE, "Undo removes the complete long stroke");

  drawStroke(220, 220, 250, 220);
  renderPaint();
  sdReady = false;
  tap(382, 373);  // Save.
  CHECK(!exists("pawpaint.bin"), "Save without SD does not create a partial file");
  sdReady = true;
  tap(382, 373);
  CHECK(exists("pawpaint.bin"), "Save writes the separate Paint file");

  tap(333, 398);  // Clear, first warning.
  renderPaint();
  CHECK(paintOpen && exists("pawpaint.bin"), "the first Clear confirmation preserves the saved picture");
  tap(174, 296);  // Cancel.
  renderPaint();
  CHECK(paintOpen && exists("pawpaint.bin") && pixel(233, 220) == rgb565(0x19151f), "Cancel keeps the drawing and saved file");
  tap(333, 398);
  tap(292, 296);  // Continue to final clear decision.
  CHECK(paintOpen && exists("pawpaint.bin"), "Continue asks again before deletion");
  tap(174, 296);  // Keep it.
  renderPaint();
  CHECK(paintOpen && exists("pawpaint.bin") && pixel(233, 220) == rgb565(0x19151f), "Keep It preserves the saved picture");
  tap(333, 398);
  tap(292, 296);
  tap(292, 296);  // Clear Now.
  renderPaint();
  CHECK(paintOpen && !exists("pawpaint.bin") && pixel(233, 220) == RGB565_WHITE, "Clear Now deletes only after both confirmations");

  // Save a known black mark for the fresh-process reload/corruption phases.
  drawStroke(220, 220, 250, 220);
  tap(382, 373);
  renderPaint();
  CHECK(exists("pawpaint.bin"), "the final drawing is saved for reload verification");
  CHECK(snapshotNvs() == before, "Paint drawing, save, undo and clear leave pet NVS unchanged");

  tap(88, 90);  // Home opens a confirmation.
  CHECK(paintOpen, "Home opens a confirmation instead of exiting");
  tap(174, 296);  // Stay.
  renderPaint();
  CHECK(paintOpen && pixel(233, 220) == rgb565(0x19151f), "Stay returns to the drawing");
  tap(88, 90);
  tap(292, 296);  // Exit.
  CHECK(!paintOpen, "Exit returns to the existing game");
  return failures ? 1 : 0;
}

static int runReload() {
  prepareGame();
  const NvsStore before = snapshotNvs();
  paintOpen = true;
  paintLoadAtEntry();
  renderPaint();
  CHECK(gfx->frameReady, "Paint renders after a fresh process starts");
  CHECK(pixel(233, 220) == rgb565(0x19151f), "saved strokes reload from pawpaint.bin");
  CHECK(snapshotNvs() == before, "loading Paint leaves pet NVS unchanged");
  FILE *f = fopen("pawpaint.bin", "wb");
  const uint8_t partial[] = {'P','A','W','1',1,1,0,1,0,0,0};
  if (f) { fwrite(partial, 1, sizeof(partial), f); fclose(f); }
  CHECK(f != nullptr, "the corruption phase receives a deliberately truncated save");
  return failures ? 1 : 0;
}

static int runCorrupt() {
  prepareGame();
  const NvsStore before = snapshotNvs();
  paintOpen = true;
  paintLoadAtEntry();
  renderPaint();
  CHECK(gfx->frameReady, "Paint recovers to a renderable blank canvas");
  CHECK(pixel(233, 220) == RGB565_WHITE, "truncated Paint data is rejected without drawing partial strokes");
  CHECK(snapshotNvs() == before, "corrupt Paint data cannot alter pet NVS");
  return failures ? 1 : 0;
}

int main(int argc, char **argv) {
  const char *phase = argc > 1 ? argv[1] : "save";
  if (!strcmp(phase, "save")) return runSave();
  if (!strcmp(phase, "reload")) return runReload();
  if (!strcmp(phase, "corrupt")) return runCorrupt();
  fprintf(stderr, "usage: paint_test [save|reload|corrupt]\n");
  return 2;
}
