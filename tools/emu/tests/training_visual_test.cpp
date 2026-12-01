// The three training games, played for a few seconds through the real sketch:
// each opens, renders, accepts taps and finishes. TRAIN_SHOTS=<dir> keeps a
// few pictures of each for review.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include <cstdio>
#include <cstdlib>
uint32_t g_seed = 7; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void setup(); void loop(); void render(); void onTap(int16_t, int16_t);
void startGame(); void startSack(); void startSpeedGame(); void sackTap();
extern Arduino_Canvas *gfx;
extern Pet pet;
extern bool gameOpen, sackOpen, spdOpen;
void emuSetSpriteDir(const char *);
void emuSetCaptureTime(uint32_t);
static uint32_t T = 400000;
static int bad = 0;
#define CK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); bad++; } } while (0)
static void shot(const char *name) {
  gfx->frameReady = false; render();
  const char *dir = getenv("TRAIN_SHOTS");
  if (!dir) return;
  char path[256]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  if (FILE *f = fopen(path, "wb")) {
    const uint16_t *fb = gfx->buffer(); fprintf(f, "P6\n466 466\n255\n");
    for (int i = 0; i < 466 * 466; i++) { uint16_t c = fb[i];
      fputc(((c >> 11) & 31) * 255 / 31, f); fputc(((c >> 5) & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
  }
}
static void tick(int n, int ms = 100) { for (int i = 0; i < n; i++) { T += ms; emuSetCaptureTime(T); loop(); } }

int main() {
  emuSetSpriteDir(SPRITE_DIR); emuSetCaptureTime(T);
  setup(); for (int i = 0; i < 4; i++) loop();
  if (pet.awaitingStarter()) pet.chooseStarter(4);
  pet.dbgHatchAs(7, false); while (pet.hasLearnOffer()) pet.declineLearn();
  pet.ceremony = 0; pet.sleeping = false; pet.newMedal = 0;
  tick(6);
  startGame(); CK(gameOpen, "the ball game opens"); tick(3); shot("01_ball_start");
  for (int k = 0; k < 20; k++) { onTap(233, 240); tick(2); }
  shot("02_ball_play"); tick(200); shot("03_ball_end");
  for (int k = 0; k < 4 && gameOpen; k++) { onTap(233, 400); tick(10); }
  startSack(); CK(sackOpen, "the punching bag opens"); tick(3); shot("04_sack_start");
  for (int k = 0; k < 25; k++) { sackTap(); tick(1); }
  shot("05_sack_play"); tick(200); shot("06_sack_end");
  for (int k = 0; k < 4 && sackOpen; k++) { onTap(233, 400); tick(10); }
  startSpeedGame(); CK(spdOpen, "the reaction game opens"); tick(3); shot("07_speed_start");
  for (int k = 0; k < 15; k++) { onTap(233, 233); tick(3); }
  shot("08_speed_play"); tick(250); shot("09_speed_end");
  printf(bad ? "FAILED\n" : "ALL PASS\n");
  return bad ? 1 : 0;
}
