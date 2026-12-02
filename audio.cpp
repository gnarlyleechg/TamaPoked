#include "audio.h"
#include "gbsynth.h"
#include "music.h"
#include "music_explore.h"
#include "music_original.h"
#include "pin_config.h"
#include <Arduino.h>
#include <Wire.h>
#include <ESP_I2S.h>
#include <Preferences.h>

// ---------------------------------------------------------------------------
// Audio del TamaPoke: códec ES8311 (DAC -> amplificador PA -> altavoz) por I2S.
// Init del ES8311 portado del driver oficial de Espressif (esp-bsp), fijado a
// MCLK=4.096MHz (256*fs), 16kHz, 16-bit, esclavo I2S. Los efectos son tonos
// cuadrados (estilo Game Boy) sintetizados en una tarea aparte para no
// bloquear el loop de juego.
// ---------------------------------------------------------------------------

#define ES8311_ADDR 0x18
#define SAMPLE_RATE 16000

static I2SClass i2s;
static bool gReady = false;
static bool gOn = true;
static volatile bool gHold = false;
static QueueHandle_t gQ = nullptr;

// ---- I2C del códec ----
static bool esW(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(ES8311_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}
static uint8_t esR(uint8_t reg) {
  Wire.beginTransmission(ES8311_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(ES8311_ADDR, 1);
  return Wire.available() ? Wire.read() : 0;
}

// Secuencia de init VERIFICADA EN ESTA PLACA (proyecto PlaneRadar2.0, misma
// Waveshare 1.75). Clave: reloj DERIVADO DEL BCLK (reg01=0xBF, sin MCLK externo)
// y referencia interna que alimenta el DAC (reg44=0x58); sin esos dos el codec
// respondia por I2C pero no salia audio. 16kHz, 16-bit, esclavo I2S.
static bool es8311Init() {
  Wire.beginTransmission(ES8311_ADDR);
  if (Wire.endTransmission() != 0) return false;

  // open()
  esW(0x0D, 0xFA); esW(0x44, 0x08); esW(0x44, 0x08);  // power up + quirk de 1a escritura
  esW(0x01, 0x30); esW(0x02, 0x00); esW(0x03, 0x10); esW(0x16, 0x24);
  esW(0x04, 0x10); esW(0x05, 0x00); esW(0x0B, 0x00); esW(0x0C, 0x00);
  esW(0x10, 0x1F); esW(0x11, 0x7F);
  esW(0x00, 0x80); esW(0x00, 0x80);                   // reset clock, esclavo
  esW(0x01, 0xBF);                                    // clk src = BCLK (sin MCLK externo)
  { uint8_t r = esR(0x06); r &= ~0x20; esW(0x06, r); }  // SCLK no invertido
  esW(0x13, 0x10); esW(0x1B, 0x0A); esW(0x1C, 0x6A);
  esW(0x44, 0x58);                                    // referencia interna -> alimenta el DAC

  // config_sample(): BCLK*8 = DIG_MCLK
  esW(0x02, 0x18); esW(0x05, 0x00); esW(0x03, 0x10); esW(0x04, 0x20);
  { uint8_t r = esR(0x07); r &= 0xC0; esW(0x07, r); }
  esW(0x08, 0xFF);
  { uint8_t r = esR(0x06); r &= 0xE0; r |= 0x03; esW(0x06, r); }  // bclk_div=4

  // formato I2S 16-bit
  esW(0x09, 0x0C); esW(0x0A, 0x0C);

  // start() DAC esclavo
  esW(0x00, 0x80); esW(0x01, 0xBF); esW(0x09, 0x0C); esW(0x0A, 0x0C);
  esW(0x17, 0xBF); esW(0x0E, 0x02); esW(0x12, 0x00); esW(0x14, 0x1A);
  esW(0x0D, 0x01); esW(0x15, 0x40); esW(0x37, 0x08); esW(0x45, 0x00);

  // volumen + unmute
  esW(0x32, 0xBF);                                    // volumen DAC ~0 dB
  { uint8_t r = esR(0x31); r &= 0x9F; esW(0x31, r); }  // unmute
  return true;
}

// ---- sintetizador de tono cuadrado ----
struct Note { uint16_t f, ms; };

static const Note N_TAP[]    = {{1175, 18}, {1568, 24}};   // a soft "pip-pop", not a beep
static const Note N_EAT[]    = {{392, 60}, {494, 60}, {0, 25}, {392, 60}, {587, 150}};  // happy little munch, low and mellow
static const Note N_PLAY[]   = {{784, 45}, {988, 60}};
static const Note N_HEART[]  = {{1047, 55}, {1319, 90}};
static const Note N_HATCH[]  = {{523, 80}, {659, 80}, {784, 110}, {1047, 170}};
static const Note N_EVOLVE[] = {{523, 80}, {659, 80}, {784, 80}, {1047, 90}, {1319, 230}};
static const Note N_MEDAL[]  = {{784, 70}, {0, 25}, {784, 70}, {0, 25}, {1047, 200}};
static const Note N_DENY[]   = {{300, 110}, {200, 170}};
static const Note N_BYE[]    = {{784, 150}, {659, 150}, {523, 280}};
static const Note N_LEVEL[]  = {{784, 70}, {1047, 130}};

struct SfxDef { const Note *n; uint8_t len; };
// battle cues, deliberately short: they land between turns, not over them
static const Note N_HIT[]    = { {180, 40}, {120, 50} };
static const Note N_BEAM[]   = { {880, 30}, {1180, 30}, {1560, 60} };
static const Note N_STATUS[] = { {440, 60}, {370, 60}, {330, 90} };
static const Note N_SUPER[]  = { {1200, 40}, {1600, 40}, {2000, 80} };
static const Note N_FAINT[]  = { {520, 90}, {400, 110}, {300, 140}, {200, 200} };
static const Note N_VICTORY[] = { {784, 120}, {784, 120}, {784, 120}, {1047, 320},
                                  {880, 140}, {1047, 420} };

// Noise notes: f has bit 15 set and the low bits are the noise period (small =
// bright hiss, large = low rumble). Everything else is a pulse tone in Hz.
#define NZ(p) ((uint16_t)(0x8000 | (p)))
static const Note N_SLEEP[]  = {{523, 220}, {0, 40}, {392, 140}, {0, 40}, {392, 140}, {0, 40}, {330, 380}};
static const Note N_WATER[]  = {{NZ(3), 45}, {NZ(5), 40}, {1500, 14}, {NZ(3), 45}, {NZ(6), 40}, {1900, 14}, {NZ(4), 60}};
static const Note N_FART[]   = {{NZ(90), 55}, {NZ(70), 45}, {NZ(110), 60}, {NZ(80), 40}};
static const Note N_BOUNCE[] = {{330, 25}, {523, 30}, {440, 40}};
static const Note N_PUNCH[]  = {{NZ(60), 30}, {NZ(100), 55}};
static const Note N_ARROW[]  = {{1900, 14}, {1500, 14}, {NZ(80), 45}};
// A purr is a low tone switched on and off about 25 times a second.
static const Note N_PURR[]   = {{110, 24}, {0, 16}, {110, 24}, {0, 16}, {110, 24}, {0, 16}, {110, 24}, {0, 16},
                                {110, 24}, {0, 16}, {110, 24}, {0, 16}, {110, 24}, {0, 16}, {110, 24}, {0, 16}};
static const Note N_SAD[]    = {{392, 140}, {349, 140}, {311, 140}, {262, 360}};
static const Note N_COIN[]   = {{1319, 50}, {1976, 160}};
static const Note N_FIND[]   = {{1568, 40}, {2093, 40}, {2637, 40}, {3136, 150}};

static const SfxDef SFX[SFX_COUNT] = {
  {N_TAP, 2}, {N_EAT, 5}, {N_PLAY, 2}, {N_HEART, 2}, {N_HATCH, 4},
  {N_EVOLVE, 5}, {N_MEDAL, 5}, {N_DENY, 2}, {N_BYE, 3}, {N_LEVEL, 2},
  {N_HIT, 2}, {N_BEAM, 3}, {N_STATUS, 3}, {N_SUPER, 3}, {N_FAINT, 4},
  {N_VICTORY, 6},
  {N_SLEEP, 7}, {N_WATER, 7}, {N_FART, 4}, {N_BOUNCE, 3}, {N_PUNCH, 2},
  {N_ARROW, 3}, {N_SAD, 4}, {N_PURR, 16},
  {N_COIN, 2}, {N_FIND, 4},
};

// A8: each cue's voice -- duty (0 thin .. 2 round), loudness, how fast it
// decays, and an optional second voice a few semitones above, so chimes ring
// instead of beep and everyday taps are soft rather than piercing.
struct SfxVoice { uint8_t duty, vol, env; int8_t harm; };
static const SfxVoice SFXV[SFX_COUNT] = {
  {1, 9, 1, 0},  {1, 11, 3, 0}, {2, 11, 2, 0}, {0, 11, 4, 7}, {2, 12, 4, 4},   // tap eat play heart hatch
  {2, 12, 5, 7}, {2, 12, 4, 4}, {1, 10, 3, 0}, {1, 11, 5, 0}, {2, 12, 4, 7},   // evolve medal deny bye level
  {1, 12, 2, 0}, {0, 11, 2, 0}, {1, 10, 3, 0}, {0, 12, 2, 5}, {1, 11, 5, 0},   // hit beam status super faint
  {2, 12, 5, 4},                                                               // victory
  {1, 8, 6, 0},  {1, 10, 2, 0}, {1, 10, 2, 0}, {2, 10, 2, 0}, {1, 11, 2, 0},   // sleep water fart bounce punch
  {0, 10, 2, 0}, {1, 9, 4, 0},  {1, 7, 1, 0},                                  // arrow sad purr
  {0, 11, 4, 5}, {0, 10, 3, 7},                                                // coin find
};
static uint16_t semis(uint16_t hz, int8_t s) {   // hz raised by s semitones (s >= 0, small)
  static const uint16_t K[13] = { 1000, 1059, 1122, 1189, 1260, 1335, 1414, 1498, 1587, 1682, 1782, 1888, 2000 };
  return (uint16_t)((uint32_t)hz * K[s < 0 ? 0 : (s > 12 ? 12 : s)] / 1000);
}

// A loop, not a one-shot: the task walks it and starts over.
static const Note M_BATTLE[] = {
  {392, 150}, {523, 150}, {659, 150}, {523, 150},
  {440, 150}, {587, 150}, {698, 150}, {587, 150},
  {392, 150}, {523, 150}, {659, 200}, {0, 100},
  {659, 120}, {587, 120}, {523, 120}, {440, 240}, {0, 160},
};
static const Note M_VICTORY[] = {
  {784, 140}, {880, 140}, {988, 140}, {1047, 420}, {0, 200},
};
struct TuneDef { const Note *n; uint8_t len; bool loop; };
static const TuneDef MUSIC[] = {
  { nullptr, 0, false },
  { M_BATTLE, 17, true },
  { M_VICTORY, 5, false },
};
static volatile uint8_t gMusic = MUS_NONE;
static volatile uint8_t gVol = 7;
static volatile bool gMusicOn = true;

// Which notes a music id plays. Everything is original except, with
// TAMAPOKE_CLASSIC_MUSIC defined at build time, the old Game Boy battle
// themes kept in music.h (preserved, not used by default).
struct TrackRef { const MusicNote *c1; uint16_t n1; const MusicNote *c2; uint16_t n2; const MusicNote *dr; uint16_t nd; bool loop; };
static TrackRef trackFor(uint8_t m) {
  auto orig = [](uint8_t i) {
    const OrigTrack &t = ORIG_TBL[i];
    return TrackRef{ t.ch1, t.n1, t.ch2, t.n2, t.dr, t.nd, t.loop };
  };
  switch (m) {
    case MUS_EXPLORE: return TrackRef{ MUSIC_EXPLORE.ch1, MUSIC_EXPLORE.n1, MUSIC_EXPLORE.ch2, MUSIC_EXPLORE.n2, nullptr, 0, true };
#ifdef TAMAPOKE_CLASSIC_MUSIC
    case MUS_BATTLE: case MUS_GYM: case MUS_WILD: { const MusicTrack &t = MUSIC_TBL[0]; return TrackRef{ t.ch1, t.n1, t.ch2, t.n2, nullptr, 0, true }; }
    case MUS_VICTORY: { const MusicTrack &t = MUSIC_TBL[3]; return TrackRef{ t.ch1, t.n1, t.ch2, t.n2, nullptr, 0, false }; }
#else
    case MUS_BATTLE: case MUS_GYM: return orig(OM_GYM);
    case MUS_WILD: return orig(OM_WILD);
    case MUS_VICTORY: return orig(OM_VICTORY);
#endif
    case MUS_HOME: return orig(OM_HOME);
    case MUS_EVENING: return orig(OM_EVENING);
    case MUS_GAME: return orig(OM_GAME);
    case MUS_EVOLVE: return orig(OM_EVOLVE);
    case MUS_RARE: return orig(OM_RARE);
    case MUS_GIFT: return orig(OM_GIFT);
    default: return orig(OM_HOME);
  }
}

static int16_t buf[256 * 2];  // estéreo intercalado (L=R)
static int16_t mono[256];
static GbSynth gSyn;

// The SFX tables are written in Hz; the synth speaks the Game Boy's frequency
// register. Converting here means the cues did not have to be rewritten.
static uint16_t hzToGb(uint16_t hz) {
  if (!hz) return 0;
  int32_t f = 2048 - (int32_t)(131072u / hz);
  return (f < 0 || f > 2047) ? 0 : (uint16_t)f;
}

// Renders `ms` of audio and pushes it to the codec. Everything sounds through
// here now -- there is no separate "play a tone" path any more, which is what
// lets music keep going while an effect cuts across it.
static void pump(uint32_t ms) {
  uint32_t left = (uint32_t)((uint64_t)ms * GB_RATE / 1000);
  while (left) {
    size_t n = left > 256 ? 256 : left;
    gSyn.render(mono, n, gVol);
    for (size_t i = 0; i < n; i++) { buf[i * 2] = mono[i]; buf[i * 2 + 1] = mono[i]; }
    i2s.write((uint8_t *)buf, n * 4);
    left -= n;
  }
}

static bool isLightSfx(uint8_t id) {
  return id == SFX_TAP || id == SFX_PLAY || id == SFX_HEART || id == SFX_BOUNCE ||
         id == SFX_PUNCH || id == SFX_ARROW || id == SFX_PURR || id == SFX_EAT ||
         id == SFX_WATER || id == SFX_SAD || id == SFX_FART;
}

static void audioTask(void *) {
  uint8_t id;
  // where each music channel has got to, and when its current note ends
  uint16_t mi1 = 0, mi2 = 0, mi3 = 0;
  uint32_t at1 = 0, at2 = 0, at3 = 0, clock = 0;
  uint8_t playing = MUS_NONE;
  bool ampOn = false;
  uint32_t lastSfxAt = 0;

  for (;;) {
    uint8_t m = gMusic;
    if (!gMusicOn) m = MUS_NONE;               // effects only: the music stays silent
    if (gHold && gOn && gReady && !ampOn) { digitalWrite(PA, HIGH); delay(30); ampOn = true; lastSfxAt = millis(); }
    bool wantAudio = (m != MUS_NONE) || gSyn.busy();
    if (!gOn || !gReady) { gSyn.allOff(); m = MUS_NONE; wantAudio = false; }

    // An effect always wins the melody voice. With three voices a cue that
    // mixed politely underneath would just be mud; cutting through is both
    // simpler and the right priority.
    if (xQueueReceive(gQ, &id, wantAudio ? 0 : pdMS_TO_TICKS(40)) == pdTRUE) {
      if (gOn && gReady && id < SFX_COUNT) {
        // The amplifier needs a moment to wake. Waking it per sound swallowed the
        // first ~30 ms, which is the whole of a ball or punch cue, so it now
        // stays on for a couple of seconds after the last sound (see below).
        if (!ampOn) { digitalWrite(PA, HIGH); delay(30); ampOn = true; }
        lastSfxAt = millis();
        const SfxDef &d = SFX[id];
        for (uint8_t i = 0; i < d.len; i++) {
          uint16_t raw = d.n[i].f;
          uint16_t f = (raw & 0x8000) ? 0 : hzToGb(raw);
          // percussion for the impact cues, a pulse for everything else
          if (raw & 0x8000)
            gSyn.noise(13, -1, 2, d.n[i].ms, raw & 0x7FFF);
          else if (id == SFX_HIT || id == SFX_FAINT)
            gSyn.noise(13, -1, 2, d.n[i].ms, (uint16_t)(4 + i * 4));
          else if (f) {
            const SfxVoice &sv = SFXV[id];
            gSyn.note(0, f, sv.duty, sv.vol, -1, sv.env, d.n[i].ms);
            if (sv.harm) {                       // a softer second voice: a chime, not a beep
              const uint16_t h = hzToGb(semis(raw, sv.harm));
              if (h) gSyn.note(1, h, sv.duty, (uint8_t)(sv.vol * 2 / 3), -1, sv.env, d.n[i].ms);
            }
          } else {
            gSyn.silence(0);
            if (SFXV[id].harm) gSyn.silence(1);
          }
          pump(d.n[i].ms);
          // a short cue gives way to the next one at once, so rapid taps in a
          // game sound NOW instead of queueing up behind each other
          if (isLightSfx(id) && uxQueueMessagesWaiting(gQ)) break;
        }
        lastSfxAt = millis();
      }
      continue;
    }

    if (m == MUS_NONE) {
      if (ampOn && !gSyn.busy() && !gHold && millis() - lastSfxAt > 2500) { digitalWrite(PA, LOW); ampOn = false; }
      playing = MUS_NONE; mi1 = mi2 = mi3 = 0; at1 = at2 = at3 = clock = 0;
      continue;
    }

    if (m != playing) { playing = m; mi1 = mi2 = mi3 = 0; at1 = at2 = at3 = clock = 0; gSyn.allOff(); }
    if (!ampOn) { digitalWrite(PA, HIGH); delay(6); ampOn = true; }

    const TrackRef t = trackFor(m);
    // start whichever channel is due
    if (clock >= at1) {
      if (mi1 >= t.n1) {                       // loop, or end a play-once tune
        if (!t.loop) { if (gMusic == m) gMusic = MUS_NONE; playing = MUS_NONE; continue; }
        mi1 = mi2 = mi3 = 0; at1 = at2 = at3 = clock;   // all voices restart together
      }
      const MusicNote &n = t.c1[mi1++];
      if (n.freq) gSyn.note(0, n.freq, n.duty, n.vol, n.envDir, n.envPeriod, n.ms);
      else gSyn.silence(0);
      at1 = clock + n.ms;
    }
    if (clock >= at2 && mi2 < t.n2) {
      const MusicNote &n = t.c2[mi2++];
      if (n.freq) gSyn.note(1, n.freq, n.duty, n.vol, n.envDir, n.envPeriod, n.ms);
      else gSyn.silence(1);
      at2 = clock + n.ms;
    }
    if (t.dr && clock >= at3 && mi3 < t.nd) {  // drums on the noise voice
      const MusicNote &n = t.dr[mi3++];
      if (n.freq) gSyn.noise(n.vol, n.envDir, n.envPeriod, n.ms, n.freq);
      at3 = clock + n.ms;
    }
    uint32_t next = (at1 < at2) ? at1 : at2;
    if (t.dr && mi3 < t.nd && at3 < next) next = at3;
    if (next <= clock) next = clock + 5;
    uint32_t step = next - clock;
    if (step > 60) step = 60;                  // stay responsive to an effect
    pump(step);
    clock += step;
  }
}

void audioMusic(uint8_t id) { gMusic = (id < MUS_COUNT) ? id : (uint8_t)MUS_NONE; }

uint8_t audioMusicNow() { return gMusic; }

void audioSetMusicOn(bool on) {
  gMusicOn = on;
  Preferences p;
  p.begin("tamapoke", false);
  p.putBool("mus", on);
  p.end();
}
bool audioMusicOn() { return gMusicOn; }

void audioSetVolume(uint8_t v) {
  gVol = v > 10 ? 10 : v;
  Preferences p;
  p.begin("tamapoke", false);
  p.putUChar("vol", gVol);
  p.end();
}
uint8_t audioVolume() { return gVol; }

void audioBegin() {
  // I2S primero: arranca el MCLK que necesita el códec para engancharse
  pinMode(PA, OUTPUT);
  digitalWrite(PA, LOW);   // amp apagado; la tarea lo enciende al reproducir

  i2s.setPins(I2S_BCK_IO, I2S_WS_IO, I2S_DO_IO, I2S_DI_IO, I2S_MCK_IO);
  if (!i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT,
                 I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH)) {
    Serial.println("I2S begin fallo");
    return;
  }
  if (!es8311Init()) { Serial.println("ES8311 no responde (audio off)"); return; }

  Preferences p;
  p.begin("tamapoke", true);
  gOn = p.getBool("snd", true);
  gVol = p.getUChar("vol", 7);
  if (gVol > 10) gVol = 7;
  gMusicOn = p.getBool("mus", true);
  p.end();

  gReady = true;
  gQ = xQueueCreate(8, sizeof(uint8_t));
  xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 1, nullptr, 0);
  sfxPlay(SFX_HATCH);  // jingle de arranque (confirma que suena)
}

void sfxPlay(uint8_t id) {
  if (!(gReady && gOn && gQ)) return;
  // light cues are dropped when a backlog has already built up; jingles always queue
  if (isLightSfx(id) && uxQueueMessagesWaiting(gQ) >= 2) return;
  xQueueSend(gQ, &id, 0);  // descarta si la cola esta llena
}

void audioHold(bool on) { gHold = on; }

void audioSetEnabled(bool on) {
  gOn = on;
  Preferences p;
  p.begin("tamapoke", false);
  p.putBool("snd", on);
  p.end();
}
bool audioEnabled() { return gOn; }
