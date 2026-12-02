// Care balance, measured on the REAL rules (pet.cpp), deterministically: every
// scenario runs a fixed set of seeds through Pet::update minute by minute with
// the RTC hour driven by the simulation. Prints medians and percentiles; checks
// the A9 targets and that nothing about neglect is permanent.
//
// Model of a "minute": the device is powered (USB), the sketch would refresh
// lastSeenEpoch from the RTC -- the simulation does that itself. Powered-off
// absence uses Pet::syncClock, the same catch-up the boot path uses.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "dex.h"
#include <cstdio>
#include <vector>
#include <algorithm>
uint32_t g_seed = 1; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false; bool wasPressed = false;
static uint32_t g_ms = 1000;
uint32_t millis() { return g_ms; }
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void sfxPlay(uint8_t) {}
static int bad = 0;
#define CK(c, m) do { if (c) printf("PASS  %s\n", m); else { printf("FAIL  %s\n", m); bad++; } } while (0)

static const uint32_t DAY0 = 1767225600UL;   // 2026-01-01 00:00 (a Thursday)
static const int RUNS = 400;

struct Sim {
  Pet p;
  uint32_t epoch = 0;
  void start(uint32_t seed, int16_t dex, uint32_t atEpoch) {
    g_seed = seed * 2654435761u + 17;
    p.begin(); p.dbgHatchAs(dex, false);
    while (p.hasLearnOffer()) p.declineLearn();
    p.fullness = p.joy = p.energy = p.hygiene = 100; p.poops = 0; p.careMistakes = 0;
    p.sleeping = false; p.weight = 0;
    epoch = atEpoch; p.lastSeenEpoch = epoch; p.setScreenOff(false);
  }
  int hour() const { return (int)((epoch / 3600) % 24); }
  void minute() { g_ms += 60000; epoch += 60; p.lastSeenEpoch = epoch; p.update(g_ms); }
  void minutes(int n) { for (int i = 0; i < n; i++) minute(); }
  // a child who checks in and keeps tapping until the companion is content:
  // naps it when tired (sleep restores energy), feeds it full, washes it, plays
  void care() {
    if (p.sleeping) return;
    if (p.energy < 60) { p.toggleLight(); minutes(12); p.toggleLight(); }
    for (int k = 0; k < 4 && p.fullness < 85; k++) p.feedBerry(0);
    if (p.poops || p.hygiene < 70) p.clean();
    for (int k = 0; k < 4 && p.joy < 85; k++) p.play();
  }
};

struct Stat { std::vector<int> v; void add(int x) { v.push_back(x); }
  int q(double f) { std::sort(v.begin(), v.end()); return v.empty() ? -1 : v[(size_t)(f * (v.size() - 1))]; }
  void print(const char *name, const char *unit) { printf("      %-46s median %4d  p10 %4d  p90 %4d %s\n", name, q(.5), q(.1), q(.9), unit); } };

