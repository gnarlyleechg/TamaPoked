// A failed pet NVS write must remain pending and retry after a bounded delay.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include <cstdio>

uint32_t g_seed = 9;
FakeSerial Serial;
FakeESP ESP;
FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0;
volatile bool g_touchDown = false;
bool wasPressed = false;
static uint32_t g_ms = 0;
uint32_t millis() { return g_ms; }
void FakeESP::restart() {}
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void sfxPlay(uint8_t) {}

static int failures = 0;
static void check(bool ok, const char *message) {
  printf("%s  %s\n", ok ? "PASS" : "FAIL", message);
  if (!ok) failures++;
}

int main() {
  nvs().clear();
  nvsFailNextWriteTo("init");
  Pet firstBoot;
  firstBoot.begin();
  auto init = nvs().find("init");
  check(init != nvs().end() && init->second.size() == 1 && init->second[0] == 1,
        "first-run initialization is saved even if its first marker write fails");

  nvs().clear();
  Pet pet;
  pet.begin();
  const uint8_t savedFullness = pet.fullness;
  pet.fullness = 17;

  nvsFailNextWriteTo("full");
  pet.saveNow();
  check(pet.savePending(), "a failed NVS field write keeps the pet save pending");
  check(nvs().at("full")[0] == savedFullness,
        "the injected field failure leaves the previous value intact");

  pet.flushSave();
  check(nvs().at("full")[0] == savedFullness,
        "retries are throttled instead of writing every display frame");

  g_ms += 60000;
  pet.flushSave();
  check(!pet.savePending(), "the pending save clears after a successful retry");

  Pet restored;
  restored.begin();
  check(restored.fullness == 17, "the retry persists the updated value for reload");

  printf("%s\n", failures ? "FAILURES" : "all good");
  return failures ? 1 : 0;
}
