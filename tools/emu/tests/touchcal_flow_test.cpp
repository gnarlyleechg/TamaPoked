// Touch calibration through the real sketch (A9): the first-start offer, a run
// on a deliberately misaligned panel, accidental-tap rejection, the
// verification screen, KEEP / AGAIN / FACTORY, cancel, persistence across a
// restart, a corrupted record, the BOOT-held recovery, the circular screen
// bounds, and that none of it touches the companion's save or other settings.
// TOUCHCAL_SHOTS=<dir> keeps pictures.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "touchcal.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
uint32_t g_seed = 7; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void setup(); void loop(); void render(); void onTap(int16_t, int16_t);
extern Arduino_Canvas *gfx;
extern Pet pet;
extern TouchCalibration touchCalibration;
extern bool touchCalOpen, touchCalVerify, touchCalAsk, clockOpen;
extern uint8_t touchCalStep;
void touchCalStart(); void touchCalCancel();
void emuSetCaptureTime(uint32_t);
static uint32_t T = 200000;
static int bad = 0;
#define CK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); bad++; } } while (0)
static void shot(const char *name) {
  gfx->frameReady = false; render();
  const char *dir = getenv("TOUCHCAL_SHOTS"); if (!dir) return;
  char path[256]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  if (FILE *f = fopen(path, "wb")) {
    const uint16_t *fb = gfx->buffer(); fprintf(f, "P6\n466 466\n255\n");
    for (int i = 0; i < 466 * 466; i++) { uint16_t c = fb[i];
      fputc(((c >> 11) & 31) * 255 / 31, f); fputc(((c >> 5) & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
  }
}
static void later(uint32_t ms) { T += ms; emuSetCaptureTime(T); }
static void tick(int n) { for (int i = 0; i < n; i++) { later(100); loop(); } }
// the misaligned panel: what the controller reports when the finger is on (x, y)
static CalTouchPoint raw(CalTouchPoint p) { return { (int16_t)(233 + (p.x - 233) * 0.92 + 9), (int16_t)(233 + (p.y - 233) * 1.06 - 7) }; }
static void tapDots(bool consistent) {
  for (int i = 0; i < 5; i++) {
    CalTouchPoint r = raw(TOUCH_TARGETS[i]);
    if (!consistent && i == 4) { r.x += 40; r.y -= 30; }       // a sloppy centre tap
    later(400); onTap(r.x, r.y);
  }
}
static bool sameMap(const TouchCalibration &a, const TouchCalibration &b) {
  return a.left == b.left && a.right == b.right && a.top == b.top && a.bottom == b.bottom;
}

int main() {
  setenv("TOUCHCAL_FIRSTRUN", "1", 1);
  emuSetCaptureTime(T);
  setup(); for (int i = 0; i < 3; i++) loop();
  const TouchCalibration factory;
  CK(touchCalAsk && pet.awaitingStarter(), "first start with no calibration: the touch check is offered");
  CK(sameMap(touchCalibration, factory), "until then the factory mapping is in use");
  shot("01_offer");

  // CHECK -> the five dots
  onTap(160, 310);
  CK(touchCalOpen && touchCalStep == 0, "CHECK starts the dots");
  shot("02_dot1");
  CalTouchPoint r0 = raw(TOUCH_TARGETS[0]);
  later(400); onTap(r0.x, r0.y);
  onTap(r0.x, r0.y);                                   // the same finger bouncing
  CK(touchCalStep == 1, "a bounce right after a tap is not taken as the next dot");
  onTap(5, 5);                                         // nowhere near the next dot
  CK(touchCalStep == 1, "a tap far from the dot is ignored");
  for (int i = 1; i < 5; i++) { const CalTouchPoint r = raw(TOUCH_TARGETS[i]); later(400); onTap(r.x, r.y); if (i == 2) shot("03_dot3"); }
  CK(touchCalVerify && !touchCalOpen, "five good taps open the verification screen");
  {
    Preferences p; p.begin("tkids", true);
    CK(!p.isKey("touchcal"), "nothing is saved before KEEP");
  }
  bool accurate = true;
  for (const CalTouchPoint &t : TOUCH_TARGETS) {
    const CalTouchPoint c = touchCalibration.correct(raw(t));
    if (abs(c.x - t.x) > 3 || abs(c.y - t.y) > 3) accurate = false;
  }
  CK(accurate, "the new mapping puts every target back within 3 px of where the finger was");
  onTap(233, 233); onTap(160, 180); onTap(320, 200);
  shot("04_verify");

  // KEEP saves; a restart restores it; the offer is not repeated
  if (pet.awaitingStarter()) pet.chooseStarter(4);
  pet.coins = 123; pet.saveNow();
  onTap(125, 339);
  CK(!touchCalVerify, "KEEP closes the check");
  const TouchCalibration kept = touchCalibration;
  {
    Preferences p; p.begin("tkids", true);
    CK(p.isKey("touchcal") && p.isKey("tcask"), "KEEP saves the calibration (and that the offer was answered)");
  }
  setup(); for (int i = 0; i < 3; i++) loop();
  CK(sameMap(touchCalibration, kept), "after a restart the saved calibration is restored");
  CK(!touchCalAsk, "and the first-start offer is not shown again");
  CK(pet.coins == 123, "the companion's save is untouched by calibration");

  // circular screen bounds: corrections stay on the glass
  bool inside = true;
  const CalTouchPoint edges[] = { {0, 0}, {465, 465}, {0, 465}, {465, 0}, {233, 0}, {0, 233} };
  for (const CalTouchPoint e : edges) { const CalTouchPoint c = touchCalibration.correct(e); if (c.x < 0 || c.x > 465 || c.y < 0 || c.y > 465) inside = false; }
  for (const CalTouchPoint &t : TOUCH_TARGETS) { const int dx = t.x - 233, dy = t.y - 233; if (dx * dx + dy * dy > 200 * 200) inside = false; }
  CK(inside, "every target sits well inside the round glass and corrected points stay on screen");

  // cancel (BOOT) keeps the saved mapping, mid-run
  touchCalStart(); { const CalTouchPoint r = raw(TOUCH_TARGETS[0]); later(400); onTap(r.x, r.y); }
  touchCalCancel();
  CK(!touchCalOpen && sameMap(touchCalibration, kept), "cancelling part-way keeps the previous calibration");

  // an inconsistent run is rejected and the dots start again
  touchCalStart(); tapDots(false);
  CK(touchCalOpen && touchCalStep == 0, "inconsistent taps are rejected: the dots start again");
  shot("05_retry");
  touchCalCancel();
  CK(sameMap(touchCalibration, kept), "and a rejected run changes nothing");

  // from Settings: CALIBRATE, a good run, then FACTORY
  clockOpen = true; render();
  onTap(180, 364);
  CK(touchCalOpen, "Settings > CALIBRATE starts the check at any time");
  tapDots(true);
  CK(touchCalVerify, "a good run reaches verification");
  onTap(341, 339);                                     // FACTORY
  CK(!touchCalVerify && sameMap(touchCalibration, factory), "FACTORY restores the factory mapping");
  {
    Preferences p; p.begin("tkids", true);
    CK(!p.isKey("touchcal"), "and removes the stored calibration");
  }
  clockOpen = true; shot("06_settings_toast"); clockOpen = false;

  // a corrupted record is ignored safely
  { Preferences p; p.begin("tkids", false); const uint8_t junk[3] = { 1, 2, 3 }; p.putBytes("touchcal", junk, 3); }
  setup(); for (int i = 0; i < 3; i++) loop();
  CK(sameMap(touchCalibration, factory), "a corrupted calibration record falls back to factory mapping");
  { Preferences p; p.begin("tkids", false); TouchCalibration silly{300, 310, 300, 310}; p.putBytes("touchcal", &silly, sizeof silly); }
  setup(); for (int i = 0; i < 3; i++) loop();
  CK(sameMap(touchCalibration, factory), "an implausible stored calibration is refused too");

  // recovery: hold BOOT for 5 seconds anywhere -> factory mapping
  touchCalStart(); tapDots(true); onTap(125, 339);     // keep a real calibration first
  CK(!sameMap(touchCalibration, factory), "(setup) a calibration is in use");
  emuBootDown() = true; for (int i = 0; i < 56; i++) { later(100); loop(); }
  emuBootDown() = false; tick(3);
  CK(sameMap(touchCalibration, factory), "holding BOOT for 5 seconds restores factory touch (recovery)");
  { Preferences p; p.begin("tkids", true); CK(p.getUChar("bright", 4) >= 1, "other settings (brightness) survive"); }

  printf(bad ? "FAILED\n" : "ALL PASS\n");
  return bad ? 1 : 0;
}