int main() {
  printf("      (rules: poop %d%%/min while fed, hygiene -1/%d min, -1 per dropping /%d min; %d seeds per scenario)\n",
         POOP_PCT, HYG_BASE_MIN, HYG_MESS_MIN, RUNS);

  // 1. no care at all, awake, by day (screen on) -- minutes until each need turns red (< 25)
  Stat hyg, full, joy, ene, first;
  for (int s = 0; s < RUNS; s++) {
    Sim m; m.start(s, 4, DAY0 + 8 * 3600);
    int th = -1, tf = -1, tj = -1, te = -1;
    for (int t = 1; t <= 600 && (th < 0 || tf < 0 || tj < 0 || te < 0); t++) {
      m.minute();
      if (th < 0 && m.p.hygiene < 25) th = t;
      if (tf < 0 && m.p.fullness < 25) tf = t;
      if (tj < 0 && m.p.joy < 25) tj = t;
      if (te < 0 && m.p.energy < 25) te = t;
    }
    hyg.add(th); full.add(tf); joy.add(tj); ene.add(te); first.add(std::min(std::min(th, tf), std::min(tj, te)));
  }
  printf("== 1. no care, awake by day: minutes until red\n");
  hyg.print("hygiene", "min"); full.print("hunger (fullness)", "min"); joy.print("joy", "min"); ene.print("energy", "min");
  first.print("first need to turn red", "min");
  const int hygMed = hyg.q(.5), fullMed = full.q(.5);
  CK(hygMed >= 55 && hygMed <= 95, "hygiene turns red after a median of about 60-90 minutes with no care");
  CK(hygMed >= fullMed - 20, "cleaning is no longer the most demanding need (hygiene lasts about as long as hunger)");

  // 2. normal active play: a child checks every 30-60 min from 07:00 to 21:00, lights out at 21:00
  Stat redShare, mistakesDay, careActs;
  for (int s = 0; s < RUNS / 4; s++) {
    Sim m; m.start(s, 4, DAY0 + 7 * 3600);
    int awake = 0, red = 0, acts = 0;
    for (int day = 0; day < 3; day++) {
      while (m.hour() < 21) {
        m.care(); acts++;
        const int gap = 30 + (int)random(31);
        for (int i = 0; i < gap && m.hour() < 21; i++) { m.minute(); if (!m.p.sleeping) { awake++; if (m.p.lowestStat() < 25) red++; } }
      }
      m.p.toggleLight(); while (m.hour() != 7) m.minute(); m.p.toggleLight();
    }
    redShare.add(awake ? red * 1000 / awake : 0); mistakesDay.add(m.p.careMistakes); careActs.add(acts / 3);
  }
  printf("== 2. normal active play (check-ins every 30-60 min, 07:00-21:00, bed at 21:00; 3 days)\n");
  redShare.print("share of awake time with any need red", "per mille"); careActs.print("check-ins per day", "");
  mistakesDay.print("care mistakes after 3 days", "");
  CK(mistakesDay.q(.5) == 0 && mistakesDay.q(.9) <= 1, "normal attentive play is (almost) never counted as neglect");

  // 3-6. absences, starting from a well-cared-for state
  struct Away { const char *name; int startHour; int minutes; bool natural; };
  const Away AWAYS[] = {
    { "3. several hours without interaction (10:00, 4 h, screen off)", 10, 240, false },
    { "4. overnight absence (21:00 -> 07:00, screen off, auto-sleep from midnight)", 21, 600, false },
    { "4b. natural sleep (lights out by the player 21:00 -> 07:00)", 21, 600, true },
    { "5. school day (07:45 -> 15:30, screen off)", 7, 465, false },
    { "6. weekend away, device left on (Fri 17:00, 48 h, screen off)", 17, 2880, false },
  };
  int weekendMistakes = 0;
  for (const Away &a : AWAYS) {
    Stat endLow, endHyg, endFull, mis, recover;
    for (int s = 0; s < RUNS / 4; s++) {
      Sim m; m.start(s, 4, DAY0 + a.startHour * 3600 + (a.startHour == 7 ? 45 * 60 : 0));
      if (a.natural) m.p.toggleLight(); else m.p.setScreenOff(true);
      m.minutes(a.minutes);
      if (a.natural) m.p.toggleLight(); else m.p.setScreenOff(false);
      endLow.add(m.p.lowestStat()); endHyg.add(m.p.hygiene); endFull.add(m.p.fullness); mis.add(m.p.careMistakes);
      int t = 0; while (m.p.lowestStat() < 40 && t < 240) { m.care(); m.minutes(5); t += 5; }   // coming back
      recover.add(t);
    }
    printf("== %s\n", a.name);
    endLow.print("lowest need on return", "/100"); endHyg.print("hygiene on return", "/100"); endFull.print("fullness on return", "/100");
    mis.print("care mistakes counted", ""); recover.print("minutes of care until every need >= 40", "min");
    if (a.minutes == 2880) weekendMistakes = mis.q(.5);
    if (a.natural) CK(mis.q(.9) == 0, "a night's sleep put to bed by the player is never neglect");
    else CK(mis.q(.9) == 0 && endLow.q(.1) >= AWAY_FLOOR, "time away with the screen off stops at a floor and is never counted as neglect");
  }

  // 6b. weekend away, device switched off: the boot catch-up (floors, no mistakes)
  {
    Sim m; m.start(0, 4, DAY0 + 17 * 3600);
    m.p.setClock(m.epoch); m.p.flushSave();
    m.p.syncClock(m.epoch + 48 * 3600);
    printf("== 6b. weekend away, device switched off (48 h, boot catch-up)\n");
    printf("      on return: fullness %u joy %u energy %u hygiene %u droppings %u, mistakes %u\n",
           m.p.fullness, m.p.joy, m.p.energy, m.p.hygiene, m.p.poops, m.p.careMistakes);
    CK(m.p.careMistakes == 0 && m.p.lowestStat() >= 15, "time switched off is never neglect, and needs stop at a floor");
  }

  // 7-9. back after the worst case (weekend, device on): recovery, mistakes forgiven, evolution
  Stat recoverAll, forgiven, evoHours;
  for (int s = 0; s < RUNS / 4; s++) {
    Sim m; m.start(s, 4, DAY0 + 17 * 3600);
    m.p.ageMinutes = (uint32_t)(16 - 1) * MINUTES_PER_LEVEL;     // Charmander at its evolution level
    m.minutes(2880);                           // screen left on, nobody there
    const uint8_t mistakes = m.p.careMistakes;
    if (s == 0) weekendMistakes = mistakes;
    int t = 0, tAll = -1, tForgive = -1, tEvo = -1;
    while (t < 48 * 60 && (tAll < 0 || tForgive < 0 || tEvo < 0)) {
      if (m.hour() >= 21 || m.hour() < 7) { m.p.toggleLight(); while (m.hour() != 7) { m.minute(); t++; } m.p.toggleLight(); }
      m.care(); m.minutes(30); t += 30;
      if (tAll < 0 && m.p.lowestStat() >= 40) tAll = t;
      if (tForgive < 0 && m.p.careMistakes == 0) tForgive = t;
      if (tEvo < 0 && m.p.canEvolveNow()) tEvo = t;
    }
    recoverAll.add(tAll); forgiven.add(tForgive < 0 ? 9999 : tForgive / 60); evoHours.add(tEvo < 0 ? 9999 : tEvo / 60);
    (void)mistakes;
  }
  // 7-9 use the worst case that remains: a day of no care with the screen ON (left on a table, ignored)
  printf("== 7-9. after a weekend of no care with the screen ON: recovery, forgiveness, evolution (Charmander at Lv16)\n");
  printf("      care mistakes counted during the weekend: median %d\n", weekendMistakes);
  recoverAll.print("7. minutes of care until every need >= 40", "min");
  forgiven.print("8. hours of good care until every mistake is forgiven", "h");
  evoHours.print("9. hours until it can evolve again", "h");
  CK(evoHours.q(.9) < 9999, "evolution is always reachable again after neglect (nothing permanent)");
  // forgiveness needs awake hours of good care (one mistake per hour); with a
  // night's sleep in between, 5 mistakes clear within about a day of wall time
  CK(forgiven.q(.9) <= 24, "every care mistake is forgiven within a day of ordinary care (mistakes count to 5 at most)");
  CK(weekendMistakes <= 5, "a long neglect counts at most the 5 mistakes that can ever delay evolution");

  printf(bad ? "FAILED\n" : "ALL PASS\n");
  return bad ? 1 : 0;
}
