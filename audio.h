#pragma once
#include <stdint.h>

// Efectos de sonido del juego (cola, no bloqueante). El orden coincide con la
// tabla SFX de audio.cpp.
enum Sfx : uint8_t {
  SFX_TAP = 0,  // tocar / boton
  SFX_EAT,      // comer
  SFX_PLAY,     // punto del minijuego / golpe
  SFX_HEART,    // le gusta / mimo
  SFX_HATCH,    // eclosion
  SFX_EVOLVE,   // evolucion
  SFX_MEDAL,    // medalla / hito
  SFX_DENY,     // accion no permitida
  SFX_BYE,      // despedida
  SFX_LEVEL,    // sube de nivel
  // battle cues: a fight in silence is what made it feel flat
  SFX_HIT,      // a physical move landing
  SFX_BEAM,     // a special move
  SFX_STATUS,   // a status move or an ailment taking hold
  SFX_SUPER,    // super effective
  SFX_FAINT,    // something goes down
  SFX_VICTORY,  // the fight is won
  // kids build: care and minigame sounds (append-only, the table is positional)
  SFX_SLEEP,    // soft lullaby when he goes to bed
  SFX_WATER,    // splash for the bath
  SFX_FART,     // short fart when he poops
  SFX_BOUNCE,   // ball game: a hit on the ball
  SFX_PUNCH,    // punching bag: a hit
  SFX_ARROW,    // reaction game: target hit
  SFX_SAD,      // reaction game: target missed
  SFX_PURR,     // petting him
  // A8 (append-only)
  SFX_COIN,     // coins earned: a bright two-note ching
  SFX_FIND,     // something discovered: a quick sparkle
  SFX_COUNT
};

// Background music. One square-wave voice and a single blocking audio task, so
// this is not mixed with the effects -- the task plays the tune a note at a
// time and hands the voice to any effect that arrives, resuming after. An
// effect therefore always cuts through, which is what you want anyway.
// A8: the soundtrack is original (music_original.h, tools/gen_soundtrack.py),
// plus the exploring tune (music_explore.h). MUS_BATTLE is kept as a name for
// the trainer theme. Home, evening and the jingles play once and then stop:
// the room is quiet most of the time on purpose.
enum Music : uint8_t {
  MUS_NONE = 0, MUS_BATTLE, MUS_VICTORY, MUS_EXPLORE,
  MUS_HOME, MUS_EVENING, MUS_WILD, MUS_GYM, MUS_GAME, MUS_EVOLVE, MUS_RARE, MUS_GIFT,
  MUS_COUNT
};
void audioMusic(uint8_t id);
uint8_t audioMusicNow();   // what is meant to be playing (MUS_NONE once a play-once tune has ended)
// Music can be off while effects stay on (the settings speaker cycles
// sound+music -> effects only -> mute). Saved.
void audioSetMusicOn(bool on);
bool audioMusicOn();

// 0..10. Stored, and applied as the square wave's amplitude; 0 is silence
// without disabling the system, which is what a mute expects to do.
void audioSetVolume(uint8_t v);
uint8_t audioVolume();

void audioBegin();          // init ES8311 + I2S + amplificador + tarea de audio
void sfxPlay(uint8_t id);   // encola un efecto (no bloquea el loop)
// Keep the speaker amplifier powered while true (a minigame is open), so quick
// taps are heard at once; false returns it to the normal power-saving behaviour.
void audioHold(bool on);
void audioSetEnabled(bool on);
bool audioEnabled();
