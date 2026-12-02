// TamaPoke - tamagotchi pixel art inspirado en la gen 1
// para Waveshare ESP32-S3-Touch-AMOLED-1.75
//
// Librerias (Library Manager o repo de Waveshare):
//   - "GFX Library for Arduino" (moononournation), con soporte CO5300 QSPI
//   - "SensorLib" (Lewis He), driver tactil CST9217
//
// Placa: ESP32S3 Dev Module | Flash 16MB | PSRAM: OPI PSRAM | USB CDC On Boot: Enabled
//
// Los sprites y la tabla de especies se generan con tools/sprites.py (emit).

#include <Arduino.h>
#include <Wire.h>
#include "Arduino_GFX_Library.h"
#include "uitext.h"
#include "TouchDrvCST.hpp"
#include "pin_config.h"
#include "species.h"
#include "dex.h"
#include "types.h"
#include "moves.h"
#include "battle.h"
#include "trainers.h"
#include "link.h"
#include "linknow.h"
#include "home_backs.h"
#include "fishing_back.h"
#include "scene_backs.h"
#include "training_scenes.h"
#include "textured_scenes.h"
#include "painted_scenes.h"
#include "companion.h"
#include "sprite_runs.h"
#include "sprite_fit.h"
#include "badges.h"
#include "avatars.h"
#include <stdarg.h>
#include "party.h"
#include "save.h"
#include "backupsd.h"
#include "imustep.h"
#include "chess.h"
#include "pet.h"
#include "sdmon.h"
#include "rtcbat.h"
#include "i18n.h"
#include "audio.h"
#include "touchcal.h"
#include "paint_game.h"
#include "premium.h"
#include "explore.h"
#include "noart.h"   // speciesHasArt(): exploration only meets species it can draw
#include "gifts.h"

// Version del firmware. Subir este numero en cada release (y manifest.json para
// el instalador web). Se muestra en la pantalla de ajustes y por serie al arrancar.
#define FW_VERSION "3.24"

Arduino_DataBus *bus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *panel = new Arduino_CO5300(
  bus, LCD_RESET, 0 /*rotation*/, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
// Framebuffer completo en PSRAM: dibujamos todo y hacemos flush() (sin parpadeo)
// UiCanvas (uitext.h) = Arduino_Canvas with smooth anti-aliased text
Arduino_Canvas *gfx = new UiCanvas(LCD_WIDTH, LCD_HEIGHT, panel);

TouchDrvCST92xx touch;
Pet pet;

// sprite animado de la SD para la especie actual (si existe el archivo)
SdMon mon;          // sprite B/N (respaldo y minijuego si no hay PMD)
PmdMon pmd;         // sprite PMD multi-accion (pantalla principal)
PmdMon evoPmd;      // forma anterior, solo durante el parpadeo de evolucion
// Smooth premium character (local /mons/qNNN.bin), drawn instead of the PMD
// clips when present. pmd stays loaded: the companion decides in PMD terms.
premium::Pack prem;
// The foe's premium pack during a battle, loaded only when measured free PSRAM
// leaves PREM_FOE_RESERVE to spare after it (never assumed); released when the
// foe changes or the battle ends. Absent = the foe uses its PMD sprite.
premium::Pack premFoe;
#define PREM_FOE_RESERVE (1200UL * 1024UL)
premium::Director premDir;
premium::Mask premEvoSil;      // the previous form's outline, kept only for the evolution flash
bool premEvoCelebrate = false;  // set while evolving: celebrate once the new form appears
static void *premMaskAlloc(size_t n) { return ps_malloc(n); }
int16_t monFor = -2;
bool monShinyFor = false;

// comportamiento del bicho en pantalla
struct {
  uint8_t mode = 0;     // 0 idle, 1 paseo, 2 gesto one-shot
  uint8_t act = PMD_IDLE;
  uint32_t t0 = 0;      // inicio de la animacion en curso
  uint32_t until = 0;   // fin del estado actual
  uint32_t lastWalkFrame = 0, walkElapsed = 0, moodSince = 0;
  PetMood mood = MOOD_HAPPY;
  float x = 233, targetX = 233;
  uint8_t fx = 0;       // companion::Fx of a gesture in progress (e.g. a little shake)
} beh;
// Living Companion V1 state. All of it is RAM only; nothing here is saved.
companion::Director cmpDir;
companion::Greeter cmpGreet;
companion::Overlay cmpOv;      // a greeting / caress / activity reaction in progress
uint8_t cmpPrevScreen = 0, cmpSeenActSeq = 0;
uint32_t cmpLastPurr = 0;
#define PET_GROUND 304  // linea de suelo de la mascota
PmdMon galleryPmd;  // original animated fallback
SdPortrait galleryPortrait;
static void unloadGalleryArt() { galleryPortrait.unload(); galleryPmd.unload(); }

// galeria pokedex
bool galleryOpen = false;
bool galleryDirty = false;
// 16 to a page, and the Pokedex is browsed ONE REGION AT A TIME. Three
// generations flat is 25 pages of swiping to reach Hoenn, which is not a
// Pokedex, it is a scroll. A vertical swipe changes region and a horizontal one
// pages within it, so nothing is ever more than ten pages from the front.
// ALL is deliberately not offered here -- it is the thing being replaced.
#define GAL_PER_PAGE 16
#define GAL_CELL 80  // shared by gallery thumbnails and battle fallback
#define GAL_REGIONS (REGION_COUNT - 1)          // the real regions, not ALL
#define GAL_LO (REGIONS[galleryRegion % GAL_REGIONS].lo)
#define GAL_HI (REGIONS[galleryRegion % GAL_REGIONS].hi)
#define GAL_SPAN (GAL_HI - GAL_LO + 1)
#define GAL_PAGES ((GAL_SPAN + GAL_PER_PAGE - 1) / GAL_PER_PAGE)
uint8_t galleryRegion = 0;
// Both the Pokedex and the gym ladder now open on a REGION CHOOSER rather than
// dropping you into whichever region was last viewed. The vertical swipe that
// changes region still works, but it is invisible, so on its own it meant the
// Johto and Hoenn content looked absent.
bool galleryPick = false;
bool gymPick = false;
uint8_t rpickPage = 0;      // the region chooser is paged; shared by all 3 modes
int galleryPage = 0;        // GAL_PAGES paginas de GAL_PER_PAGE
int16_t galleryDetail = 0;  // dex en vista detalle, 0 = rejilla

bool screenOff = false;       // pulsacion corta del boton PWR
bool cardOpen = false;        // ficha del bicho (deslizar vertical)
bool kbOpen = false;
enum : uint8_t { KB_PET = 0, KB_TRAINER };
uint8_t kbTarget = KB_PET;          // teclado para renombrar al bicho
char nameBuf[12] = "";
uint8_t nameLen = 0;
#define CARD_PAGES 4   // profile, stats, moves, progress -- medals moved to
                       // the player card, where the totals already live
uint8_t cardPage = 0;         // 0 perfil, 1 stats+medallas
// Menu overlay: opened by tapping the pet's name on the main screen. The
// horizontal swipe is already taken by the Pokedex (it pages through 10 pages
// internally), so a hub on that axis would be ambiguous; the header was inert
// and is the only free surface left.
bool menuOpen = false;
#define MENU_X 73
// Menu buttons keep all existing screens and add Paint. Six rows at 44 px high
// with a 50 px pitch fit the 320x332 panel without changing the side controls.
#define MENU_Y 68
#define MENU_W 320
#define MENU_H 332
#define MENU_ROW_H 34
#define MENU_ROW_GAP 4
// The six-row button grid fits inside the existing menu panel.

#define MENU_ROWS 11
// Kids build: the menu is a 2-column grid of buttons (opened by swiping up from
// the bottom edge, or by tapping the name band). Button i sits at column i%2, row i/2.
#define MENU_BTN_W 138
#define MENU_BTN_H 44
#define MENU_BTN_GAP 8
#define MENU_BTN_X(i) (CX - MENU_BTN_W - MENU_BTN_GAP / 2 + ((i) % 2) * (MENU_BTN_W + MENU_BTN_GAP))
#define MENU_BTN_Y(i) (MENU_Y + 14 + ((i) / 2) * (MENU_BTN_H + 6))

// Party screen. partyPick != 0 means the newcomer needs a slot: the player
// either taps someone to replace or lets it go.
bool partyOpen = false;
bool partyPick = false;
uint8_t partyDetail = 0;   // 0 = the grid, else slot + 1
// The box, reached from the party screen. `boxSwapFrom` is the party slot
// waiting for something to trade with, 0 when nothing is pending.
bool boxOpen = false;
uint8_t boxPage = 0;
uint8_t boxSwapFrom = 0;   // party slot + 1, armed from the party side
uint8_t boxSel = 0;        // box slot + 1, armed from the box side
// The box gets the same detail sheet the party has. Tapping a box slot used to
// yank the creature into the party immediately, which is a surprising amount to
// happen from one tap -- and left nowhere to put a RELEASE button.
uint8_t boxDetail = 0;        // box slot + 1 whose sheet is open
// The RELEASE confirm, on whichever sheet is up. One flag rather than two,
// because only one sheet can be open at a time and partyDetail/boxDetail
// already say which.
bool releaseConfirm = false;
#define BOX_PER_PAGE 6
uint32_t partyBannerUntil = 0;   // "<name> joined the party!"
char partyBannerName[14] = "";
#define PARTY_CELL_W 150
#define PARTY_CELL_H 70
#define PARTY_GRID_X 78
#define PARTY_GRID_Y 88

bool clockOpen = false;       // pantalla de ajuste de hora (deslizar abajo)
// ---- touch calibration (touchcal.h; A9: verify step, first-start offer, recovery) ----
// Stored on its own in the "tkids" preferences as "touchcal", separate from the
// companion's save, so it survives restarts, firmware updates that keep NVS,
// and a new game. The previous valid mapping stays in force until a new one is
// both fitted AND kept on the verification screen.
TouchCalibration touchCalibration;            // what taps are corrected with right now
static TouchCalibration touchCalPrev;         // restored if the run is cancelled
static CalTouchPoint touchSamples[5];
bool touchCalOpen = false;                    // showing the five targets
bool touchCalVerify = false;                  // the "tap around to test it" screen
bool touchCalAsk = false;                     // first-start offer (no calibration stored yet)
static bool gTouchCalOffer = false;           // set at boot: no calibration and never asked
uint64_t gFrameUsSum = 0; uint32_t gFrameN = 0, gFrameUsMax = 0;   // HEALTH: frame draw time
static bool touchCalRetry = false;
uint8_t touchCalStep = 0;
static uint32_t touchCalLastTap = 0;
static CalTouchPoint touchCalMarks[6];        // where the last taps landed (verify screen)
static uint8_t touchCalMarkN = 0;
static char touchCalToast[28] = "";
static uint32_t touchCalToastUntil = 0;
#define TC_BTN_Y 316
#define TC_BTN_H 46
#define TC_BTN_W 96
static const int TC_BTN_X[3] = { 77, 185, 293 };   // KEEP, AGAIN, FACTORY (inside the circle at that height)

static bool touchCalWrite(const TouchCalibration *c) {   // c == nullptr: back to factory (key removed)
  Preferences prefs;
  if (!prefs.begin("tkids", false)) return false;
  bool ok = c ? prefs.putBytes("touchcal", c, sizeof(*c)) == sizeof(*c) : (prefs.isKey("touchcal") ? prefs.remove("touchcal") : true);
  if (!prefs.isKey("tcask")) prefs.putUChar("tcask", 1);   // asked once, never again
  prefs.end();
  return ok;
}
extern char giftMsg[40];
extern uint32_t giftMsgUntil;
static void touchCalSay(const char *s) {        // shown in Settings, and on the home status line
  snprintf(touchCalToast, sizeof(touchCalToast), "%s", s); touchCalToastUntil = millis() + 2500;
  snprintf(giftMsg, sizeof(giftMsg), "%s", s); giftMsgUntil = millis() + 2500;
}
void touchCalStart() {
  touchCalPrev = touchCalibration;
  touchCalibration = TouchCalibration();       // targets are read raw, against factory mapping
  touchCalOpen = true; touchCalVerify = false; touchCalAsk = false;
  touchCalStep = 0; touchCalRetry = false; touchCalLastTap = 0; touchCalMarkN = 0;
}
void touchCalCancel() {                        // BOOT: nothing changes
  touchCalibration = touchCalPrev;
  touchCalOpen = touchCalVerify = false;
}
void touchCalFactory() {                       // recovery: always reachable (BOOT held 5 s, or FACTORY)
  touchCalibration = TouchCalibration(); touchCalPrev = touchCalibration;
  touchCalOpen = touchCalVerify = false;
  touchCalWrite(nullptr);
  touchCalSay(T(S_TC_RESET));
}
void drawSideButtons();
bool sideButtonTap(int16_t x, int16_t y);
void renderAct();
void actTap(int16_t x, int16_t y);
void actStep(uint32_t now);
void renderChess();
void chessTap(int16_t x, int16_t y);
void chessAiStep(uint32_t now);
void renderShop();
void shopTap(int16_t x, int16_t y);
bool startWildBattle();
void openClock();            // defined further down; loop() opens it from the BOOT button
int clockH = 12, clockM = 0;  // hora en edicion

// escena de bano: espuma sobre el bicho y limpieza al reventar
uint32_t bathUntil = 0;
bool bathPending = false;
struct { int16_t x, y; uint8_t r, ph; } bubbles[14];
uint32_t feedMenuUntil = 0;   // selector de comida abierto hasta este millis

// minijuego "toques": mantener la pokeball en el aire
bool gameOpen = false;
uint32_t gameOverUntil = 0;
// The ball game used to run until you missed three times or walked away, so a
// session had no length and the reward no shape. The bag is 10 s and the
// reaction test 15 s; this sits between them, and whichever comes first --
// the clock or three misses -- ends it.
#define GAME_MS 20000UL
uint32_t gameUntil = 0;
float ballX, ballY, ballVX, ballVY, gamePetX;
uint8_t gameScore, gameMisses;
float hitX, hitY;             // ultimo golpe (anillo de impacto)
uint32_t hitTime = 0;
bool gameNewHi = false;

// saco de entrenamiento (entrena la fuerza)
bool sackOpen = false;
uint32_t sackUntil = 0, sackOverUntil = 0;
uint16_t sackHits = 0;
float sackShake = 0;
uint8_t sackGain = 0;
bool sackNewHi = false;

// training submenu (the 5th icon): routes to the trainer for each stat.
// DEF has no minigame -- it rises on its own from good wellbeing -- so its row
// is informational and does not respond to a tap.
bool trainOpen = false;
bool actOpen = false;         // activities: fishing and treasure (menu row)
uint8_t actState = 0;         // 0 menu, 1 fishing, 2 treasure, 3 penalty, 4 explore
uint8_t fishPhase = 0;        // 0 idle, 1 waiting for a bite, 2 BITE, 3 caught, 4 too early / got away
uint32_t fishAt = 0, fishBiteAt = 0;
uint8_t treasurePick = 9;     // 9 = nothing opened yet
uint8_t treasureLoot[3] = {0, 0, 0};
char actMsg[34] = "";
uint8_t penShots = 0, penGoals = 0, penPhase = 0, penGoalie = 1, penZone = 1;  // penalty kicks (state 3)
uint32_t penShotAt = 0;       // when the last kick was taken (the companion's kick animation)
int16_t penKickX = 0;
uint8_t penRes[5] = {0, 0, 0, 0, 0};   // 1 = goal, 0 = saved, per kick
bool chessOpen = false;       // chess vs the board (menu row)
Chess chessG;
uint8_t chessState = 0;       // 0 pick a level, 1 playing, 2 game over
uint8_t chessLevel = 1;       // 1 easy, 2 medium, 3 hard
int8_t chessSel = -1;
int8_t chessPendingTo = -1;
bool chessAiDue = false;
uint32_t chessAiAt = 0, chessQuitUntil = 0;
uint8_t chessEarned = 0;
ChessResult chessRes = CHR_PLAYING;
bool shopOpen = false;        // the coin shop (menu row)
uint8_t shopTab = 0;          // 0 care, 1 battle items
char shopMsg[28] = "";
uint32_t shopMsgUntil = 0;

// move picker, opened from the MOVES card page. Most learnsets are level 0, so
// a level-up "you learned a move" prompt would almost never fire -- the moveset
// is edited on demand instead.
bool movePickOpen = false;
uint8_t movePickSlot = 0;   // which of the 4 slots is being replaced
uint8_t movePickParty = 0;  // 0 = the live pet, else the party slot + 1
uint8_t movePickPage = 0;
#define MOVE_ROW_Y(i) (96 + (i) * 58)
#define MOVE_PICK_PER_PAGE 5
#define MOVE_PICK_Y(i) (76 + (i) * 58)
// level-up learn prompt: modal, and deliberately without a timeout -- it
// decides what the creature is for the rest of its life, and once banked into
// the party, forever.
#define LEARN_ROW_Y(i) (104 + (i) * 56)
#define LEARN_SKIP_Y 334

// ---------- battle ----------
// The move menu is a 2x2 grid rather than four stacked rows: the round panel
// has to fit both creatures, both HP bars and the menu, and four full-width
// rows do not leave room for the sprites.
bool battleOpen = false;

enum : uint8_t {
  SCR_STARTER = 0, SCR_REGION, SCR_GALLERY, SCR_DEXPICK, SCR_MOVEPICK, SCR_BOX,
  SCR_PARTY, SCR_KEYBOARD, SCR_CARD, SCR_PLAYER, SCR_CLOCK, SCR_GYM, SCR_GYMPICK,
  SCR_LAN, SCR_PICK, SCR_BATTLE, SCR_WIN, SCR_LEARN, SCR_TRAIN, SCR_MENU,
  SCR_SHOP, SCR_CHESS, SCR_ACT, SCR_PAINT, SCR_GAME, SCR_MAIN, SCR_COUNT
};
extern const char *const SCREEN_NAME[SCR_COUNT];   // const is internal linkage in C++

// Declared HERE, above every use. tools/emu/build.sh generates a proto.h with
// every prototype at the top, so the emulator compiled these happily while
// arduino-cli -- which relies on the IDE's auto-prototyping and does not always
// produce one -- did not. A green emulator build is not proof the firmware
// builds; only arduino-cli is.
void bootReport();
uint8_t uiCurrentScreen();
// Declared here because renderMonSheet() and the sheet's tap handlers use both
// ~4000 lines above where they are defined. The emulator generates a proto.h and
// would compile it either way; arduino-cli would not, and that has shipped once.
void uiConfirmRects(int *b1Top, int *b1Bot, int *b2Top, int *b2Bot);
void renderParty();
void renderBox();
void drawConfirmPanel(const char *q, const char *sub1, const char *sub2,
                      uint16_t subCol, const char *o1, uint16_t c1, uint16_t t1,
                      const char *o2, uint16_t c2, uint16_t t2);
const char *const SCREEN_NAME[SCR_COUNT] = {
  "starter", "region", "gallery", "dexpick", "movepick", "box",
  "party", "keyboard", "card", "player", "clock", "gym", "gympick",
  "lan", "pick", "battle", "win", "learn", "train", "menu",
  "shop", "chess", "activities", "paint", "minigame", "main"
};

// Badge art for a region, or nullptr when that region has none yet.
//
// NEVER `BADGES_ART[region % BADGE_REGIONS]`. The moment GYM_REGIONS outgrew
// BADGE_REGIONS -- which happened when Kalos landed and the upstream badge set
// stops at Unova -- 5 % 5 = 0 silently dressed Kalos in KANTO's badges, on both
// the win screen and the player card. A wrong badge is worse than an honest
// blank: it claims you won something you did not. The callers draw a
// placeholder instead, and static_assert below stops the array being indexed
// out of range whatever the two counts are.
static_assert(BADGE_REGIONS <= GYM_REGIONS,
              "more badge sheets than ladders -- BADGES_ART would be indexed by a region that does not exist");
static const BadgeArt *badgeArtFor(uint8_t region, uint8_t i) {
  if (region >= BADGE_REGIONS || i >= TRAINER_GYMS) return nullptr;
  return &BADGES_ART[region][i];
}

// Does this region have its own badge art? Split out with a primitive return
// type so the tests can ask: the emulator's genproto.py emits every prototype
// ABOVE the includes, where the BadgeArt struct does not exist yet.
bool badgeArtExists(uint8_t region, uint8_t i) { return badgeArtFor(region, i) != nullptr; }

Combatant btlYou, btlFoe;
bool btlOver = false;
bool btlWon = false;
bool btlNewBadge = false;
uint32_t btlWinUntil = 0;   // the win screen is up
// A trainer fight is a run of 1v1s: both sides queue their squad and the next
// one steps up when the current one faints. This is the whole difficulty curve
// -- no gating, just attrition, so one strong creature sweeps Brock and dies
// four deep into Lance.
// The ladder is now sequential: a leader opens once the previous one is beaten,
// tracked per difficulty so hard mode is its own run. This replaces the earlier
// "no gating, attrition is the gate" rule -- with both ladders level-capped,
// nothing stopped you opening with Lance and simply losing, which read as a
// dead end rather than a challenge.
// reaction test (trains SPEED)
bool spdOpen = false;
uint32_t spdUntil = 0, spdOverUntil = 0, spdBorn = 0;
int16_t spdX = 0, spdY = 0;
uint16_t spdHits = 0, spdMisses = 0;
uint8_t spdGain = 0;
bool spdNewHi = false;

bool gymOpen = false;
bool gymHard = false;   // which ladder the list is showing

// LAN battle. `lanOpen` is the pairing screen; once both squads are known the
// normal battle screen takes over with btlLink set.
bool lanOpen = false;
Link lan;
// What the shared region chooser is being used FOR. It only changes the
// subtitle and whether there is a way back: at first boot every count would
// read zero, which tells the player nothing, and there is nowhere to go back to.
#define RPICK_FOR_GYMS  0
#define RPICK_FOR_DEX   1
#define RPICK_FOR_START 2
// Three rows is what the round panel fits above the BACK label. The dex now
// lists four regions and will list more, so the chooser PAGES rather than
// growing -- and every paged screen in this sketch has to be driven by
// swipe_test, which is why that test exists at all.
#define RPICK_PER_PAGE  3
extern uint8_t rpickPage;
static void renderRegionPick(uint8_t mode);   // the region chooser, defined below
// Not static: swipe_test drives these so it asks the FIRMWARE for the page
// count instead of recomputing it from its own copy of RPICK_PER_PAGE, which
// would prove the transcription rather than the screen.
uint8_t rpickRegions(uint8_t mode);           // rows this mode lists (gyms: 3)
uint8_t rpickPageCount(uint8_t mode);
uint8_t rpickModeNow();                       // which chooser is up, or 0xFF
static bool rpickSwipe(int dir);              // true if it handled the gesture
static int regionPickTap(int16_t x, int16_t y, uint8_t mode);
static void drawEggRegion();          // defined with the egg screen helpers
static int eggRegionTap(int16_t x, int16_t y);
static void drawBtlBack();
static void btlLinkPoll();   // defined with the battle code, called from render()
static void btlSwitchTo(uint8_t i);
static void btlResolve(uint8_t yourMove);
// The peer's whole team, kept live. A trainer's replacements are built fresh
// from TRAINERS[] because they only ever arrive once; a linked opponent can
// switch OUT and back IN, so its creatures have to remember how battered they
// are. Host side only -- the guest takes absolute health off the wire.
Combatant btlFoeSquad[TRAINER_TEAM_MAX];
uint8_t btlFoeSquadN = 0;
uint8_t btlMyAct = 0;        // host: our own action, latched until theirs lands
// Which ladder the gym screen and the current fight belong to. The battle keeps
// its own copy so that leaving the gym list mid-fight cannot retarget the badge.
// The BOX button on the party screen. It was 150x32 with a pixel-exact hit
// test, which is a small target on a round panel -- reported as hard to press,
// same complaint as the battle grid. Now bigger AND padded: the drawn size grew
// too, so the button looks like the size it actually is rather than hiding a
// generous hit area behind a small graphic.
// The smallest a button may be. Three separate "hard to hit" reports -- the
// battle grid's bottom row, the party screen's BOX, and the LAN button -- were
// all the same mistake: a control sized to fit its label rather than a finger.
// 44 px is the usual guidance and roughly a fingertip on this 466 px panel.
#define UI_TAP_MIN 44

// The LAN battle button on the gym region chooser.
#define LANBTN_W 190
#define LANBTN_H UI_TAP_MIN
#define LANBTN_X (233 - LANBTN_W / 2)
#define LANBTN_Y 336

#define BOXBTN_X 146
#define BOXBTN_Y 320
#define BOXBTN_W 174
#define BOXBTN_H UI_TAP_MIN
#define BOXBTN_PAD 8
// CLOSE sits below BOX with a real gap between them. They used to touch at
// y=372, and BOX's padding then reached to 380 -- so the top of CLOSE was
// inside BOX's hit area and taps there opened the box instead of closing the
// screen. Padding one button into its neighbour just moves the problem along.
#define PARTYCLOSE_Y 376
#define PARTYCLOSE_H UI_TAP_MIN
#define PARTYCLOSE_X 133
#define PARTYCLOSE_W 200

// The confirm panel, in ONE place. Three callers draw it -- the evolve/farewell/
// retire dialog on the main screen, and letting a banked creature go from the
// party or box sheet -- and hit_test asserts against the same numbers through
// uiConfirmRects(). Copies of this geometry in the tap handler are exactly how
// a YES button ends up somewhere the drawing is not.
#define CONFIRM_X 73
#define CONFIRM_Y 156
#define CONFIRM_W 320
#define CONFIRM_H 188
#define CONFIRM_BTN_X 93
#define CONFIRM_BTN_W 280
#define CONFIRM_BTN_H 52
#define CONFIRM_B1_Y 206
#define CONFIRM_B2_Y 268

// The two buttons on the party/box detail sheet. A third full-width row would
// not fit above BACK, and BRING BACK was h=38 -- under UI_TAP_MIN, the shape
// section 4 of CLAUDE.md keeps warning about.
//
// THEY ARE NOT EQUAL HALVES, and that is the whole point. The first version
// centred the pair on 233 with a dead gap between them -- which put the gap at
// the CENTRE OF THE PANEL, the one place a thumb naturally lands, so BRING BACK
// "did not work" and was reported as broken. Worse, every build up to v3.5 drew
// BRING BACK as a FULL-WIDTH button centred exactly there, so muscle memory
// aimed straight at the dead zone.
//
// The primary action now owns the centre. RELEASE is narrower, offset right,
// and still over UI_TAP_MIN -- it is irreversible, so it should be reachable
// but never the thing you hit by aiming at the middle. The gap between them is
// wider than before, not narrower.
#define PDET_BTN_Y 336
#define PDET_BTN_H 48
#define PDET_L_X 70
#define PDET_L_W 180
#define PDET_R_X 266
#define PDET_R_W 120
static_assert(PDET_L_X < 233 && 233 < PDET_L_X + PDET_L_W,
              "the panel centre must land on the sheet's PRIMARY button, not between the two");
static_assert(PDET_R_X > PDET_L_X + PDET_L_W + 8,
              "the destructive button needs a real dead gap before it");

uint8_t gymRegion = 0;
uint32_t gymWildMsgUntil = 0;
uint8_t btlRegion = 0;
#define TRAINERS (TRAINER_SETS[gymRegion % GYM_REGIONS].list)
#define BTL_TRAINERS (TRAINER_SETS[btlRegion % GYM_REGIONS].list)
bool gShowAllAvatars = false;  // emulator screenshot aid, never set on hardware
bool btlPetIn = false;       // was the live pet in the squad?
uint8_t btlTrainGain = 0;    // what the win trained, for the win screen
uint8_t btlTrainWhich = 0;
bool btlLink = false;      // this fight is against another device
bool btlLinkHost = false;
static bool gymUnlocked(uint8_t idx, bool hard) {
  return idx == 0 || pet.hasBadge(gymRegion, idx - 1, hard);
}

// Team select. Candidate 0 is the live pet, 1..PARTY_SLOTS are the banked
// members, so one bitmask covers the whole pool.
bool pickOpen = false;
// The team picker serves the gym ladder and the LAN screen both. PICK_LAN is
// not a trainer index: squadCap() already returns an uncapped six for anything
// past the roster, which is what a LAN battle wants -- two players who know
// each other can bring what they like.
#define PICK_LAN 0xFF
static void lanOffer(bool host);
uint8_t pickTrainer = 0;
bool pickHard = false;
bool lanWantHost = true;   // which button opened the picker
uint16_t squadMask = 0xFFFF;   // everything, until the player says otherwise
uint8_t pickPage = 0;
#define PICK_PER_PAGE 6
#define PICK_CELL_W 150
#define PICK_CELL_H 74
#define PICK_X(i) (78 + ((i) % 2) * (PICK_CELL_W + 10))
#define PICK_Y(i) (86 + ((i) / 2) * (PICK_CELL_H + 6))
#define PICK_GO_Y 350
// BACK beside FIGHT on the team-select screen. There was no way out of it but a
// swipe, which is invisible -- the same complaint as everywhere else.
#define PICK_BTN_W 155
#define PICK_BTN_H UI_TAP_MIN
#define PICK_BACK_X (233 - PICK_BTN_W - 7)
#define PICK_GO_X (233 + 7)
bool playerOpen = false;
// One badge page per gym region, then the medals. Three ladders will not fit on
// one page, and the page you are on IS the region -- no extra control needed,
// and horizontal paging already works everywhere else.
uint8_t playerPage = 0;
#define PLAYER_PAGES (GYM_REGIONS + 1)
#define playerBadgeRegion (playerPage % GYM_REGIONS)
uint8_t gymPage = 0;
#define GYM_ROWS 5
#define GYM_ROW_Y(i) (110 + (i) * 50)
#define GYM_ACTION_Y 372
#define GYM_ACTION_H UI_TAP_MIN
#define GYM_ACTION_W 136
#define GYM_WILD_X 93
#define GYM_LAN_X 237
int8_t btlTrainer = -1;      // index into TRAINERS, -1 = a one-off fight
bool btlHard = false;
Combatant btlSquad[TRAINER_TEAM_MAX + 1];
uint8_t btlSquadN = 0, btlSquadAt = 0;
uint8_t btlFoeAt = 0;

// Animation. Deliberately built on the thumbnails the screen already draws
// rather than on PmdMon: three PmdMon blobs are live already, and the battle
// has to stay graceful on a board with no SD at all (S_NO_SPRITES). Index 0 is
// you, 1 is the foe.
uint32_t btlLungeUntil[2] = { 0, 0 };   // acted: leans toward the opponent
uint32_t btlHitUntil[2] = { 0, 0 };     // was hit: jitters and flashes
uint16_t btlDmg[2] = { 0, 0 };          // HP the last hit took, shown floating over that side
uint32_t btlIntroAt = 0;                // when this battle began: the opening transition
uint16_t btlHpShown[2] = { 0, 0 };      // bars ease toward the real value
// Two streamed sprites, so the creatures can actually swing and flinch. They
// cost ~135 KB of PSRAM each on average and are freed when the fight ends. The
// player's side is NOT the global `pmd`: the active creature may be a banked
// party member rather than the live pet.
PmdMon btlPmd[2];
int16_t btlPmdDex[2] = { 0, 0 };
// A faint used to swap the next creature in instantly, inside the same call
// that resolved the turn -- which is why it felt like a jump cut. The swap is
// now deferred: the fainted one drops out of frame, and the replacement slides
// in only once the player dismisses that message.
uint32_t btlFaintUntil[2] = { 0, 0 };
uint32_t btlEnterUntil[2] = { 0, 0 };
int8_t btlSwapWho = -1;        // 0 = your side, 1 = the foe's, -1 = nothing due
#define BTL_FAINT_MS 700
#define BTL_ENTER_MS 420
// battle menu: 0 = actions, 1 = moves, 2 = switch list, 3 = run confirm, 4 = items
uint8_t btlMenu = 0;
static const StrId BTL_ITEM_NAME[BI_COUNT] = {
  S_ITEM_POTION, S_ITEM_SUPER_POTION, S_ITEM_FULL_HEAL
};
static const StrId BTL_ITEM_DESC[BI_COUNT] = {
  S_ITEM_POTION_DESC, S_ITEM_SUPER_POTION_DESC, S_ITEM_FULL_HEAL_DESC
};
#define BTL_LUNGE_MS 500
#define BTL_HIT_MS 420
char btlMsg[6][40];
uint8_t btlMsgCount = 0;   // queued lines; a tap shows the next
#define BTL_CELL_W 160
#define BTL_CELL_H 44
#define BTL_GRID_X 69
#define BTL_GRID_Y 274
#define BTL_CELL_X(i) (BTL_GRID_X + ((i) % 2) * (BTL_CELL_W + 8))
#define BTL_CELL_Y(i) (BTL_GRID_Y + ((i) / 2) * (BTL_CELL_H + 8))

// A cell's HIT area is bigger than the cell that is drawn. On the board the two
// bottom buttons were much harder to hit than the top two: the drawn cells are
// only 44 px tall, there was an 8 px dead gap between the rows, and everything
// below the bottom row was dead too -- so a finger landing low, or a touch panel
// reading a few pixels high, missed entirely. Nothing else is tappable in this
// area while the grid is open, so the slop costs nothing.
//
// The gap between the two rows and the two columns is split down the middle, and
// the bottom row additionally claims the empty space beneath it.
#define BTL_HIT_PAD 4
// The bottom row keeps extra room downward, but not so much that it reaches the
// BACK bar below it -- the mistake made once already with BOX and CLOSE.
#define BTL_HIT_BOTTOM 6
// BACK, under the grid: the move and switch screens had no way out except
// choosing something.
// The gym list's EASY/HARD pill. It was 24 px tall, which is half a fingertip.
// Sits between the title and the first leader row. At 72 with a 44 px height it
// ran to 116 and overlapped the first row, which begins at 110 -- introduced
// when the pill was enlarged to a real tap target.
#define GYMDIF_Y 60
#define GYMDIF_H UI_TAP_MIN
#define BTL_BACK_W 190
#define BTL_BACK_H UI_TAP_MIN
#define BTL_BACK_X (233 - BTL_BACK_W / 2)
#define BTL_BACK_Y 384
#define BTL_HIT_X0(i) (BTL_CELL_X(i) - BTL_HIT_PAD)
// The far edges stop one pixel short so the four boxes TILE: the gap between
// two cells is split down the middle with no pixel left over and none shared.
#define BTL_HIT_X1(i) (BTL_CELL_X(i) + BTL_CELL_W + BTL_HIT_PAD - 1)
#define BTL_HIT_Y0(i) (BTL_CELL_Y(i) - BTL_HIT_PAD)
#define BTL_HIT_Y1(i) (BTL_CELL_Y(i) + BTL_CELL_H - 1 + \
                       ((i) / 2 ? BTL_HIT_BOTTOM : BTL_HIT_PAD))

// Which cell a point falls in, or -1. Exposed (not static) so a test can sweep
// the panel and prove there are no dead pixels between the cells -- the bug that
// made the bottom row hard to press was a gap, not a wrong rectangle.
int btlCellIndexAt(int16_t x, int16_t y);

// Used by BOTH the move grid and the switch grid. They had a copy each of the
// same rectangle test, which is exactly how two halves of one control drift.
static inline bool btlCellHit(int i, int16_t x, int16_t y) {
  return x >= BTL_HIT_X0(i) && x <= BTL_HIT_X1(i) &&
         y >= BTL_HIT_Y0(i) && y <= BTL_HIT_Y1(i);
}
#define TRAIN_X 73
#define TRAIN_Y 96
#define TRAIN_W 320
#define TRAIN_H 274
#define TRAIN_ROW_H 56
#define TRAIN_ROW_GAP 8
#define TRAIN_ROW_Y(i) (TRAIN_Y + 54 + (i) * (TRAIN_ROW_H + TRAIN_ROW_GAP))

// las 9 especies con sprite propio en flash (respaldo sin SD): dex -> indice
int flashIdxForDex(int16_t dex) {
  static const int8_t IDX[10] = { -1, 3, 4, 5, 0, 1, 2, 6, 7, 8 };
  return (dex >= 1 && dex <= 9) ? IDX[dex] : -1;
}

#define CX 233  // centro de la pantalla redonda
#define CY 233
#define PET_CY 202  // centro vertical del sprite

static const uint16_t INK_K = 0x18C4;  // spriteColor('k')

// botones de icono siguiendo el arco inferior de la pantalla redonda
// (los exteriores van mas altos para no salirse del circulo)
struct Btn {
  int16_t cx, cy;
  const char *const *icon;
};
// Five across the arc: spacing tightened 62 -> 54 so the outer pair stays far
// enough in to keep its old y. Lifting them instead would have run the row into
// the ENE/HYG bars, which end at y=361 -- the buttons are 52 tall, so any centre
// above 387 overlaps them.
// Four, not five. The ball had its own icon here until it became DEFENCE's
// trainer and moved into the training menu -- at which point tapping it just
// opened the same menu the dumbbell does, two icons for one destination.
// They sit on the panel's curve: y = 406 - dx^2/729.
#define BTN_COUNT 4
// Referred to by NAME, never by literal index. Removing the ball icon shifted
// every index by one and drawButtons() still had `i != 2` meaning LIGHT -- which
// silently made the BATH button the one that wakes the pet.
#define BTN_FOOD  0
#define BTN_LIGHT 1
#define BTN_BATH  2
#define BTN_TRAIN 3
Btn buttons[BTN_COUNT] = {
  { 134, 393, SPR_ICON_FOOD },   // comer
  { 200, 405, SPR_ICON_LIGHT },  // luz
  { 266, 405, SPR_ICON_CLEAN },  // bano
  { 332, 393, SPR_ICON_TRAIN },  // entrenar
};
#define BTN_HALF 30  // boton de 60x60 -- mas grande y mas separado que antes
#define BTN_HIT 40   // radio tactil (un poco mas generoso)

// grietas del huevo (pixeles 'k' sobre el sprite)
static const uint8_t CRACK1[][2] = { {15,8},{16,9},{15,10} };
static const uint8_t CRACK2[][2] = { {11,13},{12,14},{11,15},{20,12},{19,13},{20,14} };
// estrellas del modo noche
static const uint16_t STARS[][2] = { {120,140},{330,120},{370,210},{95,230},{280,90},{160,95} };

bool wasPressed = false;
// eleccion de inicial (primera partida): Bulbasaur / Charmander / Squirtle, 3 filas
// The first-boot starter list is the FRONT of each region's starter array in
// dex.h -- not a copy of it. That array is also the pool a region's first egg
// is drawn from (pet.cpp rollInRegion), where Kanto's five deliberately include
// Pikachu and Eevee; the choice screen shows the canonical three and leaves the
// rest to the egg. starter_test pins the first three of every region, so
// reordering that array cannot silently change the first screen anyone sees.
#define STARTER_SHOWN 3
int16_t starterOf(uint8_t region, uint8_t i) {
  const RegionInfo &rg = REGIONS[region % REGION_COUNT];
  if (i >= rg.starterCount) i = 0;
  return rg.starters[i];
}
uint8_t starterCountShown(uint8_t region) {
  uint8_t n = REGIONS[region % REGION_COUNT].starterCount;
  return n < STARTER_SHOWN ? n : STARTER_SHOWN;
}

// First boot runs region -> starter. This is NOT persisted: a reset between the
// two lands back on the region, which is the harmless direction to fail in --
// nothing has been chosen yet, and pet.setRegion() is idempotent.
static bool starterRegionDone = false;
#define STARTER_ROW_Y 110
#define STARTER_ROW_H 70
#define STARTER_ROW_GAP 8
// boton-CTA de evolucion (centrado, mitad de pantalla)
#define EVO_BTN_W 256
#define EVO_BTN_H 64
#define EVO_BTN_X (CX - EVO_BTN_W / 2)
#define EVO_BTN_Y 172
// boton-CTA de despedida (mas ancho: lleva el nombre + frase)
#define FAR_BTN_W 408
#define FAR_BTN_H 58
#define FAR_BTN_X (CX - FAR_BTN_W / 2)
#define FAR_BTN_Y 176
// el CST9217 avisa por el pin INT cuando hay datos tactiles; lo usamos para no
// leer el bus I2C mientras el chip esta dormido (esa lectura se colgaba ~1s)
volatile bool gTouchIrq = false;
void IRAM_ATTR touchIsr() { gTouchIrq = true; }
uint32_t lastRender = 0;
// proteccion del AMOLED: atenuado por inactividad
uint32_t lastInteract = 0;
// Screen brightness 1..5, set on the settings screen and kept in its own NVS
// namespace so the pet's save format is untouched.
static const uint8_t BRIGHT_LV[5] = {60, 100, 140, 180, 230};
uint8_t gBrightLvl = 4;
uint8_t dimStage = 0;        // 0 despierto, 1 atenuado (90s), 2 casi apagado (5min)
bool swallowGesture = false; // el toque que despierta no acciona nada
uint32_t holdStart = 0;     // pulsacion larga sobre el bicho
uint32_t confirmUntil = 0;  // dialogo "soltar?" activo hasta este millis
uint8_t choiceKind = 0;     // dialogo de decision: 0 ninguno, 1 evolucion, 2 despedida
uint32_t choiceUntil = 0;   // se cierra solo a este millis
int16_t tX0, tY0, tXl, tYl; // gesto en curso (inicio y ultima posicion)
uint32_t tStart = 0;
bool holdFired = false;

void setup() {
  Serial.setRxBufferSize(8192);  // la transferencia a SD llega en bloques de 2 KB
  Serial.begin(115200);
  // CRITICO: sin esto, Serial.print BLOQUEA el juego cuando no hay un
  // monitor serie abierto en el host (el bufer TX del USB CDC se llena
  // y nadie lo vacia) -> con timeout 0 los mensajes se descartan
  Serial.setTxTimeoutMs(0);
  Serial.printf("TamaPoke fw v%s\n", FW_VERSION);
  bootReport();   // why the last run ended, and what it was doing
  loadLang();  // idioma guardado (ES por defecto)
  {
    Preferences bp;
    if (bp.begin("tkids", true)) {
      uint8_t b = bp.getUChar("bright", 4);
      gBrightLvl = (b >= 1 && b <= 5) ? b : 4;
      // a missing, short or implausible record is ignored: factory mapping
      TouchCalibration saved;
      const bool haveCal = bp.getBytes("touchcal", &saved, sizeof(saved)) == sizeof(saved) && saved.valid();
      touchCalibration = haveCal ? saved : TouchCalibration();
      touchCalPrev = touchCalibration;
      gTouchCalOffer = !haveCal && !bp.isKey("tcask");   // offered once, on a first start (see below)
      bp.end();
    }
  }
  pinMode(0, INPUT_PULLUP);   // BOOT button (GPIO0) opens the settings screen
  Wire.begin(IIC_SDA, IIC_SCL);
  // CST9217 (tactil), AXP2101 (PMU) y PCF85063 (RTC) comparten este bus I2C.
  // Red de seguridad para PMU/RTC (SensorLib NO respeta este timeout en el
  // tactil; el cuelgue del tactil dormido se resuelve gateando por INT, ver
  // handleTouch).
  Wire.setTimeOut(50);

  // CRITICO: encender la alimentacion del panel (BLDO1=OLED VDD 3.3V) ANTES de
  // inicializar el display. Si el PMU se reseteo (drenaje total), este rail
  // queda OFF y la pantalla se ve negra aunque el resto de la placa funcione.
  pmuEnablePanel();

  // QSPI a 80MHz (por defecto 40): el flush del framebuffer es el cuello de
  // botella del fps (~56ms a 40MHz). Si el panel mostrara basura, bajar a 40M.
  if (!gfx->begin(80000000)) Serial.println("gfx->begin() fallo");
  panel->setBrightness(180);

  touch.setPins(TP_RESET, TP_INT);
  bool touchOk = false;
  for (int i = 0; i < 3 && !touchOk; i++) {  // a veces falla al primer intento
    touchOk = touch.begin(Wire, 0x5A, IIC_SDA, IIC_SCL);
    if (!touchOk) delay(150);
  }
  if (!touchOk) Serial.println("CST9217 no detectado");
  // begin() deja el chip en modo comando (lee la identidad y no sale);
  // hace falta un reset por hardware para que vuelva a reportar toques
  touch.reset();
  touch.setMaxCoordinates(LCD_WIDTH, LCD_HEIGHT);
  touch.setMirrorXY(true, true);  // el panel esta montado girado 180 grados
  // INT activo-bajo: salta cuando hay datos. Gatea las lecturas I2C (ver loop)
  pinMode(TP_INT, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(TP_INT), touchIsr, FALLING);

  party.begin();
  imuStepsBegin();   // step counter for the coin economy
  pet.begin();
  // first-time setup: a brand-new game on a board with no touch calibration is
  // offered the touch check once, before choosing a region (CHECK or SKIP)
#ifdef TAMAPOKE_EMULATOR
  // the desktop host has no real panel: only offered when a test asks for it
  // (TOUCHCAL_FIRSTRUN=1), so every other first-start test keeps its own flow
  if (!getenv("TOUCHCAL_FIRSTRUN")) gTouchCalOffer = false;
#endif
  touchCalAsk = gTouchCalOffer && pet.awaitingStarter();
  sdBegin();
  // Kids build: a flash with "erase" empties the save. If the SD has a valid backup, bring it back
  // before the starter screen ever shows, then restart so every module reloads it.
  if (pet.awaitingStarter() && sdBackupRestoreFresh()) { delay(200); ESP.restart(); }
  thumbs.load();

  // reloj real: aplica el tiempo que estuvo apagado
  rtcBegin();
  batBegin();
  pwrSetup();
  uint32_t e = rtcEpoch();
  if (e == 0) {
    rtcSetEpoch(1767225600UL);  // RTC virgen: semilla (la hora absoluta da igual,
    e = rtcEpoch();             // solo importan las diferencias)
    Serial.println("RTC sin hora: sembrado, sin progresion offline esta vez");
  }
  pet.syncClock(e);
  // welcome home after a long power-off (capped at the two weeks syncClock applies,
  // so the millisecond figure can never wrap a 32-bit counter)
  cmpGreet.bootAway(millis(), (pet.awayMinutes > 14UL * 24 * 60 ? 14UL * 24 * 60 : pet.awayMinutes) * 60000UL);

  audioBegin();  // ES8311 + I2S + amplificador (suena un jingle de arranque)

  lastInteract = millis();
}

// carga/descarga el sprite de SD cuando cambia la especie
void ensureMon() {
  if (pet.speciesId == monFor && monShinyFor == pet.shiny && !sdDirty) return;
  sdDirty = false;
  monFor = pet.speciesId;
  monShinyFor = pet.shiny;
  mon.unload();
  pmd.unload();
  // Evolving: keep the old form's outline for the flash before its pack goes,
  // so only one premium pack is ever resident.
  premEvoSil.release();
  if (pet.evolving() && prem.loaded && prem.dex != pet.speciesId)
    prem.silhouette(premium::A_IDLE, 0, premEvoSil, premMaskAlloc);
  prem.unload();
  premDir = premium::Director();
  beh = {};
  if (pet.speciesId >= 1 && pet.speciesId <= DEX_COUNT) {
    pmd.load(pet.speciesId, pet.shiny);          // principal: PMD
    if (!pmd.loaded) mon.load(pet.speciesId, pet.shiny);  // respaldo: B/N
    // premium art is drawn in the species' normal colours only
    else if (!pet.shiny) loadPremium(prem, pet.speciesId);
  }
}

void loop() {
  uint32_t now = millis();
  pet.update(now);

  // The link is pumped here rather than from the LAN screen, because it has to
  // keep running through the battle too: linkNowPoll() drains what the radio
  // parked on the WiFi task, and tick() is what resends a lost packet and gives
  // up on a peer that has gone quiet.
  if (lan.live()) {
    linkNowPoll();
    lan.tick(now);
  }

  // avisa con un sonido cuando el bicho pasa a estar listo para evolucionar
  // (incluye el caso de cumplir al despertar). canEvolveNow es false durmiendo.
  static bool wasEvoReady = false;
  bool evoReady = pet.wantEvolveButton();
  if (evoReady && !wasEvoReady) sfxPlay(SFX_MEDAL);
  wasEvoReady = evoReady;
  if (!pet.awaitingStarter()) sdBackupTick(rtcEpoch(), now);   // kids build: one SD backup per real day (never of an empty save)

  handleTouch();
  companionLoop(now);
  handleSerial();
  ensureMon();

  // A sprite pack can arrive long after the card was mounted: the web installer
  // streams it over PUT into the FIRMWARE THAT IS ALREADY RUNNING. gRegionArt was
  // computed once in sdBegin(), so without this the region a player just spent ten
  // minutes downloading stayed greyed out reading NEEDS PACK until they rebooted --
  // indistinguishable, from the player's side, from the download having failed.
  // Quietly, because the host is still parsing this serial stream.
  if (sdArtDirty) {
    sdArtDirty = false;
    sdScanRegionArt(false);
  }

  // A farewell or release just finished: the creature is waiting for a slot.
  // With room it simply joins; with a full party the player is taken straight
  // to the party screen to choose who it replaces, or to let it go.
  if (pet.endedKind != CER_NONE && !partyPick) {
    // party first, then the box; only a full box makes it your choice
    if (party.add(pet.endedMon) || party.boxAdd(pet.endedMon)) {
      snprintf(partyBannerName, sizeof(partyBannerName), "%s",
               pet.endedMon.nick[0] ? pet.endedMon.nick : DEX_TBL[pet.endedMon.dex].name);
      partyBannerUntil = now + 3500;
      pet.endedKind = CER_NONE;
      sfxPlay(SFX_MEDAL);
    } else {
      partyPick = true;
      partyOpen = true;
      menuOpen = false;
    }
  }

  // pulsacion corta del PWR: pantalla on/off
  static uint32_t lastPwr = 0;
  if (now - lastPwr > 250) {
    lastPwr = now;
    if (pwrShortPressed()) {
      screenOff = !screenOff;
      pet.setScreenOff(screenOff);   // asleep only if it is also night
      if (!screenOff) lastInteract = now;
    }
  }

  // BOOT button: opens the settings screen from the main screen, closes it again
  {
    static bool lastBoot = false;
    static uint32_t bootAt = 0;
    bool down = digitalRead(0) == LOW;
    if (down && !lastBoot && now - bootAt > 300) {
      bootAt = now;
      if (screenOff || dimStage > 0) {
        lastInteract = now;               // a dark panel: the press just wakes it
        if (screenOff) { screenOff = false; pet.setScreenOff(false); }
      } else if (touchCalOpen || touchCalVerify) {
        touchCalCancel();                 // the previous mapping stays
        swallowGesture = true;
      } else if (clockOpen) {
        clockOpen = false;
      } else if (uiCurrentScreen() == SCR_MAIN) {
        openClock();
        sfxPlay(SFX_TAP);
        lastInteract = now;
      }
    }
    // recovery: holding BOOT for 5 seconds restores the factory touch mapping,
    // so a bad calibration can never lock anyone out of the menus
    static uint32_t downSince = 0; static bool resetDone = false;
    if (down && !lastBoot) { downSince = now; resetDone = false; }
    if (down && !resetDone && downSince && now - downSince >= 5000) { resetDone = true; touchCalFactory(); sfxPlay(SFX_MEDAL); }
    lastBoot = down;
  }

  // steps -> coins: the accelerometer FIFO is drained every pass (it rate-limits
  // itself) and the counted steps are handed to the pet every 5 s
  imuStepsPump(now);
  {
    static uint32_t lastStepRead = 0;
    if (now - lastStepRead > 5000) {
      lastStepRead = now;
      uint16_t st = imuStepsTake();
      if (st) {
        uint32_t e = rtcEpoch();
        pet.addSteps(st, e ? e / 86400 : pet.stepsDay);
      }
    }
  }

  chessAiStep(now);
  actStep(now);
  musicSync();
  audioHold(gameOpen || sackOpen || spdOpen);   // amplifier stays awake during a minigame

  // Touch handling can set lastInteract after the loop's initial timestamp.
  // Use a fresh timestamp so idle time cannot underflow and dim the display.
  updateBrightness(millis());

  // vuelca el autoguardado periodico SOLO con la pantalla atenuada/apagada o
  // durmiendo: la escritura a NVS congela ~1s ambos cores (caché de flash off),
  // y aqui no hay animacion que se corte ni dedo esperando respuesta. Con 90s
  // de inactividad la pantalla ya atenua, asi que se vuelca enseguida; el uso
  // activo persiste igual por los guardados de cada accion (comer/jugar/...).
  if (pet.savePending() && (screenOff || dimStage >= 1 || pet.sleeping)) {
    pet.flushSave();
  }

  // anota la hora real cada 30 s (se persiste en cada save del juego)
  static uint32_t lastClock = 0;
  if (now - lastClock > 30000) {
    lastClock = now;
    uint32_t e = rtcEpoch();
    if (e) pet.lastSeenEpoch = e;
  }

  // latido de salud cada 5 min (para el soak test; se descarta si no hay monitor)
  static uint32_t lastHealth = 0;
  if (now - lastHealth > 300000) {
    lastHealth = now;
    Serial.printf("HEALTH up=%lus heap=%lu min=%lu\n", (unsigned long)(now / 1000),
                  (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap());
  }

  // 85 ms en juego/saco: margen seguro para que el redibujado no pise el envio
  // DMA del frame anterior (a 40-65 ms solapaba y causaba flashes negros; con
  // sprites grandes el dibujo tarda mas, asi que se deja colchon)
  // Battery: no drawing while the screen is off, and a slower refresh once it has dimmed
  // (the picture is barely visible then). Waking redraws at once because lastRender is old.
  uint32_t frameMs = (gameOpen || sackOpen || spdOpen) ? 85 : (dimStage >= 2 ? 250 : 100);
  if (!screenOff && now - lastRender >= frameMs) {
    lastRender = now;
    const uint32_t t0 = micros();
    render();
    // A9 diagnostics: how long a frame takes to draw (reported by HEALTH, then reset)
    const uint32_t dt = micros() - t0;
    gFrameUsSum += dt; gFrameN++; if (dt > gFrameUsMax) gFrameUsMax = dt;
  }

  // Battery: give the CPU a rest between passes instead of spinning flat out. A short nap
  // while awake (touch still reads every few ms), longer when dark. At 80 MHz with the
  // screen off the chip draws far less; it is back at 240 MHz the moment the screen wakes.
  {
    static uint32_t curMhz = 240;
    uint32_t want = (screenOff && !lan.live()) ? 80 : 240;
    if (want != curMhz) { curMhz = want; setCpuFrequencyMhz(want); }
    delay(screenOff ? 40 : (dimStage >= 2 ? 15 : 3));
  }
}

// brillo segun sueno + inactividad (proteccion del AMOLED)
void updateBrightness(uint32_t now) {
  // los eventos visibles despiertan la pantalla solos
  if (pet.evolving() || pet.ceremony || pet.eating() || pet.showHeart()) {
    lastInteract = now;
  }
  uint32_t idle = now - lastInteract;
  dimStage = (idle > 300000) ? 2 : (idle > 90000) ? 1 : 0;
  uint8_t target = pet.sleeping ? 25 : BRIGHT_LV[gBrightLvl - 1];
  if (dimStage == 1) target = pet.sleeping ? 10 : 60;
  else if (dimStage == 2) target = 8;
  if (screenOff) target = 0;
  static uint8_t current = 255;
  if (target != current) {
    current = target;
    panel->setBrightness(target);
  }
}

// ---------- consola serie (provision de SD + depuracion) ----------

void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;
  if (sdSerialCommand(line)) return;

  if (line == "HATCH") {
    pet.eggTap(); pet.eggTap(); pet.eggTap();
    Serial.println("DONE");
  } else if (line.startsWith("SPEC ")) {
    int n = line.substring(5).toInt();
    if (n >= 1 && n <= DEX_COUNT) {
      pet.prevSpeciesId = pet.speciesId;
      pet.speciesId = n;
      Serial.printf("especie #%d %s\n", n, DEX_TBL[n].name);
    }
    Serial.println("DONE");
  } else if (line.startsWith("LVL ")) {
    // level() is 1 + age/rate, so the age for level N is (N-1) rates -- this
    // used to set N and hand back N+1, which is a poor thing for a command
    // named LVL to do when it is what every balance check is anchored on.
    long want = line.substring(4).toInt();
    if (want < 1) want = 1;
    if (want > MAX_LEVEL) want = MAX_LEVEL;
    pet.ageMinutes = (uint32_t)(want - 1) * MINUTES_PER_LEVEL;
    pet.saveNow();
    Serial.printf("lvl=%u\n", pet.level());
  } else if (line.startsWith("MISS ")) {
    // MISS <n>: sets the care mistakes -- "descuidos", the desc= on STATS.
    // Each one pushes every evolution threshold up a level, so a creature that
    // was neglected early evolves late; MISS 0 forgives that. Its sibling
    // commands are IV, TR and LVL.
    long m = line.substring(5).toInt();
    if (m < 0) m = 0;
    if (m > 255) m = 255;
    pet.careMistakes = (uint8_t)m;
    pet.saveNow();
    Serial.printf("desc=%u\n", pet.careMistakes);
  } else if (line.startsWith("TR ")) {
    // TR <atk> <def> <spe>: sets the TRAINING (this game's EVs), for testing a
    // fully-raised creature without playing the minigames for an hour. Each is
    // clamped to trMaxFor(iv), the same IV-bound ceiling the games enforce, so
    // this cannot produce a creature the player could not have raised.
    int v[3] = { 0, 0, 0 };
    int n = sscanf(line.c_str() + 3, "%d %d %d", &v[0], &v[1], &v[2]);
    if (n >= 1) {
      int a = v[0], d = (n >= 2) ? v[1] : v[0], e = (n >= 3) ? v[2] : v[0];
      pet.trAtk = (uint8_t)(a < 0 ? 0 : (a > pet.trMaxAtk() ? pet.trMaxAtk() : a));
      pet.trDef = (uint8_t)(d < 0 ? 0 : (d > pet.trMaxDef() ? pet.trMaxDef() : d));
      pet.trSpe = (uint8_t)(e < 0 ? 0 : (e > pet.trMaxSpe() ? pet.trMaxSpe() : e));
      pet.saveNow();
    }
    Serial.printf("tr=%u/%u/%u topes=%u/%u/%u\n", pet.trAtk, pet.trDef, pet.trSpe,
                  pet.trMaxAtk(), pet.trMaxDef(), pet.trMaxSpe());
  } else if (line.startsWith("IV ")) {
    // IV <fue> <def> <vel> <vit>: fija los valores individuales (pruebas).
    // Con "IV 31 31 31 31" se ve el techo; con "IV 8 8 8 8" el suelo.
    int v[4] = { 16, 16, 16, 16 };
    int n = sscanf(line.c_str() + 3, "%d %d %d %d", &v[0], &v[1], &v[2], &v[3]);
    if (n >= 1) {
      for (int i = 0; i < 4; i++) v[i] = v[i] < 0 ? 0 : (v[i] > 31 ? 31 : v[i]);
      pet.ivAtk = v[0];
      pet.ivDef = (n >= 2) ? v[1] : v[0];
      pet.ivSpe = (n >= 3) ? v[2] : v[0];
      pet.ivHp = (n >= 4) ? v[3] : v[0];
      if (pet.trAtk > pet.trMaxAtk()) pet.trAtk = pet.trMaxAtk();
      if (pet.trDef > pet.trMaxDef()) pet.trDef = pet.trMaxDef();
      if (pet.trSpe > pet.trMaxSpe()) pet.trSpe = pet.trMaxSpe();
    }
    pet.saveNow();   // IV used to change RAM only and never write
    Serial.printf("iv=%u/%u/%u/%u topes=%u/%u/%u\n", pet.ivAtk, pet.ivDef,
                  pet.ivSpe, pet.ivHp, pet.trMaxAtk(), pet.trMaxDef(), pet.trMaxSpe());
    Serial.println("DONE");
  } else if (line.startsWith("TIME ")) {
    uint32_t e = (uint32_t)line.substring(5).toInt();
    rtcSetEpoch(e);
    pet.setClock(e);
    Serial.printf("rtc=%lu\n", (unsigned long)rtcEpoch());
    Serial.println("DONE");
  } else if (line.startsWith("RTCSET ")) {  // solo RTC (simular apagados en pruebas)
    rtcSetEpoch((uint32_t)line.substring(7).toInt());
    Serial.printf("rtc=%lu\n", (unsigned long)rtcEpoch());
    Serial.println("DONE");
  } else if (line == "TIME") {
    Serial.printf("rtc=%lu\n", (unsigned long)rtcEpoch());
    Serial.println("DONE");
  } else if (line == "GAL") {
    galleryOpen = !galleryOpen;
    galleryDetail = 0;
    galleryDirty = true;
    unloadGalleryArt();
    Serial.println("DONE");
  } else if (line == "EGGS") {
    // simula 20 tiradas de huevo (no cambia el estado del juego)
    for (int i = 0; i < 20; i++) {
      int16_t d = pet.pickEggSpecies();
      Serial.printf("%d:%s(r%u) ", d, DEX_TBL[d].name, DEX_TBL[d].rarity);
    }
    Serial.println();
    Serial.println("DONE");
  } else if (line.startsWith("EGG ")) {
    // EGG <dex> [shiny]: hatch a chosen species right now. The legendary and
    // shiny IV guarantees only apply at hatch time, so this is the only way to
    // exercise them on hardware (SHINY below just toggles the flag afterwards).
    int dex = 0, sh = 0;
    int n = sscanf(line.c_str() + 4, "%d %d", &dex, &sh);
    if (n >= 1 && dex >= 1 && dex <= DEX_COUNT) {
      pet.dbgHatchAs(dex, sh != 0);
      Serial.printf("%s%s iv=%u/%u/%u/%u\n", DEX_TBL[dex].name,
                    pet.shiny ? " *SHINY*" : "", pet.ivAtk, pet.ivDef,
                    pet.ivSpe, pet.ivHp);
    }
    Serial.println("DONE");
  } else if (line.startsWith("BATTLE")) {
    // BATTLE <dex> [level] -- the only way in until the trainer roster exists
    int dex = 0, lvl = 0;
    int n = sscanf(line.c_str() + 6, "%d %d", &dex, &lvl);
    if (n >= 1 && dex >= 1 && dex <= DEX_COUNT) {
      startBattle(dex, lvl > 0 ? (uint8_t)lvl : pet.level());
      Serial.printf("battle vs %s Lv.%u\n", DEX_TBL[dex].name, btlFoe.level);
    } else {
      Serial.println("uso: BATTLE <dex> [nivel]");
    }
    Serial.println("DONE");
  } else if (line == "SHINY") {  // alterna shiny del actual (pruebas)
    pet.shiny = !pet.shiny;
    Serial.printf("shiny=%d\n", pet.shiny);
    Serial.println("DONE");
  } else if (line.startsWith("NICK ")) {
    pet.rename(line.substring(5).c_str());
    Serial.printf("nick=%s\n", pet.nick);
    Serial.println("DONE");
  } else if (line == "CAREDAY") {  // simula un dia nuevo cuidado (pruebas)
    pet.setClock(pet.lastSeenEpoch + 86400);
    pet.caress();
    Serial.printf("streak=%u bond=%u medals=0x%X\n", pet.streak, pet.bond, pet.medals);
    Serial.println("DONE");
  } else if (line == "BYE") {
    pet.startFarewell();
    Serial.println("DONE");
  } else if (line == "BEEP") {
    sfxPlay(SFX_HATCH);  // prueba de audio
    Serial.println("DONE");
  } else if (line == "EXPORT") {
    // Prints the whole save as a block of IMPORT commands. Pasting that block
    // back is the restore -- there is no separate format to get wrong, and no
    // single 2000-character line for a terminal to mangle.
    static uint8_t buf[2048];
    size_t n = saveExport(buf, sizeof(buf));
    if (!n) { Serial.println("EXPORT FAIL"); return; }
    Serial.printf("# TamaPoke save, %u bytes. Paste this whole block back.\n",
                  (unsigned)n);
    for (size_t i = 0; i < n; i += 48) {
      Serial.print("IMPORT ");
      for (size_t j = i; j < i + 48 && j < n; j++) Serial.printf("%02X", buf[j]);
      Serial.println();
    }
    Serial.println("IMPORT");        // the empty one commits
  } else if (line.startsWith("IMPORT")) {
    // IMPORT <hex>   append a chunk
    // IMPORT         commit what has been appended
    static uint8_t in[2048];
    static size_t inN = 0;
    String hex = line.substring(6);
    hex.trim();
    if (hex.length()) {
      if (hex.length() & 1) { Serial.println("IMPORT ODD"); inN = 0; return; }
      for (size_t i = 0; i + 1 < (size_t)hex.length(); i += 2) {
        if (inN >= sizeof(in)) { Serial.println("IMPORT FULL"); inN = 0; return; }
        auto nyb = [](char c) -> int {
          if (c >= '0' && c <= '9') return c - '0';
          if (c >= 'A' && c <= 'F') return c - 'A' + 10;
          if (c >= 'a' && c <= 'f') return c - 'a' + 10;
          return -1;
        };
        const char *hs = hex.c_str();
        int hi = nyb(hs[i]), lo = nyb(hs[i + 1]);
        if (hi < 0 || lo < 0) { Serial.println("IMPORT BAD"); inN = 0; return; }
        in[inN++] = (uint8_t)((hi << 4) | lo);
      }
      return;                        // silent while collecting
    }
    if (!inN) { Serial.println("IMPORT EMPTY"); return; }
    bool ok = saveImport(in, inN);
    Serial.println(ok ? "IMPORT OK" : "IMPORT REJECTED");
    inN = 0;
    if (ok) { Serial.println("DONE"); delay(100); ESP.restart(); }
  } else if (line == "WIPE") {
    sdBackupDelete();       // kids build: a deliberate WIPE also removes the SD backup
    pet.factoryReset();     // borra NVS y reinicia -> partida nueva (eleccion de inicial)
    Serial.println("DONE");
    delay(100);
    ESP.restart();
  } else if (line.startsWith("PARTY")) {
    // PARTY          list the party
    // PARTY <dex>    bank a level-50 specimen (fills slots up for testing)
    // PARTY CLEAR    empty it
    String arg = line.substring(5);
    arg.trim();
    if (arg == "CLEAR") {
      for (int i = 0; i < PARTY_SLOTS; i++) party.releaseAt(i);
    } else if (arg.length()) {
      int d = arg.toInt();
      if (d >= 1 && d <= DEX_COUNT) {
        PartyMon m;
        m.dex = d;
        m.level = 50;
        m.ivAtk = m.ivDef = m.ivSpe = m.ivHp = 20;
        m.trAtk = m.trDef = m.trSpe = 50;
        Serial.println(party.add(m) ? "added" : "party full");
      }
    }
    Serial.printf("party %u/%u:", party.count(), PARTY_SLOTS);
    for (int i = 0; i < PARTY_SLOTS; i++) {
      const PartyMon &m = party.slots[i];
      if (m.empty()) Serial.print(" -");
      else Serial.printf(" %s%s(nv%u)", DEX_TBL[m.dex].name, m.shiny ? "*" : "", m.level);
    }
    Serial.println();
    Serial.println("DONE");
  } else if (line == "REG") {
    Serial.printf("pokedex %u/%u:", pet.registeredCount(), DEX_COUNT);
    for (int i = 1; i <= DEX_COUNT; i++)
      if (pet.isRegistered(i)) Serial.printf(" %d", i);
    Serial.println();
    Serial.println("DONE");
  } else if (line == "HEALTH") {
    Serial.printf("up=%lus heap=%lu min=%lu sd=%d mon=%d\n",
                  (unsigned long)(millis() / 1000), (unsigned long)ESP.getFreeHeap(),
                  (unsigned long)ESP.getMinFreeHeap(), sdReady, pmd.loaded || mon.loaded);
    // PSRAM is where the sprites and the framebuffer live, so a memory problem
    // shows up here long before it shows up in the heap figure above.
    Serial.printf("psram=%u screen=%s btlspr=%d/%d\n", (unsigned)ESP.getFreePsram(),
                  SCREEN_NAME[uiCurrentScreen() % SCR_COUNT],
                  btlPmd[0].loaded ? 1 : 0, btlPmd[1].loaded ? 1 : 0);
    // A9 commissioning: fragmentation (largest free PSRAM block), the premium
    // packs in memory, and frame draw time since the last HEALTH
    Serial.printf("psram_largest=%u prem=%d foe=%d frames=%lu avg_ms=%.1f max_ms=%.1f\n",
                  (unsigned)ESP.getMaxAllocPsram(), prem.loaded ? prem.dex : 0, premFoe.loaded ? premFoe.dex : 0,
                  (unsigned long)gFrameN, gFrameN ? gFrameUsSum / 1000.0 / gFrameN : 0.0, gFrameUsMax / 1000.0);
    gFrameUsSum = 0; gFrameN = 0; gFrameUsMax = 0;
    Serial.println("DONE");
  } else if (line == "TOUCHCAL") {           // A9: the touch mapping in use
    Serial.printf("touchcal left=%d right=%d top=%d bottom=%d %s\n", touchCalibration.left, touchCalibration.right,
                  touchCalibration.top, touchCalibration.bottom,
                  (touchCalibration.left == 70 && touchCalibration.right == 396 && touchCalibration.top == 70 && touchCalibration.bottom == 396) ? "(factory)" : "(calibrated)");
    Serial.println("DONE");
  } else if (line == "TOUCHCAL RESET") {     // A9: serial recovery to factory touch
    touchCalFactory();
    Serial.println("touchcal factory");
    Serial.println("DONE");
  } else if (line == "STATS") {
    Serial.printf("spec=%d nv=%u com=%u fel=%u ene=%u lim=%u desc=%u sd=%d mon=%d bat=%d usb=%d rtc=%lu\n",
                  pet.speciesId, pet.level(), pet.fullness, pet.joy, pet.energy,
                  pet.hygiene, pet.careMistakes, sdReady, mon.loaded,
                  batPercent(), usbPresent(), (unsigned long)rtcEpoch());
    Serial.printf("peso=%u fue=%u def=%u vel=%u vit=%u baya=%d\n",
                  pet.weight, pet.atkStat(), pet.defStat(), pet.speStat(),
                  pet.vitStat(), pet.berryKnown);
    Serial.printf("iv=%u/%u/%u/%u tr=%u/%u/%u topes=%u/%u/%u\n",
                  pet.ivAtk, pet.ivDef, pet.ivSpe, pet.ivHp,
                  pet.trAtk, pet.trDef, pet.trSpe,
                  pet.trMaxAtk(), pet.trMaxDef(), pet.trMaxSpe());
    Serial.printf("shiny=%d streak=%u/%u bond=%u medals=0x%X(%u) nick=%s\n",
                  pet.shiny, pet.streak, pet.bestStreak, pet.bond, pet.medals,
                  pet.totalMedals, pet.nick);
    Serial.println("DONE");
  }
}

// ---------- entrada tactil ----------

bool inPetZone(int16_t x, int16_t y) {
  return x > 110 && x < 356 && y > 95 && y < 310;
}

// el toque se resuelve al LEVANTAR el dedo para distinguir tap de deslizar
void handleTouch() {
  static uint32_t lastPoll = 0;
  if (millis() - lastPoll < 20) return;  // 50 Hz le sobra a un dedo
  lastPoll = millis();
  // solo tocamos el bus si el chip aviso por INT o si el dedo sigue abajo (hay
  // que detectar el levantamiento). Leer el CST9217 dormido se colgaba ~1s y
  // congelaba el loop entero; SensorLib no respeta el timeout de Wire.
  if (!gTouchIrq && !wasPressed) return;
  gTouchIrq = false;
  int16_t x = 0, y = 0;
  const TouchPoints &points = touch.getTouchPoints();
  bool pressed = points.hasPoints();
  if (pressed) {
    const TouchPoint &point = points.getPoint(0);
    x = point.x;
    y = point.y;
  }
  if (pressed && !touchCalOpen) {
    const CalTouchPoint corrected = touchCalibration.correct({x, y});
    x = corrected.x;
    y = corrected.y;
  }

  // Paint owns the complete touch gesture so drags never fall through to pet
  // care or global swipe navigation. A touch on a dim/off display only wakes it.
  static bool paintWakeOnly = false;
  static bool paintOwnsGesture = false;
  if (paintOpen || paintOwnsGesture) {
    if (pressed && !wasPressed) {
      paintOwnsGesture = true;
      paintWakeOnly = (dimStage > 0) || screenOff;
      if (screenOff) pet.setScreenOff(false);
      screenOff = false;
      lastInteract = millis();
    }
    if (paintOpen && !paintWakeOnly) paintTouch(x, y, pressed, wasPressed);
    if (!pressed && wasPressed) {
      paintWakeOnly = false;
      paintOwnsGesture = false;
      lastInteract = millis();
    }
    wasPressed = pressed;
    return;
  }

  // saco de entrenamiento: cada toque cuenta al instante (aporrear rapido)
  if (sackOpen) {
    if (pressed && !wasPressed) {
      lastInteract = millis();
      if (y < 72) leaveSack();       // tocar arriba = salir, conservando lo ganado
      else sackTap();
    }
    wasPressed = pressed;
    return;
  }

  if (pressed && !wasPressed) {  // empieza el gesto
    tX0 = tXl = x;
    tY0 = tYl = y;
    tStart = millis();
    holdFired = false;
    swallowGesture = (dimStage > 0) || screenOff;  // si estaba a oscuras, solo despierta
    if (screenOff) pet.notifyScreenOn();           // screen on; creature stays asleep until it is cared for
    screenOff = false;
    lastInteract = millis();
  } else if (pressed) {  // sigue apoyado
    tXl = x;
    tYl = y;
    // pulsacion larga sin moverse sobre el bicho -> dialogo de soltar
    //
    // Gated on the MAIN screen, not on a hand-maintained list of screens to
    // exclude. That list had gallery/card/keyboard/clock on it and nothing
    // else, so the hold still fired on the party, box, gym, battle, player and
    // menu screens -- every one of which draws something inside inPetZone.
    // On the party screen it was genuinely dangerous: the grid overlaps the
    // zone, so holding a party slot opened "release the live pet?", and that
    // dialog's YES box sits on top of party slot 4. Hold a slot, tap where you
    // think a creature is, lose the creature you are actually raising.
    // One question with one answer, so a new screen cannot be forgotten.
    if (!holdFired && !swallowGesture && uiCurrentScreen() == SCR_MAIN && millis() - tStart > 3000 &&
        abs(tXl - tX0) < 30 && abs(tYl - tY0) < 30 && inPetZone(tX0, tY0) &&
        !pet.isEgg() && !confirmUntil && !pet.ceremony) {
      confirmUntil = millis() + 10000;
      holdFired = true;
    }
  } else if (wasPressed) {  // levanta el dedo: resolver gesto
    lastInteract = millis();
    int dx = tXl - tX0, dy = tYl - tY0;
    uint32_t dt = millis() - tStart;
    if (!holdFired && !swallowGesture) {
      if (abs(dx) > 80 && abs(dy) < 70 && dt < 800) onSwipe(dx > 0 ? 1 : -1);
      else if (abs(dy) > 80 && abs(dx) < 70 && dt < 800) onSwipeV(dy > 0 ? 1 : -1);
      else if (dt < 1500 && abs(dx) < 40 && abs(dy) < 40) onTap(tX0, tY0);
    }
  }
  wasPressed = pressed;
}

// deslizar vertical: abre/cierra la ficha del bicho

void openClock();  // prototipo

void onSwipeV(int dir) {
  if (paintOpen) return;
  if (pet.awaitingStarter()) return;  // bloqueado durante la eleccion de inicial
  if (uiCurrentScreen() == SCR_DEXPICK || uiCurrentScreen() == SCR_GYMPICK)
    return;                 // on the chooser, vertical does nothing: pick a row
  if (menuOpen) { menuOpen = false; return; }   // any swipe closes the menu
  if (battleOpen) return;   // no swiping out of a fight
  if (pickOpen) { pickOpen = false; return; }
  if (lanOpen) { lanLeave(); lanOpen = false; return; }
  if (gymOpen) {
    // Same gesture as the Pokedex: vertical changes region, horizontal pages.
    gymRegion = (uint8_t)((gymRegion + (dir > 0 ? 1 : GYM_REGIONS - 1)) % GYM_REGIONS);
    gymPage = 0;
    sfxPlay(SFX_TAP);
    return;
  }
  if (playerOpen) { playerOpen = false; return; }
  if (trainOpen) { trainOpen = false; return; }
  if (chessOpen) return;               // a chess game is only left with its BACK button
  if (actOpen) return;                 // so are the activities
  if (shopOpen) { shopOpen = false; return; }
  if (movePickOpen) { movePickOpen = false; return; }
  if (boxOpen) { boxOpen = false; boxSel = 0; return; }   // vertical backs out
  if (partyOpen) {
    if (partyDetail) { partyDetail = 0; return; }
    if (partyPick) { partyPick = false; pet.endedKind = CER_NONE; }
    partyOpen = false;
    return;
  }
  // Either minigame exits on a swipe. A swipe cannot be confused with a ball
  // hit -- the gesture resolver separates them -- which the header tap no
  // longer can now that the ball is hittable up there.
  if (gameOpen) { leaveGame(); return; }
  if (sackOpen) { leaveSack(); return; }
  if (spdOpen) { leaveSpeed(); return; }
  if (galleryOpen) {
    if (galleryDetail) { galleryDetail = 0; unloadGalleryArt(); galleryDirty = true; return; }
    galleryRegion = (uint8_t)((galleryRegion + (dir > 0 ? 1 : GAL_REGIONS - 1)) % GAL_REGIONS);
    galleryPage = 0;
    galleryDirty = true;
    sfxPlay(SFX_TAP);
    return;
  }
  if (kbOpen || pet.ceremony) return;
  if (clockOpen) { clockOpen = false; return; }
  if (cardOpen) {
    if (dir < 0) cardOpen = false;  // arriba cierra la ficha
    return;
  }
  // Swipe down is the PLAYER card, up is the creature's. The clock lost this
  // gesture on purpose -- the menu's SETTINGS row already opens it, and the
  // player card is the thing you reach for far more often.
  if (dir < 0 && tY0 >= 395 && !pet.ceremony && !confirmUntil && !feedMenuUntil) {
    menuOpen = true;                // swipe up from the bottom edge: the menu
    sfxPlay(SFX_TAP);
    return;
  }
  if (dir > 0) {
    if (!confirmUntil && !feedMenuUntil) playerOpen = true;
  } else if (!pet.isEgg() && !confirmUntil && !feedMenuUntil) {
    cardOpen = true;                // deslizar arriba: ficha
    cardPage = 0;
  }
}

// party screen: pick a slot (when a newcomer is waiting) or just leave
// A banked creature's sheet: its moves above all, since typing alone does not
// tell you whether that Lapras still has ICE BEAM -- and in hard mode that is
// what decides the fight.
// The detail sheet, shared by the party and the box so the two cannot drift.
// `fromBox` picks which action the LEFT button offers; the right one is always
// RELEASE, which is irreversible and therefore always asks first.
void renderMonSheet(const PartyMon &m, bool fromBox) {
  const DexEntry &d = DEX_TBL[m.dex];
  uiMenuBackdrop();
  char head[36];
  snprintf(head, sizeof(head), "%s%s Lv.%u", m.shiny ? "*" : "",
           m.nick[0] ? m.nick : d.name, (unsigned)m.level);
  gfx->setTextColor(d.accent);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(head) * 6, 40);
  gfx->print(head);
  char ty[24];
  if (d.type2 == T_NONE) snprintf(ty, sizeof(ty), "%s", typeName(d.type1));
  else snprintf(ty, sizeof(ty), "%s/%s", typeName(d.type1), typeName(d.type2));
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(1);
  gfx->setCursor(CX - (int)strlen(ty) * 3, 64);
  gfx->print(ty);

  for (int i = 0; i < MOVE_SLOTS; i++)
    drawMoveRow(78 + i * 52, m.moves[i], false, m.dex);

  char st[48];
  snprintf(st, sizeof(st), "ATK %u  DEF %u  SPD %u  HP %u",
           party.atkOf(m), party.defOf(m), party.speOf(m), party.vitOf(m));
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(1);
  gfx->setCursor(CX - (int)strlen(st) * 3, 300);
  gfx->print(st);

  // Bringing one back is only offered while an egg is waiting. Otherwise it
  // would silently destroy whatever creature is currently alive, and a rule the
  // player cannot see is worse than a button they cannot press. A box creature
  // goes to the party instead, which is always allowed if there is room.
  bool leftOk = fromBox ? (party.firstFree() >= 0)
                        : (pet.isEgg() && !pet.awaitingStarter());
  const char *leftLbl = fromBox ? T(S_BOX_TAKE) : T(S_REVIVE);
  gfx->fillRoundRect(PDET_L_X, PDET_BTN_Y, PDET_L_W, PDET_BTN_H, 10,
                     leftOk ? UI_BAR_OK : UI_TRACK);
  gfx->drawRoundRect(PDET_L_X, PDET_BTN_Y, PDET_L_W, PDET_BTN_H, 10, UI_EDGE);
  gfx->setTextColor(leftOk ? UI_BG_DAY : 0x8410);
  gfx->setTextSize(2);
  gfx->setCursor(PDET_L_X + PDET_L_W / 2 - (int)strlen(leftLbl) * 6,
                 PDET_BTN_Y + PDET_BTN_H / 2 - 8);
  gfx->print(leftLbl);

  gfx->fillRoundRect(PDET_R_X, PDET_BTN_Y, PDET_R_W, PDET_BTN_H, 10, UI_BAR_BAD);
  gfx->drawRoundRect(PDET_R_X, PDET_BTN_Y, PDET_R_W, PDET_BTN_H, 10, UI_EDGE);
  gfx->setTextColor(UI_WHITE);
  gfx->setTextSize(1);
  gfx->setCursor(PDET_R_X + PDET_R_W / 2 - (int)strlen(T(S_RELEASE_BTN)) * 3,
                 PDET_BTN_Y + PDET_BTN_H / 2 - 4);
  gfx->print(T(S_RELEASE_BTN));

  // WHY the button is dead, ABOVE it and in a colour that can be read.
  //
  // This used to sit BELOW the buttons in UI_TRACK -- pale beige on a pale
  // background, at the smallest text size, eight pixels above "tap: back". It
  // was reported as "every time I hit bring back it just buzzes": the refusal
  // was correct (reviving would destroy the creature you are raising) but the
  // reason was invisible, so the button read as broken rather than disabled.
  // Above the button there is clear space between it and the stat line, and
  // that is also where the eye is already travelling.
  if (!leftOk) {
    const char *why = fromBox ? T(S_PARTY_FULL) : T(S_REVIVE_EGG);
    gfx->setTextColor(UI_BAR_WARN);
    gfx->setTextSize(1);
    gfx->setCursor(CX - (int)strlen(why) * 3, PDET_BTN_Y - 14);
    gfx->print(why);
  }
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_BACK)) * 6, 404);
  gfx->print(T(S_BACK));

  // Asked before it happens, because nothing gets this creature back: it is not
  // a farewell, it does not join anything, and there is no undo.
  if (releaseConfirm) {
    char q[40];
    snprintf(q, sizeof(q), T(S_RELEASE_FMT), m.nick[0] ? m.nick : d.name);
    drawConfirmPanel(q, T(S_RELEASE_GONE), nullptr, UI_BAR_BAD,
                     T(S_YES), UI_BAR_BAD, UI_WHITE, T(S_NO), UI_TRACK, UI_INK);
  }
  gfx->flush();
}

void renderPartyDetail() {
  // An empty slot means the creature was just let go. Fall through to the grid
  // rather than returning: a bare return draws nothing AND never flushes, which
  // leaves the previous frame frozen on the panel -- the exact failure
  // flush_test exists to catch, and invisible to any screenshot.
  if (party.slots[partyDetail - 1].empty()) {
    partyDetail = 0;
    releaseConfirm = false;
    renderParty();
    return;
  }
  renderMonSheet(party.slots[partyDetail - 1], false);
}

void renderBoxDetail() {
  if (party.box[boxDetail - 1].empty()) {
    boxDetail = 0;
    releaseConfirm = false;
    renderBox();
    return;
  }
  renderMonSheet(party.box[boxDetail - 1], true);
}

// The two buttons' hit areas, so a test can prove they do not overlap without
// copying the geometry -- a test that restates the numbers drifts from them.
// Every primary button's height, so a test can hold them all to UI_TAP_MIN
// instead of waiting for somebody to report the next one by hand.
void uiButtonHeights(int *out, int max, int *n) {
  const int h[] = { BOXBTN_H, PARTYCLOSE_H, LANBTN_H, BTL_CELL_H + BTL_HIT_PAD * 2 };
  int c = (int)(sizeof(h) / sizeof(h[0]));
  if (c > max) c = max;
  for (int i = 0; i < c; i++) out[i] = h[i];
  if (n) *n = c;
}

// The gym list's difficulty pill against its first leader row. Enlarging the
// pill to a real tap target once pushed it straight over that row -- the third
// overlap of this kind, after BOX/CLOSE and the battle grid against BACK.
// Which home icon is the only one live while the pet sleeps, and where it is.
// Exposed so a test can prove it is the LIGHT: removing an icon once shifted
// every index and quietly made the BATH button the wake-up button.
// Asleep, the LIGHT is the only live icon -- it is what wakes the pet. Both the
// draw path and the tap path ask THIS, so a greyed button can never still be
// tappable and the greying can never point at the wrong icon.
bool uiButtonDisabled(int i) { return pet.sleeping && i != BTN_LIGHT; }

int uiSleepButton(int *cx, int *cy) {
  if (cx) *cx = buttons[BTN_LIGHT].cx;
  if (cy) *cy = buttons[BTN_LIGHT].cy;
  return BTN_LIGHT;
}

void uiButtonAt(int i, int *cx, int *cy, int *half) {
  if (i < 0 || i >= BTN_COUNT) return;
  if (cx) *cx = buttons[i].cx;
  if (cy) *cy = buttons[i].cy;
  if (half) *half = BTN_HALF;
}

void gymHeaderRects(int *pillTop, int *pillBot, int *rowTop) {
  if (pillTop) *pillTop = GYMDIF_Y;
  if (pillBot) *pillBot = GYMDIF_Y + GYMDIF_H;
  if (rowTop) *rowTop = GYM_ROW_Y(0);
}

void partyButtonRects(int *boxTop, int *boxBot, int *closeTop, int *closeBot) {
  if (boxTop) *boxTop = BOXBTN_Y - BOXBTN_PAD;
  if (boxBot) *boxBot = BOXBTN_Y + BOXBTN_H + BOXBTN_PAD;
  if (closeTop) *closeTop = PARTYCLOSE_Y;
  if (closeBot) *closeBot = PARTYCLOSE_Y + PARTYCLOSE_H;
}

// Which of the detail sheet's two buttons a tap landed on. One answer for the
// party and the box, off the same PDET_* constants the sheet is DRAWN with, so
// the graphic and the hit area cannot drift apart.
bool monSheetBtn(int16_t x, int16_t y, bool left) {
  if (y < PDET_BTN_Y || y > PDET_BTN_Y + PDET_BTN_H) return false;
  int x0 = left ? PDET_L_X : PDET_R_X;
  int w = left ? PDET_L_W : PDET_R_W;
  return x >= x0 && x <= x0 + w;
}

// YES / NO on the release confirm. Returns true when the tap was consumed. The
// caller swallows everything else while it is up: a modal that leaks a miss
// through to what is drawn underneath is precisely how an irreversible action
// gets triggered by a fumbled tap, which is the shape CLAUDE.md section 4 keeps
// warning about.
bool monSheetConfirmTap(int16_t x, int16_t y, bool fromBox) {
  int c1t, c1b, c2t, c2b;
  uiConfirmRects(&c1t, &c1b, &c2t, &c2b);
  if (x < CONFIRM_BTN_X || x > CONFIRM_BTN_X + CONFIRM_BTN_W) return false;
  if (y >= c1t && y <= c1b) {            // YES -- and it does not come back
    if (fromBox) { party.boxReleaseAt(boxDetail - 1); boxDetail = 0; }
    else { party.releaseAt(partyDetail - 1); partyDetail = 0; }
    // A half-finished swap named a slot that may now be empty, so disarm both
    // sides rather than leaving one pointing at a creature that is gone.
    boxSwapFrom = 0;
    boxSel = 0;
    releaseConfirm = false;
    sfxPlay(SFX_BYE);
    return true;
  }
  if (y >= c2t && y <= c2b) {            // NO
    releaseConfirm = false;
    sfxPlay(SFX_TAP);
    return true;
  }
  return false;
}

void partyTap(int16_t x, int16_t y) {
  if (boxOpen) { boxTap(x, y); return; }
  // The SHEET IS CHECKED FIRST, and that is not cosmetic ordering. It covers the
  // whole screen, and its RELEASE button (x240..370, y336..384) lands inside the
  // BOX button's hit area (x138..328, y312..372) below -- so with BOX tested
  // first, tapping RELEASE opened the box instead. Nothing behind a full-screen
  // sheet may answer a tap.
  if (partyDetail) {
    // The confirm is modal: while it is up nothing else on the sheet responds,
    // or a miss on YES would fall through to the move rows underneath it.
    if (releaseConfirm) { monSheetConfirmTap(x, y, false); return; }
    if (monSheetBtn(x, y, true)) {           // BRING BACK
      if (!pet.isEgg() || pet.awaitingStarter()) { sfxPlay(SFX_DENY); return; }
      pet.reviveFrom(party.slots[partyDetail - 1]);
      party.releaseAt(partyDetail - 1);      // it is alive now, not banked
      partyDetail = 0;
      boxSwapFrom = 0;
      partyOpen = false;
      sfxPlay(SFX_HATCH);
      return;
    }
    if (monSheetBtn(x, y, false)) {          // RELEASE -- ask first, always
      releaseConfirm = true;
      sfxPlay(SFX_TAP);
      return;
    }
    for (int i = 0; i < MOVE_SLOTS; i++) {   // tap a move to change it
      int ry = 78 + i * 52;
      if (x < 70 || x > 396 || y < ry || y > ry + 50) continue;
      movePickParty = partyDetail;
      movePickSlot = i;
      movePickPage = 0;
      movePickOpen = true;
      sfxPlay(SFX_TAP);
      return;
    }
    partyDetail = 0;
    releaseConfirm = false;
    sfxPlay(SFX_TAP);
    return;
  }
  if (!partyPick && y >= BOXBTN_Y - BOXBTN_PAD && y <= BOXBTN_Y + BOXBTN_H + BOXBTN_PAD &&
      x >= BOXBTN_X - BOXBTN_PAD && x <= BOXBTN_X + BOXBTN_W + BOXBTN_PAD) {
    boxOpen = true;                  // open the box, nothing picked yet
    boxPage = 0;
    boxSwapFrom = 0;
    sfxPlay(SFX_TAP);
    return;
  }
  // exit button, and the top band, both always work
  if ((y >= 372 && y <= 416 && x >= 133 && x <= 333) || y < 34) {
    if (partyPick) {                 // declined the swap: the pet is let go
      partyPick = false;
      pet.endedKind = CER_NONE;
    }
    partyOpen = false;
    sfxPlay(SFX_TAP);
    return;
  }
  for (int i = 0; i < PARTY_SLOTS; i++) {
    int cx0 = PARTY_GRID_X + (i % 2) * (PARTY_CELL_W + 10);
    int cy0 = PARTY_GRID_Y + (i / 2) * (PARTY_CELL_H + 8);
    if (x < cx0 || x > cx0 + PARTY_CELL_W || y < cy0 || y > cy0 + PARTY_CELL_H) continue;
    if (boxSel) {                    // a box creature is waiting for a slot
      party.swapPartyBox(i, boxSel - 1);
      boxSel = 0;
      sfxPlay(SFX_MEDAL);
      return;
    }
    if (!partyPick) {
      if (boxSwapFrom == i + 1) {    // tapped again: take it to the box
        boxOpen = true;
        boxPage = 0;
        sfxPlay(SFX_TAP);
        return;
      }
      if (party.slots[i].empty()) { boxSwapFrom = i + 1; sfxPlay(SFX_TAP); return; }
      partyDetail = i + 1;
      boxSwapFrom = i + 1;           // armed, in case the box is opened next
      sfxPlay(SFX_TAP);
      return;
    }
    party.replaceAt(i, pet.endedMon);
    snprintf(partyBannerName, sizeof(partyBannerName), "%s",
             pet.endedMon.nick[0] ? pet.endedMon.nick : DEX_TBL[pet.endedMon.dex].name);
    partyBannerUntil = millis() + 3500;
    pet.endedKind = CER_NONE;
    partyPick = false;
    partyOpen = false;
    sfxPlay(SFX_MEDAL);
    return;
  }
}

// deslizar: dir +1 = hacia la derecha
void onSwipe(int dir) {
  if (paintOpen) return;
  // The region chooser pages, and it is checked before everything else because
  // it sits on TOP of the starter/gallery/gym screens -- each of which has its
  // own horizontal handler that would otherwise swallow the gesture. Paging a
  // screen by closing it is the bug this project shipped four times.
  if (rpickSwipe(dir)) return;
  if (pet.awaitingStarter()) return;  // bloqueado durante la eleccion de inicial
  if (menuOpen) { menuOpen = false; return; }   // any swipe closes the menu
  if (battleOpen) return;   // no swiping out of a fight
  if (pickOpen) {   // horizontal pages the candidates, as everywhere else
    uint8_t pages = (pickCandidates() + PICK_PER_PAGE - 1) / PICK_PER_PAGE;
    if (!pages) pages = 1;
    int p = (int)pickPage + (dir > 0 ? -1 : 1);
    if (p < 0 || p >= pages) pickOpen = false;
    else pickPage = (uint8_t)p;
    return;
  }
  if (gymOpen) {   // horizontal pages the ladder; vertical backs out
    uint8_t pages = (TRAINER_COUNT + GYM_ROWS - 1) / GYM_ROWS;
    int p = (int)gymPage + (dir > 0 ? -1 : 1);
    if (p < 0 || p >= pages) { gymPick = true; rpickPage = 0; }  // back to the chooser
    else gymPage = (uint8_t)p;
    return;
  }
  if (playerOpen) {   // horizontal pages it, like the card and the gallery
    int p = (int)playerPage + (dir > 0 ? -1 : 1);
    if (p < 0 || p >= PLAYER_PAGES) playerOpen = false;
    else playerPage = (uint8_t)p;
    return;
  }
  if (trainOpen) { trainOpen = false; return; }
  if (chessOpen) return;               // a chess game is only left with its BACK button
  if (actOpen) return;                 // so are the activities
  if (shopOpen) { shopOpen = false; return; }
  if (movePickOpen) {   // the picker is paged; without this its later pages
    uint8_t all[64];    // were simply unreachable
    uint8_t n = learnableList(all, sizeof(all));
    uint8_t pages = n ? (n + MOVE_PICK_PER_PAGE - 1) / MOVE_PICK_PER_PAGE : 1;
    int p = (int)movePickPage + (dir > 0 ? -1 : 1);
    if (p < 0 || p >= pages) movePickOpen = false;
    else movePickPage = (uint8_t)p;
    return;
  }
  if (boxOpen) {   // horizontal pages the box, as every other paged screen
    uint8_t pages = BOX_SLOTS / BOX_PER_PAGE;
    int p = (int)boxPage + (dir > 0 ? -1 : 1);
    if (p < 0 || p >= pages) { boxOpen = false; boxSel = 0; }
    else boxPage = (uint8_t)p;
    return;
  }
  if (partyOpen) {
    if (partyDetail) { partyDetail = 0; return; }
    if (partyPick) { partyPick = false; pet.endedKind = CER_NONE; }
    partyOpen = false;
    return;
  }
  if (gameOpen) { leaveGame(); return; }   // swipe out, keeping what you earned
  if (spdOpen) { leaveSpeed(); return; }
  if (kbOpen || clockOpen) return;
  if (cardOpen) {  // dentro de la ficha: cambiar entre las 4 paginas
    int p = (int)cardPage + (dir > 0 ? -1 : 1);  // izquierda avanza
    cardPage = p < 0 ? 0 : (p > CARD_PAGES - 1 ? CARD_PAGES - 1 : p);
    return;
  }
  if (!galleryOpen) {
    // Swipe LEFT is the gym ladder, RIGHT is the party. The Pokedex lost this
    // gesture: it has a menu row, and gestures are worth more spent on screens
    // without one.
    if (!pet.ceremony && !confirmUntil) {
      if (dir < 0) { gymOpen = true; gymPick = true; gymPage = 0; rpickPage = 0; }
      else partyOpen = true;
    }
    return;
  }
  if (galleryDetail) {  // en detalle: volver a la rejilla
    galleryDetail = 0;
    unloadGalleryArt();
    galleryDirty = true;
    return;
  }
  int np = galleryPage - dir;  // deslizar a la izquierda avanza pagina
  if (np < 0) {                // back past the first page = the region chooser
    galleryPick = true;
    rpickPage = 0;
    unloadGalleryArt();
    return;
  }
  if (np > GAL_PAGES - 1) np = GAL_PAGES - 1;
  if (np != galleryPage) {
    galleryPage = np;
    galleryDirty = true;
  }
}

static bool giftHit(int16_t x, int16_t y);
void onTap(int16_t x, int16_t y) {
  if (paintOpen) { paintTap(x, y); return; }
  if (touchCalAsk) {                                  // first start: check the touch screen?
    if (y >= 280 && y <= 340) {
      if (x >= 93 && x < 228) { touchCalStart(); sfxPlay(SFX_TAP); }
      else if (x >= 238 && x <= 373) { touchCalAsk = false; touchCalWrite(&touchCalibration); sfxPlay(SFX_TAP); }
    }
    return;
  }
  if (touchCalOpen) {
    const CalTouchPoint target = TOUCH_TARGETS[touchCalStep];
    int dx = x - target.x, dy = y - target.y;
    if (dx * dx + dy * dy > 80 * 80) return;          // nowhere near the dot: ignored
    if (touchCalLastTap && millis() - touchCalLastTap < 250) return;   // a bounce, not a new tap
    touchCalLastTap = millis();
    touchSamples[touchCalStep++] = {x, y};
    if (touchCalStep == 5) {
      TouchCalibration calibrated;
      if (calibrated.fit(touchSamples)) {
        // not saved yet: try it first on the verification screen
        touchCalibration = calibrated;
        touchCalOpen = false; touchCalVerify = true; touchCalMarkN = 0;
        sfxPlay(SFX_LEVEL);
        return;
      }
      touchCalStep = 0;                                // inconsistent taps: start the dots again
      touchCalRetry = true;
      sfxPlay(SFX_DENY);
      return;
    }
    sfxPlay(SFX_TAP);
    return;
  }
  if (touchCalVerify) {                               // taps here are already corrected
    if (y >= TC_BTN_Y && y <= TC_BTN_Y + TC_BTN_H) {
      if (x >= TC_BTN_X[0] && x < TC_BTN_X[0] + TC_BTN_W) {          // KEEP: now it is saved
        if (touchCalWrite(&touchCalibration)) { touchCalPrev = touchCalibration; touchCalSay(T(S_TC_SAVED)); }
        else touchCalibration = touchCalPrev;         // storage failed: keep what worked before
        touchCalVerify = false; sfxPlay(SFX_MEDAL); return;
      }
      if (x >= TC_BTN_X[1] && x < TC_BTN_X[1] + TC_BTN_W) { const TouchCalibration keep = touchCalPrev; touchCalStart(); touchCalPrev = keep; sfxPlay(SFX_TAP); return; }
      if (x >= TC_BTN_X[2] && x < TC_BTN_X[2] + TC_BTN_W) { touchCalFactory(); sfxPlay(SFX_TAP); return; }
    }
    touchCalMarks[touchCalMarkN % 6] = { x, y }; touchCalMarkN++;
    sfxPlay(SFX_TAP);
    return;
  }
  if (pet.awaitingStarter()) {  // primera partida: region y luego inicial
    if (!starterRegionDone) {
      int r = regionPickTap(x, y, RPICK_FOR_START);
      if (r >= 0) {
        pet.setRegion((uint8_t)r);   // the region picked here is where eggs come from too
        starterRegionDone = true;
        sfxPlay(SFX_TAP);
      }
      return;
    }
    for (int i = 0; i < starterCountShown(pet.region); i++) {
      int ry = STARTER_ROW_Y + i * (STARTER_ROW_H + STARTER_ROW_GAP);
      if (x >= 70 && x <= 396 && y >= ry && y <= ry + STARTER_ROW_H) {
        pet.chooseStarter(starterOf(pet.region, (uint8_t)i));
        sfxPlay(SFX_TAP);
        break;
      }
    }
    return;
  }
  if (battleOpen) {
    battleTap(x, y);
    return;
  }
  if (playerOpen) {
    if (playerPage == 0 && y >= 32 && y < 68) {   // the name: rename yourself
      openKeyboardFor(KB_TRAINER);
      sfxPlay(SFX_TAP);
      return;
    }
    // the avatar is the only other live target; everything else backs out
    if (playerPage == 0 && x > CX - 40 && x < CX + 40 && y > 70 && y < 146) {
      pet.avatar = (uint8_t)((pet.avatar + 1) % AVATAR_COUNT);
      pet.flushSave();
      sfxPlay(SFX_TAP);
      return;
    }
    playerOpen = false;
    return;
  }
  if (pickOpen) {
    pickTap(x, y);
    return;
  }
  if (lanOpen) {
    lanTap(x, y);
    return;
  }
  if (gymOpen && gymPick) {
    int r = regionPickTap(x, y, RPICK_FOR_GYMS);
    if (r >= 0) {
      gymRegion = (uint8_t)r;
      gymPage = 0;
      gymPick = false;
      sfxPlay(SFX_TAP);
      return;
    }
    if (y >= LANBTN_Y && y <= LANBTN_Y + LANBTN_H &&
        x >= LANBTN_X && x <= LANBTN_X + LANBTN_W) {   // LAN battle
      gymOpen = false; gymPick = false;
      lan.state = LINK_OFF;
      lanOpen = true;
      sfxPlay(SFX_TAP);
      return;
    }
    if (y > 380) { gymOpen = false; gymPick = false; }
    return;
  }
  if (gymOpen) {
    if (y >= GYMDIF_Y && y <= GYMDIF_Y + GYMDIF_H) {   // the difficulty pill
      gymHard = !gymHard;
      sfxPlay(SFX_TAP);
      return;
    }
    if (y >= GYM_ACTION_Y && y <= GYM_ACTION_Y + GYM_ACTION_H) {
      if (x >= GYM_WILD_X && x <= GYM_WILD_X + GYM_ACTION_W) {
        if (startWildBattle()) sfxPlay(SFX_TAP);
        else { gymWildMsgUntil = millis() + 1800; sfxPlay(SFX_DENY); }
        return;
      }
      if (x >= GYM_LAN_X && x <= GYM_LAN_X + GYM_ACTION_W) {
        gymOpen = false;
        lan.state = LINK_OFF;
        lanOpen = true;
        sfxPlay(SFX_TAP);
        return;
      }
    }
    for (int i = 0; i < GYM_ROWS; i++) {
      uint8_t idx = gymPage * GYM_ROWS + i;
      if (idx >= TRAINER_COUNT) break;
      int ry = GYM_ROW_Y(i);
      if (x < 70 || x > 396 || y < ry || y > ry + 44) continue;
      if (!gymUnlocked(idx, gymHard)) { sfxPlay(SFX_DENY); return; }
      sfxPlay(SFX_TAP);
      gymOpen = false;
      pickTrainer = idx;
      pickHard = gymHard;
      pickPage = 0;
      pickDefault(squadCap(idx, gymHard));
      pickOpen = true;
      return;
    }
    gymOpen = false;
    return;
  }
  if (pet.hasLearnOffer()) {
    for (int i = 0; i < MOVE_SLOTS; i++) {
      int ry = LEARN_ROW_Y(i);
      if (x < 70 || x > 396 || y < ry || y > ry + 50) continue;
      sfxPlay(SFX_TAP);
      pet.acceptLearn(i);
      return;
    }
    if (x >= 70 && x <= 396 && y >= LEARN_SKIP_Y && y <= LEARN_SKIP_Y + 44) {
      sfxPlay(SFX_TAP);
      pet.declineLearn();
    }
    return;   // modal: nothing else on screen responds until it is answered
  }
  if (chessOpen) { chessTap(x, y); return; }
  if (actOpen) { actTap(x, y); return; }
  if (shopOpen) { shopTap(x, y); return; }
  if (trainOpen) {
    bool inPanel = (x >= TRAIN_X && x <= TRAIN_X + TRAIN_W &&
                    y >= TRAIN_Y && y <= TRAIN_Y + TRAIN_H);
    if (!inPanel) { trainOpen = false; return; }   // tap outside = back to the pet
    for (int i = 0; i < 3; i++) {   // all three train something now
      int ry = TRAIN_ROW_Y(i);
      if (x < TRAIN_X + 18 || x > TRAIN_X + TRAIN_W - 18) continue;
      if (y < ry || y > ry + TRAIN_ROW_H) continue;
      sfxPlay(SFX_TAP);
      trainOpen = false;
      if (i == 0) startSack();
      else if (i == 1) startSpeedGame();
      else startGame();          // the ball game trains DEF
      return;
    }
    return;
  }
  // The menu is modal and has three independent ways out: the CLOSE row, a tap
  // anywhere on the dimmed area outside the panel, and any swipe (see onSwipe).
  // Deliberately no timeout: a menu that vanishes while you read it is worse
  // than one that lingers.
  if (menuOpen) {
    bool inPanel = (x >= MENU_X && x <= MENU_X + MENU_W &&
                    y >= MENU_Y && y <= MENU_Y + MENU_H);
    if (!inPanel) { menuOpen = false; return; }   // tap outside = back to the pet
    for (int i = 0; i < MENU_ROWS; i++) {
      int bx = MENU_BTN_X(i), by = MENU_BTN_Y(i);
      if (x < bx || x > bx + MENU_BTN_W || y < by || y > by + MENU_BTN_H) continue;
      sfxPlay(SFX_TAP);
      menuOpen = false;
      switch (i) {
        case 0: cardOpen = true; cardPage = 1; break;            // STATS: straight to the stats page
        case 1: galleryOpen = true; galleryPick = true; galleryPage = 0; rpickPage = 0; galleryDetail = 0; galleryDirty = true; break;
        case 2:                                                   // BATTLE: the gym ladder
          if (!pet.ceremony && !confirmUntil) { gymOpen = true; gymPick = true; gymPage = 0; rpickPage = 0; }
          break;
        case 3: if (!pet.ceremony && !confirmUntil) partyOpen = true; break;
        case 4: shopOpen = true; shopTab = 0; shopMsg[0] = 0; break;
        case 5: chessOpen = true; chessState = 0; chessSel = -1; chessAiDue = false; break;
        case 6: actOpen = true; actState = 0; actMsg[0] = 0; break;
        case 7: paintOpen = true; paintLoadAtEntry(); break;
        case 8: openClock(); break;
        case 9:
          if (!pet.canRetireNow()) { sfxPlay(SFX_DENY); return; }
          choiceKind = 3; choiceUntil = millis() + 12000;
          break;
        default: break;                                           // CLOSE
      }
      return;
    }
    return;
  }
  if (movePickOpen) {
    uint8_t all[64];
    uint8_t n = learnableList(all, sizeof(all));
    for (uint8_t i = 0; i < MOVE_PICK_PER_PAGE; i++) {
      uint8_t idx = movePickPage * MOVE_PICK_PER_PAGE + i;
      if (idx >= n) break;
      int ry = MOVE_PICK_Y(i);
      if (x < 70 || x > 396 || y < ry || y > ry + 50) continue;
      sfxPlay(SFX_TAP);
      // Swapping for a move already in another slot would silently duplicate
      // it, so trade the two slots instead of overwriting.
      uint8_t *tgt = pickTargetMoves();
      for (int s = 0; s < MOVE_SLOTS; s++)
        if (tgt[s] == all[idx] && s != movePickSlot) tgt[s] = tgt[movePickSlot];
      tgt[movePickSlot] = all[idx];
      if (movePickParty) party.save(); else pet.flushSave();
      movePickOpen = false;
      return;
    }
    movePickOpen = false;   // tap anywhere else = back to the moves page
    return;
  }
  if (partyOpen) {
    partyTap(x, y);
    return;
  }
  if (galleryOpen) {
    if (galleryPick) {
      int r = regionPickTap(x, y, RPICK_FOR_DEX);
      if (r >= 0) {
        galleryRegion = (uint8_t)r;
        galleryPage = 0;
        galleryDetail = 0;
        galleryDirty = true;
        galleryPick = false;
        sfxPlay(SFX_TAP);
      } else if (y > 380) {
        galleryOpen = false;
      }
      return;
    }
    galleryTap(x, y);
    return;
  }
  if (kbOpen) {
    keyboardTap(x, y);
    return;
  }
  if (clockOpen) {
    clockTap(x, y);
    return;
  }
  if (pet.ceremony) return;  // durante la despedida no hay botones
  if (cardOpen) {
    if (cardPage == 0 && y < 84) openKeyboard();  // tocar el nombre = renombrar
    else if (cardPage == 2) {
      for (int i = 0; i < MOVE_SLOTS; i++) {   // tap a slot to change it
        int ry = MOVE_ROW_Y(i);
        if (x < 70 || x > 396 || y < ry || y > ry + 50) continue;
        sfxPlay(SFX_TAP);
        movePickParty = 0;      // the live pet
        movePickSlot = i;
        movePickPage = 0;
        movePickOpen = true;
        return;
      }
      cardOpen = false;            // anywhere else on the page still exits
    } else {
      cardOpen = false;
    }
    return;
  }
  if (spdOpen) {
    spdTap(x, y);
    return;
  }
  if (gameOpen) {
    gameTap(x, y);
    return;
  }
  if (choiceKind) {          // dialogo de decision: boton accion (arriba) / mantener (abajo)
    int c1t, c1b, c2t, c2b;
    uiConfirmRects(&c1t, &c1b, &c2t, &c2b);
    const bool inX = (x >= CONFIRM_BTN_X && x <= CONFIRM_BTN_X + CONFIRM_BTN_W);
    bool b1 = inX && y >= c1t && y <= c1b;   // accion
    bool b2 = inX && y >= c2t && y <= c2b;   // mantener / quedaros
    if (choiceKind == 1) {                 // evolucion
      if (b1) startEvolution();
      else if (b2) pet.declineEvolve();
    } else if (choiceKind == 3) {          // retirada a peticion
      if (b1) pet.startRetire();
      // b2 is simply "no": nothing to decline, the row is always there
    } else if (choiceKind == 2) {          // despedida
      if (b1) pet.startFarewell();
      else if (b2) pet.declineFarewell();
    }
    choiceKind = 0;
    return;
  }
  if (confirmUntil) {        // dialogo "soltar?": SI / NO
    if (millis() < confirmUntil && x >= 118 && x <= 218 && y >= 252 && y <= 304) {
      pet.release();
    }
    confirmUntil = 0;
    return;
  }
  if (feedMenuUntil) {       // selector de comida
    if (millis() < feedMenuUntil && y >= 288 && y <= 352 && x >= 101 && x <= 365) {
      int item = (x - 101) / 66;
      if (item == 3) pet.feedCandy();
      else pet.feedBerry(item);
      sfxPlay(SFX_EAT);
    }
    feedMenuUntil = 0;
    return;
  }
  if (pet.isEgg()) {
    // the region pill first, or choosing a region would also crack the egg --
    // and a near miss is swallowed rather than counted, since three taps hatch
    if (eggRegionTap(x, y)) return;
    pet.eggTap();
    sfxPlay(SFX_TAP);
    return;
  }
  companionInterrupt();   // a direct touch always outranks anything spontaneous
  // boton de evolucion: abre el dialogo evolucionar/mantener
  if (pet.wantEvolveButton() && x >= EVO_BTN_X && x <= EVO_BTN_X + EVO_BTN_W &&
      y >= EVO_BTN_Y && y <= EVO_BTN_Y + EVO_BTN_H) {
    choiceKind = 1; choiceUntil = millis() + 12000;
    return;
  }
  // boton de despedida (mismo recuadro): abre el dialogo. There is no runaway
  // ending any more -- neglect never takes the creature away.
  if (x >= FAR_BTN_X && x <= FAR_BTN_X + FAR_BTN_W &&
      y >= FAR_BTN_Y && y <= FAR_BTN_Y + FAR_BTN_H) {
    if (pet.wantFarewellButton()) { choiceKind = 2; choiceUntil = millis() + 12000; return; }
  }
  for (int i = 0; i < BTN_COUNT; i++) {
    int dx = x - buttons[i].cx, dy = y - buttons[i].cy;
    if (dx * dx + dy * dy <= BTN_HIT * BTN_HIT) {
      if (uiButtonDisabled(i)) { sfxPlay(SFX_DENY); return; }
      sfxPlay(SFX_TAP);
      if (i == BTN_FOOD) feedMenuUntil = millis() + 6000;
      else if (i == BTN_LIGHT) { pet.toggleLight(); if (pet.sleeping) { sfxPlay(SFX_SLEEP); audioMusic(MUS_EVENING); } else if (audioMusicNow() == MUS_EVENING) audioMusic(MUS_NONE); }
      else if (i == BTN_BATH) startBath();
      else trainOpen = true;
      return;
    }
  }
  if (sideButtonTap(x, y)) return;
  // tapping the name/status band opens the menu. This band was inert before,
  // and it sits clear of inPetZone (which starts at y 95).
  if (y >= 28 && y < 94) {
    menuOpen = true;
    sfxPlay(SFX_TAP);
    return;
  }
  if (giftHit(x, y)) { openGift(); return; }   // the day's little gift
  // tocar al bicho = caricia
  if (inPetZone(x, y)) {
    pet.caress();
    companionPet();
  }
}

// ---------- render ----------

bool gNight = false;  // noche real (por hora) o durmiendo: lo fija render()
uint16_t inkColor() { return gNight ? UI_INK_NIGHT : UI_INK; }

// ---------- escena de fondo: bioma del tipo + hora real del RTC ----------

#define C565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
#define HORIZON 232  // linea donde el cielo se encuentra con el suelo

uint16_t lerp565(uint16_t a, uint16_t b, int i, int n) {
  if (n <= 0) return a;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)((((ar + (br - ar) * i / n) << 11)) |
                    (((ag + (bg - ag) * i / n) << 5)) | (ab + (bb - ab) * i / n));
}

// ============================================================================
// TamaPoke design system (A8). One warm, toy-like look for every screen:
//   * paper   - cream panels and cards with a soft warm-brown outline
//   * buttons - rounded, a darker "lip" underneath so they read as pressable,
//               a thin highlight on top, labels in bold smooth text
//   * menus   - the living room itself, frosted behind the menu, so a menu
//               feels like a sheet laid over the room instead of a new place
// Geometry is never changed here: every helper draws inside the rectangle the
// screen already uses, so layouts and their tap areas stay exactly as tested.
// ============================================================================
// colour tokens (UI_PAPER, UI_EDGE, UI_TEXT, UI_ACCENT ...) live in species.h

uint16_t uiShade(uint16_t c, int k) {      // k/16 of the way to warm dark brown
  return lerp565(c, C565(60, 36, 28), k, 16);
}
uint16_t uiTint(uint16_t c, int k) {       // k/16 of the way to white
  return lerp565(c, UI_WHITE, k, 16);
}
// a readable label colour for a fill: dark brown on light fills, white on dark
uint16_t uiLabelFor(uint16_t fill) {
  const int r = (fill >> 11) & 31, g = (fill >> 5) & 63, b = fill & 31;
  const int lum = r * 2 * 299 + g * 587 + b * 2 * 114;   // ~0..63000
  return lum > 36000 ? UI_TEXT : UI_WHITE;
}

// A pressable button face inside (x, y, w, h): a 4 px lip below, face, top highlight, outline.
void uiButtonFace(int x, int y, int w, int h, int r, uint16_t fill) {
  if (h < 12 || w < 12) { gfx->fillRoundRect(x, y, w, h, r, fill); return; }
  const int lip = h >= 36 ? 4 : 3;
  gfx->fillRoundRect(x, y, w, h, r, uiShade(fill, 6));               // lip
  gfx->fillRoundRect(x, y, w, h - lip, r, fill);                       // face
  gfx->drawFastHLine(x + r, y + 3, w - 2 * r, uiTint(fill, 8));        // highlight
  gfx->drawFastHLine(x + r, y + 4, w - 2 * r, uiTint(fill, 4));
  gfx->drawRoundRect(x, y, w, h, r, UI_EDGE);
}

// Centred single-line label for a button, in the button's own readable colour.
void uiButtonLabel(int x, int y, int w, int h, const char *label, uint16_t fill, int size) {
  gfx->setTextSize(size);
  gfx->setTextColor(uiLabelFor(fill));
  const int lip = h >= 36 ? 4 : 3;
  gfx->setCursor(x + (w - (int)strlen(label) * 6 * size) / 2, y + (h - lip) / 2 - 4 * size + 1);
  gfx->print(label);
}

void uiButton(int x, int y, int w, int h, const char *label, uint16_t fill) {
  uiButtonFace(x, y, w, h, h >= 40 ? 14 : 10, fill);
  uiButtonLabel(x, y, w, h, label, fill, 2);
}

// A paper card with a soft shadow.
void uiCard(int x, int y, int w, int h, int r) {
  gfx->fillRoundRect(x + 2, y + 4, w, h, r, UI_EDGE_SOFT);
  gfx->fillRoundRect(x, y, w, h, r, UI_PAPER);
  gfx->drawRoundRect(x, y, w, h, r, UI_EDGE);
}

// A status bar: inset track, rounded fill, a light gloss line.
void uiBar(int x, int y, int w, int h, uint8_t val, uint16_t fill) {
  gfx->fillRoundRect(x, y, w, h, h / 2, UI_PAPER_2);
  gfx->drawRoundRect(x, y, w, h, h / 2, UI_EDGE_SOFT);
  int fw = (w - 4) * (val > 100 ? 100 : val) / 100;
  if (fw > 0) {
    if (fw < h - 4) fw = h - 4;
    gfx->fillRoundRect(x + 2, y + 2, fw, h - 4, (h - 4) / 2, fill);
    if (fw > 8) gfx->drawFastHLine(x + 5, y + 4, fw - 6, uiTint(fill, 7));
  }
}

// Darken everything drawn so far (a modal scrim): each channel to 3/8 (no
// channel can carry into the next), with a touch of red so the room behind
// stays warm instead of going cold grey.
void uiDim() {
  uint16_t *fb = gfx->getFramebuffer();
  for (size_t i = 0; i < (size_t)466 * 466; i++) {
    const uint16_t c = fb[i];
    if (c) fb[i] = (uint16_t)(((c >> 2) & 0x39E7) + ((c >> 3) & 0x18E3) + 0x0800);
  }
}

// A soft contact shadow: an ellipse that darkens whatever is beneath it, most
// at the centre, so a character sits ON the ground of any scene instead of on
// a flat painted blob. k = darkness 0..16 at the centre.
void uiShadow(int cx, int cy, int rx, int ry, int k) {
  if (rx < 2 || ry < 1) return;
  uint16_t *fb = gfx->getFramebuffer();
  for (int dy = -ry; dy <= ry; dy++) {
    const int y = cy + dy;
    if (y < 0 || y >= 466) continue;
    const float fy = (float)dy / ry;
    const float w = sqrtf(1.0f - fy * fy);
    const int half = (int)(rx * w);
    uint16_t *row = fb + (size_t)y * 466;
    for (int dx = -half; dx <= half; dx++) {
      const int x = cx + dx;
      if (x < 0 || x >= 466) continue;
      const float fx = (float)dx / rx;
      const float d = fx * fx + fy * fy;                 // 0 centre .. 1 edge
      const int a = (int)(k * (1.0f - d));
      if (a > 0) row[x] = lerp565(row[x], C565(40, 26, 20), a, 16);
    }
  }
}

// A paper panel from row y to the bottom, with a soft shadow cast on the scene
// above it (the home, battle and exploration screens share this edge).
void uiPanelFrom(int y) {
  uint16_t *fb = gfx->getFramebuffer();
  for (int k = 1; k <= 6 && y - k >= 0; k++) {
    uint16_t *row = fb + (size_t)(y - k) * 466;
    for (int x = 0; x < 466; x++) if (row[x]) row[x] = lerp565(row[x], 0x0000, 7 - k, 16);
  }
  gfx->fillRect(0, y, 466, 466 - y, UI_PAPER);
  gfx->drawFastHLine(0, y, 466, UI_EDGE_SOFT);
  gfx->drawFastHLine(0, y + 1, 466, UI_WHITE);
}

// Iris transition: everything outside a circle of radius r goes dark.
void uiIris(int r) {
  if (r >= 330) return;
  uint16_t *fb = gfx->getFramebuffer();
  const int r2 = r * r;
  for (int y = 0; y < 466; y++) {
    const int dy = y - CY;
    uint16_t *row = fb + (size_t)y * 466;
    for (int x = 0; x < 466; x++) {
      const int dx = x - CX;
      if (dx * dx + dy * dy > r2) row[x] = 0;
    }
  }
  if (r > 4) { gfx->drawCircle(CX, CY, r, UI_GOLD); gfx->drawCircle(CX, CY, r - 1, UI_ACCENT); }
}

// Screen title: bold, warm brown, with a small accent underline.
void uiTitle(const char *t, int y) {
  gfx->setTextSize(3);
  gfx->setTextColor(UI_TEXT);
  const int w = (int)strlen(t) * 18;
  gfx->setCursor(CX - w / 2, y);
  gfx->print(t);
  gfx->fillRoundRect(CX - 22, y + 27, 44, 4, 2, UI_ACCENT);
}

// Every menu's background: the living room, frosted (blended most of the way to
// warm paper), framed by a soft darker rim at the edge of the round screen.
// The room art is palette-indexed, so the frosting is done once per palette
// (256 colours) and each frame is a plain 2x expansion -- no per-pixel maths.
void uiMenuBackdrop() {
  static uint16_t veil[2][256];
  static bool ready[2] = { false, false };
  const int n = gNight ? 1 : 0;
  const uint16_t paper = n ? C565(236, 224, 204) : UI_PAPER;
  if (!ready[n]) {
    const uint16_t *pal = n ? ROOM_NIGHT_PALETTE : ROOM_DAY_PALETTE;
    for (int i = 0; i < 256; i++) veil[n][i] = lerp565(pgm_read_word(pal + i), paper, 13, 16);
    ready[n] = true;
  }
  const uint8_t *px = n ? ROOM_NIGHT_PIXELS : ROOM_DAY_PIXELS;
  uint16_t *fb = gfx->getFramebuffer();
  const uint16_t floorC = lerp565(paper, UI_EDGE_SOFT, 3, 16);
  const uint16_t rim1 = lerp565(paper, UI_EDGE_SOFT, 8, 16), rim2 = UI_EDGE_SOFT;
  for (int y = 0; y < 466; y++) {
    const int dy = y - CY;
    uint16_t *row = fb + (size_t)y * 466;
    const int inner = 231 * 231 - dy * dy;
    if (inner < 0) { memset(row, 0, 466 * 2); continue; }
    const int half = (int)sqrtf((float)inner);
    const int x0 = CX - half, x1 = CX + half;
    for (int x = 0; x < x0; x++) row[x] = 0;
    for (int x = x1 + 1; x < 466; x++) row[x] = 0;
    if (y < ROOM_ART_H * 2) {
      const uint8_t *src = px + (uint32_t)(y / 2) * ROOM_ART_W;
      for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < 466; x++) row[x] = veil[n][pgm_read_byte(src + x / 2)];
    } else {
      for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < 466; x++) row[x] = floorC;
    }
  }
  gfx->drawCircle(CX, CY, 230, rim2);
  gfx->drawCircle(CX, CY, 229, rim1);
  gfx->drawCircle(CX, CY, 228, rim1);
}

// hora del dia 0-23 (de la hora real cacheada cada 30s; 13 si no hay reloj)
int sceneHour() {
  uint32_t e = pet.lastSeenEpoch;
  return e ? (int)((e / 3600) % 24) : 13;
}

// suelo de cada bioma de dia (de noche se mezcla hacia el azul nocturno)
static const uint16_t BIOME_SOIL[6] = {
  C565(0x7e, 0xc0, 0x7f),  // 0 pradera
  C565(0xdc, 0xca, 0x94),  // 1 playa (arena)
  C565(0x4f, 0x8a, 0x55),  // 2 bosque
  C565(0x8a, 0x55, 0x44),  // 3 volcan
  C565(0xa8, 0x90, 0x6a),  // 4 montana
  C565(0xe6, 0xee, 0xf5),  // 5 nieve
};

void drawClouds(uint32_t now, uint16_t col) {
  for (int k = 0; k < 2; k++) {
    int cx = (int)((now / 50 + k * 250) % 560) - 40;
    int cy = 70 + k * 34;
    gfx->fillCircle(cx, cy, 16, col);
    gfx->fillCircle(cx + 18, cy + 3, 13, col);
    gfx->fillCircle(cx - 15, cy + 4, 12, col);
  }
}

// The approved TamaPup room art is a palette-indexed 233x156 image. Expand it
// once per day/night change into PSRAM; each frame then copies one RGB565 image
// to the canvas instead of issuing tens of thousands of individual draw calls.
bool drawHomeRoom(bool night) {
  static uint16_t *roomCache = nullptr;
  static bool cacheNight = false;
  static bool cacheValid = false;
  if (!roomCache) roomCache = (uint16_t *)ps_malloc(466 * 466 * sizeof(uint16_t));
  if (!roomCache) return false;

  const uint8_t *pixels = night ? ROOM_NIGHT_PIXELS : ROOM_DAY_PIXELS;
  const uint16_t *palette = night ? ROOM_NIGHT_PALETTE : ROOM_DAY_PALETTE;
  const uint8_t floorIndex = pgm_read_byte(pixels + 120 * ROOM_ART_W + ROOM_ART_W / 2);
  const uint16_t floorColor = pgm_read_word(palette + floorIndex);

  if (!cacheValid || cacheNight != night) {
    for (int y = 0; y < 466; y++) {
      const int dy = y - CY;
      for (int x = 0; x < 466; x++) {
        const int dx = x - CX;
        uint16_t color = 0;
        if (dx * dx + dy * dy <= 231 * 231) {
          if (y < ROOM_ART_H * 2) {
            const uint32_t at = (uint32_t)(y / 2) * ROOM_ART_W + x / 2;
            color = pgm_read_word(palette + pgm_read_byte(pixels + at));
          } else {
            color = floorColor;
          }
        }
        roomCache[y * 466 + x] = color;
      }
    }
    cacheNight = night;
    cacheValid = true;
  }
  gfx->draw16bitRGBBitmap(0, 0, roomCache, 466, 466);
  return true;
}

void drawScene(uint8_t biome, uint32_t now, bool night) {
  // The home screen now uses the owner's approved day/night living-room art.
  // Other game scenes keep their existing backgrounds and rendering paths.
  if (drawHomeRoom(night)) return;

  int h = sceneHour();
  uint16_t top, bot;
  if (night)            { top = C565(0x0c, 0x12, 0x24); bot = C565(0x1e, 0x26, 0x46); }
  else if (h < 8)       { top = C565(0xd1, 0x6a, 0x86); bot = C565(0xf3, 0xb8, 0x7c); }  // amanecer
  else if (h < 18)      { top = C565(0x8f, 0xc8, 0xea); bot = C565(0xdc, 0xee, 0xe6); }  // dia
  else                  { top = C565(0xc7, 0x5a, 0x4a); bot = C565(0xf0, 0xae, 0x64); }  // atardecer

  // cielo en bandas
  for (int y = 0; y < HORIZON; y += 8)
    gfx->fillRect(0, y, 466, 8, lerp565(top, bot, y, HORIZON));

  // sol o luna
  if (night) {
    gfx->fillCircle(398, 132, 22, C565(0xe8, 0xee, 0xf5));
    gfx->fillCircle(407, 126, 20, lerp565(top, bot, 132, HORIZON));  // creciente
    for (auto &st : STARS) gfx->fillRect(st[0], st[1], 4, 4, UI_WHITE);
  } else if (h < 18) {
    gfx->fillCircle(398, 138, 24, h < 8 ? C565(0xff, 0xd9, 0x8a) : C565(0xff, 0xe7, 0x9f));
    drawClouds(now, C565(0xff, 0xff, 0xff));
  } else {
    gfx->fillCircle(233, HORIZON - 6, 34, C565(0xff, 0xf1, 0xc8));  // sol poniente
  }

  // mar de la playa: una franja de agua sobre la arena
  uint16_t soil = BIOME_SOIL[biome < 6 ? biome : 0];
  if (night) soil = lerp565(soil, C565(0x16, 0x1c, 0x30), 9, 16);
  if (biome == 1) {
    uint16_t sea = night ? C565(0x1c, 0x34, 0x52) : C565(0x4f, 0x96, 0xc4);
    gfx->fillRect(0, HORIZON - 26, 466, 26, sea);
    for (int i = 0; i < 3; i++) {
      int wy = HORIZON - 22 + i * 7;
      uint16_t fc = night ? C565(0x3a, 0x58, 0x78) : C565(0xbf, 0xe6, 0xf5);
      gfx->fillRect(60 + ((now / 60 + i * 30) % 60), wy, 26, 2, fc);
      gfx->fillRect(300 - ((now / 60 + i * 20) % 60), wy, 26, 2, fc);
    }
  }

  // suelo
  gfx->fillRect(0, HORIZON, 466, 466 - HORIZON, soil);
  uint16_t hill = lerp565(soil, night ? C565(0x0c, 0x12, 0x24) : C565(0xff, 0xff, 0xff), 3, 16);
  gfx->fillRoundRect(-60, HORIZON - 14, 586, 60, 30, hill);

  // detalles del bioma
  uint16_t dk = lerp565(soil, C565(0x10, 0x18, 0x20), night ? 11 : 7, 16);
  if (biome == 2) {  // bosque: coniferas en silueta
    for (int tx : { 60, 150, 360, 416 }) {
      gfx->fillTriangle(tx, HORIZON - 46, tx - 16, HORIZON, tx + 16, HORIZON, dk);
      gfx->fillTriangle(tx, HORIZON - 60, tx - 12, HORIZON - 28, tx + 12, HORIZON - 28, dk);
    }
  } else if (biome == 3) {  // volcan: rocas y brasas
    gfx->fillTriangle(70, HORIZON, 40, HORIZON + 30, 100, HORIZON + 30, dk);
    gfx->fillTriangle(400, HORIZON + 4, 372, HORIZON + 30, 430, HORIZON + 30, dk);
    if (!night)
      for (int e = 0; e < 4; e++)
        gfx->fillRect(120 + e * 70, HORIZON + 8 + (e % 2) * 6, 4, 4, C565(0xff, 0x9b, 0x3a));
  } else if (biome == 4) {  // montana: cumbres al fondo
    gfx->fillTriangle(140, HORIZON - 50, 60, HORIZON, 220, HORIZON, dk);
    gfx->fillTriangle(330, HORIZON - 38, 250, HORIZON, 410, HORIZON, dk);
  } else if (biome == 5 && !night) {  // nieve: copos cayendo
    for (int f = 0; f < 10; f++) {
      int fx = (f * 53 + now / 40) % 466;
      int fy = (f * 90 + now / 18) % HORIZON;
      gfx->fillRect(fx, fy, 3, 3, UI_WHITE);
    }
  } else if (biome == 0) {  // pradera: matas de hierba
    for (int gx : { 80, 175, 300, 395 })
      for (int b = -1; b <= 1; b++)
        gfx->fillRect(gx + b * 5, HORIZON + 6, 2, 8 + (b == 0 ? 4 : 0), dk);
  }
}

// primera partida: elige inicial entre Bulbasaur / Charmander / Squirtle
void renderStarterSelect() {
  uiMenuBackdrop();
  const char *t = T(S_CHOOSE_STARTER);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(t) * 6, 68);
  gfx->print(t);
  for (int i = 0; i < starterCountShown(pet.region); i++) {
    int16_t d = starterOf(pet.region, i);
    const DexEntry &de = DEX_TBL[d];
    int ry = STARTER_ROW_Y + i * (STARTER_ROW_H + STARTER_ROW_GAP);
    gfx->fillRoundRect(70, ry, 326, STARTER_ROW_H, 14, lerp565(de.accent, UI_WHITE, 6, 8));
    gfx->drawRoundRect(70, ry, 326, STARTER_ROW_H, 14, de.accent);
    const uint8_t *th = thumbs.get(d);     // miniatura del inicial (si la SD esta lista)
    if (th) drawThumb(th, 76, ry - 5, 3, false);
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(3);
    gfx->setCursor(178, ry + 24);
    gfx->print(de.name);
  }
  gfx->flush();
}

// ---------- crash breadcrumbs ----------
//
// "It has a mini crash" is not a bug report you can act on, because the board
// never says WHY it restarted. These three live in RTC memory, which survives
// a panic, a watchdog and a software reset -- everything except pulling the
// power -- so the next boot can say what the firmware was doing when it died.
//
// Written every frame. That is one word to RTC RAM per render, which costs
// nothing next to a full-screen redraw, and it means the crumb always names
// the screen that was actually on the panel rather than the last one opened.
#define CRUMB_MAGIC 0x7AABE10C
RTC_NOINIT_ATTR uint32_t gCrumbMagic;
RTC_NOINIT_ATTR uint32_t gCrumbScreen;
RTC_NOINIT_ATTR uint32_t gCrumbHeap;


// Which screen is on the panel RIGHT NOW, in the same order render() tests.
uint8_t uiCurrentScreen() {
  if (pet.awaitingStarter()) return starterRegionDone ? SCR_STARTER : SCR_REGION;
  if (paintOpen) return SCR_PAINT;
  if (galleryOpen) return galleryPick ? SCR_DEXPICK : SCR_GALLERY;
  if (movePickOpen) return SCR_MOVEPICK;
  if (partyOpen) return boxOpen ? SCR_BOX : SCR_PARTY;
  if (kbOpen) return SCR_KEYBOARD;
  if (cardOpen) return SCR_CARD;
  if (playerOpen) return SCR_PLAYER;
  if (clockOpen) return SCR_CLOCK;
  if (btlWinUntil) return SCR_WIN;
  if (battleOpen) return SCR_BATTLE;
  if (pickOpen) return SCR_PICK;
  if (lanOpen) return SCR_LAN;
  if (gymOpen) return gymPick ? SCR_GYMPICK : SCR_GYM;
  if (pet.hasLearnOffer()) return SCR_LEARN;
  if (gameOpen || sackOpen || spdOpen) return SCR_GAME;
  if (trainOpen) return SCR_TRAIN;
  if (shopOpen) return SCR_SHOP;
  if (chessOpen) return SCR_CHESS;
  if (actOpen) return SCR_ACT;
  if (menuOpen) return SCR_MENU;
  return SCR_MAIN;
}

static void crumbDrop() {
  gCrumbMagic = CRUMB_MAGIC;
  gCrumbScreen = uiCurrentScreen();
  gCrumbHeap = ESP.getFreeHeap();
}

static const char *resetReasonName(int r) {
  switch (r) {
    case ESP_RST_POWERON:  return "power on";
    case ESP_RST_EXT:      return "reset pin";
    case ESP_RST_SW:       return "software (our own restart)";
    case ESP_RST_PANIC:    return "PANIC -- a crash";
    case ESP_RST_INT_WDT:  return "INTERRUPT WATCHDOG";
    case ESP_RST_TASK_WDT: return "TASK WATCHDOG -- something blocked too long";
    case ESP_RST_WDT:      return "watchdog";
    case ESP_RST_BROWNOUT: return "BROWNOUT -- the supply sagged";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    default: return "unknown";
  }
}

// Printed once at boot. On a clean start it is one line; after a crash it says
// which screen was up and how much heap was left, which is the whole point.
void bootReport() {
  int r = (int)esp_reset_reason();
  bool bad = (r == ESP_RST_PANIC || r == ESP_RST_INT_WDT ||
              r == ESP_RST_TASK_WDT || r == ESP_RST_WDT || r == ESP_RST_BROWNOUT);
  Serial.printf("boot: reset=%s heap=%u psram=%u\n", resetReasonName(r),
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
  if (bad && gCrumbMagic == CRUMB_MAGIC) {
    Serial.printf("CRASH: it died on the '%s' screen with heap=%u\n",
                  gCrumbScreen < SCR_COUNT ? SCREEN_NAME[gCrumbScreen] : "?",
                  (unsigned)gCrumbHeap);
  } else if (bad) {
    Serial.println("CRASH: no breadcrumb (RTC memory was lost too)");
  }
  gCrumbMagic = 0;   // one report per crash, not on every later boot
}

// ---------- daily discoveries (gifts.h) ----------
// Once a day a little gift box waits beside the companion; opening it is all
// there is to it. Treasures collect on the shelf (Activities > Explore).
char giftMsg[40] = "";
uint32_t giftMsgUntil = 0;
#define GIFT_X 128
#define GIFT_Y 274
static uint32_t giftToday() { const uint32_t e = rtcEpoch(); return e ? e / 86400 : 0; }
bool giftWaiting() {
  return !pet.isEgg() && !pet.sleeping && pet.ceremony == CER_NONE && !pet.evolving() &&
         gifts::waiting(giftToday(), pet.giftDay);
}
uint32_t giftOpenedAt = 0;      // the opening animation runs for GIFT_OPEN_MS after this
uint8_t giftShown = 0;          // what came out: gifts::G_* (drawn rising from the box)
#define GIFT_OPEN_MS 1600
static void drawGiftLid(int x, int y) {
  gfx->fillRoundRect(x - 20, y - 30, 40, 10, 3, C565(246, 98, 112));         // lid
  gfx->fillRect(x - 3, y - 30, 6, 10, C565(255, 214, 90));
  gfx->fillCircle(x - 7, y - 33, 5, C565(255, 214, 90)); gfx->fillCircle(x + 7, y - 33, 5, C565(255, 214, 90));   // bow
  gfx->drawRoundRect(x - 20, y - 30, 40, 10, 3, UI_EDGE);
}
static void drawGiftBox(int x, int y, uint32_t now, bool lid = true) {
  const int bob = lid ? (int)((now / 260) % 4 == 0 ? -3 : 0) : 0;
  uiShadow(x, y + 5, 22, 5, 7);                                              // sits on the floor
  y += bob;
  gfx->fillRoundRect(x - 17, y - 22, 34, 26, 4, C565(232, 72, 90));          // box
  gfx->fillRect(x - 3, y - 22, 6, 26, C565(255, 214, 90));                   // ribbon
  gfx->drawRoundRect(x - 17, y - 22, 34, 26, 4, UI_EDGE);
  if (lid) drawGiftLid(x, y);
  if (lid && (now / 400) & 1) { gfx->fillCircle(x + 22, y - 36, 2, UI_WHITE); gfx->fillCircle(x - 24, y - 14, 2, UI_WHITE); }
}
// The prize that pops out: a coin, berries, a potion or a treasure star.
static void drawGiftPrize(int x, int y, uint8_t kind) {
  switch (kind) {
    case gifts::G_COINS:
      gfx->fillCircle(x, y, 11, UI_GOLD); gfx->drawCircle(x, y, 11, UI_EDGE); gfx->drawCircle(x, y, 7, C565(255, 236, 150)); break;
    case gifts::G_POTION:
      gfx->fillRoundRect(x - 8, y - 6, 16, 18, 5, C565(176, 110, 230)); gfx->fillRect(x - 3, y - 13, 6, 8, C565(220, 220, 230));
      gfx->drawRoundRect(x - 8, y - 6, 16, 18, 5, UI_EDGE); break;
    case gifts::G_TREASURE:
      for (int k = 0; k < 5; k++) {
        const float a = -1.5708f + k * 1.2566f, b = a + 0.6283f;
        gfx->fillTriangle(x, y, x + (int)(cosf(a) * 13), y + (int)(sinf(a) * 13), x + (int)(cosf(b) * 6), y + (int)(sinf(b) * 6), UI_GOLD);
        gfx->fillTriangle(x, y, x + (int)(cosf(a) * 13), y + (int)(sinf(a) * 13), x + (int)(cosf(a - 0.6283f) * 6), y + (int)(sinf(a - 0.6283f) * 6), UI_GOLD);
      }
      gfx->fillCircle(x, y, 4, C565(255, 246, 200)); break;
    default:                                                                     // berries
      gfx->fillCircle(x - 5, y + 2, 7, C565(214, 60, 90)); gfx->fillCircle(x + 6, y + 3, 7, C565(90, 110, 220));
      gfx->fillTriangle(x - 2, y - 9, x + 6, y - 13, x + 2, y - 4, UI_GREEN); break;
  }
}
void drawGift() {
  const uint32_t now = millis();
  if (giftOpenedAt && now - giftOpenedAt < GIFT_OPEN_MS) {   // opening: lid pops, rays, the prize rises
    const uint32_t t = now - giftOpenedAt;
    drawGiftBox(GIFT_X, GIFT_Y, now, false);
    if (t < 900) {
      const int ry = (int)(t * 60 / 900), rx = (int)(t * 18 / 900);
      drawGiftLid(GIFT_X + rx, GIFT_Y - ry);
    }
    const int r = 18 + (int)(t * 30 / GIFT_OPEN_MS);
    for (int k = 0; k < 10; k++) {
      const float a = k * 0.628f + t * 0.002f;
      gfx->drawLine(GIFT_X + (int)(cosf(a) * r * 0.6f), GIFT_Y - 40 + (int)(sinf(a) * r * 0.6f),
                    GIFT_X + (int)(cosf(a) * r), GIFT_Y - 40 + (int)(sinf(a) * r), k & 1 ? UI_GOLD : UI_WHITE);
    }
    drawGiftPrize(GIFT_X, GIFT_Y - 30 - (int)(t > 300 ? 300 : t) / 10, giftShown);
    return;
  }
  if (!giftWaiting()) return;
  drawGiftBox(GIFT_X, GIFT_Y, now);
}
static bool giftHit(int16_t x, int16_t y) {
  return giftWaiting() && x >= GIFT_X - 30 && x <= GIFT_X + 30 && y >= GIFT_Y - 46 && y <= GIFT_Y + 12;
}
bool companionOffer(uint8_t kind);
void openGift() {
  const uint32_t today = giftToday();
  const uint8_t kind = gifts::giftFor(today, pet.treasures);
  const char *who = DEX_TBL[pet.speciesId].name;
  pet.markGift(today);
  giftShown = kind;
  switch (kind) {
    case gifts::G_TREASURE: {
      const uint8_t t = gifts::anyNewTreasure(pet.treasures, gifts::mix(today));
      if (t != 0xFF && pet.addTreasure(t)) { snprintf(giftMsg, sizeof(giftMsg), "a gift: a %s!", gifts::treasureName(t)); sfxPlay(SFX_MEDAL); break; }
    }  // collection complete: a few coins instead
    // fall through
    case gifts::G_COINS:
      giftShown = gifts::G_COINS;
      pet.earnCoins(gifts::GIFT_COINS); snprintf(giftMsg, sizeof(giftMsg), "a gift: %u coins!", (unsigned)gifts::GIFT_COINS); sfxPlay(SFX_COIN); break;
    case gifts::G_POTION:
      if (pet.findBattleItem(BI_POTION)) snprintf(giftMsg, sizeof(giftMsg), "a gift: a POTION!");
      else { pet.earnCoins(gifts::GIFT_COINS); snprintf(giftMsg, sizeof(giftMsg), "a gift: %u coins!", (unsigned)gifts::GIFT_COINS); }
      sfxPlay(SFX_HEART); break;
    default:
      if (pet.fullness < 95) pet.feedBerry((uint8_t)(today % 4)); else pet.cheer(explore::BERRY_FULL_JOY, 0);
      snprintf(giftMsg, sizeof(giftMsg), "a gift: berries!"); sfxPlay(SFX_EAT); break;
  }
  (void)who;
  pet.cheer(4, 1);
  giftMsgUntil = millis() + 4000;
  giftOpenedAt = millis();          // the lid pops and the prize rises (drawGift)
  audioMusic(MUS_GIFT);             // a little "ta-da" of its own
  companionOffer(companion::RX_CELEBRATE);
}

// A personality's favourite activity makes it a little happier (joy only).
static const char *const FAV_NAME[] = { "fishing", "penalty kicks", "exploring", "treasure hunts", "battles" };
static void favouriteCheer(uint8_t fav, char *msg, size_t n) {
  if (pet.isEgg() || gifts::favourite(companion::archetypeFor(pet.speciesId)) != fav) return;
  pet.cheer(gifts::FAV_JOY, 0);
  if (msg) snprintf(msg, n, "%s loves %s!", DEX_TBL[pet.speciesId].name, FAV_NAME[fav]);
}

void render() {
  crumbDrop();   // so a crash can name the screen it happened on
  if (touchCalAsk || touchCalOpen || touchCalVerify) { renderTouchCal(); return; }   // touch check (any time)
  if (touchCalToastUntil && millis() > touchCalToastUntil) touchCalToastUntil = 0;
  if (pet.awaitingStarter()) {  // primera partida: region y luego inicial
    if (!starterRegionDone) renderRegionPick(RPICK_FOR_START);
    else renderStarterSelect();
    return;
  }
  if (paintOpen) { renderPaint(); return; }
  if (galleryOpen) {
    if (galleryPick) { renderRegionPick(RPICK_FOR_DEX); return; }
    renderGallery();
    return;
  }
  if (movePickOpen) {
    renderMovePick();
    return;
  }
  if (partyOpen) {
    if (boxOpen) {
      if (boxDetail) renderBoxDetail();
      else renderBox();
    } else if (partyDetail) renderPartyDetail();
    else renderParty();
    return;
  }
  if (gameOpen) {
    renderGame();
    return;
  }
  if (sackOpen) {
    renderSack();
    return;
  }
  if (spdOpen) {
    renderSpeed();
    return;
  }
  if (trainOpen) {
    renderTrain();
    return;
  }
  if (chessOpen) {
    renderChess();
    return;
  }
  if (actOpen) {
    renderAct();
    return;
  }
  if (shopOpen) {
    renderShop();
    return;
  }
  if (kbOpen) {
    renderKeyboard();
    return;
  }
  if (clockOpen) {
    renderClock();
    return;
  }
  if (battleOpen) {
    btlLinkPoll();
    renderBattle();
    return;
  }
  if (pickOpen) {
    renderPick();
    return;
  }
  if (lanOpen) {
    renderLan();
    return;
  }
  if (gymOpen) {
    if (gymPick) renderRegionPick(RPICK_FOR_GYMS);
    else renderGyms();
    return;
  }
  if (playerOpen) {
    renderPlayer();
    return;
  }
  if (pet.hasLearnOffer()) {
    renderLearn();
    return;
  }
  if (cardOpen) {
    renderCard();
    return;
  }
  int h = sceneHour();
  gNight = pet.sleeping || h < 6 || h >= 20;
  // drawScene cubre los 466x466 completos: sin fillScreen(NEGRO) previo para
  // que un flush DMA solapado nunca capture negro a medias (anti-parpadeo)
  drawScene(pet.isEgg() ? 0 : DEX_TBL[pet.speciesId].biome, millis(), gNight);

  if (pet.ceremony) {
    const DexEntry &d = DEX_TBL[pet.speciesId];
    const char *msg = (pet.ceremony == CER_FAREWELL) ? T(S_FAREWELL)
                      : (pet.ceremony == CER_RUNAWAY) ? T(S_RUNAWAY)
                                                      : T(S_GOODBYE);
    drawHeader(d.name, d.accent, msg);
    drawCeremony();
    gfx->flush();
    return;
  }

  if (pet.isEgg()) {
    drawHeader(T(S_EGG_HDR), inkColor(), eggMsg());
    int s = 5, x = CX - 16 * s, y = PET_CY - 16 * s;
    drawMap(SPR_EGG, SPRITE_H, x, y, s, false);
    if (pet.eggCracks() >= 1)
      for (auto &c : CRACK1) gfx->fillRect(x + c[0] * s, y + c[1] * s, s, s, INK_K);
    if (pet.eggCracks() >= 2)
      for (auto &c : CRACK2) gfx->fillRect(x + c[0] * s, y + c[1] * s, s, s, INK_K);
    if (pet.eggRarity() >= R_RARO) {
      const char *rar = (pet.eggRarity() == R_LEGENDARIO) ? T(S_EGG_LEGEND) : T(S_EGG_RARE);
      gfx->setTextColor(pet.eggRarity() == R_LEGENDARIO ? UI_BAR_WARN : 0x4C98);
      gfx->setTextSize(2);
      gfx->setCursor(CX - strlen(rar) * 6, 316);
      gfx->print(rar);
    }
    char reg[24];
    snprintf(reg, sizeof(reg), T(S_POKEDEX_FMT), pet.registeredCount(), DEX_COUNT);
    drawHomePanel();
    gfx->setTextColor(inkColor());
    gfx->setTextSize(2);
    gfx->setCursor(CX - strlen(reg) * 6, 344);
    gfx->print(reg);

    // Which generation this egg comes from. It lives HERE rather than in the
    // settings screen because this is the only moment it does anything: the
    // species is decided when the egg appears, so choosing the region is
    // something you do to the egg in front of you.
    drawEggRegion();
  } else {
    const DexEntry &d = DEX_TBL[pet.speciesId];
    char name[28];
    const char *base = pet.nick[0] ? pet.nick : d.name;
    snprintf(name, sizeof(name), T(S_NAME_FMT), pet.shiny ? "*" : "", base, pet.level());
    drawHeader(name, gNight ? UI_INK_NIGHT : d.accent, giftMsgUntil && millis() < giftMsgUntil ? giftMsg : statusMsg());
    drawStreakBadge();
    drawPet();
    drawBath();
    drawPoops();
    drawGift();
    // panel inferior: base limpia para barras y botones sobre el paisaje
    drawHomePanel();
    drawBars();
    drawButtons();
    drawSideButtons();
    drawCelebration();
    if (pet.wantEvolveButton()) drawEvolveButton();        // CTA rojo: evolucionar
    else if (pet.wantFarewellButton()) drawFarewellButton();  // CTA dorado: despedida
  }

  if (pet.sleeping) {
    gfx->setTextColor(UI_INK_NIGHT);
    gfx->setTextSize(3);
    gfx->setCursor(320, 130);
    gfx->print("Zz");
  }

  // selector de comida
  if (feedMenuUntil) {
    if (millis() > feedMenuUntil) {
      feedMenuUntil = 0;
    } else {
      uiCard(101, 288, 264, 64, 16);
      drawMap(SPR_ICON_FOOD, 16, 110, 296, 3, false);
      drawMap(SPR_ICON_BERRY_B, 16, 176, 296, 3, false);
      drawMap(SPR_ICON_BERRY_G, 16, 242, 296, 3, false);
      drawMap(SPR_ICON_CANDY, 16, 308, 296, 3, false);
    }
  }

  // dialogo "soltar?" (pulsacion larga sobre el bicho)
  if (confirmUntil) {
    if (millis() > confirmUntil) {
      confirmUntil = 0;
    } else {
      // A9: release is for good, so say so, and colour it as the risky choice:
      // YES (let it go) red, NO (keep it) green. Positions and tap areas unchanged.
      uiCard(94, 154, 278, 166, 20);
      char q[28];
      snprintf(q, sizeof(q), T(S_RELEASE_FMT), DEX_TBL[pet.speciesId].name);
      gfx->setTextColor(UI_TEXT);
      gfx->setTextSize(2);
      gfx->setCursor(CX - strlen(q) * 6, 178);
      gfx->print(q);
      gfx->setTextColor(UI_RED);
      gfx->setCursor(CX - (int)strlen(T(S_RELEASE_WARN)) * 6, 206);
      gfx->print(T(S_RELEASE_WARN));
      uiButton(118, 252, 100, 52, T(S_YES), UI_RED);
      uiButton(248, 252, 100, 52, T(S_NO), UI_GREEN);
    }
  }

  // dialogo de decision (evolucionar/mantener, despedirse/quedaros)
  if (choiceKind) {
    if (millis() > choiceUntil) choiceKind = 0;
    else drawChoiceDialog();
  }

  // "<name> joined the party!" after a farewell or release
  if (partyBannerUntil) {
    if (millis() > partyBannerUntil) {
      partyBannerUntil = 0;
    } else {
      char b[40];
      snprintf(b, sizeof(b), T(S_PARTY_JOINED), partyBannerName);
      gfx->fillRoundRect(53, 176, 360, 74, 16, UI_BAR_OK);
      gfx->drawRoundRect(53, 176, 360, 74, 16, UI_EDGE);
      gfx->setTextColor(UI_WHITE);
      gfx->setTextSize(2);
      gfx->setCursor(CX - (int)strlen(b) * 6, 206);
      gfx->print(b);
    }
  }

  if (menuOpen) drawMenu();

  gfx->flush();
}

// ---------- minijuego: toques con la pokeball ----------

void startGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameOpen = true;
  gameOverUntil = 0;
  gameUntil = millis() + GAME_MS;
  gameScore = 0;
  gameMisses = 0;
  gameNewHi = false;
  hitTime = 0;
  gamePetX = 233;
  respawnBall();
}

void respawnBall() {
  ballX = 150 + random(166);
  ballY = 96;
  float sp = 1.6f + gameScore * 0.05f;  // mas viva segun avanzas
  if (sp > 4.0f) sp = 4.0f;
  ballVX = random(2) ? sp : -sp;
  ballVY = 0;
}

// Leaving a minigame early banks what was actually earned rather than voiding
// it. Quitting used to forfeit everything, which mattered little when the ball
// game trained a stat you could grind back -- but it is now purely about
// happiness, and a pet that just played should be happier for it. The
// gameOver/over guards stop a swipe during the results screen paying twice.
void leaveGame() {
  if (!gameOverUntil) pet.playResult(gameScore);
  gameOpen = false;
}
void leaveSack() {
  if (!sackOverUntil) pet.trainStrength(sackHits);
  sackOpen = false;
}
void leaveSpeed() {
  if (!spdOverUntil) pet.trainSpeed(spdHits);
  spdOpen = false;
}

void gameTap(int16_t x, int16_t y) {
  if (gameOverUntil) return;
  // The ball is checked BEFORE the quit strip. The ball bounces inside a circle
  // of radius 205 about the centre, so it reaches y=28 -- well inside the y<72
  // header. Reaching up to hit a high ball used to abandon the game instead,
  // silently forfeiting the score, the speed training and the record.
  float dx = ballX - x, dy = ballY - y;
  bool onBall = (dx * dx + dy * dy < 74 * 74);
  if (!onBall && y < 72) {  // tocar la cabecera = salir, conservando lo ganado
    leaveGame();
    return;
  }
  if (onBall) {  // toque a la bola!
    gameScore++;
    sfxPlay(SFX_BOUNCE);
    // golpe mas suave: impulso moderado que crece poco a poco con la puntuacion
    float lift = 6.6f + (gameScore > 16 ? 3.5f : gameScore * 0.22f);
    ballVY = -lift;
    ballVX += dx * 0.12f;
    if (ballVX > 6.5f) ballVX = 6.5f;
    if (ballVX < -6.5f) ballVX = -6.5f;
    hitX = ballX;
    hitY = ballY;
    hitTime = millis();
  }
}

void stepGame() {
  float grav = 0.40f + gameScore * 0.013f;  // cae un poco mas rapido cada vez
  if (grav > 0.80f) grav = 0.80f;
  ballVY += grav;
  ballX += ballVX;
  ballY += ballVY;
  // rebote en la pared circular
  float dx = ballX - CX, dy = ballY - CY;
  float d = sqrtf(dx * dx + dy * dy);
  if (d > 205) {
    float nx = dx / d, ny = dy / d;
    float dot = ballVX * nx + ballVY * ny;
    if (dot > 0) {
      ballVX = (ballVX - 2 * dot * nx) * 0.85f;
      ballVY = (ballVY - 2 * dot * ny) * 0.85f;
    }
    ballX = CX + nx * 205;
    ballY = CY + ny * 205;
  }
  // the clock, or three misses, whichever lands first
  if (gameUntil && millis() >= gameUntil && !gameOverUntil) {
    gameNewHi = (gameScore > pet.gameHi);
    pet.playResult(gameScore);
    sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
    gameOverUntil = millis() + 4000;
    return;
  }
  if (ballY > 384) {  // al suelo
    if (++gameMisses >= 3) {
      gameNewHi = (gameScore > pet.gameHi);
      pet.playResult(gameScore);  // actualiza el record y da felicidad
      sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
      gameOverUntil = millis() + 4000;
    } else {
      respawnBall();
    }
  }
  // el bicho la sigue por abajo
  float chase = (ballX - gamePetX) * 0.12f;
  if (chase > 7) chase = 7;
  if (chase < -7) chase = -7;
  gamePetX += chase;
}

// ---------- saco de entrenamiento (entrena la fuerza) ----------

void startSack() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  sackOpen = true;
  sackUntil = millis() + 10000;
  sackOverUntil = 0;
  sackHits = 0;
  sackShake = 0;
  sackNewHi = false;
}

uint32_t sackLastHit = 0;
// The companion beside a training game: premium battle-scale clips when it has
// a pack (ready stance, an attack on a hit, a victory at the end), else its PMD
// sprite, else nothing (the game itself is unchanged).
static void drawTrainBuddy(uint8_t act, uint32_t t, bool loop, int x, int ground) {
  if (pet.isEgg()) return;
  if (prem.loaded) { prem.setNight(false); premDraw(act, t, loop, true, x, ground); return; }
  if (pmd.loaded) drawPmdAct(act == premium::A_ATTACK && pmd.has(PMD_ATTACK) ? PMD_ATTACK : PMD_IDLE, x, ground, t, loop, false, 2);
}

void sackTap() {
  if (millis() >= sackUntil) return;  // ya termino el tiempo
  sackHits++;
  sackLastHit = millis();
  sfxPlay(SFX_PUNCH);
  sackShake = 16;  // sacude el saco
}

// One optional PSRAM cache for every training and gym scene. Allocate once;
// on allocation failure retain the existing low-memory drawing path.
static scene_texture::Cache scenicCache;
static painted_scene::Selection paintedSelection;
#ifdef SPRITE_DIR
static const char *scenicDirectory = SPRITE_DIR "/../scenes";
#else
static const char *scenicDirectory = "/sdcard/scenes";
#endif
static bool scenicCacheAttempted = false;
static void prepareScenicCache() {
  if (!scenicCacheAttempted) {
    scenicCacheAttempted = true;
    scenicCache.pixels = (uint16_t *)ps_malloc(scene_texture::CacheBytes);
  }
}
static bool selectPaintedScene(int id, bool night) {
  if (!sdReady) { paintedSelection.invalidate(); return false; }
  return paintedSelection.select(scenicCache, scenicDirectory, id, night);
}
static void drawTrainingBackdrop(int mode) {
  prepareScenicCache();
  if (selectPaintedScene(mode, false)) {
    scenicCache.blit(gfx, scene_texture::H);
    // Quiet backing for HUD and results. Keep the moving game area unobstructed.
    const bool result = mode == scene_art::Strength ? sackOverUntil != 0 :
                        mode == scene_art::Reaction ? spdOverUntil != 0 : gameOverUntil != 0;
    if (result) gfx->fillRoundRect(66, 132, 334, 166, 18, UI_BG_DAY);
    else if (mode == scene_art::Strength) gfx->fillRoundRect(108, 252, 250, 121, 18, UI_BG_DAY);
    else gfx->fillRoundRect(126, 18, 214, 118, 18, UI_BG_DAY);
  } else if (scenicCache.training(mode)) scenicCache.blit(gfx, scene_texture::H);
  else scene_art::training(gfx, scene_art::Training(mode));
}
void drawGameScene();  // prototipo (definida mas abajo)

void renderSack() {
  uint32_t now = millis();
  drawTrainingBackdrop(scene_art::Strength);
  const uint16_t ink = UI_INK;

  // pantalla de resultado
  if (sackOverUntil) {
    if (now > sackOverUntil) { sackOpen = false; return; }
    char b[20];
    snprintf(b, sizeof(b), T(S_HITS_FMT), sackHits);
    gfx->setTextColor(ink);
    gfx->setTextSize(4);
    gfx->setCursor(CX - strlen(b) * 12, 150);
    gfx->print(b);
    char g[18];
    snprintf(g, sizeof(g), T(S_STR_GAIN_FMT), sackGain);
    gfx->setTextColor(UI_BAR_BAD);
    gfx->setTextSize(3);
    gfx->setCursor(CX - strlen(g) * 9, 210);
    gfx->print(g);
    drawTrainBuddy(premium::A_VICTORY, 3500 - (sackOverUntil - now), false, 116, 330);
    gfx->setTextSize(2);
    if (sackNewHi && sackHits > 0) {
      gfx->setTextColor(UI_BAR_WARN);
      gfx->setCursor(CX - strlen(T(S_NEW_RECORD)) * 6, 256);
      gfx->print(T(S_NEW_RECORD));
    } else {
      char r[18];
      snprintf(r, sizeof(r), T(S_RECORD_FMT), pet.strHi);
      gfx->setTextColor(ink);
      gfx->setCursor(CX - strlen(r) * 6, 256);
      gfx->print(r);
    }
    gfx->flush();
    return;
  }

  // se acabaron los 10 s: aplicar entrenamiento
  if (now >= sackUntil) {
    sackNewHi = (sackHits > pet.strHi);
    sackGain = pet.trainStrength(sackHits);
    sfxPlay(sackNewHi ? SFX_MEDAL : SFX_PLAY);
    sackOverUntil = now + 3500;
    gfx->flush();
    return;
  }

  // aporreo activo
  sackShake *= 0.84f;
  int off = (int)(sackShake * sinf(now * 0.05f));
  int sx = CX + off, top = 86;
  gfx->fillRect(CX - 3, 56, 6, top - 56, ink);          // gancho/cuerda
  gfx->fillRect(sx - 4, top - 30, 8, 34, ink);          // cadena
  gfx->fillRoundRect(sx - 42, top, 84, 150, 26, C565(0xb5, 0x3a, 0x3a));  // saco
  gfx->fillRoundRect(sx - 42, top, 84, 22, 18, C565(0x7e, 0x28, 0x28));   // tapa
  gfx->drawRoundRect(sx - 42, top, 84, 150, 26, ink);
  gfx->fillRect(sx - 42, top + 70, 84, 4, C565(0x7e, 0x28, 0x28));        // costura
  // Shaded leather panels and a Pokeball emblem on the existing hit target.
  // Keep all decoration inside the moving bag, never change its hitbox.
  gfx->fillRoundRect(sx - 34, top + 23, 13, 101, 6, C565(213, 100, 91));
  gfx->fillRoundRect(sx + 24, top + 24, 10, 100, 5, C565(119, 35, 40));
  gfx->fillRoundRect(sx - 24, top + 112, 48, 5, 2, C565(235, 142, 124));
  gfx->fillCircle(sx, top + 68, 26, UI_INK);
  gfx->fillCircle(sx, top + 68, 23, UI_WHITE);
  gfx->fillRoundRect(sx - 20, top + 47, 40, 21, 9, C565(226, 63, 55));
  gfx->drawFastHLine(sx - 22, top + 68, 45, UI_INK);
  gfx->fillCircle(sx, top + 68, 8, UI_INK);
  gfx->fillCircle(sx, top + 68, 5, UI_WHITE);

  // the companion trains alongside: braced, and a punch on every hit
  drawTrainBuddy(now - sackLastHit < 520 ? premium::A_ATTACK : premium::A_READY,
                 now - sackLastHit < 520 ? now - sackLastHit : now, now - sackLastHit >= 520, 116, 246);

  // contador de golpes
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", sackHits);
  gfx->setTextColor(ink);
  gfx->setTextSize(6);
  gfx->setCursor(CX - strlen(buf) * 18, 268);
  gfx->print(buf);

  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_HIT_FAST)) * 6, 322);
  gfx->print(T(S_HIT_FAST));

  // barra de tiempo
  uint32_t left = sackUntil - now;
  int bw = 280, fw = (int)((uint32_t)bw * left / 10000);
  gfx->fillRoundRect(CX - bw / 2, 350, bw, 16, 5, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(CX - bw / 2, 350, fw, 16, 5, UI_BAR_OK);

  gfx->flush();
}

// fondo del minijuego: hatibat del bicho (cielo por hora + suelo del bioma)
void drawGameScene() {
  drawTrainingBackdrop(scene_art::Ball);
}

void renderGame() {
  // sin fillScreen(NEGRO): drawGameScene cubre los 466x466 completos. Si el
  // DMA del flush anterior aun lee el buffer, vera contenido valido (no negro
  // a medio pintar), que era el parpadeo a 25 fps.
  const uint16_t ink = UI_INK;

  if (gameOverUntil) {
    drawGameScene();
    if (millis() > gameOverUntil) {
      gameOpen = false;
      return;
    }
    char buf[22];
    snprintf(buf, sizeof(buf), T(S_SCORE_FMT), gameScore);
    gfx->setTextColor(ink);
    gfx->setTextSize(4);
    gfx->setCursor(CX - strlen(buf) * 12, 160);
    gfx->print(buf);
    gfx->setTextSize(2);
    if (gameNewHi && gameScore > 0) {
      gfx->setTextColor(UI_BAR_WARN);
      gfx->setCursor(CX - strlen(T(S_NEW_RECORD)) * 6, 214);
      gfx->print(T(S_NEW_RECORD));
    } else {
      char rec[20];
      snprintf(rec, sizeof(rec), T(S_RECORD_FMT), pet.gameHi);
      gfx->setTextColor(ink);
      gfx->setCursor(CX - strlen(rec) * 6, 214);
      gfx->print(rec);
    }
    const char *msg = gameScore >= 10 ? T(S_GREAT_JOY) : T(S_PLUS_JOY);
    gfx->setTextColor(ink);
    gfx->setCursor(CX - strlen(msg) * 6, 250);
    gfx->print(msg);
    gfx->flush();
    return;
  }

  drawGameScene();
  stepGame();

  // marcador, record y vidas
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", gameScore);
  gfx->setTextColor(ink);
  gfx->setTextSize(4);
  gfx->setCursor(CX - strlen(buf) * 12, 30);
  gfx->print(buf);
  char rec[12];
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.gameHi);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(rec) * 6, 76);
  gfx->print(rec);
  for (int i = 0; i < 3; i++) {
    if (i < 3 - gameMisses) gfx->fillCircle(180 + i * 28, 104, 6, UI_BAR_BAD);
    else gfx->drawCircle(180 + i * 28, 104, 6, UI_TRACK);
  }
  // The clock, drawn like the bag's and the reaction test's so all three games
  // read the same way. Thin and near the rim: the middle belongs to the ball.
  if (!gameOverUntil) {
    uint32_t now2 = millis();
    uint32_t left = (gameUntil > now2) ? gameUntil - now2 : 0;
    int bw = 200, fw = (int)((uint32_t)bw * left / GAME_MS);
    gfx->fillRoundRect(CX - bw / 2, 124, bw, 10, 4, UI_TRACK);
    if (fw > 2)
      gfx->fillRoundRect(CX - bw / 2, 124, fw, 10, 4,
                         left < 5000 ? UI_BAR_WARN : UI_BAR_OK);
  }

  if (prem.loaded && !pet.isEgg()) {           // premium: it runs after the ball
    const bool moving = ballX > gamePetX + 4 || ballX < gamePetX - 4;
    prem.setNight(false);
    premDraw(moving ? premium::A_WALK : premium::A_IDLE, millis(), true, ballX >= gamePetX, (int)gamePetX, 398);
  } else if (pmd.loaded) {
    uint8_t act = (ballX > gamePetX + 4) ? PMD_WALKR : (ballX < gamePetX - 4) ? PMD_WALKL : PMD_IDLE;
    if (!pmd.has(act)) act = PMD_IDLE;
    drawPmdAct(act, (int)gamePetX, 394, millis(), true, false, 3);
  } else if (mon.loaded) {
    int s = (mon.h * 2 > 130) ? 1 : 2;
    int w = mon.w * s, h = mon.h * s;
    uint16_t fm = mon.frameMs ? mon.frameMs : 100;
    uint16_t fi = (millis() / fm) % mon.frames;
    const uint8_t *fr = mon.data + (uint32_t)fi * mon.w * mon.h;
    int px = (int)gamePetX - w / 2, py = 394 - h;
    for (int r = 0; r < mon.h; r++)
      for (int c = 0; c < mon.w; c++) {
        uint8_t idx = fr[r * mon.w + c];
        if (idx == 0xFF) continue;
        gfx->fillRect(px + c * s, py + r * s, s, s, mon.pal[idx]);
      }
  }

  // anillo de impacto que se expande y desvanece (feedback suave del golpe)
  uint32_t ht = millis() - hitTime;
  if (hitTime && ht < 260) {
    int rad = 22 + (int)(ht / 6);
    gfx->drawCircle((int)hitX, (int)hitY, rad, C565(0xff, 0xe7, 0x9f));
    gfx->drawCircle((int)hitX, (int)hitY, rad - 2, C565(0xff, 0xd9, 0x8a));
  }

  // la pokeball
  drawMap(SPR_ICON_PLAY, 16, (int)ballX - 24, (int)ballY - 24, 3, false);

  gfx->flush();
}

// ---------- ficha del bicho (deslizar vertical) ----------

// una fila de la ficha: etiqueta, barra, valor y (si iv != IV_NONE) el valor
// individual que fija el techo de ese stat
// (sin argumento por defecto: el generador de prototipos de Arduino los
// descarta y las llamadas que lo omitan no compilarian)
#define IV_NONE 0xFF
void drawCardStat(int y, const char *label, uint16_t val, uint16_t maxBar,
                  uint16_t color, uint8_t iv) {
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(70, y);
  gfx->print(label);
  // The bar used to start at 112, which leaves 42px for a label drawn at size 2
  // -- three characters. BOND (EN), LIEN (FR) and LACO (PT) are four, so the
  // label ran under the bar. 132 fits five, with the bar narrowed to keep the
  // number clear of it.
  int bw = 130;
  int fw = (int)val * bw / maxBar;
  if (fw > bw) fw = bw;
  gfx->fillRoundRect(132, y + 2, bw, 11, 3, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(132, y + 2, fw, 11, 3, color);
  char num[8];
  snprintf(num, sizeof(num), "%u", val);
  gfx->setCursor(272, y);
  gfx->print(num);
  if (iv != IV_NONE) {
    char b[10];
    snprintf(b, sizeof(b), T(S_IV_FMT), iv);
    // un IV perfecto se resalta: es el golpe de suerte que el jugador busca
    gfx->setTextColor(iv >= 31 ? UI_BAR_WARN : UI_TRACK);
    gfx->setCursor(344, y);
    gfx->print(b);
  }
}

// ---------- ajuste de hora en pantalla (deslizar abajo) ----------
// El usuario pone su hora LOCAL a ojo; el firmware la usa tal cual, asi que
// no hay que gestionar zona horaria. Preserva el dia (no rompe racha/edad).

void openClock() {
  uint32_t e = pet.lastSeenEpoch ? pet.lastSeenEpoch : rtcEpoch();
  clockH = (e / 3600) % 24;
  clockM = (e / 60) % 60;
  clockOpen = true;
}

void applyClock() {
  uint32_t base = pet.lastSeenEpoch ? pet.lastSeenEpoch : rtcEpoch();
  uint32_t e = (base / 86400) * 86400 + (uint32_t)clockH * 3600 + (uint32_t)clockM * 60;
  rtcSetEpoch(e);
  pet.setClock(e);
  clockOpen = false;
}

void drawClockBtn(int x, int y, const char *l) {
  uiButtonFace(x, y, 58, 58, 12, UI_PAPER);
  gfx->setTextColor(UI_TEXT);
  gfx->setTextSize(4);
  gfx->setCursor(x + 17, y + 15);
  gfx->print(l);
}

// pildoras de idioma centradas en y; rellena la activa
#define LANG_PILL_Y 296
#define LANG_PILL_H 30
#define LANG_PILL_X 336          // pildora de idioma (cicla los 6 al tocar)
#define LANG_PILL_W 96
// the volume mixer sits in the gap between the sound switch and the language
// pill: minus, the level, plus
#define VOL_MINUS_X 146
#define VOL_PLUS_X 276
#define VOL_BTN_W 48
static const char *const LANG_CODES[LANG_COUNT] = { "ES", "EN", "FR", "DE", "IT", "PT" };

// A8-style touch check: the first-start offer, the five targets one at a time
// (centre and four perimeter points well inside the round glass), and the
// verification screen where the new mapping is live but not yet saved.
static void centredText(const char *s, int y, int size, uint16_t col) {
  gfx->setTextSize(size); gfx->setTextColor(col);
  gfx->setCursor(CX - (int)strlen(s) * 3 * size, y); gfx->print(s);
}
void renderTouchCal() {
  uiMenuBackdrop();
  const uint32_t now = millis();
  if (touchCalAsk) {
    uiCard(73, 104, 320, 252, 22);
    centredText(T(S_TC_TITLE), 128, 3, UI_ACCENT);
    // a finger tapping a dot
    gfx->fillCircle(CX, 200, 16, UI_GOLD); gfx->drawCircle(CX, 200, 16, UI_EDGE); gfx->fillCircle(CX, 200, 5, UI_EDGE);
    gfx->drawCircle(CX, 200, 24, UI_EDGE_SOFT);
    centredText(T(S_TC_ASK), 236, 2, UI_TEXT);
    uiButton(93, 280, 135, 60, T(S_TC_START), UI_GREEN);
    uiButton(238, 280, 135, 60, T(S_TC_SKIP), UI_SAND);
    gfx->flush();
    return;
  }
  if (touchCalOpen) {
    centredText(touchCalRetry ? T(S_TC_RETRY) : T(S_TC_TAP), 120, 2, touchCalRetry ? UI_RED : UI_TEXT);
    for (int i = 0; i < 5; i++) {                       // progress: one pip per dot
      const int px = CX - 48 + i * 24;
      gfx->fillCircle(px, 156, 7, i < touchCalStep ? UI_GREEN : UI_PAPER_2); gfx->drawCircle(px, 156, 7, UI_EDGE);
    }
    centredText(T(S_TC_STOP), 300, 2, UI_TEXT_MUTED);
    const CalTouchPoint t = TOUCH_TARGETS[touchCalStep];
    const int pulse = (int)((now / 120) % 6);
    gfx->drawCircle(t.x, t.y, 30 + pulse, UI_ACCENT);  // a gentle pulse draws the eye
    gfx->fillCircle(t.x, t.y, 22, UI_RED);
    gfx->fillCircle(t.x, t.y, 15, UI_WHITE);
    gfx->fillCircle(t.x, t.y, 8, UI_RED);
    gfx->drawCircle(t.x, t.y, 22, UI_EDGE);
    gfx->flush();
    return;
  }
  // verify: tap anywhere -- a gold dot shows where each tap landed
  centredText(T(S_TC_TITLE), 116, 2, UI_ACCENT);       // between the top and centre markers
  centredText(T(S_TC_VERIFY), 144, 2, UI_TEXT);
  for (const CalTouchPoint &t : TOUCH_TARGETS) { gfx->drawCircle(t.x, t.y, 12, UI_EDGE_SOFT); gfx->drawFastHLine(t.x - 6, t.y, 13, UI_EDGE_SOFT); gfx->drawFastVLine(t.x, t.y - 6, 13, UI_EDGE_SOFT); }
  for (uint8_t i = 0; i < touchCalMarkN && i < 6; i++) {
    const CalTouchPoint m = touchCalMarks[i];
    gfx->fillCircle(m.x, m.y, 7, UI_GOLD); gfx->drawCircle(m.x, m.y, 7, UI_EDGE);
  }
  const char *L[3] = { T(S_TC_KEEP), T(S_TC_AGAIN), T(S_TC_FACTORY) };
  const uint16_t F[3] = { UI_GREEN, UI_GOLD, UI_SAND };
  for (int i = 0; i < 3; i++) {
    uiButtonFace(TC_BTN_X[i], TC_BTN_Y, TC_BTN_W, TC_BTN_H, 12, F[i]);
    uiButtonLabel(TC_BTN_X[i], TC_BTN_Y, TC_BTN_W, TC_BTN_H, L[i], F[i], strlen(L[i]) <= 7 ? 2 : 1);
  }
  gfx->flush();
}

void renderClock() {
  uiMenuBackdrop();
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_SET_TIME)) * 9, 44);
  gfx->print(T(S_SET_TIME));
  if (touchCalToastUntil) {                         // "Touch saved!" / factory restored
    const int w = (int)strlen(touchCalToast) * 12 + 24;
    uiCard(CX - w / 2, 76, w, 28, 12);
    gfx->setTextSize(2); gfx->setTextColor(UI_GREEN);
    gfx->setCursor(CX - (int)strlen(touchCalToast) * 6, 82); gfx->print(touchCalToast);
  }

  char t[8];
  snprintf(t, sizeof(t), "%02d:%02d", clockH, clockM);
  gfx->setTextSize(7);
  gfx->setCursor(CX - 105, 108);
  gfx->print(t);

  drawClockBtn(104, 190, "-");  // hora -
  drawClockBtn(170, 190, "+");  // hora +
  drawClockBtn(252, 190, "-");  // min -
  drawClockBtn(318, 190, "+");  // min +
  gfx->setTextSize(2);
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setCursor(120, 256);
  gfx->print(T(S_HOUR));
  gfx->setCursor(276, 256);
  gfx->print(T(S_MIN));

  // sound switch: a speaker with waves when on, the same speaker crossed out when off
  {
    bool snd = audioEnabled();
    const bool mus = snd && audioMusicOn();
    int px = 34, py = LANG_PILL_Y, pw = 96, ph = LANG_PILL_H;
    // green = sound and music, gold = effects only (music off), paper = muted
    uiButtonFace(px, py, pw, ph, 8, !snd ? UI_PAPER : (mus ? UI_GREEN : UI_GOLD));
    int cx0 = px + (mus || !snd ? 30 : 16), cy0 = py + ph / 2 - 1;   // the speaker body
    if (snd && !mus) {                           // effects only: the speaker, and a crossed note
      const int nx = px + 66, ny = cy0;
      gfx->fillCircle(nx - 3, ny + 5, 4, UI_INK);
      gfx->fillRect(nx, ny - 9, 2, 14, UI_INK);
      gfx->fillRect(nx, ny - 9, 7, 3, UI_INK);
      gfx->drawLine(nx - 9, ny + 9, nx + 9, ny - 9, UI_RED);
      gfx->drawLine(nx - 8, ny + 9, nx + 10, ny - 9, UI_RED);
    }
    gfx->fillRect(cx0, cy0 - 4, 6, 8, UI_INK);
    gfx->fillTriangle(cx0 + 6, cy0 - 4, cx0 + 6, cy0 + 4, cx0 + 15, cy0 + 11, UI_INK);
    gfx->fillTriangle(cx0 + 6, cy0 - 4, cx0 + 15, cy0 + 11, cx0 + 15, cy0 - 11, UI_INK);
    if (mus) {
      for (int r = 8; r <= 16; r += 8)           // two sound waves
        for (int a = -45; a <= 45; a += 9) {
          float t0 = a * 0.0174533f, t1 = (a + 9) * 0.0174533f;
          int x0 = cx0 + 15 + (int)(r * cosf(t0)), y0 = cy0 + (int)(r * sinf(t0));
          int x1 = cx0 + 15 + (int)(r * cosf(t1)), y1 = cy0 + (int)(r * sinf(t1));
          if (a < 45) { gfx->drawLine(x0, y0, x1, y1, UI_INK); gfx->drawLine(x0 + 1, y0, x1 + 1, y1, UI_INK); }
        }
    } else if (!snd) {                           // a red X: clearly muted
      int xx = cx0 + 24;
      for (int d = 0; d < 2; d++) {
        gfx->drawLine(xx, cy0 - 7 + d, xx + 14, cy0 + 7 + d, UI_BAR_BAD);
        gfx->drawLine(xx, cy0 + 7 + d, xx + 14, cy0 - 7 + d, UI_BAR_BAD);
      }
    }
  }

  // volume: a level, not a toggle. The sound switch beside it is still the
  // master -- this is how loud it is when it is on, and 0 is silent.
  {
    uint8_t v = audioVolume();
    for (int i = 0; i < 2; i++) {
      int bx = i ? VOL_PLUS_X : VOL_MINUS_X;
      bool live = i ? (v < 10) : (v > 0);
      gfx->fillRoundRect(bx, LANG_PILL_Y, VOL_BTN_W, LANG_PILL_H, 8,
                         live ? UI_WHITE : UI_TRACK);
      gfx->drawRoundRect(bx, LANG_PILL_Y, VOL_BTN_W, LANG_PILL_H, 8, UI_EDGE);
      gfx->setTextColor(live ? UI_INK : 0x8410);
      gfx->setTextSize(2);
      gfx->setCursor(bx + VOL_BTN_W / 2 - 6, LANG_PILL_Y + 8);
      gfx->print(i ? "+" : "-");
    }
    char vl[12];
    snprintf(vl, sizeof(vl), T(S_VOL_FMT), v);
    gfx->setTextColor(v ? UI_INK : UI_TRACK);
    gfx->setTextSize(1);
    gfx->setCursor(210 + (56 - (int)strlen(vl) * 6) / 2, LANG_PILL_Y + 4);
    gfx->print(vl);
    // a small bar under the number, so the level reads at a glance
    gfx->fillRoundRect(210, LANG_PILL_Y + 18, 56, 8, 3, UI_TRACK);
    if (v) gfx->fillRoundRect(210, LANG_PILL_Y + 18, 56 * v / 10, 8, 3, UI_BAR_OK);
  }

  // brightness: five bars like a phone signal; more green bars = brighter
  {
    gfx->fillRoundRect(LANG_PILL_X, LANG_PILL_Y, LANG_PILL_W, LANG_PILL_H, 8, UI_WHITE);
    gfx->drawRoundRect(LANG_PILL_X, LANG_PILL_Y, LANG_PILL_W, LANG_PILL_H, 8, UI_EDGE);
    int base = LANG_PILL_Y + LANG_PILL_H - 4;
    for (int i = 0; i < 5; i++) {
      int h = 6 + i * 4, bx = LANG_PILL_X + 14 + i * 14;
      gfx->fillRect(bx, base - h, 10, h, i < gBrightLvl ? UI_BAR_OK : UI_TRACK);
    }
  }

  gfx->fillRoundRect(92, 340, 176, 48, 14, UI_WHITE);
  gfx->drawRoundRect(92, 340, 176, 48, 14, UI_EDGE);
  gfx->setTextSize(2);
  gfx->setTextColor(UI_INK);
  gfx->setCursor(120, 356);
  gfx->print("CALIBRATE");
  gfx->fillRoundRect(278, 340, 96, 48, 14, UI_BAR_OK);
  gfx->setTextColor(UI_BG_DAY);
  gfx->setTextSize(3);
  gfx->setCursor(308, 352);
  gfx->print("OK");

  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_CLOCK_CANCEL)) * 6, 410);
  gfx->print(T(S_CLOCK_CANCEL));

  // version del firmware (discreta, abajo del todo)
  char ver[20];
  snprintf(ver, sizeof(ver), "TamaPoke v%s", FW_VERSION);
  gfx->setTextSize(1);
  gfx->setCursor(CX - (int)strlen(ver) * 3, 436);
  gfx->print(ver);
  gfx->flush();
}

void clockTap(int16_t x, int16_t y) {
  if (y >= 190 && y <= 248) {  // fila de botones +/-
    if (x >= 104 && x < 162) clockH = (clockH + 23) % 24;
    else if (x >= 170 && x < 228) clockH = (clockH + 1) % 24;
    else if (x >= 252 && x < 310) clockM = (clockM + 59) % 60;
    else if (x >= 318 && x < 376) clockM = (clockM + 1) % 60;
    return;
  }
  if (y >= LANG_PILL_Y && y <= LANG_PILL_Y + LANG_PILL_H) {
    if (x >= 34 && x < 130) {                  // sound: all on -> effects only -> mute -> all on
      if (!audioEnabled()) { audioSetEnabled(true); audioSetMusicOn(true); }
      else if (audioMusicOn()) audioSetMusicOn(false);
      else audioSetEnabled(false);
      if (audioEnabled()) sfxPlay(SFX_TAP);    // confirma al encender
      return;
    }
    if (x >= VOL_MINUS_X && x < VOL_MINUS_X + VOL_BTN_W) {
      if (audioVolume() > 0) audioSetVolume(audioVolume() - 1);
      sfxPlay(SFX_TAP);                        // so the new level is audible
      return;
    }
    if (x >= VOL_PLUS_X && x < VOL_PLUS_X + VOL_BTN_W) {
      if (audioVolume() < 10) audioSetVolume(audioVolume() + 1);
      sfxPlay(SFX_TAP);
      return;
    }
    if (x >= LANG_PILL_X && x < LANG_PILL_X + LANG_PILL_W) {  // cicla idioma
      gBrightLvl = (gBrightLvl % 5) + 1;      // brightness 1..5, wraps
      Preferences bp;
      if (bp.begin("tkids", false)) { bp.putUChar("bright", gBrightLvl); bp.end(); }
      sfxPlay(SFX_TAP);
      return;
    }
  }
  if (y >= 340 && y <= 388) {
    if (x >= 92 && x <= 268) {
      touchCalStart();             // the previous mapping is kept until KEEP
    } else if (x >= 278 && x <= 374) {
      applyClock();
    }
  }
}

// llama + numero de racha arriba a la izquierda
void drawStreakBadge() {
  if (pet.streak < 1) return;
  int x = 26, y = 16;
  gfx->fillTriangle(x + 8, y, x + 1, y + 17, x + 15, y + 17, UI_BAR_BAD);
  gfx->fillTriangle(x + 8, y + 7, x + 4, y + 17, x + 12, y + 17, UI_BAR_WARN);
  char s[6];
  snprintf(s, sizeof(s), "%u", pet.streak);
  gfx->setTextColor(inkColor());
  gfx->setTextSize(2);
  gfx->setCursor(x + 22, y + 2);
  gfx->print(s);
}

// banner temporal: medalla nueva o hito de racha
void drawCelebration() {
  const char *l1 = nullptr, *l2 = nullptr;
  char buf[20];
  if (pet.showMedal()) {
    for (int i = 0; i < MED_COUNT; i++)
      if (pet.newMedal & (1 << i)) { l2 = medalName(i); break; }
    l1 = T(S_MEDAL_BANNER);
  } else if (pet.showMilestone()) {
    snprintf(buf, sizeof(buf), T(S_STREAK_DAYS_FMT), pet.streak);
    l1 = T(S_GREAT);
    l2 = buf;
  }
  // A new hatch clears the medal ID while a previous banner can still be timed.
  if (!l1 || !l2) return;
  // A8 reward notice: a paper card with a gold medal at its side, the title in
  // the warm accent -- a prize, not a warning box
  uiCard(73, 150, 320, 96, 18);
  const int mx = 122, my = 198;
  gfx->fillTriangle(mx - 14, my + 8, mx - 4, my + 8, mx - 16, my + 40, UI_RED);       // ribbon tails
  gfx->fillTriangle(mx + 14, my + 8, mx + 4, my + 8, mx + 16, my + 40, UI_BLUE);
  gfx->fillCircle(mx, my, 26, UI_GOLD);
  gfx->drawCircle(mx, my, 26, UI_EDGE); gfx->drawCircle(mx, my, 20, C565(255, 230, 150));
  starAt(mx, my, 6, 15, C565(255, 246, 214), -1.5708f);
  gfx->setTextColor(UI_ACCENT);
  gfx->setTextSize(3);
  gfx->setCursor(162, 168);
  gfx->print(l1);
  gfx->setTextColor(UI_TEXT);
  gfx->setTextSize(2);
  gfx->setCursor(162, 206);
  gfx->print(l2);
}

// medallas en la ficha: badge con etiqueta, color si conseguida
void drawMedalBadge(int x, int y, int i) {
  bool got = pet.hasMedal(1 << i);
  gfx->fillRoundRect(x, y, 100, 24, 6, got ? UI_BAR_OK : UI_TRACK);
  if (!got) gfx->drawRoundRect(x, y, 100, 24, 6, UI_TRACK);
  gfx->setTextColor(got ? UI_BG_DAY : 0x9492);
  gfx->setTextSize(2);
  gfx->setCursor(x + (100 - (int)strlen(medalLabel(i)) * 12) / 2, y + 5);
  gfx->print(medalLabel(i));
}

// pagina 0: perfil (retrato grande, identidad, racha, vinculo, baya)
void renderCardProfile() {
  const DexEntry &d = DEX_TBL[pet.speciesId];
  const char *nm = pet.nick[0] ? pet.nick : d.name;
  char head[26];
  snprintf(head, sizeof(head), T(S_NAME_FMT), pet.shiny ? "*" : "", nm, pet.level());
  gfx->setTextColor(d.accent);
  // auto-encoge: a tamano 3 los nombres largos no caben en la franja estrecha de
  // arriba de la pantalla redonda, asi que se cortaban por el borde
  int hlen = strlen(head);
  int hts = (hlen <= 11) ? 3 : 2;
  gfx->setTextSize(hts);
  gfx->setCursor(CX - hlen * (hts == 3 ? 9 : 6), hts == 3 ? 34 : 40);
  gfx->print(head);
  if (pet.nick[0]) {  // especie real bajo el apodo
    gfx->setTextColor(UI_TEXT_MUTED);
    gfx->setTextSize(2);
    gfx->setCursor(CX - (strlen(d.name) + 2) * 6, 64);
    gfx->printf("(%s)", d.name);
  }

  // retrato grande animado
  if (pmd.loaded) drawPmdAct(PMD_IDLE, CX, 206, millis(), true, false, 4);

  // racha con llama
  int sx = 138, sy = 224;
  gfx->fillTriangle(sx + 8, sy, sx + 1, sy + 18, sx + 15, sy + 18, UI_BAR_BAD);
  gfx->fillTriangle(sx + 8, sy + 7, sx + 4, sy + 18, sx + 12, sy + 18, UI_BAR_WARN);
  char rl[30];
  snprintf(rl, sizeof(rl), T(S_STREAK_FMT), pet.streak, pet.bestStreak);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(sx + 24, sy + 2);
  gfx->print(rl);

  drawCardStat(258, T(S_VIN), pet.bond, 100, C565(0xd4, 0x52, 0x7e), IV_NONE);

  const char *berry = !pet.berryKnown ? T(S_BERRY_UNK)
                      : pet.lovesBerry(0) ? T(S_BERRY_RED)
                      : pet.lovesBerry(1) ? T(S_BERRY_BLUE)
                                          : T(S_BERRY_GREEN);
  char info[40];
  snprintf(info, sizeof(info), T(S_INFO_FMT), berry,
           (unsigned long)(pet.ageMinutes / 1440));
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(info) * 6, 296);
  gfx->print(info);

  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setCursor(CX - strlen(T(S_RENAME_HINT)) * 6, 332);
  gfx->print(T(S_RENAME_HINT));
}

// pagina 1: combate (4 barras + boton de entrenar)
void renderCardStats() {
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_BATTLE)) * 9, 44);
  gfx->print(T(S_BATTLE));

  // typing, in the accent colour of the species (English in every language,
  // same as the species names themselves)
  const DexEntry &de = DEX_TBL[pet.speciesId];
  char ty[24];
  if (de.type2 == T_NONE) snprintf(ty, sizeof(ty), "%s", typeName(de.type1));
  else snprintf(ty, sizeof(ty), "%s/%s", typeName(de.type1), typeName(de.type2));
  gfx->setTextColor(de.accent);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(ty) * 6, 76);
  gfx->print(ty);

  // 360 de tope de barra: a nivel 73 (fin de ciclo) el stat mas alto de toda
  // la dex es la vitalidad de CHANSEY (355). El 260 anterior ya se desbordaba.
  drawCardStat(104, T(S_STAT_ATK), pet.atkStat(), 360, UI_BAR_BAD, pet.ivAtk);
  drawCardStat(144, T(S_STAT_DEF), pet.defStat(), 360, 0x4C98, pet.ivDef);
  drawCardStat(184, T(S_STAT_SPE), pet.speStat(), 360, UI_BAR_WARN, pet.ivSpe);
  drawCardStat(224, T(S_STAT_VIT), pet.vitStat(), 360, UI_BAR_OK, pet.ivHp);
  drawCardStat(264, T(S_STAT_WGT), pet.weight, 100, 0xB3C8, IV_NONE);

}

// Draws one move as a row: name, its type in the type's own colour, and either
// power or a STATUS marker. Shared by the moves page and the picker so a move
// looks the same wherever you meet it.
// A filled chip in the type's own colour, label in whichever of black/white
// reads on it. Returns its width so a caller can lay out beside it.
int drawTypeChip(int x, int y, uint8_t type) {
  const char *nm = typeName(type);
  int w = (int)strlen(nm) * 6 + 10;
  gfx->fillRoundRect(x, y, w, 15, 4, typeColor(type));
  gfx->setTextSize(1);
  gfx->setTextColor(typeColorIsLight(type) ? UI_INK : UI_WHITE);
  gfx->setCursor(x + 5, y + 4);
  gfx->print(nm);
  return w;
}

void drawMoveRow(int y, uint8_t mv, bool highlight, int16_t dex) {
  gfx->fillRoundRect(70, y, 326, 50, 12, highlight ? UI_BAR_WARN : UI_BG_DAY);
  gfx->drawRoundRect(70, y, 326, 50, 12, UI_EDGE);
  if (!mv) {
    gfx->setTextColor(UI_TEXT_MUTED);
    gfx->setTextSize(2);
    gfx->setCursor(CX - (int)strlen(T(S_MOVE_EMPTY)) * 6, y + 17);
    gfx->print(T(S_MOVE_EMPTY));
    return;
  }
  const MoveEntry &m = MOVE_TBL[mv];
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(82, y + 8);
  gfx->print(m.name);
  // There is no per-type palette (DexEntry.accent is per species), and inventing
  // one by hand would duplicate what gen_dex.py generates. Colouring same-type
  // moves in the species accent is more useful anyway: STAB is a 1.5x damage
  // bonus, so this marks the moves that actually hit hardest for this creature.
  // The chip carries the TYPE; STAB moved onto the power figure, where it
  // belongs -- STAB is a damage bonus, so saying it next to the damage reads
  // straight, and it leaves the type free to be its own colour.
  bool stab = hasStab(dex, m.type) && m.cat != MC_STATUS;
  int cw = drawTypeChip(82, y + 29, m.type);
  if (stab) {
    gfx->setTextColor(DEX_TBL[dex].accent);
    gfx->setTextSize(1);
    gfx->setCursor(82 + cw + 6, y + 33);
    gfx->print("STAB");
  }
  char pw[16];
  if (m.cat == MC_STATUS) snprintf(pw, sizeof(pw), "%s", T(S_MOVE_STATUS));
  else snprintf(pw, sizeof(pw), T(S_MOVE_PWR), m.power);
  gfx->setTextColor(stab ? DEX_TBL[dex].accent : UI_INK);
  gfx->setTextSize(1);
  gfx->setCursor(384 - (int)strlen(pw) * 6, y + 33);
  gfx->print(pw);
}

// card page 4: the four known moves. Tapping a slot opens the picker.
void renderCardMoves() {
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_MOVES)) * 9, 44);
  gfx->print(T(S_MOVES));
  for (int i = 0; i < MOVE_SLOTS; i++) drawMoveRow(MOVE_ROW_Y(i), pet.moves[i], false, pet.speciesId);
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(1);
  gfx->setCursor(CX - (int)strlen(T(S_MOVE_TAP)) * 3, 340);
  gfx->print(T(S_MOVE_TAP));
}

// Every move the species can learn by this level, so a slot can be swapped for
// anything legal -- not just the handful a level-up would have offered.
uint8_t learnableFor(int16_t dex, uint8_t lvl, uint8_t *out, uint8_t max) {
  if (dex < 1 || dex > DEX_COUNT) return 0;
  uint8_t n = learnCount(dex), w = 0;
  for (uint8_t i = 0; i < n && w < max; i++) {
    // moveUnlockLevel(), NOT learnLevel(): a TM is stored as level 0 and would
    // otherwise clear this check at level 1. That is how a level 22 Charmeleon
    // came to be offered FIRE BLAST -- the same class of bug as the level 1
    // Squirtle with SURF, in the one path that fix did not reach.
    if (moveUnlockLevel(dex, i) > lvl) continue;
    uint8_t mv = learnMove(dex, i);
    if (!mv || mv >= MOVE_COUNT) continue;
    bool dup = false;
    for (uint8_t j = 0; j < w; j++)
      if (out[j] == mv) { dup = true; break; }
    if (!dup) out[w++] = mv;
  }
  return w;
}

// The picker targets either the live pet or a banked member. A banked one keeps
// its frozen level, so it can only relearn what it could have known back then.
uint8_t learnableList(uint8_t *out, uint8_t max) {
  if (movePickParty) {
    const PartyMon &m = party.slots[movePickParty - 1];
    return learnableFor(m.dex, (uint8_t)m.level, out, max);
  }
  return pet.isEgg() ? 0 : learnableFor(pet.speciesId, pet.level(), out, max);
}

uint8_t *pickTargetMoves() {
  return movePickParty ? party.slots[movePickParty - 1].moves : pet.moves;
}
int16_t pickTargetDex() {
  return movePickParty ? party.slots[movePickParty - 1].dex : pet.speciesId;
}

void renderMovePick() {
  uiMenuBackdrop();
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_MOVE_PICK)) * 6, 40);
  gfx->print(T(S_MOVE_PICK));

  uint8_t all[64];
  uint8_t n = learnableList(all, sizeof(all));
  uint8_t pages = n ? (n + MOVE_PICK_PER_PAGE - 1) / MOVE_PICK_PER_PAGE : 1;
  if (movePickPage >= pages) movePickPage = 0;
  for (uint8_t i = 0; i < MOVE_PICK_PER_PAGE; i++) {
    uint8_t idx = movePickPage * MOVE_PICK_PER_PAGE + i;
    if (idx >= n) break;
    // the move already in this slot is highlighted, so replacing like for like
    // is obvious rather than a guess
    drawMoveRow(MOVE_PICK_Y(i), all[idx], all[idx] == pickTargetMoves()[movePickSlot], pickTargetDex());
  }
  for (uint8_t i = 0; i < pages && pages > 1; i++) {
    if (i == movePickPage) gfx->fillCircle(CX - (pages - 1) * 13 + i * 26, 380, 5, UI_INK);
    else gfx->drawCircle(CX - (pages - 1) * 13 + i * 26, 380, 4, UI_INK);
  }
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_BACK)) * 6, 402);
  gfx->print(T(S_BACK));
  gfx->flush();
}

// ---------- battle ----------

// Stream indexed scenery from flash in two scanlines. The canvas is the
// only full-size buffer required for these scenes.
static void drawIndexedBackdrop(int left, int top, int w, int h,
                                const uint8_t *pixels, const uint16_t *palette) {
  const int width = w * 2;
  uint16_t rows[466 * 2];
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const uint8_t index = pgm_read_byte(pixels + y * w + x);
      const uint16_t color = pgm_read_word(palette + index);
      rows[x * 2] = rows[x * 2 + 1] = color;
    }
    memcpy(rows + width, rows, width * sizeof(uint16_t));
    gfx->draw16bitRGBBitmap(left, top + y * 2, rows, width, 2);
  }
}

// Trainer battles retain their gym location when the opponent changes.
// Other battles use the opponent habitat and time as before.
static void drawBattleBack() {
  const int key = scene_art::gymKey(btlRegion, btlTrainer, GYM_REGIONS, TRAINER_COUNT);
  if (key >= 0) {
    const Trainer &tr = BTL_TRAINERS[btlTrainer];
    const int hour = sceneHour();
    const bool night = hour < 6 || hour >= 20;
    const uint16_t accent = typeColor(tr.type);
    prepareScenicCache();
    if (selectPaintedScene(3 + key, night)) scenicCache.blit(gfx, 127);
    else if (scenicCache.gym(btlRegion, btlTrainer, tr.type, accent, night)) scenicCache.blit(gfx, 127);
    else scene_art::gym(gfx, btlRegion, btlTrainer, tr.type, accent, night);
    return;
  }
  const int16_t dex = btlFoe.dex;
  if (dex < 1 || dex > DEX_COUNT) { gfx->fillCircle(CX, CY, 231, UI_BG_DAY); return; }
  uint8_t biome = DEX_TBL[dex].biome;
  if (biome >= sizeof(BATTLE_BACKDROPS) / sizeof(BATTLE_BACKDROPS[0])) biome = 0;
  const int hour = sceneHour();
  const bool night = hour < 6 || hour >= 20;
  const BattleBackdrop &back = BATTLE_BACKDROPS[biome];
  drawIndexedBackdrop(0, 0, ARENA_W, ARENA_H, back.pixels, back.palettes[night]);
}

// Streams a side's sprite if it is not already the one loaded. Called whenever
// a creature steps in, never per frame.
static bool premDrawPack(premium::Pack &pk, uint8_t act, uint32_t t, bool loop, bool flip, int cx, int groundY);

// The foe in premium art when it has a pack and memory clearly allows a second
// one; the creature's own pack is never touched.
static void btlSyncFoePremium(const Combatant &c) {
  if (premFoe.loaded && premFoe.dex == c.dex && !c.shiny) return;
  premFoe.unload();
  if (c.shiny || c.dex < 1 || c.dex > DEX_COUNT || (prem.loaded && prem.dex == c.dex)) return;
  const uint32_t need = premiumFileSize(c.dex);
  if (!need) return;
  if ((uint32_t)ESP.getFreePsram() < need + need / 8 + PREM_FOE_RESERVE) return;   // file + decode/tables + reserve
  loadPremium(premFoe, c.dex);
}

static void btlSyncSprite(uint8_t who, const Combatant &c) {
  if (who == 1) btlSyncFoePremium(c);
  int16_t key = c.dex * (c.shiny ? -1 : 1);
  if (btlPmdDex[who] == key && btlPmd[who].loaded) return;
  btlPmd[who].unload();
  btlPmdDex[who] = 0;
  if (c.dex < 1 || c.dex > DEX_COUNT) return;
  if (btlPmd[who].load(c.dex, c.shiny)) btlPmdDex[who] = key;   // NOT (uint8_t): Hoenn runs past 255
}

static void btlFreeSprites() {
  premFoe.unload();
  for (int i = 0; i < 2; i++) { btlPmd[i].unload(); btlPmdDex[i] = 0; }
}

static void btlSay(const char *fmt, ...) {
  if (btlMsgCount >= 6) return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(btlMsg[btlMsgCount], sizeof(btlMsg[0]), fmt, ap);
  va_end(ap);
  btlMsgCount++;
}

// Turns a TurnLog into narration. Everything here was already decided by the
// engine -- nothing is recomputed, so the text can never disagree with the maths.
// Picks the cue for an action from the TurnLog, so the sound can never
// disagree with what actually happened.
static void btlSfxFor(const TurnLog &lg) {
  if (lg.targetFainted) { sfxPlay(SFX_FAINT); return; }
  if (lg.inflicted) { sfxPlay(SFX_STATUS); return; }
  if (lg.damage && lg.effPct > 100) { sfxPlay(SFX_SUPER); return; }
  if (lg.damage) {
    sfxPlay(lg.move && MOVE_TBL[lg.move].cat == MC_SPEC ? SFX_BEAM : SFX_HIT);
    return;
  }
  if (lg.move && MOVE_TBL[lg.move].cat == MC_STATUS && !lg.missed) sfxPlay(SFX_STATUS);
}

static void btlNarrate(const Combatant &actor, const Combatant &target, const TurnLog &lg) {
  if (lg.skipped) return;
  btlSfxFor(lg);
  if (lg.hurtSelf) { btlSay(T(S_BTL_HURTSELF)); return; }
  if (lg.charged) { btlSay(T(S_BTL_USED), actor.name, MOVE_TBL[lg.move].name); return; }
  if (lg.move) btlSay(T(S_BTL_USED), actor.name, MOVE_TBL[lg.move].name);
  if (lg.missed) { btlSay(T(S_BTL_MISS), actor.name); return; }
  if (lg.immune) { btlSay(T(S_BTL_IMMUNE)); return; }
  if (lg.crit) btlSay(T(S_BTL_CRIT));
  if (lg.damage && lg.effPct > 100) btlSay(T(S_BTL_SUPER));
  else if (lg.damage && lg.effPct < 100) btlSay(T(S_BTL_WEAK));
  if (lg.inflicted) {
    static const StrId AIL_STR[] = { S_AIL_PARA, S_AIL_PARA, S_AIL_BURN, S_AIL_POISON,
                                     S_AIL_SLEEP, S_AIL_FREEZE, S_AIL_CONFUSE };
    if (lg.inflicted < 7) btlSay(T(S_BTL_STATUS), target.name, T(AIL_STR[lg.inflicted]));
  }
  if (lg.targetFainted) btlSay(T(S_BTL_FAINT), target.name);
}

// Builds one opponent through Pet, so it gets the same stat formula and the
// same learnset-driven moveset the player's creatures do.
static void foeFromSpecies(Combatant &c, int16_t dex, uint8_t lvl, uint8_t iv) {
  Pet foe;
  foe.dbgHatchAs(dex, false);
  foe.ivAtk = foe.ivDef = foe.ivSpe = foe.ivHp = iv;
  foe.ageMinutes = (uint32_t)(lvl ? lvl - 1 : 0) * MINUTES_PER_LEVEL;
  foe.relearnFromLevel();
  combatantFromPet(c, foe);
}

// Your side: the live pet first, then the banked party.
//
// Both ladders cap your LEVEL to the leader's best, so a gym is always fought
// on its own terms and grinding is never the answer -- the type chart, the
// movesets and the choices are. Hard additionally caps your team SIZE to the
// leader's, so Brock is two-on-two. The caps are applied while BUILDING the
// combatants, so nothing is ever written back to the stored creature, exactly
// like ailments.
static void buildSquad(uint8_t maxLvl, uint8_t maxCount, uint16_t mask) {
  btlSquadN = 0;
  btlSquadAt = 0;
  btlPetIn = false;
  if (maxCount > TRAINER_TEAM_MAX) maxCount = TRAINER_TEAM_MAX;
  if (!pet.isEgg() && btlSquadN < maxCount && (mask & 1)) {
    Pet tmp = pet;                       // a copy: the real pet is untouched
    if (maxLvl && tmp.level() > maxLvl)
      tmp.ageMinutes = (uint32_t)(maxLvl - 1) * MINUTES_PER_LEVEL;
    combatantFromPet(btlSquad[btlSquadN++], tmp);
    btlPetIn = true;      // the training reward goes to whoever fought for it
  }
  for (int i = 0; i < PARTY_SLOTS && btlSquadN < maxCount; i++) {
    if (party.slots[i].empty() || !(mask & (1 << (i + 1)))) continue;
    PartyMon m = party.slots[i];
    if (maxLvl && m.level > maxLvl) m.level = maxLvl;
    combatantFromParty(btlSquad[btlSquadN++], m);
  }
  if (btlSquadN) btlYou = btlSquad[0];
}

// How many you may bring: the leader's own count in hard mode, six otherwise.
uint8_t squadCap(uint8_t idx, bool hard) {
  if (idx >= TRAINER_COUNT) return TRAINER_TEAM_MAX;
  return hard ? TRAINERS[idx].count : TRAINER_TEAM_MAX;
}

// A fight against another device. The squads are already exchanged; the host
// owns resolution and the guest renders what it is sent.
void startLinkBattle() {
  if (!lan.mineN || !lan.theirsN) return;
  // Rebuilt from lan.mine, NOT from squadMask. What we fight with has to be
  // exactly what the peer was told we have -- rebuilding from the party would
  // silently diverge if anything changed between offering and starting.
  btlSquadN = 0;
  btlSquadAt = 0;
  for (uint8_t i = 0; i < lan.mineN && i < TRAINER_TEAM_MAX; i++)
    linkMonTo(btlSquad[btlSquadN++], lan.mine[i]);
  if (!btlSquadN) return;
  btlYou = btlSquad[0];
  btlLink = true;
  btlLinkHost = lan.isHost;
  btlTrainer = -1;
  btlHard = false;
  btlFoeAt = 0;
  btlFoeSquadN = 0;
  for (uint8_t i = 0; i < lan.theirsN && i < TRAINER_TEAM_MAX; i++)
    linkMonTo(btlFoeSquad[btlFoeSquadN++], lan.theirs[i]);
  btlFoe = btlFoeSquad[0];
  btlMyAct = 0;
  btlMsgCount = 0;
  btlOver = false;
  btlWon = false;
  btlMenu = 0;
  btlWinUntil = 0;
  btlSwapWho = -1;
  btlFaintUntil[0] = btlFaintUntil[1] = 0;
  btlEnterUntil[0] = btlEnterUntil[1] = 0;
  btlHpShown[0] = btlYou.maxHp;
  btlHpShown[1] = btlFoe.maxHp;
  btlSyncSprite(0, btlYou);
  btlSyncSprite(1, btlFoe);
  audioMusic(MUS_GYM);
  btlIntroAt = millis();   // the iris opens on the arena
  battleOpen = true;
}

void startTrainerBattle(uint8_t idx, bool hard) {
  if (idx >= TRAINER_COUNT || pet.isEgg() || pet.ceremony != CER_NONE) return;
  const Trainer &tr = TRAINERS[idx];
  uint8_t top = 0;
  for (int k = 0; k < tr.count; k++)
    if (tr.team[k].level > top) top = tr.team[k].level;
  // BOTH ladders cap your level to the leader's best. Without it a L73 team
  // walks every trainer at 100% and the type chart never matters. Hard adds the
  // size cap on top, plus a smarter AI and better opposing IVs.
  buildSquad(top, hard ? tr.count : TRAINER_TEAM_MAX, squadMask);
  if (!btlSquadN) return;
  btlRegion = gymRegion;  // snapshot region for the entire fight
  btlTrainer = (int8_t)idx;
  btlHard = hard;
  btlFoeAt = 0;
  const Trainer &t = TRAINERS[idx];
  foeFromSpecies(btlFoe, t.team[0].dex, t.team[0].level, hard ? HARD_IV : EASY_IV);
  btlMsgCount = 0;
  btlOver = false;
  btlWon = false;
  btlMenu = 0;
  btlWinUntil = 0;
  btlSwapWho = -1;
  btlFaintUntil[0] = btlFaintUntil[1] = 0;
  btlEnterUntil[0] = btlEnterUntil[1] = 0;
  btlHpShown[0] = btlYou.maxHp;
  btlHpShown[1] = btlFoe.maxHp;
  btlSyncSprite(0, btlYou);
  btlSyncSprite(1, btlFoe);
  audioMusic(MUS_GYM);
  btlIntroAt = millis();   // the iris opens on the arena
  btlLungeUntil[0] = btlLungeUntil[1] = 0;
  btlHitUntil[0] = btlHitUntil[1] = 0;
  battleOpen = true;
}

void startBattle(int16_t dex, uint8_t lvl) {
  if (pet.isEgg() || pet.ceremony != CER_NONE) return;
  btlTrainer = -1;
  btlHard = false;
  btlRegion = pet.region;
  btlLink = false;
  btlLinkHost = false;
  btlMyAct = 0;
  btlFoeSquadN = 0;
  if (dex < 1 || dex > DEX_COUNT) return;
  buildSquad(0, TRAINER_TEAM_MAX, 0xFFFF);
  if (!btlSquadN) return;
  // The opponent is built through Pet so it gets the same stat formula and the
  // same learnset-driven moveset the player's creature does -- no special-cased
  // "enemy" maths that could quietly diverge.
  Pet foe;
  foe.dbgHatchAs(dex, false);
  foe.ivAtk = foe.ivDef = foe.ivSpe = foe.ivHp = 20;
  foe.ageMinutes = (uint32_t)(lvl ? lvl - 1 : 0) * MINUTES_PER_LEVEL;
  foe.relearnFromLevel();
  combatantFromPet(btlFoe, foe);
  btlMsgCount = 0;
  btlOver = false;
  btlWon = false;
  btlMenu = 0;
  btlWinUntil = 0;
  btlSwapWho = -1;
  btlFaintUntil[0] = btlFaintUntil[1] = 0;
  btlEnterUntil[0] = btlEnterUntil[1] = 0;
  btlHpShown[0] = btlYou.maxHp;
  btlHpShown[1] = btlFoe.maxHp;
  btlSyncSprite(0, btlYou);
  btlSyncSprite(1, btlFoe);
  audioMusic(MUS_WILD);
  btlIntroAt = millis();   // the iris opens on the arena
  btlLungeUntil[0] = btlLungeUntil[1] = 0;
  btlHitUntil[0] = btlHitUntil[1] = 0;
  battleOpen = true;
}

bool startWildBattle() {
  if (pet.isEgg() || pet.ceremony != CER_NONE) return false;
  const int16_t dex = battleWildSpecies(gymRegion, (uint16_t)random(65535));
  if (dex < 1) return false;
  int16_t level = (int16_t)pet.level() + (int16_t)random(6) - 3;
  if (level < 1) level = 1;
  if (level > 100) level = 100;
  startBattle(dex, (uint8_t)level);
  if (!battleOpen) return false;
  btlRegion = gymRegion;
  btlSay(T(S_WILD_APPEARED_FMT), btlFoe.name);
  favouriteCheer(gifts::FAV_BATTLE, nullptr, 0);   // a confident companion loves a good battle
  return true;
}

// The guest's whole turn: copy in what the host resolved and play the same
// animations the host is playing. It runs no battle logic at all -- that is the
// entire point of one side being authoritative (see link.h).
static void btlApplyResult() {
  if (lan.resultN < sizeof(LinkResult)) { lan.resultNew = false; return; }
  LinkResult r;
  memcpy(&r, lan.result, sizeof(r));
  lan.resultNew = false;

  // The wire says "host"/"guest"; here we are always the guest, so their fields
  // are the foe's and ours are ours.
  uint32_t now = millis();
  if (r.guestIdx < btlSquadN && r.guestIdx != btlSquadAt) {
    btlSquad[btlSquadAt] = btlYou;
    btlSquadAt = r.guestIdx;
    btlYou = btlSquad[btlSquadAt];
    btlSyncSprite(0, btlYou);
    btlLungeUntil[0] = btlHitUntil[0] = btlFaintUntil[0] = 0;
    btlEnterUntil[0] = now + BTL_ENTER_MS;
  }
  if (r.hostIdx != btlFoeAt && r.hostIdx < lan.theirsN) {
    btlFoeAt = r.hostIdx;
    linkMonTo(btlFoe, lan.theirs[btlFoeAt]);
    btlHpShown[1] = btlFoe.maxHp;
    btlSyncSprite(1, btlFoe);
    btlLungeUntil[1] = btlHitUntil[1] = btlFaintUntil[1] = 0;
    btlEnterUntil[1] = now + BTL_ENTER_MS;
  }
  btlYou.hp = r.guestHp > btlYou.maxHp ? btlYou.maxHp : r.guestHp;
  btlFoe.hp = r.hostHp > btlFoe.maxHp ? btlFoe.maxHp : r.hostHp;
  btlYou.ailment = r.guestAil;
  btlFoe.ailment = r.hostAil;

  btlMsgCount = 0;
  if (r.hostMove) btlSay(T(S_BTL_USED), btlFoe.name, MOVE_TBL[r.hostMove].name);
  if (r.guestMove) btlSay(T(S_BTL_USED), btlYou.name, MOVE_TBL[r.guestMove].name);
  if (r.guestDmg) { btlHitUntil[0] = now + BTL_HIT_MS; sfxPlay(SFX_HIT); }
  if (r.hostDmg) { btlHitUntil[1] = now + BTL_HIT_MS; sfxPlay(SFX_HIT); }
  if (btlYou.fainted()) {
    btlFaintUntil[0] = now + BTL_FAINT_MS;
    btlSay(T(S_BTL_FAINT), btlYou.name);
  }
  if (btlFoe.fainted()) {
    btlFaintUntil[1] = now + BTL_FAINT_MS;
    btlSay(T(S_BTL_FAINT), btlFoe.name);
  }
}

// Radio packets land on another task, so the guest picks them up here, once a
// frame, rather than rendering from inside an interrupt.
static void btlLinkPoll() {
  if (!btlLink) return;

  // A peer that stopped answering. Ending the fight is the only honest thing to
  // do -- there is no result coming, and pretending otherwise is the hang this
  // whole layer exists to remove.
  if (!lan.live() && !btlOver) {
    btlOver = true;
    btlWon = false;
    audioMusic(MUS_NONE);
    btlMsgCount = 0;
    btlSay("%s", T(S_LAN_GONE));
    return;
  }

  if (btlLinkHost) {
    // Our own action was latched when it was tapped; theirs arrives whenever
    // the radio manages it. Whichever is second sets the turn going.
    if (btlMyAct && lan.hasPeerAct() && !btlOver && !btlMsgCount &&
        btlSwapWho < 0) {
      uint8_t act = btlMyAct;
      btlMyAct = 0;
      if (LINK_ACT_IS_SWITCH(act)) btlSwitchTo(LINK_ACT_SLOT(act));
      else btlResolve(btlYou.moves[LINK_ACT_SLOT(act) % MOVE_SLOTS]);
    }
    return;
  }

  if (lan.resultNew) btlApplyResult();
  if (lan.state == LINK_DONE && !btlOver) {
    btlOver = true;
    btlWon = lan.youWon;
    pet.noteActivity(btlWon);
    audioMusic(btlWon ? MUS_VICTORY : MUS_NONE);
    if (btlWon) sfxPlay(SFX_VICTORY);
    btlSay("%s", btlWon ? T(S_BTL_WIN) : T(S_BTL_LOSE));
  }
}

// Packs the outcome for the guest. Only the host ever calls this.
static void btlShipResult(uint8_t yourMove, uint8_t theirMove,
                          uint16_t hp0You, uint16_t hp0Foe) {
  LinkResult r = {};
  r.hostHp = btlYou.hp;   r.guestHp = btlFoe.hp;
  r.hostAil = btlYou.ailment; r.guestAil = btlFoe.ailment;
  r.hostMove = yourMove;  r.guestMove = theirMove;
  r.hostDmg = (hp0You > btlYou.hp) ? hp0You - btlYou.hp : 0;
  r.guestDmg = (hp0Foe > btlFoe.hp) ? hp0Foe - btlFoe.hp : 0;
  r.hostIdx = btlSquadAt; r.guestIdx = btlFoeAt;
  if (btlYou.fainted() || btlFoe.fainted()) r.flags |= 0x04;
  lan.sendResult((const uint8_t *)&r, (uint8_t)sizeof(r));
}

// One exchange: both sides act in speed order, then burn/poison chip.
static void btlResolve(uint8_t yourMove) {
  TurnLog lg;
  // Against another device the opponent's move comes off the wire, never from
  // the AI -- and the host is the only side that runs this at all.
  uint8_t foeMove;
  bool foeSwitched = false;
  uint32_t now = millis();
  if (btlLink) {
    // Off the wire, never from the AI. A switch is carried in the same message
    // as a move, and like our own switch it costs the turn: they change, we act.
    uint8_t act = lan.pendingAct;
    if (LINK_ACT_IS_SWITCH(act)) {
      uint8_t to = LINK_ACT_SLOT(act);
      if (to < btlFoeSquadN && to != btlFoeAt && !btlFoeSquad[to].fainted()) {
        btlFoeSquad[btlFoeAt] = btlFoe;     // remember how battered it was
        btlFoeAt = to;
        btlFoe = btlFoeSquad[to];
        btlHpShown[1] = btlFoe.hp;
        btlSyncSprite(1, btlFoe);
        btlLungeUntil[1] = btlHitUntil[1] = btlFaintUntil[1] = 0;
        btlEnterUntil[1] = now + BTL_ENTER_MS;
        btlSay(T(S_BTL_SENDS), lan.peerName, btlFoe.name);
        foeSwitched = true;
      }
      foeMove = 0;
    } else {
      foeMove = btlFoe.moves[LINK_ACT_SLOT(act) % MOVE_SLOTS];
    }
    lan.pendingAct = 0;
  } else {
    foeMove = aiChooseMove(btlFoe, btlYou, btlHard);
  }
  (void)foeSwitched;

  bool youFirst = battleMovesFirst(btlYou, yourMove, btlFoe, foeMove);
  Combatant *a = youFirst ? &btlYou : &btlFoe;
  Combatant *b = youFirst ? &btlFoe : &btlYou;
  uint8_t ma = youFirst ? yourMove : foeMove;
  uint8_t mb = youFirst ? foeMove : yourMove;

  uint16_t hp0You = btlYou.hp, hp0Foe = btlFoe.hp;
  const int first = youFirst ? 0 : 1;
  const int second = 1 - first;
  btlLungeUntil[0] = btlLungeUntil[1] = 0;
  btlHitUntil[0] = btlHitUntil[1] = 0;
  const uint16_t hpA = a->hp, hpB = b->hp;
  if (ma) {
    battleAct(*a, *b, ma, lg);
    if (a->hp < hpA) { btlHitUntil[first] = now + BTL_HIT_MS; btlDmg[first] = hpA - a->hp; }
    if (b->hp < hpB) { btlHitUntil[second] = now + BTL_HIT_MS; btlDmg[second] = hpB - b->hp; }
    btlNarrate(*a, *b, lg);
    if (lg.damage && !lg.hurtSelf) btlLungeUntil[first] = now + BTL_LUNGE_MS;
  }
  if (!b->fainted() && mb) {
    const uint16_t replyHpA = a->hp, replyHpB = b->hp;
    const uint32_t replyAt = now + BTL_LUNGE_MS;
    battleAct(*b, *a, mb, lg);
    if (a->hp < replyHpA) { btlHitUntil[first] = replyAt + BTL_HIT_MS; btlDmg[first] = replyHpA - a->hp; }
    if (b->hp < replyHpB && !btlHitUntil[second]) { btlHitUntil[second] = replyAt + BTL_HIT_MS; btlDmg[second] = replyHpB - b->hp; }
    btlNarrate(*b, *a, lg);
    if (lg.damage && !lg.hurtSelf) btlLungeUntil[second] = replyAt + BTL_LUNGE_MS;
  }
  if (btlLink && btlLinkHost) btlShipResult(yourMove, foeMove, hp0You, hp0Foe);
  if (!btlYou.fainted() && !btlFoe.fainted()) {
    battleEndTurn(btlYou, lg);
    if (lg.damage) btlNarrate(btlYou, btlYou, lg);
    battleEndTurn(btlFoe, lg);
    if (lg.damage) btlNarrate(btlFoe, btlFoe, lg);
  }
  // Someone went down. The replacement is NOT swapped in here -- that made the
  // change instant and read as a jump cut. Flag it, let the sprite drop out of
  // frame, and swap when the player dismisses the message.
  const uint32_t firstHitLeft = btlHitUntil[first] - now;
  const bool faintedOnReply = btlHitUntil[first] &&
      firstHitLeft > BTL_HIT_MS && firstHitLeft <= BTL_HIT_MS + BTL_LUNGE_MS;
  const uint32_t firstFaintUntil = now + BTL_FAINT_MS + (faintedOnReply ? BTL_LUNGE_MS : 0);
  if (btlFoe.fainted() && btlLink && btlFoeAt + 1 < btlFoeSquadN) {
    btlFaintUntil[1] = first == 1 ? firstFaintUntil : now + BTL_FAINT_MS;
    btlSwapWho = 1;
    return;
  }
  if (btlFoe.fainted() && btlTrainer >= 0 && btlFoeAt + 1 < BTL_TRAINERS[btlTrainer].count) {
    btlFaintUntil[1] = first == 1 ? firstFaintUntil : now + BTL_FAINT_MS;
    btlSwapWho = 1;
    return;
  }
  if (btlYou.fainted() && btlSquadAt + 1 < btlSquadN) {
    btlFaintUntil[0] = first == 0 ? firstFaintUntil : now + BTL_FAINT_MS;
    btlSwapWho = 0;
    return;
  }
  if (btlFoe.fainted() || btlYou.fainted()) {
    btlOver = true;
    btlWon = btlFoe.fainted();
    pet.noteActivity(btlWon);   // companion: celebrate a win, encourage after a loss
    btlNewBadge = false;
    btlTrainGain = 0;
    if (btlWon && btlTrainer >= 0 && !pet.hasBadge(btlRegion, btlTrainer, btlHard)) {
      pet.winBadge(btlRegion, btlTrainer, btlHard);
      btlNewBadge = true;
    }
    // A badge and nothing else made the ladder a one-way checklist. A win now
    // trains the creature that fought for it -- so a leader you can already
    // beat is worth returning to. It goes to the LIVE pet only: banked members
    // are frozen at the level and training they were banked with, and battling
    // already costs the live pet energy, which is what rate-limits the grind
    // without needing a cooldown.
    if (btlWon && btlTrainer >= 0 && btlPetIn) {
      // Later leaders are worth more, and hard mode is worth roughly double.
      uint8_t amt = (btlHard ? 6 + random(5) : 3 + random(3)) + btlTrainer / 3;
      btlTrainGain = pet.rewardTraining(amt, btlTrainWhich);
    }
    if (btlWon && btlTrainer >= 0) pet.earnCoins(btlHard ? 40 : 20);   // gym win coins
    audioMusic(btlWon ? MUS_VICTORY : MUS_NONE);
    if (btlWon) sfxPlay(SFX_VICTORY);
    // Tell the peer before anything else: if we stop here without sending, the
    // other device sits on a battle that will never take another turn.
    if (btlLink && btlLinkHost) lan.sendEnd(btlWon);
    if (btlLink) { btlSay("%s", btlWon ? T(S_BTL_WIN) : T(S_BTL_LOSE)); return; }
    if (btlWon && btlTrainer >= 0) { btlWinUntil = millis() + 60000; return; }
    btlSay("%s", btlWon ? T(S_BTL_WIN) : T(S_BTL_LOSE));
    // a loss is never the end of anything: say so, kindly
    if (!btlWon) btlSay("%s", btlPetIn ? T(S_GOOD_TRY_REST) : T(S_GOOD_TRY));
  }
}

static void btlHpBar(int x, int y, int w, const Combatant &c, uint16_t shown) {
  const uint16_t col = (shown * 2 > c.maxHp) ? UI_GREEN : (shown * 4 > c.maxHp) ? UI_GOLD : UI_RED;
  uiBar(x, y, w, 13, c.maxHp ? (uint8_t)((uint32_t)shown * 100 / c.maxHp) : 0, col);
}

// The command deck under the arena: warm paper, a touch darker toward the
// horizon so the arena still reads as a stage, a soft brown seam on top.
static void btlDrawLowerDeck() {
  const uint16_t nearCol = C565(0xff, 0xf6, 0xe6);
  const uint16_t farCol  = C565(0xe6, 0xd4, 0xb4);
  for (int y = 254; y < 466; y += 24) {
    const int h = ((466 - y) < 24) ? 466 - y : 24;
    gfx->fillRect(0, y, 466, h, lerp565(farCol, nearCol, y - 254, 212));
  }
  gfx->fillRect(0, 253, 466, 3, C565(0x9c, 0x74, 0x52));
}

// Visual-only button wrapper; dimensions and touch hit areas stay unchanged.
static void btlDrawButton(int x, int y, int w, int h, uint16_t color) {
  uiButtonFace(x, y, w, h, 10, color);
}

// Keep the arena shadow tied to the base of the actual sprite frame.
static void btlDrawGroundShadow(int footX, int footY) {
  uiShadow(footX, footY + 1, 46, 9, 9);          // blends into whatever arena is underneath
}

static void btlSide(int tx, int ty, int sx, int sy, const Combatant &c, uint8_t who) {
  // Name plates in the shared paper style: the name large, level and health
  // below, a species-coloured edge tab. Text is no longer 6 px pixel type.
  const bool ail = c.ailment != AIL_NONE;
  const int ph = (who == 0) ? 58 : (ail ? 48 : 40);
  uiCard(tx - 8, ty - 8, 158, ph, 10);
  const uint16_t accent = (c.dex >= 1 && c.dex <= DEX_COUNT)
                            ? DEX_TBL[c.dex].accent : UI_INK;
  gfx->fillRoundRect(tx - 6, ty - 2, 5, ph - 12, 2, accent);
  const bool big = strlen(c.name) <= 11;
  gfx->setTextColor(UI_TEXT);
  gfx->setTextSize(big ? 2 : 1);
  gfx->setCursor(tx + 2, big ? ty - 4 : ty);
  gfx->print(c.name);
  char lv[8];
  snprintf(lv, sizeof(lv), "Lv%u", c.level);
  gfx->setTextSize(1);
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setCursor(tx + 2, ty + 18);
  gfx->print(lv);
  btlHpBar(tx + 30, ty + 15, 112, c, btlHpShown[who]);
  if (who == 0) {                 // your own numbers, as the games do
    char hp[16];
    snprintf(hp, sizeof(hp), "%u/%u", btlHpShown[who], c.maxHp);
    gfx->setTextColor(UI_TEXT);
    gfx->setTextSize(2);
    gfx->setCursor(tx + 142 - (int)strlen(hp) * 12, ty + 31);
    gfx->print(hp);
  }
  if (ail) {                      // a status is the thing you most need to see
    static const StrId AIL_STR[] = { S_AIL_PARA, S_AIL_PARA, S_AIL_BURN, S_AIL_POISON,
                                     S_AIL_SLEEP, S_AIL_FREEZE, S_AIL_CONFUSE };
    gfx->setTextSize(1);
    gfx->setTextColor(UI_RED);
    gfx->setCursor(tx + 2, ty + (who == 0 ? 36 : 31));
    gfx->print(T(AIL_STR[c.ailment]));
  }
  // a platform under each creature, so they stand in the scene rather than
  // floating over it
  uint32_t now = millis();
  int ox = 0, oy = 0;
  bool flash = false;
  if (now < btlFaintUntil[who]) {          // sinks out of frame as it faints
    uint32_t left = btlFaintUntil[who] - now;
    if (left <= BTL_FAINT_MS) oy += (int)((BTL_FAINT_MS - left) * 70 / BTL_FAINT_MS);
  } else if (c.fainted() && btlSwapWho == (int8_t)who) {
    return;                                // gone, waiting to be replaced
  }
  if (now < btlEnterUntil[who]) {          // and the next one rises into place
    uint32_t left = btlEnterUntil[who] - now;
    oy += (int)(left * 70 / BTL_ENTER_MS);
  }
  const uint32_t lungeLeft = btlLungeUntil[who] - now;
  const uint32_t hitLeft = btlHitUntil[who] - now;
  const bool lunging = btlLungeUntil[who] && lungeLeft && lungeLeft <= BTL_LUNGE_MS;
  const bool flinching = btlHitUntil[who] && hitLeft && hitLeft <= BTL_HIT_MS;
  if (lunging) {
    uint32_t left = lungeLeft;
    int amt = (int)(left > BTL_LUNGE_MS / 2 ? BTL_LUNGE_MS - left : left) * 22 / (BTL_LUNGE_MS / 2);
    ox = who == 0 ? amt : -amt;            // you lunge right, the foe lunges left
    oy = who == 0 ? -amt / 2 : amt / 2;
  }
  if (flinching && !lunging) ox += ((hitLeft / 50) % 2) ? 5 : -5;

  // The premium character fights in its own clips; it faces the foe (yours
  // stands on the left, so it is mirrored). Vine Whip and the leaf burst take
  // turns, fitted into the lunge like the PMD attack below.
  premium::Pack *pk = (prem.loaded && c.dex == prem.dex && !c.shiny) ? &prem
                    : (who == 1 && premFoe.loaded && c.dex == premFoe.dex && !c.shiny) ? &premFoe : nullptr;
  if (pk && pk->has(premium::A_READY)) {
    uint8_t act = premium::A_READY;
    bool loop = true;
    uint32_t t = now;
    if (lunging) {
      act = (((btlLungeUntil[who] / BTL_LUNGE_MS) & 1) && pk->has(premium::A_SPECIAL)) ? premium::A_SPECIAL : premium::A_ATTACK;
      loop = false;
      t = (BTL_LUNGE_MS - lungeLeft) * pk->totalMs(act) / BTL_LUNGE_MS;
    } else if (flinching) {
      act = premium::A_HURT;
      loop = false;
      t = BTL_HIT_MS - hitLeft;
    }
    pk->setNight(false);
    if (premDrawPack(*pk, act, t, loop, who == 0, sx + 24 + ox, sy + 78 + oy)) return;
  }
  // Real PMD playback when the sprite streamed: attack while lunging, hurt
  // while flinching, idle otherwise. `has()` guards every one, because not
  // every species ships every action -- falling through to idle, and to the
  // flat thumbnail if the sprite is missing entirely (no SD).
  if (btlPmd[who].loaded) {
    // PMD actions use an explicit fixed feet anchor.
    btlDrawGroundShadow(sx + 24, sy + 78);
    uint8_t act = PMD_IDLE;
    bool loop = true;
    uint32_t t = now;
    if (lunging && btlPmd[who].has(PMD_ATTACK)) {
      act = PMD_ATTACK;
      loop = false;
      // Fit the authored clip into the lunge so its recovery is visible, too.
      t = (BTL_LUNGE_MS - lungeLeft) * pmdActTotalMs(btlPmd[who].acts[act]) / BTL_LUNGE_MS;
    } else if (flinching && btlPmd[who].has(PMD_HURT)) {
      act = PMD_HURT;
      loop = false;
      t = BTL_HIT_MS - hitLeft;
    }
    drawPmdActM(btlPmd[who], act, sx + 24 + ox, sy + 78 + oy, t, loop, false, 4);
    return;
  }
  const uint8_t *th = thumbs.get(c.dex);
  if (!th) return;
  // drawThumb centers the bitmap in GAL_CELL; its height is stored in th[1].
  // Keep this grounded on the actual frame, rather than assume a 16px sprite.
  const int thumbH = th[1] * 3;
  btlDrawGroundShadow(sx + GAL_CELL / 2, sy + (GAL_CELL - thumbH) / 2 + thumbH);
  if (flinching && !lunging) flash = (hitLeft / 60) % 2 == 0;
  drawThumb(th, sx + ox, sy + oy, 3, flash);
}

// Bars drain rather than snap: a hit that removes half your health should be
// visible as it happens, not as a value that was already different.
static void btlEaseBars() {
  const uint16_t real[2] = { btlYou.hp, btlFoe.hp };
  for (int i = 0; i < 2; i++) {
    int diff = (int)real[i] - (int)btlHpShown[i];
    if (!diff) continue;
    int step = diff / 5;
    if (!step) step = diff > 0 ? 1 : -1;
    btlHpShown[i] = (uint16_t)((int)btlHpShown[i] + step);
  }
}

// The moment the ladder builds toward. It used to be one more line in the same
// message box as "It's super effective!", with the badge awarded silently.
void renderWin() {
  const Trainer &t = BTL_TRAINERS[btlTrainer];
  uiMenuBackdrop();

  gfx->setTextColor(UI_BAR_WARN);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_BTL_WIN)) * 9, 54);
  gfx->print(T(S_BTL_WIN));

  char l[40];
  snprintf(l, sizeof(l), T(S_BTL_BEAT), t.name);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(l) * 6, 96);
  gfx->print(l);

  // the badge, large, with the hard-mode halo if that is how it was won
  if (btlTrainer < TRAINER_GYMS) {
    int by = 190;
    if (btlHard) {
      for (int r = 62; r >= 56; r--) gfx->drawCircle(CX, by, r, r % 2 ? 0xFEA0 : 0xFF60);
    }
    const BadgeArt *a = badgeArtFor(btlRegion, btlTrainer);
    if (a) {
      for (int r = 0; r < BADGE_PX; r++)
        for (int c = 0; c < BADGE_PX; c++) {
          uint8_t v = a->idx[r * BADGE_PX + c];
          if (v == 0xFF) continue;
          // 3x, so it reads as a prize rather than a list entry
          gfx->fillRect(CX - BADGE_PX * 3 / 2 + c * 3, by - BADGE_PX * 3 / 2 + r * 3,
                        3, 3, a->pal[v]);
        }
    } else {
      // This region has no badge art. Say so with a plain medal in the leader's
      // type colour rather than borrowing another region's badge.
      const Trainer &tr = TRAINER_SETS[btlRegion % GYM_REGIONS].list[btlTrainer];
      gfx->fillCircle(CX, by, 26, typeColor(tr.type));
      gfx->drawCircle(CX, by, 26, UI_INK);
      char n[4];
      snprintf(n, sizeof(n), "%u", (unsigned)(btlTrainer + 1));
      gfx->setTextSize(3);
      gfx->setTextColor(typeColorIsLight(tr.type) ? UI_INK : UI_WHITE);
      gfx->setCursor(CX - (int)strlen(n) * 9, by - 11);
      gfx->print(n);
    }
    if (btlNewBadge) {
      gfx->setTextColor(UI_BAR_OK);
      gfx->setTextSize(2);
      gfx->setCursor(CX - strlen(T(S_BTL_NEWBADGE)) * 6, 286);
      gfx->print(T(S_BTL_NEWBADGE));
    }
  }
  snprintf(l, sizeof(l), T(S_BADGES_FMT), pet.badgeCountIn(btlRegion, btlHard));
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(l) * 6, 316);
  gfx->print(l);

  // what the win was worth beyond the badge
  if (btlTrainGain) {
    static const StrId NAMES[3] = { S_TR_ATK, S_TR_DEF, S_TR_SPE };
    snprintf(l, sizeof(l), T(S_WIN_TRAIN_FMT),
             T(NAMES[btlTrainWhich % 3]), btlTrainGain);
    gfx->setTextColor(UI_BAR_OK);
    gfx->setTextSize(2);
    gfx->setCursor(CX - (int)strlen(l) * 6, 344);
    gfx->print(l);
  } else if (btlPetIn && btlTrainer >= 0) {
    gfx->setTextColor(UI_TEXT_MUTED);
    gfx->setTextSize(1);
    gfx->setCursor(CX - (int)strlen(T(S_WIN_MAXED)) * 3, 348);
    gfx->print(T(S_WIN_MAXED));
  }

  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_BACK)) * 6, 380);
  gfx->print(T(S_BACK));
  gfx->flush();
}

void renderBattle() {
  if (btlWinUntil) { renderWin(); return; }
  btlEaseBars();
  gfx->fillScreen(RGB565_BLACK);
  drawBattleBack();
  // Subtle ground gradient and horizon line; the existing controls remain
  // in their original positions with the same generous touch regions.
  btlDrawLowerDeck();

  // x=82 not 58: at y=60 the round bezel starts around x=77, and a longer
  // name like BLASTOISE was losing its first characters off the edge
  btlSide(82, 82, 300, 76, btlFoe, 1);    // leave room above the foe for attack effects
  btlSide(250, 190, 76, 168, btlYou, 0);  // you read bottom-right, sprite bottom-left
  // How much a hit took, floating up over whoever took it (clear, wordless feedback).
  {
    const uint32_t nowD = millis();
    const int dx[2] = { 76 + 40, 300 + 30 }, dy[2] = { 168 + 10, 76 + 4 };
    for (int w = 0; w < 2; w++) {
      if (!btlHitUntil[w] || !btlDmg[w]) continue;
      const uint32_t left = btlHitUntil[w] - nowD;
      if (left > BTL_HIT_MS) continue;                       // not started yet (a reply still to come)
      const uint32_t age = BTL_HIT_MS - left;
      const int rise = (int)(age * 26 / BTL_HIT_MS);
      char d[8]; snprintf(d, sizeof d, "-%u", (unsigned)btlDmg[w]);
      // the number pops in large, then settles as it floats up; a quick burst
      // of rays marks the instant of impact
      const int sz = age < 140 ? 4 : 3;
      const int x = dx[w] - (int)strlen(d) * 3 * sz, y = dy[w] - rise - (sz - 3) * 6;
      if (age < 160) {
        const int rr = 14 + (int)age / 8;
        for (int k = 0; k < 8; k++) {
          const float a = k * 0.785f + 0.3f;
          gfx->drawLine(dx[w] + (int)(cosf(a) * rr * 0.5f), dy[w] + 10 + (int)(sinf(a) * rr * 0.5f),
                        dx[w] + (int)(cosf(a) * rr), dy[w] + 10 + (int)(sinf(a) * rr), UI_GOLD);
        }
      }
      gfx->setTextSize(sz);
      printEdged(d, x, y, w == 0 ? C565(255, 120, 100) : UI_WHITE, UI_EDGE, 2);
    }
  }

  // Waiting on the other device. Without this the screen is identical to the
  // one where it is your turn, so a tap that has been sent and a tap that was
  // never registered look exactly the same.
  bool lanWait = btlLink && !btlOver &&
                 (btlLinkHost ? (btlMyAct && !lan.hasPeerAct())
                              : (lan.state == LINK_WAITING));
  if (lanWait && !btlMsgCount) {
    uiCard(BTL_GRID_X, BTL_GRID_Y, 328, BTL_CELL_H * 2 + 8, 14);
    gfx->setTextColor(UI_TEXT_MUTED);
    gfx->setTextSize(2);
    const char *w = T(S_LAN_WAITFOE);
    gfx->setCursor(CX - (int)strlen(w) * 6, BTL_GRID_Y + 40);
    gfx->print(w);
  } else if (btlMsgCount) {            // narration takes over the menu area
    uiCard(BTL_GRID_X, BTL_GRID_Y, 328, BTL_CELL_H * 2 + 8, 14);
    // readable narration: size 2 whenever every line fits the card (26 chars)
    uint8_t n = btlMsgCount < 4 ? btlMsgCount : 4, longest = 0;
    for (uint8_t i = 0; i < n; i++) if (strlen(btlMsg[i]) > longest) longest = (uint8_t)strlen(btlMsg[i]);
    const bool big = longest <= 26 && n <= 3;
    gfx->setTextColor(UI_TEXT);
    gfx->setTextSize(big ? 2 : 1);
    for (uint8_t i = 0; i < n; i++) {
      gfx->setCursor(CX - (int)strlen(btlMsg[i]) * (big ? 6 : 3), BTL_GRID_Y + (big ? 12 + i * 22 : 14 + i * 18));
      gfx->print(btlMsg[i]);
    }
    gfx->setTextSize(1);
    gfx->setTextColor(UI_TEXT_MUTED);
    gfx->setCursor(CX - 30, BTL_GRID_Y + 84);
    gfx->print("tap...");
  } else if (btlMenu == 0) {
    static const StrId ACTIONS[4] = {
      S_FIGHT, S_BTL_ITEM, S_BTL_SWITCH, S_BTL_RUN
    };
    // the classic four, each in its own colour so they are found by colour, not by reading
    static const uint16_t FILL[4] = { C565(240, 118, 92), UI_GOLD, UI_GREEN, UI_BLUE };
    for (int i = 0; i < 4; i++) {
      const bool enabled = !(i == 1 && btlLink);
      const int x = BTL_CELL_X(i), y = BTL_CELL_Y(i);
      const uint16_t f = enabled ? FILL[i] : UI_PAPER_2;
      btlDrawButton(x, y, BTL_CELL_W, BTL_CELL_H, f);
      uiButtonLabel(x, y, BTL_CELL_W, BTL_CELL_H, T(ACTIONS[i]), f, 2);
      if (!enabled) {
        gfx->setTextColor(UI_EDGE_SOFT);
        gfx->setCursor(x + (BTL_CELL_W - (int)strlen(T(ACTIONS[i])) * 12) / 2, y + (BTL_CELL_H - 4) / 2 - 7);
        gfx->print(T(ACTIONS[i]));
      }
    }
  } else if (btlMenu == 3) {           // "Run away?" -- YES left, NO under the old RUN spot
    uiCard(BTL_GRID_X, BTL_GRID_Y, 328, BTL_CELL_H, 12);
    gfx->setTextColor(UI_TEXT);
    gfx->setTextSize(2);
    gfx->setCursor(CX - (int)strlen(T(S_BTL_RUN_Q)) * 6, BTL_GRID_Y + 14);
    gfx->print(T(S_BTL_RUN_Q));
    const char *yn[2] = { T(S_YES), T(S_NO) };
    for (int i = 0; i < 2; i++) {
      int x = BTL_CELL_X(i + 2), y = BTL_CELL_Y(i + 2);
      const uint16_t f = i ? UI_GREEN : UI_SAND;
      btlDrawButton(x, y, BTL_CELL_W, BTL_CELL_H, f);
      uiButtonLabel(x, y, BTL_CELL_W, BTL_CELL_H, yn[i], f, 2);
    }
  } else if (btlMenu == 4) {
    drawBtlBack();
    for (uint8_t i = 0; i < BI_COUNT; i++) {
      const int x = BTL_CELL_X(i), y = BTL_CELL_Y(i);
      const bool owned = pet.battleItems[i] != 0;
      btlDrawButton(x, y, BTL_CELL_W, BTL_CELL_H, owned ? UI_PAPER : UI_PAPER_2);
      gfx->setTextColor(owned ? UI_TEXT : UI_EDGE_SOFT);
      const bool bigName = strlen(T(BTL_ITEM_NAME[i])) <= 11;
      gfx->setTextSize(bigName ? 2 : 1);
      gfx->setCursor(x + 8, y + (bigName ? 5 : 8));
      gfx->print(T(BTL_ITEM_NAME[i]));
      gfx->setTextSize(1);
      gfx->setTextColor(owned ? UI_TEXT_MUTED : UI_EDGE_SOFT);
      gfx->setCursor(x + 8, y + 24);
      gfx->print(T(BTL_ITEM_DESC[i]));
      char count[8];
      snprintf(count, sizeof(count), "x%u", (unsigned)pet.battleItems[i]);
      gfx->setCursor(x + BTL_CELL_W - (int)strlen(count) * 6 - 8, y + 34);
      gfx->print(count);
    }
  } else if (btlMenu == 2) {
    drawBtlBack();
    // who to bring on instead; the current one and anything fainted is inert
    for (uint8_t i = 0; i < btlSquadN && i < 4; i++) {
      int x = BTL_CELL_X(i), y = BTL_CELL_Y(i);
      const Combatant &m = (i == btlSquadAt) ? btlYou : btlSquad[i];
      bool usable = (i != btlSquadAt) && !m.fainted();
      btlDrawButton(x, y, BTL_CELL_W, BTL_CELL_H, usable ? UI_PAPER : UI_PAPER_2);
      gfx->setTextColor(usable ? UI_TEXT : UI_EDGE_SOFT);
      gfx->setTextSize(strlen(m.name) <= 11 ? 2 : 1);
      gfx->setCursor(x + 10, y + 6);
      gfx->print(m.name);
      char hp[20];
      snprintf(hp, sizeof(hp), "%u/%u", m.hp, m.maxHp);
      gfx->setTextSize(1);
      gfx->setCursor(x + 10, y + 27);
      gfx->print(hp);
    }
  } else {
    drawBtlBack();
    for (int i = 0; i < MOVE_SLOTS; i++) {
      int x = BTL_CELL_X(i), y = BTL_CELL_Y(i);
      uint8_t mv = btlYou.moves[i];
      // tinted by the move's type, so the type reads at a glance
      btlDrawButton(x, y, BTL_CELL_W, BTL_CELL_H, mv ? lerp565(typeColor(MOVE_TBL[mv].type), UI_PAPER, 11, 16) : UI_PAPER_2);
      if (!mv) continue;
      gfx->setTextColor(UI_TEXT);
      const bool bigName = strlen(MOVE_TBL[mv].name) <= 12;
      gfx->setTextSize(bigName ? 2 : 1);
      gfx->setCursor(x + 8, y + (bigName ? 4 : 10));
      gfx->print(MOVE_TBL[mv].name);
      // Same chip as the move list: in a fight the type IS the decision, and
      // grey 6px text was the least visible thing on the busiest screen.
      int cw = drawTypeChip(x + 10, y + 26, MOVE_TBL[mv].type);
      if (hasStab(btlYou.dex, MOVE_TBL[mv].type) &&
          MOVE_TBL[mv].cat != MC_STATUS) {
        gfx->setTextSize(1);
        gfx->setTextColor(DEX_TBL[btlYou.dex].accent);
        gfx->setCursor(x + 10 + cw + 4, y + 30);
        gfx->print("+");
      }
    }
  }
  // the opening: a golden iris widens over the arena in the first half second
  {
    const uint32_t since = millis() - btlIntroAt;
    if (btlIntroAt && since < 520) uiIris(16 + (int)(since * 320 / 520));
  }
  gfx->flush();
}

// Brings on the flagged replacement and starts its entrance.
static void btlDoSwap() {
  uint32_t now = millis();
  if (btlSwapWho == 1 && btlLink) {
    btlFoeSquad[btlFoeAt] = btlFoe;
    // the next one still standing, not simply the next index
    uint8_t nxt = btlFoeAt;
    while (++nxt < btlFoeSquadN && btlFoeSquad[nxt].fainted()) {}
    if (nxt >= btlFoeSquadN) { btlSwapWho = -1; return; }
    btlFoeAt = nxt;
    btlFoe = btlFoeSquad[btlFoeAt];
    btlHpShown[1] = btlFoe.hp;
    btlSyncSprite(1, btlFoe);
    btlLungeUntil[1] = btlHitUntil[1] = btlFaintUntil[1] = 0;
    btlEnterUntil[1] = now + BTL_ENTER_MS;
    btlSay(T(S_BTL_SENDS), lan.peerName, btlFoe.name);
  } else if (btlSwapWho == 1) {
    const Trainer &t = BTL_TRAINERS[btlTrainer];
    btlFoeAt++;
    foeFromSpecies(btlFoe, t.team[btlFoeAt].dex, t.team[btlFoeAt].level,
                   btlHard ? HARD_IV : EASY_IV);
    btlHpShown[1] = btlFoe.maxHp;
    btlSyncSprite(1, btlFoe);
    btlLungeUntil[1] = btlHitUntil[1] = btlFaintUntil[1] = 0;
    btlEnterUntil[1] = now + BTL_ENTER_MS;
    btlSay(T(S_BTL_SENDS), t.name, btlFoe.name);
  } else if (btlSwapWho == 0) {
    btlSquad[btlSquadAt] = btlYou;     // remember how battered it was
    btlSquadAt++;
    btlYou = btlSquad[btlSquadAt];
    btlHpShown[0] = btlYou.hp;
    btlSyncSprite(0, btlYou);
    btlLungeUntil[0] = btlHitUntil[0] = btlFaintUntil[0] = 0;
    btlEnterUntil[0] = now + BTL_ENTER_MS;
    btlSay(T(S_BTL_GO), btlYou.name);
  }
  btlSwapWho = -1;
}

// Switching spends your turn: the opponent still acts. That is what stops it
// being a free look at the matchup every round.
static void btlSwitchTo(uint8_t i) {
  if (i >= btlSquadN || i == btlSquadAt) return;
  btlSquad[btlSquadAt] = btlYou;
  btlSquadAt = i;
  btlYou = btlSquad[i];
  btlHpShown[0] = btlYou.hp;
  btlSyncSprite(0, btlYou);
  btlLungeUntil[0] = btlHitUntil[0] = btlFaintUntil[0] = 0;
  btlEnterUntil[0] = millis() + BTL_ENTER_MS;
  btlMenu = 0;
  btlSay(T(S_BTL_GO), btlYou.name);
  btlResolve(0);          // move 0 = no attack, so only the foe acts
}

int btlCellIndexAt(int16_t x, int16_t y) {
  for (int i = 0; i < 4; i++)
    if (btlCellHit(i, x, y)) return i;
  return -1;
}

// The way out of the move and switch screens. Without it the only exits were
// choosing something or leaving the fight entirely.
static void drawBtlBack() {
  gfx->fillRoundRect(BTL_BACK_X, BTL_BACK_Y, BTL_BACK_W, BTL_BACK_H, 11, UI_TRACK);
  gfx->drawRoundRect(BTL_BACK_X, BTL_BACK_Y, BTL_BACK_W, BTL_BACK_H, 11, UI_EDGE);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(T(S_BACK)) * 6, BTL_BACK_Y + 14);
  gfx->print(T(S_BACK));
}

static bool btlBackTap(int16_t x, int16_t y) {
  if (x < BTL_BACK_X || x > BTL_BACK_X + BTL_BACK_W ||
      y < BTL_BACK_Y || y > BTL_BACK_Y + BTL_BACK_H) return false;
  btlMenu = 0;
  sfxPlay(SFX_TAP);
  return true;
}

// Running. A gym leader keeps their badge and the fight simply ends; against
// another device the peer is told, so it does not sit waiting for a move that
// will never come.
static void btlRun() {
  sfxPlay(SFX_DENY);
  btlFreeSprites();
  audioMusic(MUS_NONE);
  if (btlLink) { lanLeave(); btlLink = false; lanOpen = true; }
  battleOpen = false;
  btlMenu = 0;
}

void battleTap(int16_t x, int16_t y) {
  if (btlWinUntil) {          // dismiss the win screen and leave the fight
    btlWinUntil = 0;
    btlFreeSprites();
    audioMusic(MUS_NONE);
    battleOpen = false;
    if (btlLink) { btlLink = false; lanOpen = true; }
    return;
  }
  if (btlMsgCount) {          // a tap clears the narration and returns the menu
    btlMsgCount = 0;
    if (btlOver) {
      btlFreeSprites();
      battleOpen = false;
      // Back to the LAN screen rather than all the way out: that is where a
      // rematch is offered, and re-pairing for every fight would be tedious.
      if (btlLink) { btlLink = false; lanOpen = true; }
      return;
    }
    if (btlSwapWho >= 0) btlDoSwap();   // the replacement arrives on this beat
    return;
  }
  if (btlMenu == 0) {
    if (btlCellHit(0, x, y)) { sfxPlay(SFX_TAP); btlMenu = 1; return; }
    if (btlCellHit(1, x, y)) {
      if (btlLink) { sfxPlay(SFX_DENY); return; }
      sfxPlay(SFX_TAP);
      btlMenu = 4;
      return;
    }
    if (btlCellHit(2, x, y)) { sfxPlay(SFX_TAP); btlMenu = 2; return; }
    if (btlCellHit(3, x, y)) { sfxPlay(SFX_TAP); btlMenu = 3; return; }
    return;
  }
  if (btlMenu == 4) {
    if (btlBackTap(x, y)) return;
    for (uint8_t i = 0; i < BI_COUNT; i++) {
      if (!btlCellHit(i, x, y)) continue;
      if (!pet.battleItems[i]) {
        sfxPlay(SFX_DENY);
        btlSay("%s", T(S_BTL_NO_ITEMS));
        return;
      }
      Combatant healed = btlYou;
      if (!battleApplyItem(healed, i)) {
        sfxPlay(SFX_DENY);
        btlSay("%s", T(S_BTL_ITEM_NO_EFFECT));
        return;
      }
      if (!pet.consumeBattleItem(i)) {
        sfxPlay(SFX_DENY);
        btlSay("%s", T(S_BTL_NO_ITEMS));
        return;
      }
      btlYou = healed;
      btlSquad[btlSquadAt] = btlYou;
      btlMenu = 0;
      sfxPlay(SFX_HEART);
      btlSay(T(S_BTL_USED_ITEM_FMT), btlYou.name, T(BTL_ITEM_NAME[i]));
      btlResolve(0);                 // the opponent still gets its turn
      return;
    }
    return;
  }
  if (btlMenu == 3) {         // only an explicit YES leaves the fight
    if (btlCellHit(2, x, y)) { btlRun(); return; }
    sfxPlay(SFX_TAP);
    btlMenu = 0;              // NO, or a tap anywhere else, stays in the fight
    return;
  }
  if (btlMenu == 2) {
    if (btlBackTap(x, y)) return;
    for (uint8_t i = 0; i < btlSquadN && i < 4; i++) {
      if (!btlCellHit(i, x, y)) continue;
      const Combatant &m = (i == btlSquadAt) ? btlYou : btlSquad[i];
      if (i == btlSquadAt || m.fainted()) { sfxPlay(SFX_DENY); return; }
      sfxPlay(SFX_TAP);
      if (btlLink && !btlLinkHost) {
        // The guest asks; it never switches on its own. A switch rides the same
        // message as a move, so the host spends the turn on it exactly as it
        // would for us.
        lan.sendAct(LINK_ACT_SWITCH_TO(i));
        btlMenu = 0;
        return;
      }
      if (btlLink) {            // host: latched like a move, see btlLinkPoll
        btlMyAct = LINK_ACT_SWITCH_TO(i);
        btlMenu = 0;
        if (!lan.hasPeerAct()) return;
        btlMyAct = 0;
      }
      btlSwitchTo(i);
      return;
    }
    btlMenu = 0;      // anywhere else backs out
    return;
  }
  if (btlBackTap(x, y)) return;
  for (int i = 0; i < MOVE_SLOTS; i++) {
    if (!btlYou.moves[i]) continue;
    if (!btlCellHit(i, x, y)) continue;
    sfxPlay(SFX_TAP);
    btlMenu = 0;
    if (btlLink && !btlLinkHost) {
      lan.sendAct(LINK_ACT_MOVE(i));   // the guest asks; the host decides
      return;
    }
    if (btlLink) {
      // Latched, not discarded. The host used to throw the tap away when the
      // rival had not chosen yet, so you had to keep jabbing at the move until
      // the timing happened to line up.
      btlMyAct = LINK_ACT_MOVE(i);
      if (!lan.hasPeerAct()) return;   // resolved by btlLinkPoll when it lands
      btlMyAct = 0;
    }
    btlResolve(btlYou.moves[i]);
    return;
  }
  btlMenu = 0;        // a tap off the grid goes back to FIGHT/POKEMON
}

// ---------- player card (swipe down) ----------
// Everything here is player-wide and outlives the creature: badges, the daily
// streak, the Pokedex and the party. No player sprite yet -- the SD carries
// PMD creature sprites only, so a trainer portrait needs new art.
// Page 1: who you are -- avatar, badges, totals. Tap the avatar to cycle it;
// the four sprites are hand-drawn (see species.h) because SpriteCollab has no
// trainer art and ripped sprites would be unlicensed.
static void renderPlayerBadges() {
  // the player's name if they have set one, the generic title if not; either
  // way tapping it opens the keyboard
  const char *tn = pet.trainerName[0] ? pet.trainerName : T(S_TRAINER);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(3);
  gfx->setCursor(CX - (int)strlen(tn) * 9, 40);
  gfx->print(tn);

  // Pages 1 and 2 are the other regions' ladders: name them, and drop the
  // avatar so the badges have the room. Only page 0 is "you".
  if (playerBadgeRegion != 0) {
    const char *rn = TRAINER_SETS[playerBadgeRegion].region;
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(2);
    gfx->setCursor(CX - (int)strlen(rn) * 6, 120);
    gfx->print(rn);
  } else if (gShowAllAvatars) {          // emulator only: every avatar at once
    for (uint8_t i = 0; i < AVATAR_COUNT; i++)
      drawAvatar(i, 60 + (i % 4) * 88, 60 + (i / 4) * 60, 3);
  } else {
    drawAvatar(pet.avatar, CX - AVATAR_PX * 2, 72, 4);
    // the sprite alone is not always obvious at 16x16, so it is named
    const char *an = AVATARS[pet.avatar % AVATAR_COUNT].name;
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(1);
    gfx->setCursor(CX - (int)strlen(an) * 3, 143);
    gfx->print(an);
    gfx->setTextColor(UI_TEXT_MUTED);
    gfx->setCursor(CX - (int)strlen(T(S_AVATAR_HINT)) * 3, 154);
    gfx->print(T(S_AVATAR_HINT));
  }

  // The real badges, 2x4. Unearned ones draw as a faint outline so the shape
  // of what is missing is still visible.
  for (int i = 0; i < TRAINER_GYMS; i++) {
    int bx = 140 + (i % 4) * 62, by = 188 + (i / 4) * 62;
    bool got = pet.hasBadge(playerBadgeRegion, i, false);
    bool hard = pet.hasBadge(playerBadgeRegion, i, true);
    if (hard) {
      // Beaten on hard: a golden halo. Concentric rings, not a filled disc --
      // a disc sat behind the art and read as a gold coin rather than a glow.
      gfx->drawCircle(bx, by, 25, 0xFDE0);
      gfx->drawCircle(bx, by, 24, 0xFEA0);
      gfx->drawCircle(bx, by, 23, 0xFF60);
      gfx->drawCircle(bx, by, 22, 0xFEA0);
      gfx->drawCircle(bx, by, 21, 0xFDE0);
    }
    if (!got) {
      gfx->drawCircle(bx, by, 20, UI_TRACK);
      continue;
    }
    const BadgeArt *a = badgeArtFor(playerBadgeRegion, i);
    if (!a) {                 // no art for this region: a filled disc, won is won
      gfx->fillCircle(bx, by, 14, typeColor(TRAINER_SETS[playerBadgeRegion % GYM_REGIONS].list[i].type));
      gfx->drawCircle(bx, by, 14, UI_INK);
      continue;
    }
    for (int r = 0; r < BADGE_PX; r++)
      for (int c = 0; c < BADGE_PX; c++) {
        uint8_t v = a->idx[r * BADGE_PX + c];
        if (v == 0xFF) continue;
        gfx->fillRect(bx - BADGE_PX / 2 + c, by - BADGE_PX / 2 + r, 1, 1, a->pal[v]);
      }
  }
  char l[32];
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  snprintf(l, sizeof(l), T(S_STREAK_FMT), pet.streak, pet.bestStreak);
  gfx->setCursor(CX - (int)strlen(l) * 6, 286);
  gfx->print(l);
  snprintf(l, sizeof(l), T(S_POKEDEX_FMT), pet.registeredCount(), DEX_COUNT);
  gfx->setCursor(CX - (int)strlen(l) * 6, 312);
  gfx->print(l);
  snprintf(l, sizeof(l), T(S_PARTY_FMT), party.count());
  gfx->setCursor(CX - (int)strlen(l) * 6, 338);
  gfx->print(l);
}

// Page 2: the medals. They used to sit on the creature's card; they belong with
// the player, since totalMedals accumulates across every pet you raise.
static void renderPlayerMedals() {
  int got = 0;
  for (int i = 0; i < MED_COUNT; i++)
    if (pet.hasMedal(1 << i)) got++;
  char head[24];
  snprintf(head, sizeof(head), T(S_MEDALS_FMT), got, MED_COUNT);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(head) * 9, 44);
  gfx->print(head);

  for (int i = 0; i < MED_COUNT; i++) {
    int x = 46 + (i % 2) * 190, y = 96 + (i / 2) * 58;
    bool g = pet.hasMedal(1 << i);
    gfx->fillRoundRect(x, y, 180, 48, 10, g ? UI_BAR_OK : UI_TRACK);
    gfx->drawRoundRect(x, y, 180, 48, 10, UI_EDGE);
    gfx->setTextColor(g ? UI_BG_DAY : UI_INK);
    gfx->setTextSize(2);
    gfx->setCursor(x + (180 - (int)strlen(medalLabel(i)) * 12) / 2, y + 6);
    gfx->print(medalLabel(i));
    gfx->setTextSize(1);
    gfx->setCursor(x + (180 - (int)strlen(medalDesc(i)) * 6) / 2, y + 30);
    gfx->print(medalDesc(i));
  }
  char tot[28];
  snprintf(tot, sizeof(tot), T(S_MEDALS_TOTAL_FMT), pet.totalMedals);
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(1);
  gfx->setCursor(CX - (int)strlen(tot) * 3, 344);
  gfx->print(tot);
}

void renderPlayer() {
  uiMenuBackdrop();
  if (playerPage < GYM_REGIONS) renderPlayerBadges();
  else renderPlayerMedals();

  for (uint8_t i = 0; i < PLAYER_PAGES; i++) {
    int dx = CX - (PLAYER_PAGES - 1) * 13 + i * 26;
    if (i == playerPage) gfx->fillCircle(dx, 366, 5, UI_INK);
    else gfx->drawCircle(dx, 366, 4, UI_INK);
  }
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_BACK)) * 6, 392);
  gfx->print(T(S_BACK));
  gfx->flush();
}

// ---------- reaction test (trains SPEED) ----------
// The third training verb. The bag is a masher and the ball is a juggler, so
// this one is a reaction: a target appears somewhere on the panel and you tap
// it before it expires. The window shrinks as you go, which is what makes it
// read as speed rather than as endurance.
#define SPD_MS 15000UL       // session length
#define SPD_LIFE0 1100       // first target's window, ms
#define SPD_LIFE_MIN 380
#define SPD_R 46             // target radius

void spdSpawn() {
  // Keep the whole target inside the bezel: pick an angle and a radius that
  // leave SPD_R of margin, rather than a square that clips at the corners.
  int ang = random(360);
  int rad = random(150);
  float a = ang * 3.14159f / 180.0f;
  spdX = CX + (int)(cosf(a) * rad);
  spdY = CY + (int)(sinf(a) * rad);
  spdBorn = millis();
}

void startSpeedGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  spdOpen = true;
  spdUntil = millis() + SPD_MS;
  spdOverUntil = 0;
  spdHits = 0;
  spdMisses = 0;
  spdGain = 0;
  spdNewHi = false;
  spdSpawn();
}

static uint16_t spdLife() {
  int life = SPD_LIFE0 - spdHits * 32;
  return life < SPD_LIFE_MIN ? SPD_LIFE_MIN : life;
}

uint32_t spdLastHit = 0;
void spdTap(int16_t x, int16_t y) {
  if (spdOverUntil) return;
  int dx = x - spdX, dy = y - spdY;
  if (dx * dx + dy * dy <= (SPD_R + 14) * (SPD_R + 14)) {
    spdHits++;
    spdLastHit = millis();
    sfxPlay(SFX_ARROW);
    spdSpawn();
  } else {
    sfxPlay(SFX_SAD);  // tapped empty space
  }
}

void renderSpeed() {
  uint32_t now = millis();
  drawTrainingBackdrop(scene_art::Reaction);
  const uint16_t ink = UI_INK;

  if (spdOverUntil) {
    if (now > spdOverUntil) { spdOpen = false; return; }
    char b[24];
    snprintf(b, sizeof(b), T(S_SCORE_FMT), spdHits);
    gfx->setTextColor(ink);
    gfx->setTextSize(4);
    gfx->setCursor(CX - strlen(b) * 12, 150);
    gfx->print(b);
    char g[20];
    snprintf(g, sizeof(g), T(S_SPD_GAIN_FMT), spdGain);
    gfx->setTextColor(UI_BAR_WARN);
    gfx->setTextSize(3);
    gfx->setCursor(CX - strlen(g) * 9, 210);
    gfx->print(g);
    drawTrainBuddy(premium::A_VICTORY, 3500 - (spdOverUntil - now), false, 116, 330);
    gfx->setTextSize(2);
    if (spdNewHi && spdHits > 0) {
      gfx->setTextColor(UI_BAR_WARN);
      gfx->setCursor(CX - strlen(T(S_NEW_RECORD)) * 6, 256);
      gfx->print(T(S_NEW_RECORD));
    } else {
      char r[20];
      snprintf(r, sizeof(r), T(S_RECORD_FMT), pet.spdHi);
      gfx->setTextColor(ink);
      gfx->setCursor(CX - strlen(r) * 6, 256);
      gfx->print(r);
    }
    gfx->flush();
    return;
  }

  // session over?
  if (now >= spdUntil) {
    spdNewHi = (spdHits > pet.spdHi);
    spdGain = pet.trainSpeed(spdHits);
    sfxPlay(spdNewHi ? SFX_MEDAL : SFX_PLAY);
    spdOverUntil = now + 3500;
    gfx->flush();
    return;
  }
  // target expired?
  if (now - spdBorn > spdLife()) {
    spdMisses++;
    sfxPlay(SFX_SAD);
    spdSpawn();
  }

  // the companion cheers from the corner: braced, and a strike on every catch
  drawTrainBuddy(now - spdLastHit < 480 ? premium::A_ATTACK : premium::A_READY,
                 now - spdLastHit < 480 ? now - spdLastHit : now, now - spdLastHit >= 480, 104, 414);

  // the target, shrinking as its window runs out so the urgency is visible
  uint32_t age = now - spdBorn;
  int life = spdLife();
  int r = SPD_R - (int)((uint32_t)SPD_R * age / (life ? life : 1) / 2);
  if (r < 8) r = 8;
  // Pokeball-style reaction target, with the same animated radius and center.
  gfx->fillCircle(spdX, spdY, r, UI_INK);
  const int inner = r - 2;
  gfx->fillCircle(spdX, spdY, inner, UI_WHITE);
  // Draw only the upper hemisphere, bounded by the original target circle.
  for (int dy = -inner; dy < 0; ++dy) {
    int dx = 0;
    while ((dx + 1) * (dx + 1) + dy * dy <= inner * inner) ++dx;
    gfx->drawFastHLine(spdX - dx, spdY + dy, 2 * dx + 1, C565(221, 60, 51));
  }
  gfx->drawFastHLine(spdX - inner, spdY, 2 * inner + 1, UI_INK);
  gfx->fillCircle(spdX, spdY, r / 3, UI_INK);
  gfx->fillCircle(spdX, spdY, r / 3 - 1, UI_WHITE);

  char b[12];
  snprintf(b, sizeof(b), "%u", spdHits);
  gfx->setTextColor(ink);
  gfx->setTextSize(4);
  gfx->setCursor(CX - strlen(b) * 12, 30);
  gfx->print(b);
  // seconds left
  uint32_t left = (spdUntil > now) ? (spdUntil - now + 999) / 1000 : 0;
  snprintf(b, sizeof(b), "%us", (unsigned)left);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(b) * 6, 76);
  gfx->print(b);
  gfx->flush();
}

// ---------- team select ----------
// Which creatures come to this fight. It exists because hard mode caps your
// team to the leader's size, so the difference between a sweep and a wipe is
// bringing the right type -- and the squad used to be simply whoever sat first
// in the party.

// candidate n: 0 = the live pet, 1..PARTY_SLOTS = banked members
bool pickExists(uint8_t n) {
  if (n == 0) return !pet.isEgg();
  return n <= PARTY_SLOTS && !party.slots[n - 1].empty();
}
uint8_t pickChosen() {
  uint8_t c = 0;
  for (uint8_t n = 0; n <= PARTY_SLOTS; n++)
    if (pickExists(n) && (squadMask & (1 << n))) c++;
  return c;
}
uint8_t pickCandidates() {
  uint8_t c = 0;
  for (uint8_t n = 0; n <= PARTY_SLOTS; n++)
    if (pickExists(n)) c++;
  return c;
}
// Trims the selection to the first `cap` candidates. The default used to be
// "everything", which with a live pet plus six banked is seven against a cap of
// six -- so the screen opened already invalid.
void pickDefault(uint8_t cap) {
  squadMask = 0;
  uint8_t taken = 0;
  for (uint8_t n = 0; n <= PARTY_SLOTS && taken < cap; n++)
    if (pickExists(n)) { squadMask |= (1 << n); taken++; }
}

static void drawPickCell(uint8_t n, int x, int y, uint8_t capLvl) {
  bool on = (squadMask & (1 << n)) != 0;
  int16_t dex; uint16_t lvl; const char *nm; bool shiny;
  if (n == 0) {
    dex = pet.speciesId; lvl = pet.level(); shiny = pet.shiny;
    nm = pet.nick[0] ? pet.nick : DEX_TBL[dex].name;
  } else {
    const PartyMon &m = party.slots[n - 1];
    dex = m.dex; lvl = m.level; shiny = m.shiny;
    nm = m.nick[0] ? m.nick : DEX_TBL[dex].name;
  }
  if (capLvl && lvl > capLvl) lvl = capLvl;   // show the level it will FIGHT at
  gfx->fillRoundRect(x, y, PICK_CELL_W, PICK_CELL_H, 10, on ? UI_BG_DAY : UI_TRACK);
  gfx->drawRoundRect(x, y, PICK_CELL_W, PICK_CELL_H, 10, on ? UI_INK : 0x8410);
  const uint8_t *th = thumbs.get(dex);
  if (th) drawThumb(th, x - 12, y - 6, 2, !on);
  gfx->setTextColor(on ? UI_INK : 0x8410);
  gfx->setTextSize(1);
  gfx->setCursor(x + 54, y + 14);
  gfx->print(nm);
  char l[16];
  snprintf(l, sizeof(l), "Lv.%u%s", (unsigned)lvl, shiny ? " *" : "");
  gfx->setCursor(x + 54, y + 30);
  gfx->print(l);
  // its typing is the whole reason you are on this screen
  const DexEntry &d = DEX_TBL[dex];
  gfx->setTextColor(on ? d.accent : 0x8410);
  gfx->setCursor(x + 54, y + 48);
  gfx->print(typeName(d.type1));
  if (d.type2 != T_NONE) {
    gfx->setCursor(x + 54, y + 60);
    gfx->print(typeName(d.type2));
  }
  if (on) {
    gfx->fillCircle(x + PICK_CELL_W - 16, y + 16, 9, UI_BAR_OK);
    gfx->setTextColor(UI_BG_DAY);
    gfx->setCursor(x + PICK_CELL_W - 19, y + 13);
    gfx->print("*");
  }
}

void renderPick() {
  uiMenuBackdrop();
  uint8_t cap = squadCap(pickTrainer, pickHard);
  uint8_t top = 0;          // the level cap shown on each cell; 0 = uncapped
  char head[40];
  if (pickTrainer == PICK_LAN) {
    snprintf(head, sizeof(head), "%s: %s", T(S_LAN),
             lanWantHost ? T(S_LAN_HOST) : T(S_LAN_JOIN));
  } else {
    const Trainer &t = TRAINERS[pickTrainer];
    for (int k = 0; k < t.count; k++)
      if (t.team[k].level > top) top = t.team[k].level;
    snprintf(head, sizeof(head), "%s  Lv.%u x%u", t.name, top, t.count);
  }
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(head) * 6, 44);
  gfx->print(head);
  char sub[28];
  snprintf(sub, sizeof(sub), T(S_PICK_FMT), pickChosen(), cap);
  gfx->setTextSize(1);
  gfx->setTextColor(pickChosen() > cap ? UI_BAR_BAD : UI_TRACK);
  gfx->setCursor(CX - (int)strlen(sub) * 3, 68);
  gfx->print(sub);

  uint8_t seen = 0, drawn = 0;
  for (uint8_t n = 0; n <= PARTY_SLOTS; n++) {
    if (!pickExists(n)) continue;
    if (seen++ < pickPage * PICK_PER_PAGE) continue;
    if (drawn >= PICK_PER_PAGE) break;
    drawPickCell(n, PICK_X(drawn), PICK_Y(drawn), top);
    drawn++;
  }
  uint8_t pages = (pickCandidates() + PICK_PER_PAGE - 1) / PICK_PER_PAGE;
  if (!pages) pages = 1;
  for (uint8_t i = 0; i < pages && pages > 1; i++) {
    int dx = CX - (pages - 1) * 13 + i * 26;
    if (i == pickPage) gfx->fillCircle(dx, 332, 5, UI_INK);
    else gfx->drawCircle(dx, 332, 4, UI_INK);
  }

  bool ok = pickChosen() > 0 && pickChosen() <= cap;
  gfx->fillRoundRect(PICK_BACK_X, PICK_GO_Y, PICK_BTN_W, PICK_BTN_H, 12, UI_TRACK);
  gfx->drawRoundRect(PICK_BACK_X, PICK_GO_Y, PICK_BTN_W, PICK_BTN_H, 12, UI_EDGE);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(PICK_BACK_X + (PICK_BTN_W - (int)strlen(T(S_BACK)) * 12) / 2,
                 PICK_GO_Y + 14);
  gfx->print(T(S_BACK));
  gfx->fillRoundRect(PICK_GO_X, PICK_GO_Y, PICK_BTN_W, PICK_BTN_H, 12,
                     ok ? UI_BAR_OK : UI_TRACK);
  gfx->drawRoundRect(PICK_GO_X, PICK_GO_Y, PICK_BTN_W, PICK_BTN_H, 12, UI_EDGE);
  gfx->setTextColor(ok ? UI_BG_DAY : 0x8410);
  gfx->setTextSize(2);
  gfx->setCursor(PICK_GO_X + (PICK_BTN_W - (int)strlen(T(S_FIGHT)) * 12) / 2,
                 PICK_GO_Y + 14);
  gfx->print(T(S_FIGHT));
  gfx->flush();
}

void pickTap(int16_t x, int16_t y) {
  if (y >= PICK_GO_Y && y <= PICK_GO_Y + PICK_BTN_H &&
      x >= PICK_BACK_X && x <= PICK_BACK_X + PICK_BTN_W) {   // BACK
    sfxPlay(SFX_TAP);
    pickOpen = false;
    if (pickTrainer == PICK_LAN) { lanOpen = true; }
    else { gymOpen = true; }
    return;
  }
  if (y >= PICK_GO_Y && y <= PICK_GO_Y + PICK_BTN_H &&
      x >= PICK_GO_X && x <= PICK_GO_X + PICK_BTN_W) {
    uint8_t cap = squadCap(pickTrainer, pickHard);
    if (pickChosen() == 0 || pickChosen() > cap) return;   // GO stays inert
    sfxPlay(SFX_TAP);
    pickOpen = false;
    if (pickTrainer == PICK_LAN) {
      // The squad is chosen BEFORE the radio comes up, so what gets offered to
      // the peer is what the player picked -- lanOffer() builds lan.mine from
      // squadMask, and the fight is then rebuilt from lan.mine rather than from
      // the party (see startLinkBattle).
      lanOffer(lanWantHost);
      lanOpen = true;
      return;
    }
    startTrainerBattle(pickTrainer, pickHard);
    return;
  }
  uint8_t seen = 0, drawn = 0;
  for (uint8_t n = 0; n <= PARTY_SLOTS; n++) {
    if (!pickExists(n)) continue;
    if (seen++ < pickPage * PICK_PER_PAGE) continue;
    if (drawn >= PICK_PER_PAGE) break;
    int cx0 = PICK_X(drawn), cy0 = PICK_Y(drawn);
    drawn++;
    if (x < cx0 || x > cx0 + PICK_CELL_W || y < cy0 || y > cy0 + PICK_CELL_H) continue;
    squadMask ^= (1 << n);
    sfxPlay(SFX_TAP);
    return;
  }
}

// ---------- LAN battle ----------
// Pairing on a touch-only screen: one device hosts, the other joins, and the
// protocol does the rest. There is no MAC entry because there is no keyboard
// worth typing one on.
void renderLan() {
  uiMenuBackdrop();
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_LAN)) * 6, 44);
  gfx->print(T(S_LAN));

  const char *msg = T(S_LAN_PICK);
  switch (lan.state) {
    case LINK_HANDSHAKE:
    case LINK_LISTENING: msg = T(S_LAN_WAIT); break;
    case LINK_SQUADS:    msg = T(S_LAN_WAIT); break;
    case LINK_READY:     msg = T(S_LAN_READY); break;
    case LINK_REFUSED:   msg = T(S_LAN_REFUSED); break;
    case LINK_LOST:      msg = T(S_LAN_GONE); break;
    case LINK_DONE:      msg = lan.youWon ? T(S_BTL_WIN) : T(S_BTL_LOSE); break;
    default: break;
  }
  gfx->setTextColor((lan.state == LINK_REFUSED || lan.state == LINK_LOST)
                      ? UI_BAR_BAD : UI_TRACK);
  gfx->setTextSize(1);
  gfx->setCursor(CX - (int)strlen(msg) * 3, 76);
  gfx->print(msg);

  if (lan.state == LINK_OFF || lan.state == LINK_REFUSED ||
      lan.state == LINK_LOST) {
    const char *lab[2] = { T(S_LAN_HOST), T(S_LAN_JOIN) };
    for (int i = 0; i < 2; i++) {
      int y = 120 + i * 70;
      gfx->fillRoundRect(90, y, 286, 56, 12, UI_BG_DAY);
      gfx->drawRoundRect(90, y, 286, 56, 12, UI_EDGE);
      gfx->setTextColor(UI_INK);
      gfx->setTextSize(2);
      gfx->setCursor(CX - (int)strlen(lab[i]) * 6, y + 20);
      gfx->print(lab[i]);
    }
  } else if (lan.state == LINK_READY) {
    char l[40];
    if (lan.peerName[0]) {
      gfx->setTextColor(UI_INK);
      gfx->setTextSize(2);
      gfx->setCursor(CX - (int)strlen(lan.peerName) * 6, 130);
      gfx->print(lan.peerName);
    }
    snprintf(l, sizeof(l), T(S_LAN_VS), lan.theirsN);
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(2);
    gfx->setCursor(CX - (int)strlen(l) * 6, 150);
    gfx->print(l);
    gfx->fillRoundRect(120, 220, 226, 56, 12, UI_BAR_OK);
    gfx->drawRoundRect(120, 220, 226, 56, 12, UI_EDGE);
    gfx->setTextColor(UI_BG_DAY);
    gfx->setCursor(CX - strlen(T(S_FIGHT)) * 6, 240);
    gfx->print(T(S_FIGHT));
  } else if (lan.state == LINK_DONE) {
    // Both squads are still in hand on both devices, so going again costs one
    // packet -- there is nothing to re-exchange.
    if (lan.peerName[0]) {
      gfx->setTextColor(UI_INK);
      gfx->setTextSize(2);
      gfx->setCursor(CX - (int)strlen(lan.peerName) * 6, 140);
      gfx->print(lan.peerName);
    }
    gfx->fillRoundRect(120, 220, 226, 56, 12, UI_BG_DAY);
    gfx->drawRoundRect(120, 220, 226, 56, 12, UI_EDGE);
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(2);
    gfx->setCursor(CX - strlen(T(S_LAN_REMATCH)) * 6, 240);
    gfx->print(T(S_LAN_REMATCH));
  }
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_BACK)) * 6, 392);
  gfx->print(T(S_BACK));
  gfx->flush();
}

// Hands our chosen squad to the link, then announces.
// Leaving deliberately: tell the peer so it reports at once instead of sitting
// out the timeout, then free the radio -- it costs real current.
void lanLeave() {
  if (lan.live()) lan.sendBye();
  linkNowEnd();
  lan.state = LINK_OFF;
}

static void lanOffer(bool host) {
  // The squad is built BEFORE the radio is touched. What we advertise has to be
  // exactly what the player just chose in the picker, and that does not depend
  // on whether the radio comes up -- doing it the other way round meant a
  // failed radio skipped the squad entirely and left nothing to inspect.
  lan.begin(host, pet.trainerName);
  snprintf(lan.peerName, sizeof(lan.peerName), "%s", pet.trainerName);
  buildSquad(0, TRAINER_TEAM_MAX, squadMask);
  for (uint8_t i = 0; i < btlSquadN; i++) {
    LinkMon m;
    linkMonFrom(m, btlSquad[i]);
    lan.addMon(m);
  }
  if (!linkNowBegin(&lan)) {          // no radio: say so rather than hanging
    lan.state = LINK_REFUSED;
    return;
  }
  // BOTH sides announce. Which of them ends up hosting is settled by id inside
  // the hello, so the buttons are only a preference -- two players who both tap
  // HOST still get a working fight instead of two authorities, and two who both
  // tap JOIN still get one instead of mutual silence.
  lan.start();
}

void lanTap(int16_t x, int16_t y) {
  if (lan.state == LINK_OFF || lan.state == LINK_REFUSED ||
      lan.state == LINK_LOST) {
    for (int i = 0; i < 2; i++) {
      int by = 120 + i * 70;
      if (x < 90 || x > 376 || y < by || y > by + 56) continue;
      sfxPlay(SFX_TAP);
      lanWantHost = (i == 0);
      lanOpen = false;
      pickTrainer = PICK_LAN;
      pickHard = false;
      pickPage = 0;
      pickDefault(squadCap(PICK_LAN, false));
      pickOpen = true;
      return;
    }
  } else if (lan.state == LINK_READY) {
    if (x >= 120 && x <= 346 && y >= 220 && y <= 276) {
      sfxPlay(SFX_TAP);
      lanOpen = false;
      startLinkBattle();
      return;
    }
  } else if (lan.state == LINK_DONE) {
    if (x >= 120 && x <= 346 && y >= 220 && y <= 276) {
      sfxPlay(SFX_TAP);
      lan.sendRematch();      // both sides go back to READY and tap FIGHT
      return;
    }
  }
  if (y > 370) { lanLeave(); lanOpen = false; }   // back
}

// ---------- gym list ----------
void renderGyms() {
  uiMenuBackdrop();
  // The ladder's own region in the title, since a vertical swipe moves between
  // three of them and "GYMS" alone would not say which you are looking at.
  char title[28];
  snprintf(title, sizeof(title), "%s %s", TRAINER_SETS[gymRegion % GYM_REGIONS].region,
           T(S_GYMS));
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(title) * 6, 42);
  gfx->print(title);
  // The badge count used to sit here, directly behind the difficulty pill. The
  // region chooser already shows it per region, which is where you are choosing
  // from, so it was both redundant and in the way.
  // difficulty pill: hard caps YOUR team to the leader's size and level, so it
  // is a different ladder with its own badges rather than a damage multiplier
  const char *dif = T(gymHard ? S_HARD : S_EASY);
  int dw = (int)strlen(dif) * 12 + 48;      // wider as well as taller
  if (dw < 120) dw = 120;
  gfx->fillRoundRect(CX - dw / 2, GYMDIF_Y, dw, GYMDIF_H, 12,
                     gymHard ? UI_BAR_BAD : UI_TRACK);
  gfx->setTextColor(gymHard ? UI_BG_DAY : UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(dif) * 6, GYMDIF_Y + 14);
  gfx->print(dif);

  for (int i = 0; i < GYM_ROWS; i++) {
    uint8_t idx = gymPage * GYM_ROWS + i;
    if (idx >= TRAINER_COUNT) break;
    const Trainer &t = TRAINERS[idx];
    int y = GYM_ROW_Y(i);
    bool done = pet.hasBadge(gymRegion, idx, gymHard);
    bool open_ = gymUnlocked(idx, gymHard);
    gfx->fillRoundRect(70, y, 326, 44, 10, done ? UI_TRACK : UI_BG_DAY);
    gfx->drawRoundRect(70, y, 326, 44, 10, open_ ? UI_INK : UI_TRACK);
    gfx->setTextColor(open_ ? UI_INK : UI_TEXT_MUTED);
    gfx->setTextSize(2);
    gfx->setCursor(84, y + 8);
    gfx->print(t.name);
    gfx->setTextSize(1);
    gfx->setTextColor(UI_TEXT_MUTED);
    gfx->setCursor(84, y + 28);
    gfx->print(open_ ? t.place : T(S_LOCKED));
    // the level of the strongest creature: the honest measure of the wall
    uint8_t top = 0;
    for (int k = 0; k < t.count; k++)
      if (t.team[k].level > top) top = t.team[k].level;
    char lv[16];
    snprintf(lv, sizeof(lv), "Lv.%u x%u", top, t.count);
    gfx->setTextColor(done ? UI_BAR_OK : (open_ ? UI_INK : UI_TEXT_MUTED));
    gfx->setCursor(384 - (int)strlen(lv) * 6, y + 28);
    gfx->print(lv);
    if (done) {
      gfx->setTextColor(UI_BAR_OK);
      gfx->setCursor(370, y + 8);
      gfx->print("*");
    }
  }
  uint8_t pages = (TRAINER_COUNT + GYM_ROWS - 1) / GYM_ROWS;
  for (uint8_t i = 0; i < pages; i++) {
    int dx = CX - (pages - 1) * 13 + i * 26;
    if (i == gymPage) gfx->fillCircle(dx, 362, 5, UI_INK);
    else gfx->drawCircle(dx, 362, 4, UI_INK);
  }
  const int actionX[2] = { GYM_WILD_X, GYM_LAN_X };
  const StrId actionLabel[2] = { S_WILD, S_LAN };
  for (uint8_t i = 0; i < 2; i++) {
    gfx->fillRoundRect(actionX[i], GYM_ACTION_Y, GYM_ACTION_W, GYM_ACTION_H,
                       10, UI_BG_DAY);
    gfx->drawRoundRect(actionX[i], GYM_ACTION_Y, GYM_ACTION_W, GYM_ACTION_H,
                       10, UI_INK);
    const bool noWild = i == 0 && gymWildMsgUntil && millis() < gymWildMsgUntil;
    const char *label = noWild ? T(S_WILD_NONE) : T(actionLabel[i]);
    gfx->setTextColor(noWild ? UI_BAR_BAD : UI_INK);
    gfx->setTextSize(noWild ? 1 : 2);
    gfx->setCursor(CX - (int)strlen(label) * (noWild ? 3 : 6) +
                   (i == 0 ? -70 : 70), GYM_ACTION_Y + (noWild ? 18 : 14));
    gfx->print(label);
  }
  gfx->flush();
}

// The region pill under a waiting egg. Tapping it cycles; Pet::setRegion swaps
// the egg to that region's creature, keeping the rarity it was granted and
// remembering each region's answer so flipping back and forth is not a re-roll.
#define EGGREG_X 133
#define EGGREG_Y 374
#define EGGREG_W 200
#define EGGREG_H 34
// The hit area is BIGGER than the pill, like the BOX button and the battle
// grid, and for the same reason: a 34 px target is under UI_TAP_MIN and a
// finger is not a stylus.
//
// The guard band matters more than the padding. Missing this pill fell through
// to pet.eggTap(), and THREE taps hatch the egg -- so fumbling at the region
// selector hatched the very egg you were trying to re-aim. A near miss now
// does nothing at all, which is the correct answer for a control whose
// neighbour is irreversible.
#define EGGREG_PAD 16
#define EGGREG_GUARD 14

static void drawEggRegion() {
  char l[24];
  snprintf(l, sizeof(l), "%s >", pet.regionName());
  gfx->fillRoundRect(EGGREG_X, EGGREG_Y, EGGREG_W, EGGREG_H, 10, UI_WHITE);
  gfx->drawRoundRect(EGGREG_X, EGGREG_Y, EGGREG_W, EGGREG_H, 10, UI_EDGE);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(EGGREG_X + (EGGREG_W - (int)strlen(l) * 12) / 2, EGGREG_Y + 9);
  gfx->print(l);
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(1);
  gfx->setCursor(CX - (int)strlen(T(S_EGG_REGION)) * 3, EGGREG_Y + EGGREG_H + 6);
  gfx->print(T(S_EGG_REGION));
}

// True if the tap was on the region pill, so the egg does not also get cracked.
// The egg's region pill: its graphic, and the area that actually accepts a tap.
// Exposed so a test can prove the second is bigger than the first and that a
// near miss does not reach pet.eggTap().
void uiEggPillRect(int *x, int *y, int *w, int *h, bool hitArea) {
  int pad = hitArea ? EGGREG_PAD : 0;
  if (x) *x = EGGREG_X - pad;
  if (y) *y = EGGREG_Y - pad;
  if (w) *w = EGGREG_W + 2 * pad;
  if (h) *h = EGGREG_H + 2 * pad;
}

// 1 = cycled the region, -1 = a near miss that must NOT reach the egg, 0 = not
// ours at all.
static int eggRegionTap(int16_t x, int16_t y) {
  if (!pet.isEgg()) return 0;
  int inset = EGGREG_PAD, guard = EGGREG_PAD + EGGREG_GUARD;
  bool hit = x >= EGGREG_X - inset && x <= EGGREG_X + EGGREG_W + inset &&
             y >= EGGREG_Y - inset && y <= EGGREG_Y + EGGREG_H + inset;
  if (hit) {
    pet.setRegion(nextAvailableRegion(pet.region));
    sfxPlay(SFX_TAP);
    return 1;
  }
  bool near = x >= EGGREG_X - guard && x <= EGGREG_X + EGGREG_W + guard &&
              y >= EGGREG_Y - guard && y <= EGGREG_Y + EGGREG_H + guard;
  if (near) { sfxPlay(SFX_DENY); return -1; }
  return 0;
}

// The region chooser used by the Pokedex and the gym ladder. Each row carries
// its own progress, so the screen answers "where am I up to" as well as "where
// do I want to go".
#define RPICK_X 74
#define RPICK_W 318
#define RPICK_H 62
#define RPICK_Y(i) (108 + (i) * 72)
// The page dots sit BETWEEN the last row and the LAN button, not over it.
// They used to be at y=366, which is inside the LAN button (336..380) and on
// top of its label -- invisible until a region chooser had more than one page,
// so it appeared the moment Sinnoh made GYM_REGIONS 4 and went unnoticed
// because swipe_test drives the paging and never looks at the pixels.
#define RPICK_DOTS_Y 325
#define RPICK_DOT_R 5
// Guards, not decoration: both of these are the collision that shipped, and a
// static_assert is the only check that cannot be forgotten when somebody moves
// a button. The dots must clear the LAN button below and the last row above.
static_assert(RPICK_DOTS_Y + RPICK_DOT_R < LANBTN_Y,
              "the region-chooser page dots overlap the LAN button");
static_assert(RPICK_DOTS_Y - RPICK_DOT_R > RPICK_Y(RPICK_PER_PAGE - 1) + RPICK_H,
              "the region-chooser page dots overlap the last region row");

// How many regions this mode lists. Gyms genuinely only exist for three
// (GYM_REGIONS); the Pokedex and the starter screen list every REAL region,
// which is GAL_REGIONS -- REGION_COUNT minus the ALL pseudo-region.
//
// This used to be GYM_REGIONS for ALL THREE MODES, with the names read out of
// TRAINER_SETS -- a trainer table driving the Pokedex chooser. So the moment
// Sinnoh landed it had no row, while the gallery's vertical swipe cycled it
// happily: built, reachable, and looking absent. That is the exact failure the
// chooser was added to prevent.
uint8_t rpickRegions(uint8_t mode) {
  return (mode == RPICK_FOR_GYMS) ? (uint8_t)GYM_REGIONS : (uint8_t)GAL_REGIONS;
}

uint8_t rpickPageCount(uint8_t mode) {
  uint8_t n = rpickRegions(mode);
  uint8_t p = (uint8_t)((n + RPICK_PER_PAGE - 1) / RPICK_PER_PAGE);
  return p ? p : 1;
}

// The chooser WRAPS rather than closing off the end, unlike the other paged
// screens. It is the root of its own screen, and at first boot there is
// nowhere to go back to at all -- exiting would strand the player before they
// have chosen anything.
// Which chooser is on the panel, or 0xFF for none. THE single answer: the
// swipe handler and swipe_test both ask this rather than each deciding.
uint8_t rpickModeNow() {
  switch (uiCurrentScreen()) {
    case SCR_REGION:  return RPICK_FOR_START;
    case SCR_DEXPICK: return RPICK_FOR_DEX;
    case SCR_GYMPICK: return RPICK_FOR_GYMS;
    default: return 0xFF;
  }
}

static bool rpickSwipe(int dir) {
  uint8_t mode = rpickModeNow();
  if (mode == 0xFF) return false;
  uint8_t pages = rpickPageCount(mode);
  int p = (int)rpickPage + (dir > 0 ? -1 : 1);
  if (p < 0) p = pages - 1;
  if (p >= pages) p = 0;
  rpickPage = (uint8_t)p;
  sfxPlay(SFX_TAP);
  return true;
}

static void renderRegionPick(uint8_t mode) {
  bool forGyms = (mode == RPICK_FOR_GYMS);
  uint8_t nreg = rpickRegions(mode);
  uint8_t pages = rpickPageCount(mode);
  if (rpickPage >= pages) rpickPage = 0;
  uint8_t first = (uint8_t)(rpickPage * RPICK_PER_PAGE);
  uiMenuBackdrop();
  char ttl[40];
  if (mode == RPICK_FOR_START) snprintf(ttl, sizeof(ttl), "%s", T(S_CHOOSE_REGION));
  else if (forGyms) snprintf(ttl, sizeof(ttl), "%s", T(S_GYMS));
  else snprintf(ttl, sizeof(ttl), T(S_POKEDEX_FMT), pet.registeredCount(), DEX_COUNT);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(ttl) * 6, 48);
  gfx->print(ttl);

  for (uint8_t row = 0; row < RPICK_PER_PAGE; row++) {
    uint8_t i = (uint8_t)(first + row);
    if (i >= nreg) break;
    int y = RPICK_Y(row);
    // The sprite pack is the gate. A region without it is drawn GREYED with a
    // reason rather than dropped from the list: hiding it would say "this
    // region does not exist" when what we mean is "download its pack".
    bool open = forGyms || regionAvailable(i);
    gfx->fillRoundRect(RPICK_X, y, RPICK_W, RPICK_H, 12, open ? UI_WHITE : UI_BG_DAY);
    gfx->drawRoundRect(RPICK_X, y, RPICK_W, RPICK_H, 12, open ? UI_INK : UI_TRACK);
    const char *nm = forGyms ? TRAINER_SETS[i].region : REGIONS[i].name;
    gfx->setTextColor(open ? UI_INK : UI_TRACK);
    gfx->setTextSize(3);
    gfx->setCursor(RPICK_X + 18, y + 12);
    gfx->print(nm);
    // At first boot there is no subtitle: naming the starter here would give
    // away the next screen, and the counts the other two modes show would all
    // read zero on a new save anyway.
    char sub[28];
    sub[0] = 0;
    if (!open)
      snprintf(sub, sizeof(sub), "%s", T(S_NEED_PACK));
    else if (mode == RPICK_FOR_GYMS)
      snprintf(sub, sizeof(sub), T(S_BADGES_FMT), pet.badgeCountIn(i, gymHard));
    else if (mode == RPICK_FOR_DEX)
      snprintf(sub, sizeof(sub), "%u/%u",
               pet.registeredCountIn(REGIONS[i].lo, REGIONS[i].hi),
               (unsigned)(REGIONS[i].hi - REGIONS[i].lo + 1));
    if (sub[0]) {
      gfx->setTextColor(mode == RPICK_FOR_DEX ? UI_TEXT_MUTED : UI_TRACK);
      gfx->setTextSize(2);
      gfx->setCursor(RPICK_X + RPICK_W - 18 - (int)strlen(sub) * 12, y + 22);
      gfx->print(sub);
    }
  }
  if (forGyms) {
    gfx->fillRoundRect(LANBTN_X, LANBTN_Y, LANBTN_W, LANBTN_H, 11, UI_BG_DAY);
    gfx->drawRoundRect(LANBTN_X, LANBTN_Y, LANBTN_W, LANBTN_H, 11, UI_EDGE);
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(2);
    gfx->setCursor(CX - strlen(T(S_LAN)) * 6, LANBTN_Y + 14);
    gfx->print(T(S_LAN));
  }
  if (pages > 1) {                        // dots: which page of regions this is
    int total = pages * 16 - 8;
    for (uint8_t d = 0; d < pages; d++) {
      int cx = CX - total / 2 + d * 16;
      if (d == rpickPage) gfx->fillCircle(cx, RPICK_DOTS_Y, RPICK_DOT_R, UI_INK);
      else gfx->drawCircle(cx, RPICK_DOTS_Y, RPICK_DOT_R, UI_TRACK);
    }
  }
  if (mode != RPICK_FOR_START) {          // first boot has nowhere to go back to
    gfx->setTextColor(UI_TEXT_MUTED);
    gfx->setTextSize(2);
    gfx->setCursor(CX - strlen(T(S_BACK)) * 6, 392);
    gfx->print(T(S_BACK));
  }
  gfx->flush();
}

// Returns the region tapped, or -1. Takes the mode because the row on screen is
// an offset into the current page, not the region index -- and because a region
// whose sprite pack is missing must not be selectable, which is the whole point
// of the gate. The chooser still SHOWS it, greyed, saying why.
static int regionPickTap(int16_t x, int16_t y, uint8_t mode) {
  if (x < RPICK_X || x > RPICK_X + RPICK_W) return -1;
  uint8_t nreg = rpickRegions(mode);
  for (uint8_t row = 0; row < RPICK_PER_PAGE; row++) {
    uint8_t i = (uint8_t)(rpickPage * RPICK_PER_PAGE + row);
    if (i >= nreg) break;
    if (y >= RPICK_Y(row) && y <= RPICK_Y(row) + RPICK_H) {
      if (mode != RPICK_FOR_GYMS && !regionAvailable(i)) {
        sfxPlay(SFX_DENY);      // locked: say no out loud rather than do nothing
        return -1;
      }
      return i;
    }
  }
  return -1;
}

// ---------- level-up learn prompt ----------
void renderLearn() {
  uiMenuBackdrop();
  uint8_t mv = pet.learnOffer();
  char head[40];
  const char *nm = pet.nick[0] ? pet.nick : DEX_TBL[pet.speciesId].name;
  snprintf(head, sizeof(head), T(S_LEARN_Q), nm);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(1);
  gfx->setCursor(CX - (int)strlen(head) * 3, 48);
  gfx->print(head);
  gfx->setTextColor(DEX_TBL[pet.speciesId].accent);
  gfx->setTextSize(3);
  gfx->setCursor(CX - (int)strlen(MOVE_TBL[mv].name) * 9, 66);
  gfx->print(MOVE_TBL[mv].name);

  for (int i = 0; i < MOVE_SLOTS; i++) drawMoveRow(LEARN_ROW_Y(i), pet.moves[i], false, pet.speciesId);

  gfx->fillRoundRect(70, LEARN_SKIP_Y, 326, 44, 12, UI_TRACK);
  gfx->drawRoundRect(70, LEARN_SKIP_Y, 326, 44, 12, UI_EDGE);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_LEARN_SKIP)) * 6, LEARN_SKIP_Y + 14);
  gfx->print(T(S_LEARN_SKIP));
  gfx->flush();
}

// pagina 2: medallas con etiqueta descriptiva
void renderCardMedals() {
  int got = 0;
  for (int i = 0; i < MED_COUNT; i++)
    if (pet.hasMedal(1 << i)) got++;
  char head[20];
  snprintf(head, sizeof(head), T(S_MEDALS_FMT), got, MED_COUNT);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(head) * 9, 48);
  gfx->print(head);

  for (int i = 0; i < MED_COUNT; i++) {
    int x = 28 + (i % 2) * 206, y = 104 + (i / 2) * 54;
    bool g = pet.hasMedal(1 << i);
    gfx->fillRoundRect(x, y, 196, 44, 10, g ? UI_BAR_OK : UI_TRACK);
    if (g) {  // marca de conseguida
      gfx->fillCircle(x + 22, y + 22, 11, UI_BG_DAY);
      gfx->setTextColor(UI_BAR_OK);
      gfx->setTextSize(2);
      gfx->setCursor(x + 16, y + 13);
      gfx->print("v");
    }
    gfx->setTextColor(g ? UI_BG_DAY : 0x8410);
    gfx->setTextSize(2);
    gfx->setCursor(x + 44, y + 14);
    gfx->print(medalDesc(i));
  }
}

// pagina 3: progreso (nivel, evolucion, descuidos) — saca a la luz mecanicas
// que antes eran invisibles (cuanto falta para subir/evolucionar y por que)
void renderCardProgress() {
  const DexEntry &d = DEX_TBL[pet.speciesId];
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_PROGRESS)) * 9, 44);
  gfx->print(T(S_PROGRESS));

  // nivel grande
  char lv[10];
  snprintf(lv, sizeof(lv), T(S_LVL_FMT), pet.level());
  gfx->setTextSize(5);
  gfx->setCursor(CX - strlen(lv) * 15, 86);
  gfx->print(lv);

  // barra de progreso al siguiente nivel (1 nivel = 60 min de juego)
  uint8_t into = pet.ageMinutes % MINUTES_PER_LEVEL;
  int bx = 93, bw = 280, by = 158, bh = 22;
  gfx->fillRoundRect(bx, by, bw, bh, 6, UI_TRACK);
  int fw = (bw - 4) * into / MINUTES_PER_LEVEL;
  if (fw > 0) gfx->fillRoundRect(bx + 2, by + 2, fw, bh - 4, 5, UI_BAR_OK);
  char nx[26];
  snprintf(nx, sizeof(nx), T(S_NEXT_LVL_FMT), MINUTES_PER_LEVEL - into, pet.level() + 1);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(nx) * 6, by + 32);
  gfx->print(nx);

  // estado de evolucion
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setCursor(CX - strlen(T(S_EVO_LABEL)) * 6, 230);
  gfx->print(T(S_EVO_LABEL));
  char evoBuf[28];
  const char *evo;
  uint16_t evoCol = UI_INK;
  if (d.evolvesTo == 0) {
    evo = T(S_FINAL_FORM);
  } else {
    // The SAME sum canEvolveNow() uses -- including the day owed for retiring
    // the previous creature early. A card that left evoPenalty() out would
    // promise an evolution that then does not happen.
    int needed = d.evolveLevel + pet.careMistakes + pet.evoPenalty();
    if (pet.level() >= needed) {
      if (pet.lowestStat() >= 40) { evo = T(S_EVO_READY); evoCol = UI_BAR_OK; }
      else { evo = T(S_EVO_BLOCKED); evoCol = UI_BAR_BAD; }
    } else {
      snprintf(evoBuf, sizeof(evoBuf), T(S_EVO_IN_FMT), needed - pet.level());
      evo = evoBuf;
    }
  }
  gfx->setTextColor(evoCol);
  gfx->setCursor(CX - strlen(evo) * 6, 256);
  gfx->print(evo);

  // the day inherited from an early retire, said out loud -- otherwise this
  // creature simply evolves late and the player has no way to know why
  if (pet.evoPenalty()) {
    gfx->setTextSize(1);
    gfx->setTextColor(UI_BAR_WARN);
    gfx->setCursor(CX - (int)strlen(T(S_EVO_SLOW)) * 3, 286);
    gfx->print(T(S_EVO_SLOW));
    gfx->setTextSize(2);
  }

  // descuidos (retrasan la evolucion)
  char ms[24];
  snprintf(ms, sizeof(ms), T(S_MISTAKES_FMT), pet.careMistakes);
  gfx->setTextColor(pet.careMistakes > 0 ? UI_BAR_BAD : UI_INK);
  gfx->setCursor(CX - strlen(ms) * 6, 312);
  gfx->print(ms);
}

void renderCard() {
  uiMenuBackdrop();
  if (cardPage == 0) renderCardProfile();
  else if (cardPage == 1) renderCardStats();
  else if (cardPage == 2) renderCardMoves();
  else renderCardProgress();

  // indicador de paginas + ayuda
  for (int i = 0; i < CARD_PAGES; i++) {
    int dx = CX - (CARD_PAGES - 1) * 13 + i * 26;
    if (i == cardPage) gfx->fillCircle(dx, 374, 5, UI_INK);
    else gfx->drawCircle(dx, 374, 4, UI_INK);
  }
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_BACK)) * 6, 398);
  gfx->print(T(S_BACK));
  gfx->flush();
}

// ---------- menu overlay ----------

// Row labels are built fresh each frame because two of them carry live counts.
static void menuRowLabel(int i, char *out, size_t n) {
  static const char *const L[MENU_ROWS] = {"STATS", "POKEDEX", "BATTLE", "PARTY", "SHOP",
                                           "CHESS", "ACTIVITIES", "PAINT", "SETTINGS", "RETIRE", "CLOSE"};
  snprintf(out, n, "%s", L[i]);
}

void drawMenu() {
  // dim the game behind the panel so the overlay reads as modal, and so it is
  // obvious that tapping the darkened area is a way out
  uiDim();
  uiCard(MENU_X, MENU_Y, MENU_W, MENU_H, 22);

  // soft colour families: companion (stats, dex, party), play (battle, chess,
  // activities, paint), things (shop), housekeeping (settings, retire, close)
  static const uint16_t ROWFILL[MENU_ROWS] = {
    C565(196, 222, 246), C565(196, 222, 246), C565(250, 200, 180), C565(196, 222, 246), C565(250, 226, 160),
    C565(204, 232, 196), C565(204, 232, 196), C565(236, 210, 240), C565(232, 222, 206), C565(232, 222, 206),
    UI_SAND };
  for (int i = 0; i < MENU_ROWS; i++) {
    int bx = MENU_BTN_X(i), by = MENU_BTN_Y(i);
    bool dead = (i == 9 && !pet.canRetireNow());   // an egg or a companion
    const uint16_t fill = dead ? UI_PAPER_2 : ROWFILL[i];
    uiButtonFace(bx, by, MENU_BTN_W, MENU_BTN_H, 12, fill);
    char lbl[28];
    menuRowLabel(i, lbl, sizeof(lbl));
    uiButtonLabel(bx, by, MENU_BTN_W, MENU_BTN_H, lbl, fill, 2);
    if (dead) {                                    // greyed: readable, plainly not live
      gfx->setTextColor(UI_EDGE_SOFT);
      gfx->setCursor(bx + MENU_BTN_W / 2 - (int)strlen(lbl) * 6, by + (MENU_BTN_H - 4) / 2 - 7);
      gfx->print(lbl);
    }
  }
}

// ---------- training submenu (5th icon) ----------

// Bars here show progress toward the IV-capped ceiling, not a raw stat: 100%
// means this individual cannot train the stat any higher, which is the whole
// point of trMaxFor() gating training by IV.
static uint8_t trainPct(uint8_t cur, uint8_t cap) {
  return cap ? (uint8_t)((uint16_t)cur * 100 / cap) : 0;
}

void renderTrain() {
  uiMenuBackdrop();                  // drawn fresh: this screen does not sit over the room
  uiCard(TRAIN_X, TRAIN_Y, TRAIN_W, TRAIN_H, 22);
  gfx->drawFastHLine(TRAIN_X + 30, TRAIN_Y + 45, TRAIN_W - 60, UI_TRACK);

  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(T(S_TRAIN)) * 6, TRAIN_Y + 20);
  gfx->print(T(S_TRAIN));

  const char *lbl[3] = { T(S_TR_ATK), T(S_TR_SPE), T(S_TR_DEF) };
  uint8_t cur[3] = { pet.trAtk, pet.trSpe, pet.trDef };
  uint8_t cap[3] = { pet.trMaxAtk(), pet.trMaxSpe(), pet.trMaxDef() };

  for (int i = 0; i < 3; i++) {
    int y = TRAIN_ROW_Y(i);
    bool passive = false;      // every row opens a game now, DEF included
    const uint16_t skillColor[3] = { C565(188, 83, 65), C565(74, 140, 167), C565(91, 142, 106) };
    gfx->fillRoundRect(TRAIN_X + 18, y + 2, TRAIN_W - 36, TRAIN_ROW_H, 12, UI_TRACK);
    gfx->fillRoundRect(TRAIN_X + 18, y, TRAIN_W - 36, TRAIN_ROW_H, 12,
                       passive ? UI_TRACK : lerp565(skillColor[i], UI_WHITE, 7, 8));
    gfx->drawRoundRect(TRAIN_X + 18, y, TRAIN_W - 36, TRAIN_ROW_H, 12, UI_EDGE);
    gfx->fillRoundRect(TRAIN_X + 23, y + 9, 4, TRAIN_ROW_H - 18, 2, skillColor[i]);
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(2);
    gfx->setCursor(TRAIN_X + 32, y + 10);
    gfx->print(lbl[i]);

    uint8_t pct = trainPct(cur[i], cap[i]);
    int bx = TRAIN_X + 32, bw = TRAIN_W - 64, bh = 12, by = y + 34;
    gfx->fillRoundRect(bx, by, bw, bh, 4, UI_TRACK);
    int fw = (bw - 4) * pct / 100;
    if (fw > 0)
      gfx->fillRoundRect(bx + 2, by + 2, fw, bh - 4, 3, pct >= 100 ? UI_BAR_OK : UI_BAR_WARN);
  }

  gfx->setTextColor(UI_INK);
  gfx->setTextSize(1);
  gfx->setCursor(CX - (int)strlen(T(S_TR_DEF_HINT)) * 3, TRAIN_Y + TRAIN_H - 22);
  gfx->print(T(S_TR_DEF_HINT));
  gfx->flush();   // without this the panel never updates and the screen freezes
}

// ---------- chess (kids build) ----------
// You play white, at the bottom, against the board. Tap a piece, then a square.
// The engine is chess.cpp (perft-tested on the PC); this is only the screen.
// A game can only be left with BACK, and BACK asks twice mid-game, so a stray
// touch never throws a game away. Winning pays coins.
#define CH_SQ 40
#define CH_X0 73
#define CH_Y0 78
#define CH_LIGHT C565(240, 217, 181)
#define CH_DARK  C565(181, 136, 99)
#define CH_LAST  C565(205, 210, 106)
#define CH_PICK  C565(130, 190, 90)

static void chessButton(int x, int y, int w, int h, const char *label, uint16_t fill) {
  if (fill == UI_TRACK) fill = UI_SAND;                  // the neutral BACK/undo colour
  uiButton(x, y, w, h, label, fill);
}
#define CH_BACK_X 183
#define CH_BACK_Y 424
#define CH_BACK_W 100
#define CH_BACK_H 32

// A chess piece as a flat silhouette in colour c, centred on (cx, cy), about 34 px tall.
// t is CH_P..CH_K. Drawn five times (an outline made of four 1 px offsets, then the fill).
static void chessGlyph(int cx, int cy, int t, uint16_t c, uint16_t det, bool detail) {
  gfx->fillRoundRect(cx - 12, cy + 10, 24, 6, 2, c);                 // base
  switch (t) {
    case CH_P:
      gfx->fillCircle(cx, cy - 7, 6, c);
      gfx->fillTriangle(cx - 9, cy + 10, cx + 9, cy + 10, cx, cy - 3, c);
      gfx->fillRect(cx - 6, cy + 3, 12, 3, c);
      break;
    case CH_R:
      gfx->fillRect(cx - 9, cy - 13, 18, 5, c);
      gfx->fillRect(cx - 9, cy - 17, 4, 5, c); gfx->fillRect(cx - 2, cy - 17, 4, 5, c); gfx->fillRect(cx + 5, cy - 17, 4, 5, c);
      gfx->fillRect(cx - 6, cy - 9, 12, 13, c);
      gfx->fillRect(cx - 9, cy + 3, 18, 7, c);
      break;
    case CH_N:
      gfx->fillTriangle(cx - 10, cy + 10, cx + 10, cy + 10, cx + 4, cy - 12, c);
      gfx->fillTriangle(cx + 4, cy - 12, cx - 11, cy - 1, cx - 1, cy + 3, c);
      gfx->fillTriangle(cx + 1, cy - 12, cx + 5, cy - 18, cx + 7, cy - 10, c);
      if (detail) gfx->fillCircle(cx - 1, cy - 6, 2, det);
      break;
    case CH_B:
      gfx->fillTriangle(cx - 9, cy + 10, cx + 9, cy + 10, cx, cy - 4, c);
      gfx->fillCircle(cx, cy - 8, 6, c);
      gfx->fillCircle(cx, cy - 16, 2, c);
      gfx->fillRect(cx - 7, cy + 2, 14, 3, c);
      if (detail) gfx->drawLine(cx + 1, cy - 13, cx + 4, cy - 8, det);
      break;
    case CH_Q:
      gfx->fillTriangle(cx - 10, cy - 12, cx + 10, cy - 12, cx, cy - 1, c);
      for (int i = -2; i <= 2; i++) gfx->fillCircle(cx + i * 5, cy - 14, 2, c);
      gfx->fillTriangle(cx - 9, cy + 10, cx + 9, cy + 10, cx, cy - 4, c);
      gfx->fillRect(cx - 7, cy + 2, 14, 3, c);
      break;
    case CH_K:
      gfx->fillCircle(cx, cy - 5, 6, c);
      gfx->fillRect(cx - 1, cy - 19, 3, 9, c); gfx->fillRect(cx - 4, cy - 16, 9, 3, c);
      gfx->fillTriangle(cx - 10, cy + 10, cx + 10, cy + 10, cx, cy - 3, c);
      gfx->fillRect(cx - 7, cy + 2, 14, 3, c);
      break;
  }
}
static void chessPiece(int cx, int cy, int t, bool white) {
  uint16_t fill = white ? C565(255, 247, 223) : C565(35, 43, 48);
  uint16_t line = white ? UI_INK : C565(229, 214, 181);
  static const int8_t OFF[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, 1}, {-1, 1}, {1, -1}};
  for (int i = 0; i < 8; i++) chessGlyph(cx + OFF[i][0], cy + OFF[i][1], t, line, line, false);
  chessGlyph(cx, cy, t, fill, line, true);
}

// The confirmation controls fit below the board on the round display.
static constexpr int CH_CONFIRM_Y = CH_Y0 + 8 * CH_SQ + 4;
static constexpr int CH_CONFIRM_H = 34;
static constexpr int CH_CONFIRM_W = 106;
static constexpr int CH_CANCEL_X = CX - 113;
static constexpr int CH_MOVE_X = CX + 7;

void renderChess() {
  uiMenuBackdrop();
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  if (chessState == 0) {
    gfx->setCursor(CX - 30, 60);
    gfx->print("CHESS");
    gfx->setTextSize(1);
    gfx->setCursor(CX - 66, 92);
    gfx->print("you play white. pick a level");
    chessButton(CX - 90, 120, 180, 52, "EASY", UI_BAR_OK);
    chessButton(CX - 90, 184, 180, 52, "MEDIUM", UI_BAR_WARN);
    chessButton(CX - 90, 248, 180, 52, "HARD", UI_BAR_BAD);
    chessButton(CH_BACK_X, 340, CH_BACK_W, 44, "BACK", UI_TRACK);
    gfx->flush();
    return;
  }
  // Show the resulting position without changing the live game.
  const bool previewing = chessPendingTo >= 0;
  Chess preview = chessG;
  if (previewing) preview.play(chessSel, chessPendingTo, CH_Q);
  const Chess &shown = previewing ? preview : chessG;
  ChessMove mv[64];
  int nmv = (!previewing && chessSel >= 0) ? chessG.movesFrom(chessSel, mv) : 0;
  bool checked = chessG.inCheck(chessG.whiteToMove);
  constexpr int side = 8 * CH_SQ;
  gfx->drawRect(CH_X0 - 2, CH_Y0 - 2, side + 4, side + 4, UI_INK);
  for (int r = 0; r < 8; r++) {
    for (int f = 0; f < 8; f++) {
      int s = r * 8 + f, x = CH_X0 + f * CH_SQ, y = CH_Y0 + (7 - r) * CH_SQ;
      uint16_t col = ((r + f) & 1) ? CH_LIGHT : CH_DARK;
      if (chessG.hasLast && (s == chessG.last.from || s == chessG.last.to)) col = CH_LAST;
      if (s == chessSel) col = CH_PICK;
      if (s == chessPendingTo) col = UI_BAR_OK;
      gfx->fillRect(x, y, CH_SQ, CH_SQ, col);
      gfx->drawFastHLine(x, y, CH_SQ, lerp565(col, UI_WHITE, 1, 5));
      gfx->drawFastHLine(x, y + CH_SQ - 1, CH_SQ, lerp565(col, UI_INK, 1, 5));
      int8_t p = shown.b[s];
      if (s == chessPendingTo) {
        gfx->drawRect(x, y, CH_SQ, CH_SQ, UI_INK);
        gfx->drawRect(x + 1, y + 1, CH_SQ - 2, CH_SQ - 2, UI_WHITE);
      }
      if (!previewing && checked && p == (chessG.whiteToMove ? CH_K : -CH_K)) gfx->drawRect(x + 1, y + 1, CH_SQ - 2, CH_SQ - 2, UI_BAR_BAD);
      if (p) {
        chessPiece(x + 20, y + 20, p > 0 ? p : -p, p > 0);
      }
    }
  }
  for (int i = 0; i < nmv; i++) {     // where the chosen piece can go
    int x = CH_X0 + (mv[i].to % 8) * CH_SQ, y = CH_Y0 + (7 - mv[i].to / 8) * CH_SQ;
    gfx->drawCircle(x + 20, y + 20, 7, UI_INK);
    if (!shown.b[mv[i].to]) gfx->fillCircle(x + 20, y + 20, 5, CH_PICK);
  }
  // header and status
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  const char *lv = chessLevel == 1 ? "EASY" : chessLevel == 2 ? "MEDIUM" : "HARD";
  char b[40];
  snprintf(b, sizeof(b), "CHESS - %s", lv);
  gfx->setCursor(CX - (int)strlen(b) * 6, 36);
  gfx->print(b);
  if (chessState == 1) {
    snprintf(b, sizeof(b), "%s", chessAiDue ? "thinking..." : (checked ? "CHECK! your move" : "your move"));
  } else if (chessRes == CHR_WHITE_WINS) snprintf(b, sizeof(b), "YOU WIN! +%u coins", chessEarned);
  else if (chessRes == CHR_BLACK_WINS) snprintf(b, sizeof(b), "I won! +%u coins", chessEarned);
  else snprintf(b, sizeof(b), "a draw! +%u coins", chessEarned);
  if (previewing) {
    chessButton(CH_CANCEL_X, CH_CONFIRM_Y, CH_CONFIRM_W, CH_CONFIRM_H, "CANCEL", UI_TRACK);
    chessButton(CH_MOVE_X, CH_CONFIRM_Y, CH_CONFIRM_W, CH_CONFIRM_H, "MOVE", UI_BAR_OK);
  } else {
    gfx->setCursor(CX - (int)strlen(b) * 6, 402);
    gfx->print(b);
    bool sure = chessState == 1 && millis() < chessQuitUntil;
    chessButton(CH_BACK_X, CH_BACK_Y, CH_BACK_W, CH_BACK_H, sure ? "SURE?" : "BACK", sure ? UI_BAR_BAD : UI_TRACK);
  }
  gfx->flush();
}

static void chessFinish() {
  chessRes = chessG.status();
  if (chessRes == CHR_PLAYING) return;
  chessState = 2;
  chessAiDue = false;
  chessSel = -1;
  chessEarned = (chessRes == CHR_WHITE_WINS) ? chessLevel * 10 : (chessRes == CHR_BLACK_WINS) ? 2 : 5;
  pet.earnCoins(chessEarned);
  sfxPlay(chessRes == CHR_WHITE_WINS ? SFX_VICTORY : chessRes == CHR_BLACK_WINS ? SFX_SAD : SFX_TAP);
}

void chessAiStep(uint32_t now) {
  if (!chessOpen || !chessAiDue || now < chessAiAt) return;
  chessAiDue = false;
  ChessMove m = chessG.aiMove(chessLevel, now);
  bool cap = chessG.b[m.to] != 0;
  chessG.apply(m);
  sfxPlay(cap ? SFX_HIT : SFX_TAP);
  chessFinish();
}

void chessTap(int16_t x, int16_t y) {
  if (chessPendingTo >= 0) {
    if (y < CH_CONFIRM_Y || y >= CH_CONFIRM_Y + CH_CONFIRM_H) return;
    if (x >= CH_CANCEL_X && x < CH_CANCEL_X + CH_CONFIRM_W) {
      chessPendingTo = -1;  // Keep the piece selected for another try.
      sfxPlay(SFX_TAP);
    } else if (x >= CH_MOVE_X && x < CH_MOVE_X + CH_CONFIRM_W) {
      const int to = chessPendingTo;
      chessPendingTo = -1;
      if (!chessG.play(chessSel, to, CH_Q)) {
        sfxPlay(SFX_DENY);
        return;
      }
      chessSel = -1;
      sfxPlay(SFX_TAP);
      chessFinish();
      if (chessState == 1) { chessAiDue = true; chessAiAt = millis() + 250; }
    }
    return;
  }
  bool onBack = (x >= CH_BACK_X - 10 && x <= CH_BACK_X + CH_BACK_W + 10 && y >= (chessState == 0 ? 340 : CH_BACK_Y) - 6 &&
                 y <= (chessState == 0 ? 384 : CH_BACK_Y + CH_BACK_H + 8));
  if (chessState == 0) {
    if (onBack) { sfxPlay(SFX_TAP); chessOpen = false; return; }
    for (int i = 0; i < 3; i++) {
      int by = 120 + i * 64;
      if (x >= CX - 90 && x <= CX + 90 && y >= by && y <= by + 52) {
        chessLevel = (uint8_t)(i + 1);
        chessG.reset();
        chessState = 1; chessSel = -1; chessPendingTo = -1; chessAiDue = false; chessQuitUntil = 0;
        sfxPlay(SFX_TAP);
        return;
      }
    }
    return;
  }
  if (onBack) {
    if (chessState == 2 || millis() < chessQuitUntil) { sfxPlay(SFX_TAP); chessOpen = false; return; }
    chessQuitUntil = millis() + 3000;       // mid-game: asks once more
    sfxPlay(SFX_TAP);
    return;
  }
  if (chessState == 2) {                    // tap the board after a game for a new one
    sfxPlay(SFX_TAP);
    chessState = 0;
    return;
  }
  if (chessAiDue) return;                   // the board is thinking
  chessQuitUntil = 0;
  int f = (x - CH_X0) / CH_SQ, rr = (y - CH_Y0) / CH_SQ;
  if (x < CH_X0 || y < CH_Y0 || f < 0 || f > 7 || rr < 0 || rr > 7) { chessSel = -1; return; }
  int s = (7 - rr) * 8 + f;
  if (chessG.b[s] > 0) {                    // one of your pieces: pick it up (or put it back)
    chessSel = (chessSel == s) ? -1 : (int8_t)s;
    sfxPlay(SFX_TAP);
    return;
  }
  if (chessSel >= 0) {
    ChessMove moves[64];
    const int count = chessG.movesFrom(chessSel, moves);
    for (int i = 0; i < count; ++i) {
      if (moves[i].to == s) {
        chessPendingTo = s;
        sfxPlay(SFX_TAP);
        return;
      }
    }
  }
  if (chessSel >= 0) sfxPlay(SFX_DENY);     // not a legal square for that piece
  chessSel = -1;
}

// ---------- activities: fishing and treasure (kids build) ----------
// Two little games that pay coins, up to a daily cap (Pet::earnActivity). Both
// are one-finger: fishing is a reaction test, treasure is a pick of three.
static uint32_t actDayNow() { uint32_t e = rtcEpoch(); return e ? e / 86400 : pet.actDay; }

static void actPay(uint8_t want) {
  uint8_t got = pet.earnActivity(want, actDayNow());
  if (got == want && got) snprintf(actMsg, sizeof(actMsg), got == 1 ? "+1 coin!" : "+%u coins!", got);
  else if (got) snprintf(actMsg, sizeof(actMsg), "+%u coins (daily limit)", got);
  else if (want) snprintf(actMsg, sizeof(actMsg), "daily limit - back tomorrow");
  else snprintf(actMsg, sizeof(actMsg), "nothing this time");
}

static void exploreStep(uint32_t now);
void actStep(uint32_t now) {
  if (actOpen && actState == 4) { exploreStep(now); return; }
  if (!actOpen || actState != 1) return;
  if (fishPhase == 1 && now >= fishBiteAt) { fishPhase = 2; fishAt = now; sfxPlay(SFX_STATUS); }
  else if (fishPhase == 2 && now - fishAt > 1000) { fishPhase = 4; snprintf(actMsg, sizeof(actMsg), "it got away..."); sfxPlay(SFX_SAD); }
}

// ---- the fishing scene: your creature on a little dock, rod out over the water ----
static void fishDraw(int x, int y, bool faceLeft) {          // a small orange fish
  int d = faceLeft ? -1 : 1;
  gfx->fillRoundRect(x - 13, y - 7, 26, 14, 7, 0xFD20);
  gfx->fillTriangle(x - d * 11, y, x - d * 22, y - 8, x - d * 22, y + 8, 0xFD20);
  gfx->fillCircle(x + d * 7, y - 2, 2, 0x0000);
  gfx->drawRoundRect(x - 13, y - 7, 26, 14, 7, 0xA2A0);
}
static void fishLine(int x0, int y0, int x1, int y1, int sag) {   // a drooping fishing line
  int px = x0, py = y0;
  for (int i = 1; i <= 10; i++) {
    int x = x0 + (x1 - x0) * i / 10;
    int y = y0 + (y1 - y0) * i / 10 + sag * (i * (10 - i)) / 25;
    gfx->drawLine(px, py, x, y, 0xFFFF);
    px = x; py = y;
  }
}
static void drawFishingRipple(int x, int y, int radius, uint16_t color) {
  // Flatten the ring to follow the perspective of the lake surface.
  int height = radius / 4;
  gfx->drawLine(x - radius, y, x - radius * 2 / 3, y - height, color);
  gfx->drawFastHLine(x - radius * 2 / 3, y - height, radius * 4 / 3 + 1, color);
  gfx->drawLine(x + radius * 2 / 3, y - height, x + radius, y, color);
  gfx->drawLine(x - radius, y, x - radius * 2 / 3, y + height, color);
  gfx->drawFastHLine(x - radius * 2 / 3, y + height, radius * 4 / 3 + 1, color);
  gfx->drawLine(x + radius * 2 / 3, y + height, x + radius, y, color);
}

static void drawFishScene() {
  const int L = 40, T = 108;
  const int WATER_Y = 262;
  uint32_t now = millis();
  drawIndexedBackdrop(L, T, FISH_ART_W, FISH_ART_H, FISH_ART_PIXELS, FISH_ART_PALETTE);
  gfx->drawRect(L, T, FISH_ART_W * 2, FISH_ART_H * 2, UI_INK);

  int petX = L + 80, ground = WATER_Y - 2;                                    // your creature
  if (prem.loaded && !pet.isEgg()) {                                           // premium: it watches, perks up, cheers
    uint8_t a = premium::A_IDLE; uint32_t t = now; bool loop = true;
    if (fishPhase == 2) a = premium::A_LOOK;
    else if (fishPhase == 3 && now - fishAt < 1800) { a = premium::A_HAPPY; t = now - fishAt; loop = false; }
    else if (fishPhase == 4 && now - fishAt < 1400) { a = premium::A_NOD; t = now - fishAt; loop = false; }
    prem.setNight(false);
    premDraw(a, t, loop, true, petX, ground + 4);
  } else if (pmd.loaded) drawPmdAct(PMD_IDLE, petX, ground, now, true, false, 3);
  else if (mon.loaded) {
    int sc = (mon.h * 2 > 130) ? 1 : 2, w = mon.w * sc, h = mon.h * sc;
    uint16_t fm = mon.frameMs ? mon.frameMs : 100, fi = (now / fm) % mon.frames;
    const uint8_t *fr = mon.data + (uint32_t)fi * mon.w * mon.h;
    int px = petX - w / 2, py = ground - h;
    for (int r = 0; r < mon.h; r++)
      for (int c = 0; c < mon.w; c++) {
        uint8_t idx = fr[r * mon.w + c];
        if (idx != 0xFF) gfx->fillRect(px + c * sc, py + r * sc, sc, sc, mon.pal[idx]);
      }
  } else {
    gfx->fillCircle(petX, ground - 36, 34, C565(240, 190, 90));              // no art on the card: a stand-in
    gfx->fillCircle(petX + 12, ground - 44, 3, 0x0000);
  }

  int handX = petX + 34, handY = ground - 52;                                 // the rod
  int tipX = handX + 64, tipY = handY - 58;
  gfx->drawLine(handX, handY, tipX, tipY, C565(120, 80, 40));
  gfx->drawLine(handX, handY + 1, tipX, tipY + 1, C565(120, 80, 40));
  gfx->drawLine(handX + 1, handY, tipX + 1, tipY, C565(120, 80, 40));

  int bx = L + 270, by = WATER_Y + 18;                                        // bobber spot on the water
  if (fishPhase == 0) {                                                       // line reeled in
    gfx->drawLine(tipX, tipY, tipX, tipY + 38, 0xFFFF);
    gfx->fillCircle(tipX, tipY + 44, 6, 0xF800); gfx->fillCircle(tipX, tipY + 41, 3, 0xFFFF);
  } else if (fishPhase == 1 || fishPhase == 2 || fishPhase == 4) {
    int dip = (fishPhase == 2) ? 12 : (((now / 450) & 1) ? 1 : 0);
    if (fishPhase == 4) dip = -4;
    fishLine(tipX, tipY, bx, by - 6 + dip, fishPhase == 4 ? 14 : 6);
    drawFishingRipple(bx, by + 5, 14 + (int)((now / 90) % 8), C565(171, 208, 212));
    if (fishPhase == 2) {
      drawFishingRipple(bx, by + 6, 26 + (int)((now / 60) % 6), UI_WHITE);
      for (int i = 0; i < 5; i++) gfx->fillCircle(bx - 20 + i * 10, by - 14 - (int)((now / 40 + i * 7) % 16), 2, 0xFFFF);
      gfx->fillCircle(petX + 2, ground - 105, 18, C565(106, 33, 28));
      gfx->setTextSize(3);
      gfx->setTextColor(UI_WHITE);
      gfx->setCursor(petX - 6, ground - 117);
      gfx->print("!");
    }
    gfx->fillCircle(bx, by + dip, 7, 0xF800); gfx->fillCircle(bx, by - 3 + dip, 4, 0xFFFF);
  } else {                                                                    // phase 3: it jumps and is caught
    uint32_t t = now - fishAt; if (t > 700) t = 700;
    float u = t / 700.0f;
    int fx = bx + (int)((tipX - bx) * u), fy = by - (int)(sinf(3.14159f * u) * 80) - (int)((by - tipY - 40) * u);
    fishLine(tipX, tipY, fx, fy - 8, 3);
    fishDraw(fx, fy, true);
  }
}

// ---- treasure chests ----
static void drawChest(int x, int y, bool open, bool chosen, uint8_t coins) {   // 100 x 90 box
  uint16_t wood = C565(150, 100, 50), dark = C565(100, 62, 28), gold = 0xFEA0;
  gfx->fillRoundRect(x + 2, y + 75, 96, 15, 7, C565(51, 34, 25));
  if (chosen) {
    gfx->drawRoundRect(x, y - 8, 100, 100, 10, gold);
    gfx->drawRoundRect(x - 2, y - 10, 104, 104, 12, gold);
  }
  gfx->fillRoundRect(x + 4, y + 36, 92, 48, 6, wood);                            // body
  gfx->fillRoundRect(x + 9, y + 39, 82, 13, 4, C565(172, 111, 57));
  gfx->fillRoundRect(x + 9, y + 72, 82, 8, 4, C565(119, 72, 43));
  gfx->fillRect(x + 4, y + 52, 92, 3, dark);
  gfx->drawRoundRect(x + 4, y + 36, 92, 48, 6, UI_EDGE);
  // Decorative grain and highlights, within the existing chest footprint.
  for (int k = 0; k < 3; ++k) gfx->drawFastHLine(x + 31, y + 57 + 8*k, 38, dark);
  gfx->fillRect(x + 20, y + 36, 8, 48, gold); gfx->fillRect(x + 72, y + 36, 8, 48, gold);   // straps
  gfx->fillRect(x + 21, y + 40, 2, 40, C565(255, 239, 178));
  gfx->fillRect(x + 73, y + 40, 2, 40, C565(255, 239, 178));
  if (!open) {
    gfx->fillRoundRect(x + 4, y + 16, 92, 26, 12, wood);                           // lid, shut
    gfx->fillRoundRect(x + 10, y + 19, 80, 10, 5, C565(187, 123, 66));
    gfx->drawRoundRect(x + 4, y + 16, 92, 26, 12, UI_EDGE);
    gfx->fillRect(x + 20, y + 18, 8, 22, gold); gfx->fillRect(x + 72, y + 18, 8, 22, gold);
    gfx->fillRoundRect(x + 42, y + 34, 16, 16, 3, gold);                           // lock
    // Pokeball-inspired clasp: original geometric emblem, not a new creature.
    gfx->fillCircle(x + 50, y + 40, 8, UI_WHITE);
    gfx->fillRoundRect(x + 43, y + 33, 14, 7, 3, C565(188, 54, 48));
    gfx->drawCircle(x + 50, y + 40, 8, UI_INK);
    gfx->drawFastHLine(x + 43, y + 40, 15, UI_INK);
    gfx->fillCircle(x + 50, y + 40, 3, UI_WHITE);
    gfx->drawCircle(x + 50, y + 40, 3, UI_INK);
  } else {
    gfx->fillRoundRect(x + 8, y + 30, 84, 12, 4, 0x2104);                          // the dark inside
    gfx->fillRoundRect(x + 4, y - 4, 92, 22, 10, wood);                            // lid, tipped back
    gfx->drawRoundRect(x + 4, y - 4, 92, 22, 10, UI_EDGE);
    gfx->fillRect(x + 20, y - 2, 8, 18, gold); gfx->fillRect(x + 72, y - 2, 8, 18, gold);
    for (int i = 0; i < 6 && i < coins; i++) {                            // a heap of coins
      gfx->fillCircle(x + 26 + i * 10, y + 30 - (i % 2) * 5, 6, gold);
      gfx->drawCircle(x + 26 + i * 10, y + 30 - (i % 2) * 5, 6, 0xC480);
    }
  }
}

// ---- penalty kicks ----
static void drawPenaltyScene() {
  const int L = 40, T = 100, W = 386, H = 236;
  uint32_t now = millis();
  gfx->fillRoundRect(L, T, W, H, 14, C565(70, 160, 80));                           // the pitch
  for (int i = 0; i < 6; i++) if (i & 1) gfx->fillRect(L + 4, T + 20 + i * 34, W - 8, 34, C565(60, 148, 72));   // mowing stripes
  gfx->drawRoundRect(L, T, W, H, 14, UI_EDGE);
  int gl = CX - 111, gt = T + 14, gw = 222, gh = 86;                               // goal and net
  gfx->fillRect(gl, gt, gw, gh, C565(40, 95, 50));
  for (int i = 0; i <= gw; i += 12) gfx->drawFastVLine(gl + i, gt, gh, C565(120, 170, 120));
  for (int j = 0; j <= gh; j += 12) gfx->drawFastHLine(gl, gt + j, gw, C565(120, 170, 120));
  gfx->fillRect(gl - 4, gt - 4, gw + 8, 5, 0xFFFF); gfx->fillRect(gl - 4, gt - 4, 5, gh + 4, 0xFFFF); gfx->fillRect(gl + gw - 1, gt - 4, 5, gh + 4, 0xFFFF);
  gfx->drawRect(gl - 30, gt + gh, gw + 60, 60, 0xFFFF);                             // the box
  gfx->fillCircle(CX, T + 196, 3, 0xFFFF);                                           // the penalty spot
  int kx = CX, ky = gt + gh - 22;                                                    // the keeper
  if (penPhase == 1) kx = CX - 74 + penGoalie * 74;
  else kx = CX + (int)(sinf(now / 260.0f) * 10);                                     // shuffles while waiting
  int lean = (penPhase == 1) ? (penGoalie - 1) * 10 : 0;
  gfx->fillRoundRect(kx - 9 + lean, ky - 14, 18, 30, 5, 0xFD20);                     // body
  gfx->fillCircle(kx + lean, ky - 22, 8, C565(240, 200, 160));                       // head
  gfx->fillRect(kx - 9 + lean, ky + 14, 7, 12, C565(30, 30, 90)); gfx->fillRect(kx + 2 + lean, ky + 14, 7, 12, C565(30, 30, 90));
  int ay = (penPhase == 1) ? ky - 24 : ky - 4;                                       // arms up when diving
  gfx->fillRect(kx - 24 + lean, ay, 15, 6, 0xFD20); gfx->fillRect(kx + 9 + lean, ay, 15, 6, 0xFD20);
  gfx->fillCircle(kx - 26 + lean, ay + 3, 5, 0xFFFF); gfx->fillCircle(kx + 26 + lean, ay + 3, 5, 0xFFFF);   // gloves
  int bx = CX, by = T + 186;                                                         // the ball
  if (penPhase == 1) { bx = CX - 74 + penZone * 74; by = gt + gh - 40; }
  gfx->fillCircle(bx, by, 9, 0xFFFF); gfx->drawCircle(bx, by, 9, 0x2104); gfx->fillCircle(bx, by, 3, 0x2104);
  if (penPhase == 0 && penShots < 5) {                                                // aiming crosshair sweeping the goal
    uint32_t t = now % 1400;
    int pos = t < 700 ? (int)t : (int)(1400 - t);
    penKickX = (int16_t)(CX - 100 + pos * 200 / 700);
    gfx->drawCircle(penKickX, gt + 40, 10, 0xF800); gfx->drawCircle(penKickX, gt + 40, 5, 0xF800);
    gfx->drawFastHLine(penKickX - 14, gt + 40, 28, 0xF800); gfx->drawFastVLine(penKickX, gt + 26, 28, 0xF800);
  }
  for (int i = 0; i < 5; i++) {                                                       // five score pips
    uint16_t c = i < penShots ? (penRes[i] ? UI_GREEN : UI_RED) : C565(200, 200, 200);
    gfx->fillCircle(CX - 48 + i * 24, T + H - 14, 8, c); gfx->drawCircle(CX - 48 + i * 24, T + H - 14, 8, UI_EDGE);
  }
  // A8: the companion takes the kicks -- ready while you aim, kicks on the
  // shot, cheers a goal, flinches at a save, celebrates a good round
  {
    const uint32_t since = now - penShotAt;
    uint8_t act = premium::A_READY; uint32_t t = now; bool loop = true;
    if (penShotAt && since < 520) { act = premium::A_ATTACK; t = since; loop = false; }
    else if (penPhase == 1 && penShots > 0) {
      act = penRes[penShots - 1] ? premium::A_VICTORY : premium::A_HURT; t = since - 520; loop = act == premium::A_VICTORY;
    } else if (penShots >= 5 && penGoals >= 3) act = premium::A_VICTORY;
    uiShadow(CX - 110, T + 216, 34, 6, 7);
    drawTrainBuddy(act, t, loop, CX - 110, T + 216);
  }
}

// ---- exploration (activities row 1): a short trip through one of the biomes ----
// Decisions live in explore.h; this is the scene, the companion's little walk
// and reactions, and the taps. Rewards use what already exists: coins within
// the daily cap, the battle bag, berries, joy and bond.
explore::Trip expTrip;
uint8_t expPhase = 0;                 // 0 choose where, 1 on the trip, 2 a wild Pokemon is here
uint8_t expDest[3] = { 0, 1, 2 };
uint32_t expTrips = 0;
uint32_t expAt = 0;                   // start of the current walk / reaction
int16_t expX = 110, expFromX = 110, expToX = 110;
int8_t expSpot = -1;                  // the spot being walked to / just revealed
bool expWalking = false;
uint8_t expReact = premium::A_IDLE;   // the premium clip of the current reaction
int16_t expWildDex = -1;
PmdMon expWild;
char expMsg[40] = "";
static const int16_t EXP_SX[explore::SPOTS] = { 228, 310, 390 };
// where spot i stands on this trip (A8: each trip shifts them a little)
static int expSX(uint8_t i) { return EXP_SX[i] + expTrip.jitter(i); }
static bool exploreNight() { const int h = sceneHour(); return h < 6 || h >= 20; }
static const int EXP_GROUND = 246;

bool startWildBattleWith(int16_t dex) {
  if (pet.isEgg() || pet.ceremony != CER_NONE || dex < 1 || dex > DEX_COUNT) return false;
  int16_t level = (int16_t)pet.level() + (int16_t)random(6) - 3;
  if (level < 1) level = 1;
  if (level > 100) level = 100;
  startBattle(dex, (uint8_t)level);
  if (!battleOpen) return false;
  btlRegion = gymRegion;
  btlSay(T(S_WILD_APPEARED_FMT), btlFoe.name);
  favouriteCheer(gifts::FAV_BATTLE, nullptr, 0);   // a confident companion loves a good battle
  return true;
}

// a wild species that lives in this biome, can hatch and can be drawn on this card
static int16_t exploreWildSpecies(uint8_t biome, uint32_t roll) {
  uint16_t n = 0;
  for (int16_t d = 1; d <= DEX_COUNT; d++)
    if (DEX_TBL[d].biome == biome && DEX_TBL[d].rarity >= R_COMUN && DEX_TBL[d].rarity <= R_RARO &&
        speciesHasArt(d) && regionAvailable(regionOfDex(d))) n++;
  if (!n) return -1;
  uint16_t k = (uint16_t)(roll % n);
  for (int16_t d = 1; d <= DEX_COUNT; d++)
    if (DEX_TBL[d].biome == biome && DEX_TBL[d].rarity >= R_COMUN && DEX_TBL[d].rarity <= R_RARO &&
        speciesHasArt(d) && regionAvailable(regionOfDex(d)) && !k--) return d;
  return -1;
}

// The walking tune plays while out on a trip, and only then: it stops when the
// trip ends, when a wild battle takes over (its own music), and when the panel
// is off or nearly dark, so it never runs the speaker on an unattended device.
bool expMusicOn = false;
void exploreMusicSync() {
  const bool want = actOpen && actState == 4 && (expPhase == 1 || expPhase == 2) &&
                    !battleOpen && !screenOff && dimStage < 2;
  if (want == expMusicOn) {
    // a discovery jingle plays over the walk; the walk resumes when it ends
    if (want && audioMusicNow() == MUS_NONE) audioMusic(MUS_EXPLORE);
    return;
  }
  expMusicOn = want;
  if (want) audioMusic(MUS_EXPLORE);
  else if (!battleOpen) audioMusic(MUS_NONE);
}

// A8 music director, once per loop. Most of the time the room is quiet on
// purpose; music belongs to an activity and stops with it:
//   exploration  -> its walking tune (exploreMusicSync)
//   mini-games   -> "Ready, Set, Bounce" while a game is open
//   home/evening -> play once (greeting, bedtime) and never to a dark screen
//   battles, evolution, gifts, rare finds -> started where they happen
bool gameMusicOn = false;
void musicSync() {
  exploreMusicSync();
  const bool wantGame = (gameOpen || sackOpen || spdOpen || (actOpen && actState == 3)) &&
                        !battleOpen && !screenOff && dimStage < 2;
  if (wantGame != gameMusicOn) {
    gameMusicOn = wantGame;
    if (wantGame) audioMusic(MUS_GAME);
    else if (audioMusicNow() == MUS_GAME) audioMusic(MUS_NONE);
  }
  const uint8_t m = audioMusicNow();
  if ((screenOff || dimStage >= 2) && (m == MUS_HOME || m == MUS_EVENING || m == MUS_GIFT)) audioMusic(MUS_NONE);
}

// The daytime home tune, once, when the companion greets you after time apart
// (at most once an hour, never at night or to a sleeping pet).
void homeTuneOnGreeting() {
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (last && now - last < 3600000UL) return;
  const int h = sceneHour();
  if (pet.sleeping || h < 7 || h >= 20 || audioMusicNow() != MUS_NONE) return;
  last = now;
  audioMusic(MUS_HOME);
}

static void exploreLeave() {
  expWild.unload(); expWildDex = -1; expPhase = 0; expSpot = -1; expWalking = false; expMsg[0] = 0;
}

static void exploreBegin(uint8_t biome) {
  expTrips++;
  expTrip.begin(biome, explore::mix32(actDayNow() * 977u + expTrips * 131u + (uint32_t)millis()));
  expPhase = 1; expX = expFromX = expToX = 110; expSpot = -1; expWalking = false;
  expReact = premium::A_IDLE; expMsg[0] = 0;
  if (!pet.isEgg()) snprintf(expMsg, sizeof(expMsg), "where should we look?");
  favouriteCheer(gifts::FAV_EXPLORE, expMsg, sizeof(expMsg));
}

static const char *const EXP_ITEM_NAME[BI_COUNT] = { "a POTION!", "a SUPER POTION!", "a FULL HEAL!" };

// arrived at spot i: decide and pay what it holds
static void exploreReveal(uint8_t i, uint32_t now) {
  const uint8_t f = expTrip.visit(i);
  const uint32_t r = expTrip.roll(i, 5);
  expAt = now;
  switch (f) {
    case explore::F_BERRY:
      if (pet.fullness < 95 && !pet.sleeping) { pet.feedBerry((uint8_t)(r % 4)); snprintf(expMsg, sizeof(expMsg), "berries! yum!"); }
      else { pet.cheer(explore::BERRY_FULL_JOY, 0); snprintf(expMsg, sizeof(expMsg), "berries! (too full to eat)"); }
      expReact = premium::A_EAT; sfxPlay(SFX_EAT); break;
    case explore::F_COINS:
      actPay(explore::coinsFor(r)); snprintf(expMsg, sizeof(expMsg), "%s", actMsg);
      expReact = premium::A_HAPPY; sfxPlay(SFX_COIN); break;
    case explore::F_ITEM: {
      const uint8_t it = explore::itemFor(r);
      if (pet.findBattleItem(it)) snprintf(expMsg, sizeof(expMsg), "found %s", EXP_ITEM_NAME[it]);
      else { actPay(explore::coinsFor(r)); snprintf(expMsg, sizeof(expMsg), "%s", actMsg); }
      expReact = premium::A_HAPPY; sfxPlay(SFX_MEDAL); break;
    }
    case explore::F_WILD: {
      expWildDex = exploreWildSpecies(expTrip.biome, r);
      if (expWildDex > 0 && expWild.load(expWildDex, false)) {
        expPhase = 2; snprintf(expMsg, sizeof(expMsg), "a wild %s!", DEX_TBL[expWildDex].name);
        expReact = premium::A_LOOK; sfxPlay(SFX_STATUS);
      } else {                                         // nothing drawable lives here: a surprise instead
        expWildDex = -1; pet.cheer(explore::SURPRISE_JOY, 0);
        snprintf(expMsg, sizeof(expMsg), "%s", explore::surpriseAt(expTrip.biome, r, exploreNight())); expReact = premium::A_LOOK; sfxPlay(SFX_HEART);
      }
      break;
    }
    case explore::F_RARE: {
      // a keepsake from this place for the treasure shelf; once a place's four
      // are all found, a shiny stone (coins) instead
      const uint8_t t = gifts::newTreasure(pet.treasures, expTrip.biome, r);
      pet.cheer(explore::RARE_JOY, 1);
      if (t != 0xFF && pet.addTreasure(t)) snprintf(expMsg, sizeof(expMsg), "a treasure: %s!", gifts::treasureName(t));
      else { actPay(explore::RARE_COINS); snprintf(expMsg, sizeof(expMsg), "a shiny stone! %s", actMsg); }
      expReact = premium::A_POSE; audioMusic(MUS_RARE); sfxPlay(SFX_FIND); break;
    }
    default:
      pet.cheer(explore::SURPRISE_JOY, 0);
      snprintf(expMsg, sizeof(expMsg), "%s", explore::surpriseAt(expTrip.biome, r, exploreNight()));
      expReact = premium::A_LOOK; sfxPlay(SFX_HEART); break;
  }
}

static void exploreStep(uint32_t now) {
  if (!expWalking) return;
  const uint32_t d = now - expAt;
  const uint32_t dur = 260 + (uint32_t)abs(expToX - expFromX) * 5;
  if (d >= dur) { expX = expToX; expWalking = false; if (expSpot >= 0) exploreReveal((uint8_t)expSpot, now); }
  else expX = (int16_t)(expFromX + (expToX - expFromX) * (int32_t)d / (int32_t)dur);
}

#define EXP_CARD_Y(i) (90 + (i) * 74)
#define EXP_CARD_H 66
uint8_t expShelfPick = 0xFF;
#define SHELF_X(t) (CX - 105 + ((t) % 4) * 70)
#define SHELF_Y(t) (104 + ((t) / 4) * 46)

// A8: each of the 24 keepsakes is a little drawing of what it is called
// (gifts.h names), sitting on its place's shelf. Not-yet-found ones are a
// faint outline, so the collection shows what is still out there.
void starAt(int x, int y, int r0, int r1, uint16_t c, float rot) {
  for (int k = 0; k < 5; k++) {
    const float a = rot + k * 1.2566f;
    const int ox = x + (int)(cosf(a) * r1), oy = y + (int)(sinf(a) * r1);
    gfx->fillTriangle(x, y, ox, oy, x + (int)(cosf(a + 0.6283f) * r0), y + (int)(sinf(a + 0.6283f) * r0), c);
    gfx->fillTriangle(x, y, ox, oy, x + (int)(cosf(a - 0.6283f) * r0), y + (int)(sinf(a - 0.6283f) * r0), c);
  }
}
static void featherAt(int x, int y, uint16_t c, uint16_t d) {
  gfx->fillTriangle(x - 3, y + 13, x + 9, y - 13, x - 9, y - 6, c);
  gfx->fillTriangle(x - 3, y + 13, x + 9, y - 13, x + 5, y + 4, c);
  gfx->drawLine(x - 4, y + 15, x + 8, y - 12, d);
}
static void drawTreasureIcon(uint8_t t, int x, int y, bool found) {
  if (!found) {                                         // a faint outline of what is still out there
    const uint16_t g = C565(176, 150, 120);
    gfx->drawCircle(x, y, 13, g); gfx->drawCircle(x, y, 12, g);
    gfx->setTextSize(2); gfx->setTextColor(g); gfx->setCursor(x - 6, y - 7); gfx->print("?");
    return;
  }
  // A9: a pale display plate behind every found keepsake -- the dark ones
  // (obsidian, ember stone) were lost against the dark wood
  gfx->fillCircle(x, y, 17, C565(232, 212, 176)); gfx->drawCircle(x, y, 17, C565(150, 104, 64));
  uiShadow(x, y + 15, 14, 3, 8);                        // sits on the shelf
  const uint16_t K = UI_EDGE;
  switch (t) {
    case 0:  // clover
      gfx->drawLine(x, y + 4, x + 3, y + 14, C565(60, 130, 50));
      for (int k = 0; k < 4; k++) gfx->fillCircle(x + ((k & 1) ? 5 : -5), y + ((k & 2) ? 4 : -6), 6, C565(80, 180, 70));
      gfx->fillCircle(x, y - 1, 2, C565(40, 110, 40)); break;
    case 1:  // dandelion
      gfx->drawLine(x, y, x, y + 14, C565(70, 150, 60));
      gfx->fillCircle(x, y - 4, 10, C565(250, 250, 244)); gfx->drawCircle(x, y - 4, 10, C565(200, 200, 190));
      for (int k = 0; k < 8; k++) gfx->drawPixel(x + (int)(cosf(k * 0.785f) * 6), y - 4 + (int)(sinf(k * 0.785f) * 6), C565(190, 190, 170)); break;
    case 2:  // ladybug shell
      gfx->fillCircle(x, y + 2, 12, C565(220, 50, 50)); gfx->fillCircle(x, y - 9, 5, C565(40, 30, 30));
      gfx->drawFastVLine(x, y - 9, 22, C565(40, 30, 30));
      for (int k = 0; k < 4; k++) gfx->fillCircle(x + ((k & 1) ? 6 : -6), y + ((k & 2) ? 7 : -1), 2, C565(40, 30, 30));
      gfx->fillCircle(x - 5, y - 3, 2, C565(255, 160, 150)); break;
    case 3:  // honey drop
      gfx->fillTriangle(x, y - 14, x - 9, y + 2, x + 9, y + 2, C565(240, 170, 40));
      gfx->fillCircle(x, y + 4, 10, C565(240, 170, 40)); gfx->fillCircle(x - 3, y + 1, 3, C565(255, 230, 150)); break;
    case 4:  // seashell
      gfx->fillCircle(x, y + 2, 12, C565(250, 190, 190)); gfx->fillRect(x - 13, y + 3, 27, 12, 0);
      gfx->fillRoundRect(x - 4, y + 2, 8, 8, 2, C565(236, 160, 160));
      for (int k = -2; k <= 2; k++) gfx->drawLine(x, y + 4, x + k * 5, y - 8 + abs(k) * 2, C565(210, 130, 130)); break;
    case 5:  starAt(x, y, 5, 13, C565(250, 130, 70), -1.5708f); gfx->fillCircle(x, y, 3, C565(255, 190, 130)); break;   // starfish
    case 6:  // sea glass
      gfx->fillRoundRect(x - 10, y - 8, 20, 17, 7, C565(110, 210, 190)); gfx->fillRoundRect(x - 6, y - 5, 7, 4, 2, C565(210, 250, 240)); break;
    case 7:  // pearl in its shell
      gfx->fillRoundRect(x - 13, y + 2, 26, 10, 5, C565(150, 110, 170)); gfx->fillCircle(x, y - 2, 8, C565(250, 248, 255));
      gfx->fillCircle(x - 3, y - 5, 2, UI_WHITE); gfx->drawCircle(x, y - 2, 8, C565(200, 190, 220)); break;
    case 8:  // acorn
      gfx->fillCircle(x, y + 4, 9, C565(190, 120, 60)); gfx->fillRoundRect(x - 10, y - 8, 20, 9, 4, C565(120, 80, 40));
      gfx->drawFastVLine(x, y - 12, 4, C565(90, 60, 30)); gfx->fillCircle(x - 3, y + 3, 2, C565(230, 170, 110)); break;
    case 9:  // red leaf
      gfx->fillTriangle(x, y - 13, x - 11, y + 2, x + 11, y + 2, C565(220, 70, 50));
      gfx->fillTriangle(x, y + 12, x - 11, y + 2, x + 11, y + 2, C565(220, 70, 50));
      gfx->drawLine(x, y - 10, x, y + 14, C565(150, 40, 30)); break;
    case 10: // pine cone
      for (int k = 0; k < 4; k++) gfx->fillRoundRect(x - 9 + k * 2, y - 12 + k * 6, 18 - k * 4, 8, 3, k & 1 ? C565(150, 100, 60) : C565(120, 80, 45)); break;
    case 11: // mushroom
      gfx->fillRoundRect(x - 4, y, 8, 13, 3, C565(245, 236, 220));
      gfx->fillCircle(x, y, 12, C565(220, 60, 60)); gfx->fillRect(x - 13, y + 1, 27, 12, 0);
      gfx->fillRoundRect(x - 4, y, 8, 13, 3, C565(245, 236, 220));
      gfx->fillCircle(x - 5, y - 5, 2, UI_WHITE); gfx->fillCircle(x + 4, y - 7, 2, UI_WHITE); break;
    case 12: // ember stone
      gfx->fillCircle(x, y + 2, 11, C565(70, 50, 50));
      gfx->drawLine(x - 6, y - 2, x + 1, y + 4, C565(255, 140, 40)); gfx->drawLine(x + 1, y + 4, x + 7, y - 1, C565(255, 190, 60)); break;
    case 13: // obsidian shard
      gfx->fillTriangle(x - 2, y - 14, x - 10, y + 12, x + 10, y + 10, C565(30, 26, 40));
      gfx->drawLine(x - 2, y - 12, x - 6, y + 6, C565(140, 130, 180)); break;
    case 14: // fire opal
      gfx->fillCircle(x, y, 11, C565(250, 110, 50)); gfx->fillCircle(x - 3, y - 3, 5, C565(255, 190, 90));
      gfx->fillCircle(x + 4, y + 4, 3, C565(220, 60, 90)); gfx->fillCircle(x - 4, y - 5, 2, UI_WHITE); break;
    case 15: // sun crystal
      for (int k = 0; k < 8; k++) gfx->drawLine(x, y, x + (int)(cosf(k * 0.785f) * 14), y + (int)(sinf(k * 0.785f) * 14), C565(255, 210, 80));
      gfx->fillCircle(x, y, 8, C565(255, 226, 90)); gfx->fillCircle(x - 2, y - 3, 2, UI_WHITE); break;
    case 16: featherAt(x, y, C565(150, 100, 60), C565(90, 60, 30)); break;                                    // eagle feather
    case 17: // quartz
      gfx->fillTriangle(x - 6, y + 12, x - 2, y - 13, x + 2, y + 12, C565(236, 220, 240));
      gfx->fillTriangle(x + 1, y + 12, x + 6, y - 6, x + 10, y + 12, C565(220, 200, 236));
      gfx->fillTriangle(x - 10, y + 12, x - 7, y - 3, x - 3, y + 12, C565(246, 236, 250)); break;
    case 18: starAt(x, y, 4, 12, C565(250, 250, 245), -1.2f); gfx->fillCircle(x, y, 3, C565(240, 200, 60)); break;   // edelweiss
    case 19: // moon rock
      gfx->fillCircle(x, y, 11, C565(180, 180, 190)); gfx->fillCircle(x - 4, y - 3, 3, C565(140, 140, 150));
      gfx->fillCircle(x + 4, y + 4, 2, C565(140, 140, 150)); gfx->fillCircle(x + 5, y - 5, 1, C565(140, 140, 150)); break;
    case 20: // snow crystal
      for (int k = 0; k < 6; k++) {
        const float a = k * 1.047f; const int ex = x + (int)(cosf(a) * 13), ey = y + (int)(sinf(a) * 13);
        gfx->drawLine(x, y, ex, ey, C565(150, 210, 250)); gfx->drawLine(x + 1, y, ex + 1, ey, C565(200, 236, 255));
      }
      gfx->fillCircle(x, y, 3, UI_WHITE); break;
    case 21: gfx->fillRoundRect(x - 11, y - 7, 22, 16, 8, C565(190, 226, 250)); gfx->fillRoundRect(x - 6, y - 4, 7, 4, 2, UI_WHITE); break;  // ice pebble
    case 22: featherAt(x, y, C565(200, 230, 250), C565(120, 170, 210)); break;                                // frost feather
    default: // aurora gem
      gfx->fillTriangle(x, y - 13, x - 11, y - 2, x + 11, y - 2, C565(110, 230, 170));
      gfx->fillTriangle(x, y + 13, x - 11, y - 2, x + 11, y - 2, C565(150, 110, 230));
      gfx->drawLine(x - 4, y - 6, x - 1, y - 9, UI_WHITE); break;
  }
  (void)K;
}

static void renderTreasureShelf() {
  char b[48];
  // a wooden cabinet: six shelves, one per place, each with its place's colour tab
  static const uint16_t BIOME_TAB[6] = { C565(120, 200, 90), C565(110, 190, 230), C565(110, 160, 80),
                                         C565(240, 110, 60), C565(170, 170, 190), C565(200, 230, 250) };
  gfx->fillRoundRect(CX - 150, 76, 300, 288, 16, C565(122, 82, 52));
  gfx->fillRoundRect(CX - 142, 82, 284, 276, 12, C565(92, 60, 38));
  gfx->drawRoundRect(CX - 150, 76, 300, 288, 16, UI_EDGE);
  for (uint8_t r = 0; r < 6; r++) {
    const int py = SHELF_Y(r * 4) + 19;
    gfx->fillRect(CX - 142, py, 284, 6, C565(176, 120, 72));
    gfx->drawFastHLine(CX - 142, py, 284, C565(206, 156, 100));
    gfx->drawFastHLine(CX - 142, py + 6, 284, C565(64, 40, 24));
    gfx->fillRoundRect(CX - 140, py - 30, 6, 28, 3, BIOME_TAB[r]);
  }
  gfx->setTextColor(UI_TEXT); gfx->setTextSize(2);
  snprintf(b, sizeof(b), "TREASURES %u/%u", (unsigned)gifts::count(pet.treasures), (unsigned)gifts::TREASURES);
  gfx->setCursor(CX - (int)strlen(b) * 6, 50); gfx->print(b);
  for (uint8_t t = 0; t < gifts::TREASURES; t++) {
    if (t == expShelfPick) { gfx->fillCircle(SHELF_X(t), SHELF_Y(t), 20, C565(140, 100, 60)); gfx->drawCircle(SHELF_X(t), SHELF_Y(t), 20, UI_GOLD); gfx->drawCircle(SHELF_X(t), SHELF_Y(t), 21, UI_GOLD); }
    drawTreasureIcon(t, SHELF_X(t), SHELF_Y(t), gifts::has(pet.treasures, t));
  }
  gfx->setTextColor(UI_TEXT);
  gfx->setTextSize(1);
  const char *line = expShelfPick == 0xFF ? "find them exploring, or in a gift"
                   : gifts::has(pet.treasures, expShelfPick) ? gifts::treasureName(expShelfPick)
                   : "not found yet";
  if (expShelfPick != 0xFF && gifts::has(pet.treasures, expShelfPick)) {
    snprintf(b, sizeof(b), "%s - from the %s", gifts::treasureName(expShelfPick), explore::biomeName(gifts::treasureBiome(expShelfPick)));
    line = b;
  }
  {                                                       // A9: readable size whenever it fits
    const int sz = strlen(line) <= 26 ? 2 : 1;
    gfx->setTextSize(sz); gfx->setCursor(CX - (int)strlen(line) * 3 * sz, sz == 2 ? 372 : 382); gfx->print(line);
  }
  chessButton(CX - 50, 396, 100, 36, "BACK", UI_TRACK);
  gfx->flush();
}

static void drawBackdropThumb(int x, int y, int w, int h, uint8_t biome, bool night) {   // 1x crop of a backdrop
  const BattleBackdrop &bk = BATTLE_BACKDROPS[biome < 6 ? biome : 0];
  uint16_t row[240];
  const int sx0 = (ARENA_W - w) / 2, sy0 = (ARENA_H - h) / 2;
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < w && c < 240; c++) row[c] = pgm_read_word(bk.palettes[night] + pgm_read_byte(bk.pixels + (sy0 + r) * ARENA_W + sx0 + c));
    gfx->draw16bitRGBBitmap(x, y + r, row, w, 1);
  }
  gfx->drawRect(x, y, w, h, UI_INK);
}

// A8: every place has its own bushes, rocks and sparkles -- a berry bush in
// the meadow, dune grass on the beach, a fern in the forest, a scorched shrub
// on the volcano, an alpine shrub on the mountain, a snow-capped bush in the
// snow; mossy boulders, tide rocks with a starfish, mossy stumps, glowing lava
// rock, speckled granite, ice -- all sitting on a soft shadow. A visited spot
// is quieter (greyed, no berries, no twinkle), so what is left is obvious.
static void drawExploreSpot(uint8_t kind, uint8_t biome, int x, int y, bool used, uint32_t now) {
  auto C = [used](uint16_t c) { return used ? lerp565(c, C565(150, 146, 140), 7, 16) : c; };
  if (kind != explore::SPOT_SPARKLE) uiShadow(x, y + 1, 30, 6, 9);
  if (kind == explore::SPOT_BUSH) {
    switch (biome) {
      case 1:   // dune grass and a shell
        for (int k = -3; k <= 3; k++) gfx->fillTriangle(x + k * 7 - 3, y, x + k * 7 + 3, y, x + k * 9, y - 30 + abs(k) * 4, C(k & 1 ? C565(150, 170, 80) : C565(190, 200, 110)));
        if (!used) gfx->fillCircle(x + 20, y - 3, 4, C565(250, 200, 200));
        break;
      case 2:   // a fern
        for (int k = -2; k <= 2; k++) gfx->fillTriangle(x, y, x + k * 14 - 6, y - 26 + abs(k) * 6, x + k * 14 + 6, y - 30 + abs(k) * 6, C(C565(40, 120, 60)));
        gfx->fillTriangle(x - 5, y, x + 5, y, x, y - 36, C(C565(60, 150, 70)));
        break;
      case 3:   // a scorched shrub with embers
        gfx->fillCircle(x - 12, y - 10, 12, C(C565(90, 80, 50))); gfx->fillCircle(x + 12, y - 10, 12, C(C565(90, 80, 50)));
        gfx->fillCircle(x, y - 18, 14, C(C565(110, 96, 56)));
        if (!used) { gfx->fillCircle(x - 6, y - 20, 2, C565(255, 150, 50)); gfx->fillCircle(x + 8, y - 12, 2, C565(255, 190, 70)); }
        break;
      case 4:   // an alpine shrub with tiny blue flowers
        gfx->fillCircle(x - 14, y - 9, 13, C(C565(70, 130, 110))); gfx->fillCircle(x + 13, y - 9, 13, C(C565(70, 130, 110)));
        gfx->fillCircle(x, y - 18, 15, C(C565(90, 150, 126)));
        if (!used) { gfx->fillCircle(x - 7, y - 22, 3, C565(130, 170, 255)); gfx->fillCircle(x + 8, y - 15, 3, C565(130, 170, 255)); }
        break;
      case 5:   // a snow-capped bush
        gfx->fillCircle(x - 14, y - 9, 13, C(C565(60, 120, 90))); gfx->fillCircle(x + 13, y - 9, 13, C(C565(60, 120, 90)));
        gfx->fillCircle(x, y - 18, 15, C(C565(70, 140, 100)));
        gfx->fillRoundRect(x - 16, y - 34, 32, 10, 5, UI_WHITE); gfx->fillCircle(x - 16, y - 20, 5, UI_WHITE);
        break;
      default:  // a meadow berry bush
        gfx->fillCircle(x - 16, y - 10, 16, C(C565(56, 150, 64))); gfx->fillCircle(x + 14, y - 10, 15, C(C565(56, 150, 64)));
        gfx->fillCircle(x, y - 22, 18, C(C565(92, 186, 84)));
        gfx->fillCircle(x - 6, y - 30, 6, C(C565(140, 214, 110)));
        if (!used) { gfx->fillCircle(x - 8, y - 18, 3, C565(220, 40, 60)); gfx->fillCircle(x + 9, y - 12, 3, C565(220, 40, 60)); gfx->fillCircle(x + 2, y - 26, 3, C565(220, 40, 60)); }
        break;
    }
  } else if (kind == explore::SPOT_ROCK) {
    switch (biome) {
      case 1:   // a tide rock with a starfish
        gfx->fillRoundRect(x - 26, y - 24, 52, 26, 12, C(C565(170, 160, 140)));
        gfx->fillRoundRect(x - 18, y - 20, 20, 6, 3, C(C565(210, 200, 180)));
        if (!used) starAt(x + 12, y - 10, 3, 8, C565(250, 130, 70), -1.5708f);
        break;
      case 2:   // a mossy stump
        gfx->fillRoundRect(x - 20, y - 30, 40, 32, 6, C(C565(130, 90, 56)));
        gfx->fillRoundRect(x - 20, y - 34, 40, 10, 5, C(C565(196, 150, 100)));
        gfx->drawCircle(x, y - 29, 5, C(C565(150, 100, 60)));
        gfx->fillRoundRect(x - 22, y - 36, 18, 6, 3, C(C565(90, 160, 70)));
        break;
      case 3:   // lava rock, glowing cracks
        gfx->fillRoundRect(x - 26, y - 26, 52, 28, 12, C(C565(64, 52, 52)));
        if (!used) {
          const uint16_t g = ((now / 400) & 1) ? C565(255, 150, 50) : C565(255, 110, 40);
          gfx->drawLine(x - 14, y - 16, x - 2, y - 8, g); gfx->drawLine(x - 2, y - 8, x + 10, y - 18, g);
        }
        break;
      case 4:   // speckled granite
        gfx->fillRoundRect(x - 26, y - 30, 52, 32, 12, C(C565(196, 190, 186)));
        for (int k = 0; k < 6; k++) gfx->fillCircle(x - 16 + k * 6, y - 20 + (k % 3) * 5, 1, C(C565(120, 116, 116)));
        break;
      case 5:   // ice with a cap of snow
        gfx->fillRoundRect(x - 26, y - 26, 52, 28, 12, C(C565(180, 220, 246)));
        gfx->fillRoundRect(x - 24, y - 30, 40, 10, 5, UI_WHITE);
        gfx->drawLine(x - 10, y - 16, x + 6, y - 6, C(C565(230, 246, 255)));
        break;
      default:  // a mossy boulder
        gfx->fillRoundRect(x - 26, y - 28, 52, 30, 13, C(C565(156, 150, 142)));
        gfx->fillRoundRect(x - 18, y - 24, 22, 8, 4, C(C565(200, 196, 190)));
        gfx->fillRoundRect(x - 2, y - 30, 26, 8, 4, C(C565(110, 170, 80)));
        break;
    }
    gfx->drawRoundRect(x - 26, y - 28, 52, 30, 12, used ? C565(140, 130, 120) : UI_EDGE);
  } else {
    // a sparkle in the place's own colour; at night it glows
    static const uint16_t SP[6] = { C565(255, 230, 90), C565(170, 240, 255), C565(220, 255, 120),
                                    C565(255, 170, 70), C565(255, 255, 255), C565(170, 220, 255) };
    const bool night = exploreNight();
    const int s = used ? 6 : 10 + (int)((now / 180) % 4);
    const uint16_t c = used ? C565(200, 190, 150) : SP[biome < 6 ? biome : 0];
    if (night && !used) { gfx->drawCircle(x, y - 16, 16, lerp565(c, 0, 8, 16)); gfx->drawCircle(x, y - 16, 20, lerp565(c, 0, 12, 16)); }
    gfx->fillTriangle(x, y - 16 - s, x - 4, y - 16, x + 4, y - 16, c); gfx->fillTriangle(x, y - 16 + s, x - 4, y - 16, x + 4, y - 16, c);
    gfx->fillTriangle(x - s, y - 16, x, y - 20, x, y - 12, c); gfx->fillTriangle(x + s, y - 16, x, y - 20, x, y - 12, c);
    if (!used) { gfx->fillCircle(x + 14, y - 30, 2, UI_WHITE); gfx->fillCircle(x - 12, y - 4, 1, UI_WHITE); }
  }
}

// What a spot gave, floating above it. The newest one pops in with a burst.
static void drawExploreFound(uint8_t f, int x, int y, uint32_t age) {
  if (age < 700) {                                   // the celebration: rays and a quick grow
    const int rr = 16 + (int)age / 18;
    for (int k = 0; k < 10; k++) {
      const float a = k * 0.628f;
      gfx->drawLine(x + (int)(cosf(a) * rr * 0.65f), y + (int)(sinf(a) * rr * 0.65f), x + (int)(cosf(a) * rr), y + (int)(sinf(a) * rr), k & 1 ? UI_GOLD : UI_WHITE);
    }
  }
  const int r = 13 + (age < 250 ? (int)(250 - age) / 40 : 0);
  gfx->fillCircle(x, y, r, UI_WHITE); gfx->drawCircle(x, y, r, UI_EDGE);
  switch (f) {
    case explore::F_BERRY: gfx->fillCircle(x, y + 1, 7, C565(210, 40, 60)); gfx->fillCircle(x - 2, y - 7, 3, C565(80, 160, 70)); break;
    case explore::F_COINS: case explore::F_RARE:
      gfx->fillCircle(x, y, 8, f == explore::F_RARE ? C565(120, 200, 255) : 0xFEA0); gfx->drawCircle(x, y, 8, 0xC480); break;
    case explore::F_ITEM: gfx->fillRoundRect(x - 5, y - 8, 10, 16, 4, C565(150, 80, 200)); break;
    case explore::F_WILD: gfx->setTextSize(2); gfx->setTextColor(UI_INK); gfx->setCursor(x - 5, y - 7); gfx->print("!"); break;
    default: gfx->fillTriangle(x, y - 9, x - 8, y + 6, x + 8, y + 6, 0xFEA0); break;
  }
}

static void renderExplore() {
  const uint32_t now = millis();
  const int hour = sceneHour();
  const bool night = hour < 6 || hour >= 20;
  char b[48];
  if (expPhase == 0) {                                    // where to today?
    gfx->setTextColor(UI_TEXT); gfx->setTextSize(2);
    gfx->setCursor(CX - 42, 48); gfx->print("EXPLORE");
    gfx->fillRoundRect(CX - 18, 66, 36, 3, 1, UI_ACCENT);
    gfx->setTextColor(UI_TEXT_MUTED);
    gfx->setCursor(CX - (int)strlen(T(S_EXP_WHERE)) * 6, 72); gfx->print(T(S_EXP_WHERE));
    const int8_t home = (!pet.isEgg() && pet.speciesId > 0) ? (int8_t)DEX_TBL[pet.speciesId].biome : -1;
    explore::destinations(actDayNow(), home, expDest);
    for (int i = 0; i < 3; i++) {
      const int y = EXP_CARD_Y(i);
      uiCard(CX - 168, y, 336, EXP_CARD_H, 14);
      drawBackdropThumb(CX - 160, y + 7, 150, 52, expDest[i], night);
      gfx->setTextSize(2); gfx->setTextColor(UI_TEXT);
      gfx->setCursor(CX + 4, y + (expDest[i] == home ? 14 : 24)); gfx->print(explore::biomeName(expDest[i]));
      if (expDest[i] == home) {                   // its home: a small heart and a word
        gfx->setTextSize(1); gfx->setTextColor(UI_ACCENT); gfx->setCursor(CX + 18, y + 42); gfx->print("its favourite place!");
        gfx->fillCircle(CX + 6, y + 44, 3, UI_RED); gfx->fillCircle(CX + 11, y + 44, 3, UI_RED);
        gfx->fillTriangle(CX + 3, y + 45, CX + 14, y + 45, CX + 8, y + 51, UI_RED);
      }
    }
    snprintf(b, sizeof(b), "TREASURES %u/%u", (unsigned)gifts::count(pet.treasures), (unsigned)gifts::TREASURES);
    chessButton(CX - 100, 314, 200, 34, b, C565(250, 214, 120));
    chessButton(CX - 50, 358, 100, 38, "BACK", UI_TRACK);
    gfx->flush();
    return;
  }
  if (expPhase == 3) { renderTreasureShelf(); return; }
  const BattleBackdrop &bk = BATTLE_BACKDROPS[expTrip.biome < 6 ? expTrip.biome : 0];
  drawIndexedBackdrop(0, 0, ARENA_W, ARENA_H, bk.pixels, bk.palettes[night]);
  uiCard(CX - 74, 34, 148, 28, 12);
  gfx->setTextColor(UI_TEXT); gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(explore::biomeName(expTrip.biome)) * 6, 40); gfx->print(explore::biomeName(expTrip.biome));
  for (uint8_t i = 0; i < explore::SPOTS; i++) {
    const bool used = expTrip.found[i] != 0xFF;
    drawExploreSpot(expTrip.spot[i], expTrip.biome, expSX(i), EXP_GROUND, used, now);
    if (used && !(expPhase == 2 && expSpot == (int8_t)i))
      drawExploreFound(expTrip.found[i], expSX(i), EXP_GROUND - 62, expSpot == (int8_t)i ? now - expAt : 100000);
  }
  if (expPhase == 2 && expWild.loaded && expSpot >= 0)   // the wild Pokemon stands by its spot
    drawPmdActM(expWild, PMD_IDLE, expSX((uint8_t)expSpot) + 20, EXP_GROUND + 4, now, true, false, 2);
  // the companion: premium art when it has some, the PMD sprite otherwise
  if (!pet.isEgg()) {
    const bool right = expToX >= expFromX;
    if (prem.loaded) {
      uint8_t act = premium::A_IDLE; uint32_t t = now; bool loop = true;
      if (expWalking) act = premium::A_WALK;
      else if (expSpot >= 0 && now - expAt < 2400) { act = expReact; t = now - expAt; loop = act == premium::A_EAT; }
      premDraw(act, t, loop, right, expX, EXP_GROUND + 6);
    } else if (pmd.loaded) {
      const uint8_t a = expWalking ? (right ? PMD_WALKR : PMD_WALKL) : (expSpot >= 0 && now - expAt < 1500 ? PMD_POSE : PMD_IDLE);
      drawPmdAct(a, expX, EXP_GROUND + 6, now, true, false, 2);
    }
  }
  // the lower panel: three trip pips, the line, the choices
  uiPanelFrom(254);
  for (uint8_t i = 0; i < explore::SPOTS; i++) {           // three pips: spots looked at
    const bool used = expTrip.found[i] != 0xFF;
    gfx->fillCircle(CX - 24 + i * 24, 270, 7, used ? UI_GREEN : UI_PAPER_2); gfx->drawCircle(CX - 24 + i * 24, 270, 7, UI_EDGE);
  }
  gfx->setTextColor(UI_TEXT); gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(expMsg) * 6, 290); gfx->print(expMsg);
  if (expPhase == 2) {
    chessButton(CX - 150, 320, 140, 48, "BATTLE!", UI_RED);
    chessButton(CX + 10, 320, 140, 48, "SAY HI", UI_GREEN);
  } else if (expTrip.done() && !expWalking) {
    chessButton(CX - 110, 322, 220, 44, "ANOTHER TRIP", UI_GOLD);
  } else if (!expWalking && expSpot < 0) {
    gfx->setTextSize(2); gfx->setTextColor(UI_TEXT_MUTED);
    snprintf(b, sizeof(b), "%s", T(S_EXP_HINT));
    gfx->setCursor(CX - (int)strlen(b) * 6, 330); gfx->print(b);
  }
  chessButton(CX - 50, 386, 100, 38, "BACK", UI_TRACK);
  gfx->flush();
}

void exploreTap(int16_t x, int16_t y) {
  const uint32_t now = millis();
  if (expPhase == 0) {
    for (int i = 0; i < 3; i++) {
      const int yy = EXP_CARD_Y(i);
      if (x >= CX - 168 && x <= CX + 168 && y >= yy && y <= yy + EXP_CARD_H) { exploreBegin(expDest[i]); sfxPlay(SFX_TAP); return; }
    }
    if (x >= CX - 100 && x <= CX + 100 && y >= 310 && y <= 350) { expPhase = 3; expShelfPick = 0xFF; sfxPlay(SFX_TAP); return; }
    if (x >= CX - 60 && x <= CX + 60 && y >= 354 && y <= 400) { sfxPlay(SFX_TAP); exploreLeave(); actState = 0; }
    return;
  }
  if (expPhase == 3) {                                  // the treasure shelf
    if (y >= 392) { expPhase = 0; sfxPlay(SFX_TAP); return; }
    for (uint8_t t = 0; t < gifts::TREASURES; t++) {
      const int cx = SHELF_X(t), cy = SHELF_Y(t);
      if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= 22 * 22) { expShelfPick = t; sfxPlay(SFX_TAP); return; }
    }
    return;
  }
  if (expPhase == 2) {
    if (y >= 314 && y <= 374 && x < CX && expWildDex > 0) {          // battle it
      const int16_t d = expWildDex;
      expWild.unload(); expWildDex = -1; expPhase = 1;
      snprintf(expMsg, sizeof(expMsg), "what a battle!");
      if (!startWildBattleWith(d)) { snprintf(expMsg, sizeof(expMsg), "it ran off!"); sfxPlay(SFX_DENY); }
      return;
    }
    if (y >= 314 && y <= 374 && x >= CX) {                            // greet it
      snprintf(expMsg, sizeof(expMsg), "%s waved back!", expWildDex > 0 ? DEX_TBL[expWildDex].name : "it");
      pet.cheer(explore::GREET_JOY, explore::GREET_BOND);
      expWild.unload(); expWildDex = -1; expPhase = 1; expAt = now; expReact = premium::A_HAPPY; sfxPlay(SFX_HEART);
      return;
    }
    return;
  }
  if (expWalking) return;
  if (expTrip.done() && x >= CX - 115 && x <= CX + 115 && y >= 318 && y <= 370) {   // another trip
    exploreLeave(); sfxPlay(SFX_TAP); return;
  }
  for (uint8_t i = 0; i < explore::SPOTS; i++) {
    if (expTrip.found[i] != 0xFF) continue;
    if (x >= expSX(i) - 36 && x <= expSX(i) + 36 && y >= EXP_GROUND - 70 && y <= EXP_GROUND + 14) {
      expSpot = (int8_t)i; expFromX = expX; expToX = (int16_t)(expSX(i) - 62); expAt = now; expWalking = true;
      snprintf(expMsg, sizeof(expMsg), "%s %s", pet.isEgg() ? "it" : DEX_TBL[pet.speciesId].name,
               explore::approach(companion::archetypeFor(pet.speciesId)));
      sfxPlay(SFX_TAP);
      return;
    }
  }
}

void renderAct() {
  if (actState == 4) {
    uiMenuBackdrop();
    renderExplore();
    return;
  }
  uiMenuBackdrop();
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  char b[40];
  if (actState == 0) {
    gfx->setCursor(CX - 66, 56);
    gfx->print("ACTIVITIES");
    uint16_t left = pet.actToday >= 60 ? 0 : 60 - pet.actToday;
    snprintf(b, sizeof(b), "%u coins left today", (unsigned)left);   // A9: readable size
    gfx->setTextSize(2);
    gfx->setTextColor(UI_TEXT_MUTED);
    gfx->setCursor(CX - (int)strlen(b) * 6, 82);
    gfx->print(b);
    gfx->setTextColor(UI_INK);
    chessButton(CX - 100, 104, 200, 50, "EXPLORE", C565(120, 170, 230));
    chessButton(CX - 90, 162, 180, 50, "FISHING", UI_BAR_OK);
    chessButton(CX - 90, 220, 180, 50, "TREASURE", UI_BAR_WARN);
    chessButton(CX - 90, 278, 180, 50, "PENALTY", UI_BAR_BAD);
    chessButton(CX - 50, 340, 100, 44, "BACK", UI_TRACK);
    gfx->flush();
    return;
  }
  if (actState == 1) {                         // fishing
    drawFishScene();
    gfx->setTextSize(2);
    gfx->setTextColor(UI_INK);
    gfx->setCursor(CX - 90, 56);
    gfx->print("PRIEN LAKE PARK");
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(2);
    const char *head = fishPhase == 0 ? (actMsg[0] ? actMsg : "tap to cast") : fishPhase == 1 ? "wait for a bite..." : fishPhase == 2 ? "TAP NOW!" : actMsg;
    gfx->setCursor(CX - (int)strlen(head) * 6, 92);
    gfx->print(head);
    if (fishPhase == 3 || fishPhase == 4) {
      gfx->setTextSize(1);
      gfx->setCursor(CX - 54, 368);
      gfx->print("tap to cast again");
    }
    chessButton(CX - 50, 386, 100, 38, "BACK", UI_TRACK);
    gfx->flush();
    return;
  }
  if (actState == 3) {                         // penalty kicks
    drawPenaltyScene();
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(2);
    const char *line = (penPhase == 0 && penShots < 5) ? (penShots == 0 && actMsg[0] ? actMsg : "tap to shoot!") : actMsg;
    gfx->setCursor(CX - (int)strlen(line) * 6, 346);
    gfx->print(line);
    if (penShots >= 5) {
      gfx->setTextSize(1);
      gfx->setCursor(CX - 54, 368);
      gfx->print("tap to play again");
    }
    chessButton(CX - 50, 386, 100, 38, "BACK", UI_TRACK);
    gfx->flush();
    return;
  }
  const uint16_t glow = C565(244, 224, 180);
  drawIndexedBackdrop(48, 116, CAVERN_W, CAVERN_H, CAVERN_PIXELS, CAVERN_PALETTE);
  gfx->drawRect(48, 116, CAVERN_W * 2, CAVERN_H * 2, UI_INK);
  gfx->setCursor(CX - 54, 56);
  gfx->print("TREASURE");
  gfx->setTextSize(1);
  const char *tip = treasurePick == 9 ? (actMsg[0] ? actMsg : "pick a chest") : actMsg;
  gfx->setCursor(CX - (int)strlen(tip) * 3, 92);
  gfx->print(tip);
  for (int i = 0; i < 3; i++) {
    int x = 66 + i * 112, y = 150;
    bool open = treasurePick != 9;
    drawChest(x, y, open, open && i == treasurePick, open ? treasureLoot[i] : 0);
    if (open) {
      snprintf(b, sizeof(b), "%u", treasureLoot[i]);
      gfx->fillRoundRect(x + 25, y + 102, 50, 35, 9, glow);
      gfx->setTextSize(3);
      gfx->setTextColor(UI_INK);
      gfx->setCursor(x + 50 - (int)strlen(b) * 9, y + 108);
      gfx->print(b);
    }
  }
  if (treasurePick != 9) {
    gfx->fillRoundRect(CX - 112, 316, 224, 32, 10, glow);
    gfx->setTextSize(2);
    gfx->setTextColor(UI_INK);
    gfx->setCursor(CX - 102, 325);
    gfx->print("tap to play again");
  }
  chessButton(CX - 50, 380, 100, 40, "BACK", UI_TRACK);
  gfx->flush();
}

void actTap(int16_t x, int16_t y) {
  if (actState == 0) {
    if (x >= CX - 60 && x <= CX + 60 && y >= 334 && y <= 390) { sfxPlay(SFX_TAP); actOpen = false; return; }
    if (x >= CX - 100 && x <= CX + 100 && y >= 104 && y <= 154) { actState = 4; exploreLeave(); sfxPlay(SFX_TAP); return; }
    if (x >= CX - 90 && x <= CX + 90 && y >= 278 && y <= 328) { actState = 3; penShots = 0; penGoals = 0; penPhase = 0; actMsg[0] = 0; favouriteCheer(gifts::FAV_PENALTY, actMsg, sizeof(actMsg)); sfxPlay(SFX_TAP); return; }
    if (x >= CX - 90 && x <= CX + 90 && y >= 162 && y <= 212) { actState = 1; fishPhase = 0; actMsg[0] = 0; favouriteCheer(gifts::FAV_FISHING, actMsg, sizeof(actMsg)); sfxPlay(SFX_TAP); return; }
    if (x >= CX - 90 && x <= CX + 90 && y >= 220 && y <= 270) { actState = 2; treasurePick = 9; actMsg[0] = 0; favouriteCheer(gifts::FAV_TREASURE, actMsg, sizeof(actMsg)); sfxPlay(SFX_TAP); return; }
    return;
  }
  if (actState == 4) {
    if (x >= CX - 60 && x <= CX + 60 && y >= 380 && y <= 428 && (expPhase == 1 || expPhase == 2)) {   // BACK from a trip: to the activity list
      sfxPlay(SFX_TAP); exploreLeave(); actState = 0; return;
    }
    exploreTap(x, y);
    return;
  }
  if (x >= CX - 60 && x <= CX + 60 && y >= 372 && y <= 428) {       // BACK to the activity list
    sfxPlay(SFX_TAP); actState = 0; actMsg[0] = 0; return;
  }
  if (actState == 3) {
    if (penShots >= 5) {                                           // round over: tap = play again
      penShots = 0; penGoals = 0; penPhase = 0; actMsg[0] = 0; sfxPlay(SFX_TAP); return;
    }
    if (penPhase == 1) { penPhase = 0; actMsg[0] = 0; return; }    // next shot
    penZone = penKickX < CX - 37 ? 0 : (penKickX > CX + 37 ? 2 : 1);
    penGoalie = (uint8_t)random(3);
    penRes[penShots] = (penZone != penGoalie) ? 1 : 0;
    penShots++;
    penPhase = 1;
    penShotAt = millis();
    if (penZone != penGoalie) { penGoals++; snprintf(actMsg, sizeof(actMsg), "GOAL!"); sfxPlay(SFX_ARROW); }
    else { snprintf(actMsg, sizeof(actMsg), "saved!"); sfxPlay(SFX_SAD); }
    if (penShots >= 5) actPay((uint8_t)(penGoals * 2));      // 2 coins a goal, within the daily cap
    return;
  }
  if (actState == 1) {
    if (fishPhase == 0 || fishPhase == 3 || fishPhase == 4) {        // cast
      fishPhase = 1; fishBiteAt = millis() + 1500 + random(2800); actMsg[0] = 0; sfxPlay(SFX_WATER);
    } else if (fishPhase == 1) {                                     // too early
      fishPhase = 4; snprintf(actMsg, sizeof(actMsg), "too early!"); sfxPlay(SFX_DENY);
    } else if (fishPhase == 2) {                                     // a bite: quick = bigger fish
      uint32_t react = millis() - fishAt;
      actPay((uint8_t)(2 + random(3) + (react < 450 ? 3 : 0)));
      fishPhase = 3; fishAt = millis(); sfxPlay(SFX_ARROW);
    }
    return;
  }
  if (treasurePick == 9) {                                           // choose a chest
    for (int i = 0; i < 3; i++) {
      int cx = 66 + i * 112;
      if (x < cx || x > cx + 100 || y < 160 || y > 240) continue;
      static const uint8_t LOOT[10] = {0, 1, 2, 2, 3, 3, 4, 5, 6, 8};
      for (int k = 0; k < 3; k++) treasureLoot[k] = LOOT[random(10)];
      treasurePick = (uint8_t)i;
      actPay(treasureLoot[i]);
      sfxPlay(treasureLoot[i] ? SFX_HEART : SFX_SAD);
      return;
    }
  } else {
    treasurePick = 9; actMsg[0] = 0; sfxPlay(SFX_TAP);              // play again
  }
}

// ---------- the coin shop (kids build) ----------
// Coins come from walking (Pet::addSteps) and from gym wins. Gifts act on the
// live creature at once; there is no inventory to lose. Items unlock as the
// Pokedex fills, which is the reason to keep collecting.
struct ShopItem { const char *name; const char *desc; uint16_t cost; uint16_t need; };
static const ShopItem SHOP_ITEMS[] = {
  { "BIG MEAL",     "fills his tummy",   5,  0 },
  { "BUBBLE BATH",  "squeaky clean",     5,  0 },
  { "TOY",          "a happy playtime",  8,  3 },
  { "ENERGY DRINK", "wide awake",        8,  6 },
  { "VITAMIN",      "trains a stat",    30, 12 },
};
#define SHOP_COUNT ((int)(sizeof(SHOP_ITEMS) / sizeof(SHOP_ITEMS[0])))
static const uint16_t BTL_ITEM_COST[BI_COUNT] = { 8, 18, 12 };
static const uint8_t BTL_ITEM_UNLOCK[BI_COUNT] = { 0, 3, 6 };
#define SHOP_X 93
#define SHOP_Y 45
#define SHOP_W 280
#define SHOP_H 375
#define SHOP_TAB_Y 95
#define SHOP_TAB_H 40
#define SHOP_TAB_W 126
#define SHOP_TAB_X(i) (SHOP_X + 12 + (i) * 134)
#define SHOP_ROW_H 45
#define SHOP_ROW_Y(i) (SHOP_Y + 100 + (i) * 47)
#define SHOP_BATTLE_ROW_H 60
#define SHOP_BATTLE_ROW_Y(i) (SHOP_Y + 100 + (i) * 75)

void renderShop() {
  uiMenuBackdrop();
  uiCard(SHOP_X, SHOP_Y, SHOP_W, SHOP_H, 20);

  char b[40];
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  snprintf(b, sizeof(b), "%s  -  %u", T(S_SHOP), (unsigned)pet.coins);
  gfx->setCursor(CX - (int)strlen(b) * 6, SHOP_Y + 8);
  gfx->print(b);
  gfx->setTextSize(1);
  gfx->setTextColor(UI_TEXT_MUTED);
  snprintf(b, sizeof(b), T(S_STEPS_FMT), (unsigned)pet.stepsToday);
  gfx->setCursor(CX - (int)strlen(b) * 3, SHOP_Y + 31);
  gfx->print(b);

  static const StrId tabs[2] = { S_SHOP_CARE_TAB, S_SHOP_BATTLE_TAB };
  for (uint8_t i = 0; i < 2; i++) {
    const int x = SHOP_TAB_X(i);
    const bool selected = shopTab == i;
    // selected tab: the warm accent; the other: plain paper
    uiButtonFace(x, SHOP_TAB_Y, SHOP_TAB_W, SHOP_TAB_H, 10, selected ? UI_ACCENT : UI_PAPER_2);
    gfx->setTextColor(selected ? UI_WHITE : UI_TEXT);
    gfx->setTextSize(2);
    const char *label = T(tabs[i]);
    gfx->setCursor(x + (SHOP_TAB_W - (int)strlen(label) * 12) / 2,
                   SHOP_TAB_Y + 12);
    gfx->print(label);
  }

  uint16_t have = pet.registeredCount();
  if (shopTab == 0) {
    for (int i = 0; i < SHOP_COUNT; i++) {
      const ShopItem &it = SHOP_ITEMS[i];
      const int y = SHOP_ROW_Y(i);
      const bool locked = have < it.need;
      const bool poor = !locked && pet.coins < it.cost;
      gfx->fillRoundRect(SHOP_X + 16, y, SHOP_W - 32, SHOP_ROW_H, 10,
                         locked ? UI_TRACK : UI_BG_DAY);
      gfx->drawRoundRect(SHOP_X + 16, y, SHOP_W - 32, SHOP_ROW_H, 10, UI_EDGE);
      gfx->setTextColor(locked ? 0x8410 : UI_INK);
      gfx->setTextSize(2);
      gfx->setCursor(SHOP_X + 26, y + 5);
      gfx->print(it.name);
      gfx->setTextSize(1);
      if (locked) snprintf(b, sizeof(b), T(S_SHOP_UNLOCK_FMT), (unsigned)it.need);
      else snprintf(b, sizeof(b), "%s", it.desc);
      gfx->setCursor(SHOP_X + 26, y + 29);
      gfx->print(b);
      if (!locked) {
        gfx->setTextSize(2);
        gfx->setTextColor(poor ? UI_BAR_BAD : UI_INK);
        snprintf(b, sizeof(b), "%u", (unsigned)it.cost);
        gfx->setCursor(SHOP_X + SHOP_W - 25 - (int)strlen(b) * 12, y + 13);
        gfx->print(b);
      }
    }
  } else {
    for (uint8_t i = 0; i < BI_COUNT; i++) {
      const int y = SHOP_BATTLE_ROW_Y(i);
      const bool locked = have < BTL_ITEM_UNLOCK[i];
      const bool full = pet.battleItems[i] >= 99;
      const bool poor = !locked && pet.coins < BTL_ITEM_COST[i];
      const bool enabled = !locked && !full;
      gfx->fillRoundRect(SHOP_X + 16, y, SHOP_W - 32, SHOP_BATTLE_ROW_H, 10,
                         enabled ? UI_BG_DAY : UI_TRACK);
      gfx->drawRoundRect(SHOP_X + 16, y, SHOP_W - 32, SHOP_BATTLE_ROW_H, 10, UI_EDGE);
      gfx->setTextColor(enabled ? UI_INK : 0x8410);
      gfx->setTextSize(2);
      gfx->setCursor(SHOP_X + 26, y + 5);
      gfx->print(T(BTL_ITEM_NAME[i]));
      gfx->setTextSize(1);
      gfx->setCursor(SHOP_X + 26, y + 30);
      gfx->print(full ? T(S_SHOP_FULL) : T(BTL_ITEM_DESC[i]));
      char owned[8];
      snprintf(owned, sizeof(owned), "x%u", (unsigned)pet.battleItems[i]);
      gfx->setTextColor(UI_INK);
      gfx->setCursor(SHOP_X + SHOP_W - 24 - (int)strlen(owned) * 6, y + 8);
      gfx->print(owned);
      if (!locked && !full) {
        char cost[8];
        snprintf(cost, sizeof(cost), "%u", (unsigned)BTL_ITEM_COST[i]);
        gfx->setTextSize(2);
        gfx->setTextColor(poor ? UI_BAR_BAD : UI_INK);
        gfx->setCursor(SHOP_X + SHOP_W - 24 - (int)strlen(cost) * 12, y + 31);
        gfx->print(cost);
      }
      if (locked) {
        gfx->setTextSize(1);
        snprintf(b, sizeof(b), T(S_SHOP_UNLOCK_FMT), (unsigned)BTL_ITEM_UNLOCK[i]);
        gfx->setCursor(SHOP_X + 26, y + 44);
        gfx->print(b);
      }
    }
  }
  if (shopMsg[0] && millis() < shopMsgUntil) {
    gfx->setTextSize(1);
    gfx->setTextColor(UI_INK);
    gfx->setCursor(CX - (int)strlen(shopMsg) * 3, SHOP_Y + SHOP_H - 15);
    gfx->print(shopMsg);
  }
  gfx->flush();
}

static void shopSay(const char *m) {
  snprintf(shopMsg, sizeof(shopMsg), "%s", m);
  shopMsgUntil = millis() + 2500;
}

void shopTap(int16_t x, int16_t y) {
  const bool inPanel = x >= SHOP_X && x <= SHOP_X + SHOP_W &&
                       y >= SHOP_Y && y <= SHOP_Y + SHOP_H;
  if (!inPanel) { shopOpen = false; return; }
  if (y >= SHOP_TAB_Y && y <= SHOP_TAB_Y + SHOP_TAB_H) {
    for (uint8_t i = 0; i < 2; i++) {
      const int tx = SHOP_TAB_X(i);
      if (x >= tx && x <= tx + SHOP_TAB_W) {
        shopTab = i;
        shopMsg[0] = 0;
        sfxPlay(SFX_TAP);
        return;
      }
    }
  }
  if (shopTab == 0) {
    for (int i = 0; i < SHOP_COUNT; i++) {
      const int ry = SHOP_ROW_Y(i);
      if (x < SHOP_X + 16 || x > SHOP_X + SHOP_W - 16 ||
          y < ry || y > ry + SHOP_ROW_H) continue;
      const ShopItem &it = SHOP_ITEMS[i];
      if (pet.registeredCount() < it.need) { sfxPlay(SFX_DENY); shopSay("collect more Pokemon"); return; }
      if (pet.isEgg() || pet.ceremony) { sfxPlay(SFX_DENY); shopSay("needs a creature"); return; }
      if (pet.coins < it.cost) { sfxPlay(SFX_DENY); shopSay("not enough coins"); return; }
      if (!pet.giveGift((uint8_t)i)) { sfxPlay(SFX_DENY); shopSay("nothing to do right now"); return; }
      pet.spendCoins(it.cost);
      sfxPlay(i == 0 ? SFX_EAT : SFX_HEART);
      shopSay("thank you!");
      return;
    }
    return;
  }
  for (uint8_t i = 0; i < BI_COUNT; i++) {
    const int ry = SHOP_BATTLE_ROW_Y(i);
    if (x < SHOP_X + 16 || x > SHOP_X + SHOP_W - 16 ||
        y < ry || y > ry + SHOP_BATTLE_ROW_H) continue;
    if (pet.registeredCount() < BTL_ITEM_UNLOCK[i]) {
      char msg[28];
      snprintf(msg, sizeof(msg), T(S_SHOP_UNLOCK_FMT), (unsigned)BTL_ITEM_UNLOCK[i]);
      sfxPlay(SFX_DENY);
      shopSay(msg);
      return;
    }
    if (pet.battleItems[i] >= 99) { sfxPlay(SFX_DENY); shopSay(T(S_SHOP_FULL)); return; }
    if (pet.coins < BTL_ITEM_COST[i]) { sfxPlay(SFX_DENY); shopSay("not enough coins"); return; }
    if (!pet.buyBattleItem(i, BTL_ITEM_COST[i])) { sfxPlay(SFX_DENY); return; }
    sfxPlay(SFX_HEART);
    shopSay("thank you!");
    return;
  }
}

// ---------- the box ----------
// Storage past the six that fight. A creature is moved by picking a party slot
// and then a box slot, which swaps them -- so one gesture covers deposit,
// withdraw and exchange rather than needing three.
void renderBox() {
  uiMenuBackdrop();
  char head[32];
  snprintf(head, sizeof(head), T(S_BOX_FMT), party.boxCount(), BOX_SLOTS);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(head) * 6, 40);
  gfx->print(head);
  if (boxSwapFrom) {
    const PartyMon &p = party.slots[boxSwapFrom - 1];
    char sub[40];
    snprintf(sub, sizeof(sub), T(S_BOX_SWAP),
             p.empty() ? "-" : (p.nick[0] ? p.nick : DEX_TBL[p.dex].name));
    gfx->setTextColor(UI_BAR_WARN);
    gfx->setTextSize(1);
    gfx->setCursor(CX - (int)strlen(sub) * 3, 64);
    gfx->print(sub);
  }
  for (uint8_t i = 0; i < BOX_PER_PAGE; i++) {
    uint8_t idx = boxPage * BOX_PER_PAGE + i;
    if (idx >= BOX_SLOTS) break;
    const PartyMon &m = party.box[idx];
    int x = PARTY_GRID_X + (i % 2) * (PARTY_CELL_W + 10);
    int y = 88 + (i / 2) * (PARTY_CELL_H + 8);
    gfx->fillRoundRect(x, y, PARTY_CELL_W, PARTY_CELL_H, 10,
                       m.empty() ? UI_TRACK : UI_WHITE);
    gfx->drawRoundRect(x, y, PARTY_CELL_W, PARTY_CELL_H, 10, UI_EDGE);
    if (m.empty()) {
      gfx->setTextColor(0x8410);
      gfx->setTextSize(1);
      gfx->setCursor(x + PARTY_CELL_W / 2 - 18, y + PARTY_CELL_H / 2 - 4);
      gfx->print(T(S_PARTY_EMPTY));
      continue;
    }
    const uint8_t *th = thumbs.get(m.dex);
    if (th) drawThumb(th, x - 14, y - 4, 2, false);
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(1);
    gfx->setCursor(x + 52, y + 16);
    gfx->print(m.nick[0] ? m.nick : DEX_TBL[m.dex].name);
    char l[16];
    snprintf(l, sizeof(l), "Lv.%u%s", (unsigned)m.level, m.shiny ? " *" : "");
    gfx->setCursor(x + 52, y + 34);
    gfx->print(l);
  }
  uint8_t pages = BOX_SLOTS / BOX_PER_PAGE;
  for (uint8_t i = 0; i < pages; i++) {
    int dx = CX - (pages - 1) * 13 + i * 26;
    if (i == boxPage) gfx->fillCircle(dx, 366, 5, UI_INK);
    else gfx->drawCircle(dx, 366, 4, UI_INK);
  }
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_BACK)) * 6, 392);
  gfx->print(T(S_BACK));
  gfx->flush();
}

void boxTap(int16_t x, int16_t y) {
  // The sheet is checked first and is modal in the same way the party's is.
  if (boxDetail) {
    if (releaseConfirm) { monSheetConfirmTap(x, y, true); return; }
    if (monSheetBtn(x, y, true)) {          // TO PARTY
      int free = party.firstFree();
      if (free < 0) { sfxPlay(SFX_DENY); return; }
      party.swapPartyBox((uint8_t)free, boxDetail - 1);
      boxDetail = 0;
      boxSel = 0;
      sfxPlay(SFX_MEDAL);
      return;
    }
    if (monSheetBtn(x, y, false)) {         // RELEASE -- ask first, always
      releaseConfirm = true;
      sfxPlay(SFX_TAP);
      return;
    }
    boxDetail = 0;                          // anywhere else backs out
    releaseConfirm = false;
    sfxPlay(SFX_TAP);
    return;
  }
  for (uint8_t i = 0; i < BOX_PER_PAGE; i++) {
    uint8_t idx = boxPage * BOX_PER_PAGE + i;
    if (idx >= BOX_SLOTS) break;
    int cx0 = PARTY_GRID_X + (i % 2) * (PARTY_CELL_W + 10);
    int cy0 = 88 + (i / 2) * (PARTY_CELL_H + 8);
    if (x < cx0 || x > cx0 + PARTY_CELL_W || y < cy0 || y > cy0 + PARTY_CELL_H) continue;
    if (boxSwapFrom) {           // a party slot is waiting: complete the trade
      if (party.slots[boxSwapFrom - 1].empty() && party.box[idx].empty()) {
        sfxPlay(SFX_DENY);
        return;
      }
      party.swapPartyBox(boxSwapFrom - 1, idx);
      boxSwapFrom = 0;
      boxSel = 0;
      sfxPlay(SFX_MEDAL);
      return;
    }
    // Otherwise open its SHEET. It used to go straight to the party, which is a
    // lot to happen from one tap and left nowhere to put RELEASE; the sheet
    // offers TO PARTY explicitly and shows what you are about to move.
    if (party.box[idx].empty()) { sfxPlay(SFX_DENY); return; }
    if (party.firstFree() < 0) {
      boxSel = idx + 1;          // party is full: go choose who steps out
      boxOpen = false;
      sfxPlay(SFX_TAP);
      return;
    }
    boxDetail = idx + 1;
    releaseConfirm = false;
    sfxPlay(SFX_TAP);
    return;
  }
  boxOpen = false;               // anywhere else backs out
  boxSwapFrom = 0;
  boxDetail = 0;
  releaseConfirm = false;
}

// ---------- party ----------

void drawPartySlot(int i, int x, int y) {
  const PartyMon &m = party.slots[i];
  gfx->fillRoundRect(x, y, PARTY_CELL_W, PARTY_CELL_H, 10,
                     m.empty() ? UI_TRACK : UI_WHITE);
  gfx->drawRoundRect(x, y, PARTY_CELL_W, PARTY_CELL_H, 10, UI_EDGE);
  if (m.empty()) {
    gfx->setTextColor(0x8410);
    gfx->setTextSize(2);
    gfx->setCursor(x + (PARTY_CELL_W - (int)strlen(T(S_PARTY_EMPTY)) * 12) / 2,
                   y + PARTY_CELL_H / 2 - 8);
    gfx->print(T(S_PARTY_EMPTY));
    return;
  }
  const uint8_t *th = thumbs.get(m.dex);
  if (th) drawThumb(th, x - 6, y - 3, 1, false);
  const DexEntry &d = DEX_TBL[m.dex];
  const char *nm = m.nick[0] ? m.nick : d.name;
  gfx->setTextColor(d.accent);
  gfx->setTextSize(1);
  gfx->setCursor(x + 62, y + 18);
  gfx->print(nm);
  if (m.shiny) {
    gfx->setTextColor(UI_BAR_WARN);
    gfx->setCursor(x + 62 + (int)strlen(nm) * 6 + 3, y + 18);
    gfx->print("*");
  }
  char lv[12];
  snprintf(lv, sizeof(lv), T(S_LVL_FMT), (unsigned)m.level);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(x + 62, y + 36);
  gfx->print(lv);
}

void renderParty() {
  uiMenuBackdrop();

  char head[24];
  snprintf(head, sizeof(head), T(S_PARTY_FMT), party.count());
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(3);
  gfx->setCursor(CX - (int)strlen(head) * 9, 42);
  gfx->print(head);

  // the box lives behind this button; it also shows how full it is, so the
  // player knows there is anything in there without opening it
  if (!partyPick) {
    char bl[24];
    snprintf(bl, sizeof(bl), T(S_BOX_FMT), party.boxCount(), BOX_SLOTS);
    bool armed = boxSwapFrom != 0;
    gfx->fillRoundRect(BOXBTN_X, BOXBTN_Y, BOXBTN_W, BOXBTN_H, 10,
                       armed ? UI_BAR_WARN : UI_BG_DAY);
    gfx->drawRoundRect(BOXBTN_X, BOXBTN_Y, BOXBTN_W, BOXBTN_H, 10, UI_EDGE);
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(2);
    gfx->setCursor(233 - (int)strlen(bl) * 6, BOXBTN_Y + 12);
    gfx->print(bl);
  }

  if (boxSel) {
    const PartyMon &b = party.box[boxSel - 1];
    char sw[44];
    snprintf(sw, sizeof(sw), T(S_BOX_SWAP),
             b.nick[0] ? b.nick : DEX_TBL[b.dex].name);
    gfx->setTextColor(UI_BAR_WARN);
    gfx->setTextSize(1);
    gfx->setCursor(CX - (int)strlen(sw) * 3, 72);
    gfx->print(sw);
  }

  // when a newcomer is waiting, say so instead of the usual hint
  if (partyPick) {
    gfx->setTextColor(UI_BAR_BAD);
    gfx->setTextSize(1);
    gfx->setCursor(CX - (int)strlen(T(S_PARTY_FULL)) * 3, 74);
    gfx->print(T(S_PARTY_FULL));
  }

  for (int i = 0; i < PARTY_SLOTS; i++) {
    int x = PARTY_GRID_X + (i % 2) * (PARTY_CELL_W + 10);
    int y = PARTY_GRID_Y + (i / 2) * (PARTY_CELL_H + 8);
    drawPartySlot(i, x, y);
  }

  // exit: an explicit button, always in the same place
  const char *ex = partyPick ? T(S_PARTY_LETGO) : T(S_CLOSE);
  gfx->fillRoundRect(PARTYCLOSE_X, PARTYCLOSE_Y, PARTYCLOSE_W, PARTYCLOSE_H, 12,
                     partyPick ? UI_BAR_BAD : UI_TRACK);
  gfx->drawRoundRect(PARTYCLOSE_X, PARTYCLOSE_Y, PARTYCLOSE_W, PARTYCLOSE_H, 12, UI_EDGE);
  gfx->setTextColor(partyPick ? UI_WHITE : UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(ex) * 6, PARTYCLOSE_Y + 14);
  gfx->print(ex);
  gfx->flush();
}

// ---------- teclado para renombrar ----------

static const char KB_KEYS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.-";  // 28 + DEL + OK = 30
#define KB_COLS 6
#define KB_X 40
#define KB_Y 150
#define KB_W 64
#define KB_H 52

// The keyboard is shared, so it has to be told what it is naming. It used to
// hardcode pet.rename() on commit, which is why a second caller needed this.
void openKeyboardFor(uint8_t target) {
  kbTarget = target;
  kbOpen = true;
  const char *cur = (target == KB_TRAINER) ? pet.trainerName : pet.nick;
  strncpy(nameBuf, cur, sizeof(nameBuf) - 1);
  nameBuf[sizeof(nameBuf) - 1] = 0;
  nameLen = strlen(nameBuf);
}
void openKeyboard() { openKeyboardFor(KB_PET); }

void renderKeyboard() {
  uiMenuBackdrop();
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_NAME)) * 6, 56);
  gfx->print(T(S_NAME));
  // buffer actual
  gfx->fillRoundRect(83, 84, 300, 40, 8, UI_WHITE);
  gfx->drawRoundRect(83, 84, 300, 40, 8, UI_EDGE);
  gfx->setTextSize(3);
  gfx->setCursor(95, 94);
  gfx->print(nameLen ? nameBuf : "_");

  for (int i = 0; i < 30; i++) {
    int x = KB_X + (i % KB_COLS) * KB_W, y = KB_Y + (i / KB_COLS) * KB_H;
    bool special = (i >= 28);
    gfx->fillRoundRect(x, y, KB_W - 6, KB_H - 6, 6, special ? UI_BAR_WARN : UI_WHITE);
    gfx->drawRoundRect(x, y, KB_W - 6, KB_H - 6, 6, UI_EDGE);
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(2);
    if (i < 28) {
      gfx->setCursor(x + KB_W / 2 - 9, y + KB_H / 2 - 10);
      gfx->print(KB_KEYS[i]);
    } else {
      const char *lab = (i == 28) ? "<-" : "OK";
      gfx->setCursor(x + KB_W / 2 - 15, y + KB_H / 2 - 10);
      gfx->print(lab);
    }
  }
  gfx->flush();
}

void keyboardTap(int16_t x, int16_t y) {
  int col = (x - KB_X) / KB_W, row = (y - KB_Y) / KB_H;
  if (col < 0 || col >= KB_COLS || row < 0 || row >= 5) return;
  int i = row * KB_COLS + col;
  if (i >= 30) return;
  if (i == 28) {  // borrar
    if (nameLen) nameBuf[--nameLen] = 0;
  } else if (i == 29) {  // OK
    if (kbTarget == KB_TRAINER) pet.renameTrainer(nameBuf);
    else pet.rename(nameBuf);
    kbOpen = false;
  } else if (nameLen < sizeof(nameBuf) - 1) {
    nameBuf[nameLen++] = KB_KEYS[i];
    nameBuf[nameLen] = 0;
  }
}

// ---------- galeria pokedex ----------

#define GAL_X 73
#define GAL_Y 84

// dibuja una miniatura centrada en su celda; sil=true la pinta en tinta
void drawThumb(const uint8_t *b, int x, int y, int s, bool sil) {
  uint8_t w = b[0], h = b[1], n = b[2];
  const uint8_t *pal = b + 3;
  const uint8_t *d = pal + n * 2;
  int ox = x + (GAL_CELL - w * s) / 2;
  int oy = y + (GAL_CELL - h * s) / 2;
  forSpriteRuns(d, w, h, sil, [&](int x, int y, int len, uint8_t idx) {
    uint16_t col = sil ? INK_K : (uint16_t)(pal[idx * 2] | (pal[idx * 2 + 1] << 8));
    gfx->fillRect(ox + x * s, oy + y * s, len * s, s, col);
  });
}

void renderGallery() {
  if (galleryDetail) {  // vista detalle: se redibuja siempre (animada)
    uiMenuBackdrop();
    const DexEntry &d = DEX_TBL[galleryDetail];
    bool reg = pet.isRegistered(galleryDetail);
    // Only registered species reveal their accent color; unknown species
    // keep the original silhouette and mystery label.
    const uint16_t accent = reg ? d.accent : UI_TRACK;
    gfx->fillRoundRect(62, 104, 342, 278, 24, UI_WHITE);
    gfx->drawRoundRect(62, 104, 342, 278, 24, lerp565(UI_INK, accent, 3, 4));
    for (int r = 109; r > 0; r -= 4)
      gfx->fillCircle(CX, 223, r, lerp565(accent, UI_WHITE, 7 + (109-r)*8/109, 16));
    gfx->drawCircle(CX, 223, 109, lerp565(accent, UI_WHITE, 3, 4));
    gfx->fillRoundRect(CX - 72, 301, 144, 15, 7, lerp565(accent, UI_WHITE, 4, 5));
    gfx->fillRoundRect(CX - 52, 303, 104, 7, 3, lerp565(accent, UI_WHITE, 2, 3));
    char head[24];
    snprintf(head, sizeof(head), "N.%03d %s%s", galleryDetail,
             pet.isShinyRegistered(galleryDetail) ? "*" : "", reg ? d.name : "???");
    gfx->setTextColor(reg ? d.accent : UI_INK);
    int glen = strlen(head);
    int gts = (glen <= 13) ? 3 : 2;  // auto-encoge nombres largos (no caben a t3)
    gfx->setTextSize(gts);
    gfx->setCursor(CX - glen * (gts == 3 ? 9 : 6), gts == 3 ? 56 : 60);
    gfx->print(head);
    if (reg && galleryPortrait.view.pixels) {
      const int left = CX - galleryPortrait.view.w / 2;
      const int top = 300 - galleryPortrait.view.h;
      galleryPortrait.view.draw([&](int x, int y, int len, uint16_t *row) {
        gfx->draw16bitRGBBitmap(left + x, top + y, row, len, 1);
      });
    } else if (galleryPmd.loaded) {
      // animado y a color si esta registrado; silueta estatica si no (estilo "?")
      drawPmdActM(galleryPmd, PMD_IDLE, CX, 300, reg ? millis() : 0, true, !reg, 6);
    } else {
      const uint8_t *t = thumbs.get(galleryDetail);
      if (t) {
        // Center the real thumbnail and keep its feet over the stage.
        int sc = 4;
        while (sc > 1 && (t[0] * sc > 210 || t[1] * sc > 172)) --sc;
        drawThumb(t, CX - GAL_CELL / 2,
                  300 - (GAL_CELL + t[1] * sc) / 2, sc, !reg);
      }
    }
    gfx->fillRoundRect(CX - 97, 390, 194, 42, 16, UI_WHITE);
    gfx->drawRoundRect(CX - 97, 390, 194, 42, 16, UI_EDGE);
    const char *backLabel = T(S_DETAIL_BACK);
    const int backLen = (int)strlen(backLabel);
    const int backSize = backLen <= 15 ? 2 : 1;
    gfx->setTextColor(UI_INK);
    gfx->setTextSize(backSize);
    gfx->setCursor(CX - backLen * 3 * backSize, 411 - 4 * backSize);
    gfx->print(backLabel);
    gfx->flush();
    return;
  }

  if (!galleryDirty) return;  // la rejilla es estatica
  galleryDirty = false;

  uiMenuBackdrop();
  // the region's own name and its own tally: "how much of Johto have I seen"
  // is the question you are actually asking here
  char head[32];
  const RegionInfo &grg = REGIONS[galleryRegion % GAL_REGIONS];
  snprintf(head, sizeof(head), "%s %u/%u", grg.name,
           pet.registeredCountIn(grg.lo, grg.hi), (unsigned)GAL_SPAN);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(head) * 9, 36);
  gfx->print(head);

  for (int r = 0; r < 4; r++) {
    for (int c = 0; c < 4; c++) {
      int16_t dex = GAL_LO + galleryPage * GAL_PER_PAGE + r * 4 + c;
      if (dex > GAL_HI || dex > DEX_COUNT) break;
      int x = GAL_X + c * GAL_CELL, y = GAL_Y + r * GAL_CELL;
      // Stay within the existing cell and let the round panel clip only the
      // same peripheral cells as before. The cards add no new touch targets.
      const bool known = pet.isRegistered(dex);
      const uint16_t card = known ? lerp565(DEX_TBL[dex].accent, UI_WHITE, 7, 8)
                                  : lerp565(UI_TRACK, UI_WHITE, 5, 6);
      gfx->fillRoundRect(x + 3, y + 3, GAL_CELL - 6, GAL_CELL - 6, 10, card);
      gfx->drawRoundRect(x + 3, y + 3, GAL_CELL - 6, GAL_CELL - 6, 10, UI_TRACK);
      const uint8_t *t = thumbs.get(dex);
      if (t) {
        drawThumb(t, x, y, 2, !pet.isRegistered(dex));
        if (pet.isShinyRegistered(dex)) {
          gfx->setTextColor(UI_BAR_WARN);
          gfx->setTextSize(2);
          gfx->setCursor(x + 62, y + 4);
          gfx->print("*");
        }
      } else {
        char num[8];
        snprintf(num, sizeof(num), "%u", (unsigned)dex);
        gfx->setTextColor(UI_TEXT_MUTED);
        gfx->setTextSize(2);
        gfx->setCursor(x + 24, y + 32);
        gfx->print(num);
      }
    }
  }
  // A page number, not a row of dots. 25 dots do not fit across the bottom of
  // a round panel -- the chord at that height is only ~228 px -- and counting
  // them to find where you are is worse than reading the number.
  char pg[24];
  snprintf(pg, sizeof(pg), "%d/%d", galleryPage + 1, (int)GAL_PAGES);
  gfx->setTextColor(UI_TEXT_MUTED);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(pg) * 6, 428);
  gfx->print(pg);
  gfx->flush();
}

void galleryTap(int16_t x, int16_t y) {
  if (galleryDetail) {  // volver a la rejilla
    galleryDetail = 0;
    unloadGalleryArt();
    galleryDirty = true;
    return;
  }
  if (y < 72) {  // tocar la cabecera = salir
    galleryOpen = false;
    unloadGalleryArt();
    return;
  }
  // C++ truncates negative division toward zero: guard the outer edges
  // before dividing or taps just above/left of the grid select cell zero.
  if (x < GAL_X || y < GAL_Y || x >= GAL_X + 4 * GAL_CELL || y >= GAL_Y + 4 * GAL_CELL) return;
  int c = (x - GAL_X) / GAL_CELL, r = (y - GAL_Y) / GAL_CELL;
  if (c < 0 || c > 3 || r < 0 || r > 3) return;
  int16_t dex = GAL_LO + galleryPage * GAL_PER_PAGE + r * 4 + c;
  if (dex > GAL_HI || dex > DEX_COUNT) return;
  galleryDetail = dex;
  unloadGalleryArt();
  const bool shiny = pet.isShinyRegistered(dex);
  // Never expose an unregistered species via the optional art path.
  if (!pet.isRegistered(dex) || !galleryPortrait.load(dex, shiny))
    galleryPmd.load(dex, shiny);
}

void drawBattery() {
  int pc = batPercent();
  if (pc < 0) return;  // sin bateria conectada
  int x = CX - 14, y = 12, w = 24, h = 11;
  bool charging = batCharging();
  uint16_t col = charging ? UI_BAR_OK
                 : (pc >= 40) ? inkColor()
                 : (pc >= 15) ? UI_BAR_WARN
                              : UI_BAR_BAD;
  gfx->drawRoundRect(x, y, w, h, 2, col);
  gfx->fillRect(x + w, y + 3, 3, 5, col);  // borne
  if (charging) {
    // rayo de carga (zigzag) en vez de la barra de nivel
    uint16_t bolt = C565(0xff, 0xd9, 0x4a);
    int bx = x + w / 2;
    gfx->fillTriangle(bx + 3, y + 1, bx - 4, y + 6, bx + 1, y + 6, bolt);
    gfx->fillTriangle(bx - 1, y + 5, bx + 4, y + 5, bx - 3, y + 10, bolt);
  } else {
    int fw = (w - 4) * pc / 100;
    if (fw > 0) gfx->fillRect(x + 2, y + 2, fw, h - 4, col);
  }
}

// Text that stays legible on the painted rooms: a dark edge around light letters.
void printEdged(const char *s, int x, int y, uint16_t fill, uint16_t edge, int w) {
  gfx->setTextColor(edge);
  for (int dy = -w; dy <= w; dy++)
    for (int dx = -w; dx <= w; dx++) {
      if (!dx && !dy) continue;
      gfx->setCursor(x + dx, y + dy);
      gfx->print(s);
    }
  gfx->setTextColor(fill);
  gfx->setCursor(x, y);
  gfx->print(s);
}

void drawHeader(const char *name, uint16_t nameColor, const char *msg) {
  drawBattery();
  const uint16_t edge = gNight ? C565(0, 0, 8) : C565(22, 28, 44);
  // the species colour, lightened so it holds up against the room, on a dark edge
  const uint16_t fill = gNight ? nameColor : lerp565(nameColor, UI_WHITE, 5, 8);
  gfx->setTextSize(3);
  printEdged(name, CX - strlen(name) * 9, 52, fill, edge, 2);
  gfx->setTextSize(2);
  printEdged(msg, CX - strlen(msg) * 6, 90, UI_WHITE, edge, 1);
}

// animacion de la ceremonia (10s): despedida = reverencia con corazones y se
// aleja caminando; escapada = se asusta y sale corriendo. Sustituye al idle.
void drawCeremony() {
  if (!pmd.loaded) { drawPet(); return; }  // respaldo si no hay sprite PMD
  uint32_t now = millis();
  float t = pet.ceremonyT();               // 0..1 a lo largo de los 10s
  bool panic = (pet.ceremony == CER_RUNAWAY);
  int x = CX, y = PET_GROUND;
  uint8_t act = PMD_IDLE;

  if (panic) {
    // final triste: penumbra azulada + lluvia
    for (int i = 0; i < 46; i++) {
      int rx = (i * 47 + now / 3) % 466;
      int ry = (i * 91 + now / 2) % 470;
      gfx->drawLine(rx, ry, rx - 3, ry + 12, C565(0x6a, 0x84, 0xb0));
    }
    bool fade = false;
    if (t < 0.30f) {                       // cabizbajo, temblando
      act = pmd.has(PMD_HURT) ? PMD_HURT : PMD_IDLE;
      x = CX + (int)(4 * sinf(now * 0.04f));
    } else {                               // se aleja despacio y se desvanece
      act = pmd.has(PMD_WALKL) ? PMD_WALKL : PMD_IDLE;
      x = CX - (int)(((t - 0.30f) / 0.70f) * (CX + 120));
      fade = (t > 0.6f) && ((now / 160) % 2 == 0);  // parpadea hacia la silueta
    }
    drawPmdAct(act, x, y, now, true, fade, 5);  // fade=silueta: se difumina al irse
    // lagrima cayendo del bicho
    if (t < 0.55f) {
      int ty = y - 150 + (int)((now / 6) % 40);
      gfx->fillRect(x + 6, ty, 3, 6, C565(0x9a, 0xc4, 0xe8));
    }
    return;
  }

  // despedida epica: halo dorado pulsante + chispas y corazones que ascienden
  int gcy = PET_GROUND - 96;
  for (int k = 0; k < 4; k++) {
    int r = 60 + k * 34 + (int)(10 * sinf(now * 0.02f));
    gfx->drawCircle(CX, gcy, r, C565(0xff, 0xdf, 0x8a));
  }
  for (int i = 0; i < 16; i++) {
    int px = (i * 71 + 28) % 466;
    int py = 410 - (int)((now / 8 + i * 70) % 360);   // suben y reaparecen abajo
    if (py < 30) continue;
    if (i % 4 == 0) drawMap(SPR_HEART, 32, px - 8, py - 8, 1, false);  // corazoncito
    else gfx->fillRect(px, py, 4, 4, (i % 2) ? C565(0xff, 0xe7, 0x9f) : C565(0xff, 0x9a, 0xc0));
  }

  if (t < 0.45f) {                         // reverencia / pose de despedida
    act = pmd.has(PMD_POSE) ? PMD_POSE : (pmd.has(PMD_NOD) ? PMD_NOD : PMD_IDLE);
  } else {                                 // se aleja por la derecha
    act = pmd.has(PMD_WALKR) ? PMD_WALKR : PMD_IDLE;
    x = CX + (int)(((t - 0.45f) / 0.55f) * (CX + 140));
  }
  drawPmdAct(act, x, y, now, true, false, 5);
  if (pet.showHeart())                     // corazon grande siguiendo al bicho
    drawMap(SPR_HEART, 32, x + 50, y - 190, 2, false);
}

// dialogo de decision (2 botones apilados): evolucionar/mantener o despedirse/quedaros
// The two confirm buttons' hit areas, so a test can hold them to UI_TAP_MIN and
// prove they do not overlap without restating the numbers.
void uiConfirmRects(int *b1Top, int *b1Bot, int *b2Top, int *b2Bot) {
  *b1Top = CONFIRM_B1_Y;
  *b1Bot = CONFIRM_B1_Y + CONFIRM_BTN_H;
  *b2Top = CONFIRM_B2_Y;
  *b2Bot = CONFIRM_B2_Y + CONFIRM_BTN_H;
}

// Draws the panel and its two buttons. sub1/sub2 are optional lines between the
// question and the buttons -- what the choice COSTS, which for anything
// irreversible has to be on screen before the tap, not after it.
void drawConfirmPanel(const char *q, const char *sub1, const char *sub2,
                      uint16_t subCol, const char *o1, uint16_t c1, uint16_t t1,
                      const char *o2, uint16_t c2, uint16_t t2) {
  // A9: the consequences (what an early retire costs) are essential, so they
  // are full-size text, word-wrapped; the card grows upward to make room. The
  // buttons -- and their tap areas -- do not move.
  char lines[6][28]; int n = 0;
  for (const char *s : { sub1, sub2 }) {
    if (!s) continue;
    const char *p = s;
    while (*p && n < 6) {
      int len = (int)strlen(p), cut = len;
      if (len > 24) { cut = 24; while (cut > 0 && p[cut] != ' ') cut--; if (!cut) cut = 24; }
      snprintf(lines[n++], sizeof(lines[0]), "%.*s", cut, p);
      p += cut; while (*p == ' ') p++;
    }
  }
  const int top = n ? CONFIRM_B1_Y - 50 - n * 20 : CONFIRM_Y;
  uiCard(CONFIRM_X, top, CONFIRM_W, CONFIRM_B2_Y + CONFIRM_BTN_H + 16 - top, 18);
  gfx->setTextColor(UI_TEXT);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(q) * 6, top + 16);
  gfx->print(q);
  gfx->setTextColor(subCol == UI_BAR_BAD ? UI_RED : subCol);
  for (int i = 0; i < n; i++) {
    gfx->setCursor(CX - (int)strlen(lines[i]) * 6, top + 40 + i * 20);
    gfx->print(lines[i]);
  }
  gfx->setTextColor(UI_TEXT);
  (void)t1; (void)t2;   // labels take the readable colour for their fill
  uiButtonFace(CONFIRM_BTN_X, CONFIRM_B1_Y, CONFIRM_BTN_W, CONFIRM_BTN_H, 14, c1);
  uiButtonLabel(CONFIRM_BTN_X, CONFIRM_B1_Y, CONFIRM_BTN_W, CONFIRM_BTN_H, o1, c1, 2);
  uiButtonFace(CONFIRM_BTN_X, CONFIRM_B2_Y, CONFIRM_BTN_W, CONFIRM_BTN_H, 14, c2);
  uiButtonLabel(CONFIRM_BTN_X, CONFIRM_B2_Y, CONFIRM_BTN_W, CONFIRM_BTN_H, o2, c2, 2);
}

void drawChoiceDialog() {
  const char *q, *o1, *o2;
  const char *sub1 = nullptr, *sub2 = nullptr;
  uint16_t c1, c2, t1, t2;
  if (choiceKind == 1) {  // evolucion
    q = T(S_EVO_Q); o1 = T(S_EVO_TAP); o2 = T(S_EVO_KEEP);
    c1 = UI_BAR_BAD; t1 = UI_WHITE; c2 = UI_TRACK; t2 = UI_INK;
  } else if (choiceKind == 3) {   // retirada a peticion
    q = T(S_RETIRE_Q); o1 = T(S_FAR_GO); o2 = T(S_FAR_STAY);
    c1 = UI_BAR_WARN; t1 = UI_INK; c2 = UI_BAR_OK; t2 = UI_WHITE;
    // The price, spelled out, and only when there is one: retiring a creature
    // that has already earned its farewell costs nothing and must not claim to.
    // An EARLY one now costs TWO things and says both -- the creature is not
    // banked at all, which is the half a player would not otherwise discover
    // until the party screen came up empty.
    if (!pet.retireIsFree()) { sub1 = T(S_RETIRE_COST); sub2 = T(S_RETIRE_GONE); }
  } else {                // despedida
    q = T(S_FAR_Q); o1 = T(S_FAR_GO); o2 = T(S_FAR_STAY);
    c1 = UI_BAR_WARN; t1 = UI_INK; c2 = UI_BAR_OK; t2 = UI_WHITE;
  }
  drawConfirmPanel(q, sub1, sub2, UI_BAR_BAD, o1, c1, t1, o2, c2, t2);
}

// boton-CTA rojo y grande para evolucionar (pulsa para llamar la atencion)
void drawEvolveButton() {
  uint32_t now = millis();
  int p = (int)(5 * sinf(now * 0.006f));  // late: -5..5
  int x = EVO_BTN_X - p, y = EVO_BTN_Y - p, w = EVO_BTN_W + 2 * p, h = EVO_BTN_H + 2 * p;
  gfx->fillRoundRect(x, y, w, h, 18, UI_BAR_BAD);
  gfx->drawRoundRect(x, y, w, h, 18, UI_WHITE);
  gfx->drawRoundRect(x + 2, y + 2, w - 4, h - 4, 16, UI_WHITE);
  gfx->setTextColor(UI_WHITE);
  gfx->setTextSize(3);
  const char *t = T(S_EVO_TAP);
  gfx->setCursor(CX - (int)strlen(t) * 9, y + h / 2 - 11);
  gfx->print(t);
}

// boton-CTA dorado de despedida: "<nombre> quiere decirte algo..."
void drawFarewellButton() {
  uint32_t now = millis();
  int p = (int)(4 * sinf(now * 0.005f));
  int x = FAR_BTN_X - p, y = FAR_BTN_Y - p, w = FAR_BTN_W + 2 * p, h = FAR_BTN_H + 2 * p;
  gfx->fillRoundRect(x, y, w, h, 16, UI_BAR_WARN);
  gfx->drawRoundRect(x, y, w, h, 16, UI_EDGE);
  char buf[52];
  const char *nm = pet.nick[0] ? pet.nick : DEX_TBL[pet.speciesId].name;
  snprintf(buf, sizeof(buf), T(S_FAREWELL_BTN), nm);
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(buf) * 6, y + h / 2 - 8);
  gfx->print(buf);
}


// The "evolve" answer: the pet changes species now and the old form is kept for
// the flash (ensureMon swaps the sprite packs on the next loop).
void startEvolution() {
  const int16_t old = pet.speciesId;
  pet.evolve();
  if (pet.speciesId != old) { evoPmd.load(old, pet.shiny); premEvoCelebrate = true; audioMusic(MUS_EVOLVE); }
}

// animacion epica de evolucion: halo radial + rayos giratorios + parpadeo del
// sprite acelerando + chispas que salen disparadas + fogonazo final
void drawEvolveFX(uint32_t now) {
  float t = pet.evolveT();          // 0..1
  int cx = CX, cy = PET_GROUND - 96;

  // halo radial que crece y pulsa
  int halo = 36 + (int)(t * 150) + (int)(8 * sinf(now * 0.02f));
  for (int k = 0; k < 4; k++) {
    int r = halo - k * 7;
    if (r > 0) gfx->drawCircle(cx, cy, r, UI_WHITE);
  }
  // rayos giratorios desde el centro del bicho
  float base = now * 0.004f;
  for (int i = 0; i < 12; i++) {
    float a = base + i * (float)(PI / 6);
    int len = 90 + (int)(70 * (0.5f + 0.5f * sinf(now * 0.012f + i)));
    gfx->drawLine(cx, cy, cx + (int)(cosf(a) * len), cy + (int)(sinf(a) * len), UI_WHITE);
  }
  // parpadeo entre la forma ANTERIOR y la NUEVA (siluetas), acelerando; al
  // final (t>0.9) se queda fija en la nueva para el fogonazo de revelado
  int period = 60 + (int)(220 * (1.0f - t));
  const bool oldPhase = t < 0.9f && ((now / period) % 2) == 0;
  bool showOld = oldPhase && evoPmd.loaded;
  if (prem.loaded) {
    // smooth outlines: the new form from its resident pack, the old one from
    // the outline captured before its pack was released
    uint16_t *fb = gfx->getFramebuffer();
    if (oldPhase && premEvoSil.valid()) {
      premium::blitShape(fb, LCD_WIDTH, LCD_HEIGHT, premEvoSil.a, nullptr, premEvoSil.w, premEvoSil.h,
                         cx - premEvoSil.ax, PET_GROUND - premEvoSil.ay, false, INK_K);
    } else if (showOld) {
      drawPmdActM(evoPmd, PMD_IDLE, cx, PET_GROUND, 0, true, true, 5);
    } else if (const uint8_t *img = prem.image(premium::A_IDLE, 0)) {
      const premium::ActInfo &a = prem.acts[premium::A_IDLE];
      premium::blitShape(fb, LCD_WIDTH, LCD_HEIGHT, img, prem.alpha, a.w, a.h, cx - a.ax, PET_GROUND - a.ay, false, INK_K);
    }
  } else if (showOld) drawPmdActM(evoPmd, PMD_IDLE, cx, PET_GROUND, 0, true, true, 5);
  else drawPmdAct(PMD_IDLE, cx, PET_GROUND, 0, true, true, 5);
  // chispas que salen disparadas
  for (int i = 0; i < 10; i++) {
    float a = i * (float)(PI / 5) + t * 4.0f;
    int d = (int)((now / 14 + i * 33) % 200);
    int sx = cx + (int)(cosf(a) * d), sy = cy + (int)(sinf(a) * d);
    gfx->fillRect(sx - 2, sy - 2, 5, 5, (i & 1) ? C565(0xff, 0xe0, 0x70) : UI_WHITE);
  }
  // fogonazo final antes de revelar la forma nueva
  if (t > 0.9f) gfx->fillCircle(cx, cy, (int)(300 * (t - 0.9f) / 0.1f), UI_WHITE);
}

void drawPet() {
  if (pmd.loaded) {
    drawPetPMD();
    return;
  }
  if (mon.loaded) {
    drawPetSD();
    return;
  }
  int fi = flashIdxForDex(pet.speciesId);
  if (fi < 0) {
    // sin SD y sin sprite de flash: aviso claro de que faltan sprites
    gfx->setTextColor(inkColor());
    gfx->setTextSize(6);
    gfx->setCursor(CX - 18, PET_CY - 80);
    gfx->print("?");
    gfx->setTextSize(2);
    const char *l1 = T(S_NO_SPRITES);
    gfx->setCursor(CX - (int)strlen(l1) * 6, PET_CY - 4);
    gfx->print(l1);
    const char *l2 = T(S_LOAD_SPRITES);
    gfx->setCursor(CX - (int)strlen(l2) * 6, PET_CY + 20);
    gfx->print(l2);
    return;
  }
  const Species &sp = SPECIES[fi];
  int s = sp.scale;
  int x = CX - 16 * s;
  int y = PET_CY - 16 * s;

  // animacion de evolucion: alterna la silueta de la forma anterior y la nueva
  if (pet.evolving()) {
    bool flash = (millis() / 300) % 2;
    int16_t showDex = (flash && pet.prevSpeciesId >= 0) ? pet.prevSpeciesId : pet.speciesId;
    int sfi = flashIdxForDex(showDex);
    if (sfi >= 0) {
      const Species &show = SPECIES[sfi];
      drawMap(show.sprite, SPRITE_H, CX - 16 * show.scale, PET_CY - 16 * show.scale, show.scale, flash);
    }
    return;
  }

  PetMood m = pet.mood();
  if (m == MOOD_HAPPY && (millis() / 500) % 2) y -= 6;  // saltito

  drawMap(sp.sprite, SPRITE_H, x, y, s, false);

  // expresiones superpuestas usando las anclas de la especie
  bool blink = (millis() % 3500 < 300);
  if (m == MOOD_SLEEPING || blink) {
    overlayEye(sp, x, y, s, sp.eyeColL);
    overlayEye(sp, x, y, s, sp.eyeColR);
  }
  if (m == MOOD_EATING) overlayMouth(sp, x, y, s, true);
  else if (m == MOOD_SAD) overlayMouth(sp, x, y, s, false);

  if (pet.showHeart()) drawMap(SPR_HEART, 32, x + 20 * s, y - 2 * s, 2, false);
}

// ---------- escena de bano ----------

void startBath() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || bathUntil) return;
  bathUntil = millis() + 3000;
  bathPending = true;
  sfxPlay(SFX_WATER);
  int cx = (int)beh.x;
  for (auto &b : bubbles) {
    b.x = cx - 70 + random(140);
    b.y = PET_GROUND - random(150);
    b.r = 8 + random(16);
    b.ph = random(64);
  }
}

void drawBath() {
  uint32_t now = millis();
  if (now > bathUntil) {
    bathUntil = 0;
    if (bathPending) {
      bathPending = false;
      pet.clean();
      // pose de alegria al quedar limpio
      if (pmd.has(PMD_POSE)) {
        beh.mode = 2;
        beh.act = PMD_POSE;
        beh.t0 = now;
        beh.until = now + pmdActTotalMs(pmd.acts[PMD_POSE]) * 2;
      }
    }
    return;
  }
  uint32_t left = bathUntil - now;
  if (left > 800) {
    // espuma: pompas meciendose y subiendo poco a poco
    float t = now / 220.0f;
    for (auto &b : bubbles) {
      int bx = b.x + (int)(sinf(t + b.ph) * 6);
      int by = b.y - (int)((3000 - left) / 90);
      if (prem.loaded) {
        // The premium character shows through: small see-through soap bubbles,
        // a rim and a glint each, instead of opaque foam blobs hiding it.
        const int r = 4 + b.r / 3;
        gfx->drawCircle(bx, by, r, UI_WHITE);
        gfx->drawCircle(bx, by, r - 1, 0xBF7F);
        gfx->fillCircle(bx - r / 3, by - r / 3, r / 4 > 0 ? r / 4 : 1, UI_WHITE);
        continue;
      }
      gfx->fillCircle(bx, by, b.r, UI_WHITE);
      gfx->drawCircle(bx, by, b.r, 0x7E3D);
      gfx->fillCircle(bx - b.r / 3, by - b.r / 3, b.r / 4, UI_BG_DAY);
    }
  } else {
    // las pompas revientan: destellos
    for (int i = 0; i < 8; i++) {
      auto &b = bubbles[i];
      int sx = b.x + (i % 3) * 6 - 6, sy = b.y - 18;
      uint16_t col = (i % 2) ? UI_BAR_WARN : UI_WHITE;
      gfx->fillRect(sx - 6, sy - 1, 13, 3, col);
      gfx->fillRect(sx - 1, sy - 6, 3, 13, col);
    }
  }
}

// ---------- mascota PMD: comportamiento ----------

uint32_t pmdActTotalMs(const PmdAct &a) {
  uint32_t t = 0;
  for (uint8_t i = 0; i < a.frames; i++) t += a.ms[i];
  return t ? t : 100;
}

uint8_t pmdFrameAt(const PmdAct &a, uint32_t t, bool loop) {
  uint32_t total = pmdActTotalMs(a);
  if (!loop && t >= total) return a.frames - 1;
  t %= total;
  uint8_t i = 0;
  while (t >= a.ms[i]) {
    t -= a.ms[i];
    i = (i + 1) % a.frames;
  }
  return i;
}

// dibuja una accion anclada por la base (centro-x, suelo) y devuelve su escala
// dibuja una accion de un PmdMon concreto (m); drawPmdAct usa el global pmd
void drawPmdActM(PmdMon &m, uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS) {
  const PmdAct &a = m.acts[actId];
  if (!a.frames || !a.data || !a.w || !a.h || !maxS) return;
  // Native scale is important for high-res frames. Keep even the largest
  // valid uint8_t-sized legacy frame drawable at 1x.
  uint8_t s = spriteFitScale(m.acts[PMD_IDLE].h, a.w, a.h, maxS, 255, 255);
  if (!s) return;
  uint8_t fi = pmdFrameAt(a, t, loop);
  const uint8_t *fr = a.data + (uint32_t)fi * a.w * a.h;
  // anclar por los pies (a.base), no por el alto del lienzo: asi las acciones
  // con padding distinto (Hurt, Eat...) quedan todas a la misma altura de suelo
  int x0 = cx - a.w * s / 2, y0 = groundY - (a.base ? a.base : a.h) * s;
  forSpriteRuns(fr, a.w, a.h, sil, [&](int x, int y, int len, uint8_t idx) {
    gfx->fillRect(x0 + x * s, y0 + y * s, len * s, s, sil ? INK_K : m.pal[idx]);
  });
}
void drawPmdAct(uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS) {
  drawPmdActM(pmd, actId, cx, groundY, t, loop, sil, maxS);
}

// ---------- Living Companion V1 (decisions live in companion.h) ----------

// bit n set = the creature has clip n; ms[n] = that clip's length in ms
static void cmpPmdInfo(uint16_t &mask, uint32_t *ms) {
  mask = 0;
  for (uint8_t a = 0; a < PMD_NACTS; a++) {
    ms[a] = 0;
    if (pmd.has(a)) { mask |= (uint16_t)(1u << a); ms[a] = pmdActTotalMs(pmd.acts[a]); }
  }
}

static uint8_t cmpNeed() {
  companion::Vitals v = { pet.fullness, pet.energy, pet.hygiene, pet.joy, pet.sleeping, pet.isEgg() };
  return companion::needOf(v);
}

// The on-screen box of a clip, scaled exactly as drawPmdActM scales it. The
// drawing code clamps against it and the clipping test measures against it.
bool pmdActBox(PmdMon &m, uint8_t actId, uint8_t maxS, int &w, int &h) {
  const PmdAct &a = m.acts[actId];
  if (!a.frames || !a.w || !a.h) return false;
  const uint8_t s = spriteFitScale(m.acts[PMD_IDLE].h, a.w, a.h, maxS, 255, 255);
  if (!s) return false;
  w = a.w * s;
  h = (a.base ? a.base : a.h) * s;
  return true;
}

// Starts a reaction unless something of higher priority is already playing.
bool companionOffer(uint8_t kind) {
  if (!pmd.loaded || pet.isEgg() || pet.sleeping || pet.ceremony || pet.evolving() || pet.eating()) return false;
  uint16_t mask; uint32_t ms[PMD_NACTS];
  cmpPmdInfo(mask, ms);
  const uint32_t now = millis();
  const companion::Anim a = companion::planReaction(kind, mask, ms, now, cmpOv.petFlip & 1);
  if (!cmpOv.offer(a, now)) return false;
  beh.mode = 0; beh.fx = 0; beh.t0 = now;
  beh.until = now + a.dur + 600;          // then a quiet moment, not an instant new gesture
  return true;
}

// A direct touch outranks everything spontaneous or automatic.
void companionInterrupt() {
  cmpGreet.cancel();
  if (cmpOv.cur.prio < companion::P_CARESS) cmpOv.cancel();
  if (beh.mode == 2) { beh.mode = 0; beh.fx = 0; beh.until = millis() + 1500; }
}

// A caress: one short affectionate reaction + the existing heart and purr.
// Rapid tapping still earns the hearts and bond (Pet::caress) but does not
// restart a reaction that is still in its first 60%.
void companionPet() {
  if (pet.sleeping || pet.isEgg() || pet.ceremony) return;
  const uint32_t now = millis();
  const companion::Anim &c = cmpOv.cur;
  if (c.kind == companion::RX_PET && c.active(now) && now - c.t0 < c.dur * 6 / 10) return;
  cmpOv.petFlip ^= 1;
  const bool started = companionOffer(companion::RX_PET);
  if ((started || !pmd.loaded) && now - cmpLastPurr >= 900) { sfxPlay(SFX_PURR); cmpLastPurr = now; }
}

// Per-frame bookkeeping: detects a return home and a return from an activity.
void companionLoop(uint32_t now) {
  // lastInteract can be stamped a hair after `now` was read this iteration
  cmpGreet.observe(now, lastInteract > now ? 0 : now - lastInteract);
  if (pet.sleeping || pet.isEgg()) cmpGreet.cancel();
  const uint8_t cur = uiCurrentScreen();
  if (cur == SCR_MAIN && cmpPrevScreen != SCR_MAIN) {
    const bool fromActivity = cmpPrevScreen == SCR_BATTLE || cmpPrevScreen == SCR_WIN || cmpPrevScreen == SCR_GAME;
    if (fromActivity && pet.activitySeq != cmpSeenActSeq) {
      if (companionOffer(pet.activityGood ? companion::RX_CELEBRATE : companion::RX_ENCOURAGE) && pet.activityGood)
        sfxPlay(SFX_HEART);
    }
  }
  if (cur == SCR_MAIN) cmpSeenActSeq = pet.activitySeq;  // results noted elsewhere are not "just returned"
  cmpPrevScreen = cur;
}

// elige el siguiente capricho del bicho cuando esta contento
void behNext() {
  const uint32_t now = millis();
  beh.t0 = now;
  beh.fx = 0;
  uint16_t mask; uint32_t ms[PMD_NACTS];
  cmpPmdInfo(mask, ms);
  const uint8_t need = cmpNeed();
  const companion::Profile pr = companion::adjustFor(companion::profileFor(pet.speciesId), (companion::Need)need);
  const companion::Beat b = companion::nextBeat(cmpDir, pr, (companion::Need)need, mask, ms, (int)beh.x, now,
                              (uint32_t)random(0x7fffffff), (uint32_t)random(0x7fffffff), (uint32_t)random(0x7fffffff));
  if (b.kind == companion::BEAT_WALK) {
    beh.mode = 1;
    beh.targetX = b.targetX;
    beh.lastWalkFrame = now;
    beh.walkElapsed = 0;
    beh.until = now + b.durationMs;
  } else if (b.kind == companion::BEAT_GESTURE) {
    beh.mode = 2;
    beh.act = b.act;
    beh.fx = b.fx;
    beh.until = now + b.durationMs;
  } else {
    beh.mode = 0;
    beh.until = now + b.durationMs;
  }
}

#ifndef ARDUINO
// Read-only windows onto the creature's behaviour, for host tests and the
// recorder. They compile out of the firmware image.
uint8_t emuBehMode() { return beh.mode; }
uint8_t emuBehAct() { return beh.act; }
uint8_t emuBehFx() { return beh.fx; }
float emuBehX() { return beh.x; }
void emuSetBehX(float x) { beh.x = x; beh.targetX = x; beh.mode = 0; beh.until = millis() + 100000; }
int emuLastPetPx = 0, emuLastPetPy = 0;
uint8_t emuLastPetAct = 0;
void emuWalkPilot(int x, bool right, uint32_t elapsed) {
  const uint32_t now = millis();
  beh.x = x;
  beh.targetX = right ? 325 : 150;
  beh.mode = 1;
  beh.until = now + 10000;
  beh.lastWalkFrame = now;
  beh.walkElapsed = elapsed;
}
#endif
// A quiet, wordless hint of what the creature wants. Appears for a few seconds
// out of every several, never flashes, and carries no text or alarm.
void drawNeedCue(uint32_t now, uint8_t need, int cx, int ground) {
  int bw = 0, bh = 0;
  if (prem.loaded) { bw = 140; bh = prem.acts[premium::A_IDLE].ay; }   // the bulb's top
  else if (!pmdActBox(pmd, PMD_IDLE, 5, bw, bh)) return;
  const int top = ground - bh;
  if (need == companion::NEED_HUNGRY) {            // a berry it is thinking about
    const int ph = companion::cuePhase(now, 11000, 2600);
    if (ph < 0) return;
    const int edge = ph < 500 ? ph : (1000 - ph < 500 ? 1000 - ph : 500);   // grow in, shrink out
    const int bob = (int)(3 * sinf(ph * 0.012f));
    const int x = cx + 36, y = top - 26 - bob;
    const int R = 4 + edge * 18 / 500;             // thought bubble, up to 22 px
    gfx->fillCircle(x - 26, y + 30, 3, UI_WHITE);  // the two small trailing bubbles
    gfx->fillCircle(x - 17, y + 19, 5, UI_WHITE);
    gfx->fillCircle(x, y, R, UI_WHITE);
    gfx->drawCircle(x, y, R, C565(170, 175, 190));
    const int r = edge * 13 / 500;                 // the berry inside it
    if (r >= 2) {
      gfx->fillCircle(x, y + 1, r, C565(194, 56, 51));
      if (r > 5) {
        gfx->fillCircle(x - r / 3, y - r / 3, 1, C565(250, 220, 210));
        gfx->drawLine(x, y + 1 - r, x + 4, y - r - 3, C565(74, 128, 48));
      }
    }
  } else if (need == companion::NEED_SLEEPY) {     // soft z's drifting up
    const int ph = companion::cuePhase(now, 7000, 3400);
    if (ph < 0) return;
    gfx->setTextColor(inkColor());
    gfx->setTextSize(3);
    gfx->setCursor(cx + bw / 2 - 10, top + 30 - ph / 50);
    gfx->print("z");
    if (ph > 280) {
      gfx->setTextSize(4);
      gfx->setCursor(cx + bw / 2 + 6, top + 6 - (ph - 280) / 50);
      gfx->print("z");
    }
  } else if (need == companion::NEED_DIRTY && beh.mode == 2 && beh.fx == companion::FX_SHAKE) {
    for (int i = 0; i < 4; i++) {                  // a few specks shaken loose
      const int side = (i & 1) ? 1 : -1;
      const int x = cx + side * (bw / 2 + 4 + i * 5);
      const int y = ground - bh / 2 + (i * 17) % 30 - 15 + (int)((now / 90 + i) % 3) * 2;
      gfx->fillRect(x, y, 3, 3, C565(140, 110, 70));
    }
  }
}

#ifndef ARDUINO
uint8_t emuLastPremAct = 0xFF;
bool emuLastPremFlip = false;
int emuLastPremX0 = 0, emuLastPremY0 = 0, emuLastPremW = 0, emuLastPremH = 0;
#endif
// One premium frame, its anchor on (cx, groundY). False if the pack turns out
// damaged: it is dropped and the ordinary sprite takes over from then on.
static bool premDrawPack(premium::Pack &pk, uint8_t act, uint32_t t, bool loop, bool flip, int cx, int groundY) {
  if (!pk.has(act)) act = premium::A_IDLE;
  const uint8_t f = pk.frameAt(act, t, loop);
  const uint8_t *img = pk.image(act, f);
  if (!img) { pk.unload(); return false; }
  const premium::ActInfo &a = pk.acts[act];
  const int x0 = flip ? cx - (a.w - 1 - a.ax) : cx - a.ax;
  const int y0 = groundY - a.ay;
  premium::blit(gfx->getFramebuffer(), LCD_WIDTH, LCD_HEIGHT, img, a.w, a.h, x0, y0, flip, pk.shown, pk.alpha);
#ifndef ARDUINO
  if (&pk == &prem) {
    emuLastPremAct = act; emuLastPremFlip = flip;
    emuLastPremX0 = x0; emuLastPremY0 = y0; emuLastPremW = a.w; emuLastPremH = a.h;
  }
#endif
  return true;
}

bool premDraw(uint8_t act, uint32_t t, bool loop, bool flip, int cx, int groundY) {
  return premDrawPack(prem, act, t, loop, flip, cx, groundY);
}

// The premium character on the home screen. The companion still decides what
// happens (act, overlay, gesture); premium::Director picks the clip that shows
// it, adding the transitions the PMD sprites never had.
void drawPetPremium(uint32_t now, PetMood mood, bool calm, uint8_t need, uint8_t act) {
  premium::In in;
  in.now = now;
  if (!calm) in.base = mood == MOOD_SLEEPING ? premium::B_SLEEP : premium::B_EAT;
  else if (bathUntil && now < bathUntil) in.base = premium::B_BATH;
  else if (act == PMD_WALKL || act == PMD_WALKR) in.base = premium::B_WALK;
  in.walkDir = act == PMD_WALKR ? 1 : (act == PMD_WALKL ? -1 : 0);
  if (calm && cmpOv.active(now)) {
    in.shot = premium::reactionFor(cmpOv.cur.kind, cmpOv.petFlip, companion::archetypeFor(pet.speciesId));
    in.shotKey = cmpOv.cur.t0 | 1u;
  } else if (calm && beh.mode == 2) {
    in.shot = premium::gestureFor(beh.act, beh.fx, need, beh.t0, companion::archetypeFor(pet.speciesId));
    in.shotKey = beh.t0 | 1u;
  }
  in.sleepy = calm && need == companion::NEED_SLEEPY;
  const premium::Out o = premDir.update(prem, in);
  // The character is wider than the PMD sprite: the companion's floor range
  // (150..325) maps proportionally onto 168..298, clear of the side buttons.
  // The companion's floor range (150..325) maps onto the band where this
  // character fits clear of the bezel and the side buttons (measured at load).
  int px = prem.floorLo + (int)lroundf((beh.x - 150.0f) * (prem.floorHi - prem.floorLo) / (325 - 150));
  if (px < prem.floorLo) px = prem.floorLo;
  if (px > prem.floorHi) px = prem.floorHi;
  prem.setNight(gNight);
  if (!premDraw(o.act, o.t, o.loop, o.flip, px, PET_GROUND)) return;
#ifndef ARDUINO
  emuLastPetPx = px; emuLastPetPy = PET_GROUND; emuLastPetAct = act;
#endif
  if (calm && need != companion::NEED_NONE) drawNeedCue(now, need, px, PET_GROUND);
  if (pet.showHeart()) drawMap(SPR_HEART, 32, px + (o.flip ? -4 : -60), PET_GROUND - 200, 2, false);
}

void drawPetPMD() {
  uint32_t now = millis();

  if (pet.evolving()) {
    drawEvolveFX(now);
    return;
  }
  if (evoPmd.loaded) evoPmd.unload();  // termino la evolucion: libera la forma anterior
  if (premEvoCelebrate) {               // the new form greets its first moment with a little celebration
    premEvoCelebrate = false;
    premEvoSil.release();
    companionOffer(companion::RX_CELEBRATE);
  }

  const PetMood mood = pet.mood();
  // HAPPY and SAD share one calm body-language path: "sad" is no longer a
  // flinching HURT pose, it is the same relaxed creature showing a quiet need.
  const bool calm = (mood == MOOD_HAPPY || mood == MOOD_SAD);
  const bool wasCalm = (beh.mood == MOOD_HAPPY || beh.mood == MOOD_SAD);
  if (mood != beh.mood) {
    beh.mood = mood;
    beh.moodSince = now;
    if (!(calm && wasCalm)) {
      beh.mode = 0;
      beh.fx = 0;
      beh.t0 = now;
      beh.until = now + 2000;
    }
  }
  const uint8_t need = calm ? cmpNeed() : (uint8_t)companion::NEED_NONE;

  uint8_t act = PMD_IDLE;
  uint32_t elapsed = now - beh.t0;
  bool loop = true;
  int offX = 0, offY = 0;
  if (!calm) {
    cmpOv.cancel();                       // sleeping / eating own the creature
    elapsed = now - beh.moodSince;
    const uint8_t pose = mood == MOOD_SLEEPING ? PMD_SLEEP : PMD_EAT;
    if (pmd.has(pose)) act = pose;
  } else {
    // welcome home: only on a clear moment, never over care, never over sleep
    if (cmpGreet.pending) {
      const bool careBusy = bathUntil || pet.showHeart() || (feedMenuUntil && now < feedMenuUntil) ||
                            (choiceKind && now < choiceUntil) || confirmUntil;
      if (cmpGreet.take(now, !careBusy && !cmpOv.active(now), pet.sleeping) &&
          companionOffer(companion::RX_GREET)) {
        sfxPlay(SFX_HEART);
        homeTuneOnGreeting();     // and, by day, the home tune once
      }
    }
    if (cmpOv.active(now)) {
      act = cmpOv.cur.act;
      elapsed = now - cmpOv.cur.t0;
      offX = companion::swayX(cmpOv.cur, now);
      offY = companion::bobY(cmpOv.cur, now);
    } else {
      if (now > beh.until) behNext();
      elapsed = now - beh.t0;
      if (beh.mode == 1) {
        const float distance = beh.targetX - beh.x;
        const uint8_t walk = distance > 0 ? PMD_WALKR : PMD_WALKL;
        const uint32_t sinceFrame = now - beh.lastWalkFrame;
        // Pause through a hidden screen or a long stall rather than jumping.
        const uint32_t delta = sinceFrame > 250 ? 0 : sinceFrame;
        if (pmd.has(walk)) {
          // One loop covers a fixed stretch of floor at the authored cadence. The
          // premium walk has its own stride, and stands still through its turns,
          // starts and stops so planted feet never skate.
          float step;
          if (prem.loaded && prem.has(premium::A_WALK))
            step = premDir.holding() ? 0.0f
                 : prem.walkPx / (prem.floorHi > prem.floorLo ? (prem.floorHi - prem.floorLo) / 175.0f : 1.0f) * delta /
                   prem.totalMs(premium::A_WALK);
          else
            step = 44.0f * delta / pmdActTotalMs(pmd.acts[walk]);
          if (step < fabsf(distance)) {
            beh.x += distance > 0 ? step : -step;
            beh.lastWalkFrame = now;
            beh.walkElapsed += delta;
            act = walk;
            elapsed = beh.walkElapsed;
          } else {
            beh.x = beh.targetX;
          }
        }
        if (act == PMD_IDLE) {
          beh.mode = 0;
          beh.t0 = now;
          beh.until = now + 2000;
          elapsed = 0;
        }
      } else if (beh.mode == 2 && pmd.has(beh.act)) {
        act = beh.act;
        loop = (beh.fx == companion::FX_SHAKE);
        if (beh.fx == companion::FX_SHAKE)       // a small, quick shake: +-3 px
          offX = (int)lroundf(3.0f * sinf((now - beh.t0) * 0.045f));
      }
      if (need == companion::NEED_SLEEPY && act == PMD_IDLE) {
        elapsed /= 2;                            // moves in slow motion...
        offY += 2;                               // ...and sits a little low
      }
    }
  }

  if (prem.loaded) {
    drawPetPremium(now, mood, calm, need, act);
    if (prem.loaded) return;               // else the pack was damaged: draw the PMD clip
  }

  // Keep the whole sprite inside the round panel, whatever clip is playing.
  int px = (int)beh.x + offX;
  const int py = PET_GROUND + offY;
  {
    int bw, bh;
    if (pmdActBox(pmd, act, 5, bw, bh)) px = companion::clampCenterX(px, py, bw, bh);
  }
#ifndef ARDUINO
  emuLastPetPx = px; emuLastPetPy = py; emuLastPetAct = act;
#endif
  drawPmdAct(act, px, py, elapsed, loop, false, 5);
  if (mood == MOOD_EATING && act == PMD_IDLE) {
    // Some forms never received an Eat clip. Show the berry being eaten
    // alongside their own idle art, including when the pet is shiny.
    const int x = px + 48;
    const int y = PET_GROUND - 29;
    const uint32_t bite = elapsed % 560;
    if (bite < 300) {
      gfx->fillCircle(x - bite / 24, y, 8 - bite / 65, C565(194, 56, 51));
      gfx->drawLine(x - bite / 24, y - 5, x + 4 - bite / 24, y - 9, C565(74, 128, 48));
    } else if (bite < 450) {
      const int drift = (bite - 300) / 33;
      gfx->fillCircle(x - 12 - drift, y - drift, 2, C565(249, 183, 122));
      gfx->fillCircle(x - 8 + drift, y + drift, 2, C565(194, 56, 51));
    }
  }

  if (calm && need != companion::NEED_NONE) drawNeedCue(now, need, px, py);
  if (pet.showHeart()) drawMap(SPR_HEART, 32, px + 50, PET_GROUND - 190, 2, false);
}

// sprite animado desde la SD: zoom entero por pixel, frames a su ritmo
void drawPetSD() {
  int s = mon.scale;
  int w = mon.w * s, h = mon.h * s;
  int x = CX - w / 2;
  int y = PET_CY - h / 2;

  bool sil = false;
  if (pet.evolving()) {
    sil = (millis() / 300) % 2;
  } else if (pet.mood() == MOOD_HAPPY && (millis() / 500) % 2) {
    y -= 6;  // saltito
  }

  uint16_t fm = mon.frameMs ? mon.frameMs : 100;
  uint16_t fi = pet.sleeping ? 0 : (millis() / fm) % mon.frames;
  const uint8_t *fr = mon.data + (uint32_t)fi * mon.w * mon.h;
  for (int r = 0; r < mon.h; r++) {
    const uint8_t *row = fr + r * mon.w;
    for (int c = 0; c < mon.w; c++) {
      uint8_t idx = row[c];
      if (idx == 0xFF) continue;
      gfx->fillRect(x + c * s, y + r * s, s, s, sil ? INK_K : mon.pal[idx]);
    }
  }

  // emotes en vez de expresiones (los sprites importados no tienen anclas)
  if (pet.showHeart()) drawMap(SPR_HEART, 32, x + w - 30, y - 50, 2, false);
}

// ojo cerrado: borra el ojo 3x4 y dibuja el parpado
void overlayEye(const Species &sp, int x, int y, int s, int col) {
  gfx->fillRect(x + col * s, y + sp.eyeRow * s, 3 * s, 4 * s, sp.bodyColor);
  gfx->fillRect(x + col * s, y + (sp.eyeRow + 2) * s, 3 * s, s, INK_K);
}

// borra la sonrisa base y pinta boca abierta (comer) o ceno (triste)
void overlayMouth(const Species &sp, int x, int y, int s, bool open) {
  int mc = sp.mouthCol, mr = sp.mouthRow;
  gfx->fillRect(x + (mc - 3) * s, y + mr * s, 7 * s, 2 * s, sp.bodyColor);
  if (open) {
    gfx->fillRect(x + (mc - 2) * s, y + mr * s, 5 * s, 2 * s, INK_K);
  } else {
    gfx->fillRect(x + (mc - 2) * s, y + mr * s, 5 * s, s, INK_K);
    gfx->fillRect(x + (mc - 3) * s, y + (mr + 1) * s, s, s, INK_K);
    gfx->fillRect(x + (mc + 3) * s, y + (mr + 1) * s, s, s, INK_K);
  }
}

void drawPoops() {
  for (int i = 0; i < pet.poops; i++) {
    drawMap(SPR_POOP, 32, 36 + i * 46, 244, 2, false);
  }
}

void drawBars() {
  drawBar(78, 318, T(S_BAR_FOOD), pet.fullness);
  drawBar(244, 318, T(S_BAR_JOY), pet.joy);
  drawBar(78, 346, T(S_BAR_ENE), pet.energy);
  drawBar(244, 346, T(S_BAR_HYG), pet.hygiene);
}

void drawBar(int x, int y, const char *label, uint8_t val) {
  gfx->setTextColor(gNight ? UI_INK_NIGHT : UI_TEXT);
  gfx->setTextSize(2);
  gfx->setCursor(x, y);
  gfx->print(label);
  // +54: a clear gap after a 4-letter label (it used to touch the bar)
  const uint16_t fill = (val >= 50) ? UI_GREEN : (val >= 25) ? UI_GOLD : UI_RED;
  uiBar(x + 54, y - 1, 94, 17, val, fill);
}

// The care panel under the room: warm paper by day, deep evening blue at night,
// with a soft shadow cast onto the room so the two read as one object.
void drawHomePanel() {
  const uint16_t bg = gNight ? C565(34, 37, 60) : UI_PAPER;
  uint16_t *fb = gfx->getFramebuffer();
  for (int k = 1; k <= 6; k++) {                     // shadow on the 6 rows above
    uint16_t *row = fb + (size_t)(312 - k) * 466;
    for (int x = 0; x < 466; x++) if (row[x]) row[x] = lerp565(row[x], 0x0000, 7 - k, 16);
  }
  gfx->fillRect(0, 312, 466, 154, bg);
  gfx->drawFastHLine(0, 312, 466, gNight ? C565(18, 20, 34) : UI_EDGE_SOFT);
  gfx->drawFastHLine(0, 313, 466, gNight ? C565(56, 60, 92) : UI_WHITE);
}

// Kids build: two always-visible side buttons so nobody has to remember a swipe.
// Left = BATTLE (gym ladder), right = MENU (everything else).
#define SIDE_R 26
#define SIDE_LX 46
#define SIDE_RX 420
#define SIDE_Y 236
void drawSideButtons() {
  if (pet.sleeping || pet.isEgg()) return;
  uint16_t ink = UI_EDGE;  // warm dark brown, day or night
  // soft contact shadows so the two buttons sit on the room rather than float
  gfx->fillCircle(SIDE_LX + 2, SIDE_Y + 4, SIDE_R, lerp565(0x0000, C565(60, 40, 30), 1, 2));
  gfx->fillCircle(SIDE_RX + 2, SIDE_Y + 4, SIDE_R, lerp565(0x0000, C565(60, 40, 30), 1, 2));
  // BATTLE: a ball (red top, white bottom)
  gfx->fillCircle(SIDE_LX, SIDE_Y, SIDE_R, UI_WHITE);
  for (int dy = -SIDE_R + 2; dy < 0; dy++) {
    int hw = (int)sqrtf((float)((SIDE_R - 1) * (SIDE_R - 1) - dy * dy));
    gfx->drawFastHLine(SIDE_LX - hw, SIDE_Y + dy, 2 * hw, 0xE0A3);
  }
  gfx->drawFastHLine(SIDE_LX - SIDE_R + 1, SIDE_Y, 2 * SIDE_R - 2, ink);
  gfx->fillCircle(SIDE_LX, SIDE_Y, 8, UI_WHITE);
  gfx->drawCircle(SIDE_LX, SIDE_Y, 8, ink);
  gfx->drawCircle(SIDE_LX, SIDE_Y, SIDE_R, ink);
  gfx->drawCircle(SIDE_LX, SIDE_Y, SIDE_R - 1, ink);
  // MENU: a 2x2 grid of rounded tiles in the warm accent
  gfx->fillCircle(SIDE_RX, SIDE_Y, SIDE_R, UI_PAPER);
  gfx->drawCircle(SIDE_RX, SIDE_Y, SIDE_R, ink);
  gfx->drawCircle(SIDE_RX, SIDE_Y, SIDE_R - 1, ink);
  for (int i = 0; i < 4; i++)
    gfx->fillRoundRect(SIDE_RX - 15 + (i % 2) * 17, SIDE_Y - 15 + (i / 2) * 17, 13, 13, 4, i == 0 ? UI_ACCENT : ink);
  // readable labels (they were 6 px pixel text): bold, light on a dark edge
  gfx->setTextSize(2);
  printEdged("BATTLE", SIDE_LX - 36, SIDE_Y + SIDE_R + 7, UI_WHITE, ink, 1);
  printEdged("MENU", SIDE_RX - 24, SIDE_Y + SIDE_R + 7, UI_WHITE, ink, 1);
}

bool sideButtonTap(int16_t x, int16_t y) {
  if (pet.sleeping || pet.isEgg() || pet.ceremony || confirmUntil) return false;
  int r = SIDE_R + 14;                                   // generous finger target
  if (abs(x - SIDE_LX) < r && abs(y - SIDE_Y) < r + 8) {
    // The poop sprites are drawn across the lower-left edge of this generous
    // target. Let their visible pixels win the overlap instead of opening Gyms.
    for (uint8_t i = 0; i < pet.poops; ++i) {
      const int px = 36 + i * 46;
      if (x >= px && x < px + 64 && y >= 244 && y < 308) return false;
    }
    sfxPlay(SFX_TAP); gymOpen = true; gymPick = true; gymPage = 0; rpickPage = 0; return true;
  }
  if (abs(x - SIDE_RX) < r && abs(y - SIDE_Y) < r + 8) {
    sfxPlay(SFX_TAP); menuOpen = true; return true;
  }
  return false;
}

void drawButtons() {
  for (int i = 0; i < BTN_COUNT; i++) {
    bool off = uiButtonDisabled(i);   // durmiendo solo funciona LUZ
    int bx = buttons[i].cx - BTN_HALF, by = buttons[i].cy - BTN_HALF;
    // asleep: the LIGHT glows gold (the one live button), the rest go quiet
    const uint16_t face = off ? C565(52, 56, 86) : (pet.sleeping ? UI_GOLD : UI_WHITE);
    uiButtonFace(bx, by, 2 * BTN_HALF, 2 * BTN_HALF, 16, face);
    if (!off) drawMap(buttons[i].icon, 16, buttons[i].cx - 16, buttons[i].cy - 18, 2, false);
    // a need that is running low marks its button with a small, still dot
    const bool low = !pet.sleeping && ((i == BTN_FOOD && pet.fullness < 25) || (i == BTN_LIGHT && pet.energy < 25) ||
                                       (i == BTN_BATH && pet.hygiene < 25));
    if (low) {
      gfx->fillCircle(bx + 2 * BTN_HALF - 6, by + 6, 8, UI_RED);
      gfx->drawCircle(bx + 2 * BTN_HALF - 6, by + 6, 8, UI_WHITE);
      gfx->fillRect(bx + 2 * BTN_HALF - 7, by + 1, 3, 6, UI_WHITE);
      gfx->fillRect(bx + 2 * BTN_HALF - 7, by + 9, 3, 3, UI_WHITE);
    }
  }
}

const char *eggMsg() {
  switch (pet.eggCracks()) {
    case 0: return T(S_EGG_TOUCH);
    case 1: return T(S_EGG_MOVES);
    default: return T(S_EGG_ALMOST);
  }
}

const char *statusMsg() {
  if (pet.evolving()) return T(S_EVOLVING);
  if (bathUntil) return "Splish splash!";  // onomatopeya universal
  if (pet.sleeping) return "Zzz...";
  if (pet.eating()) return T(S_EATING);
  if (pet.showHeart()) return T(S_LIKES);
  if (pet.fullness < 25) return T(S_HUNGRY);
  if (pet.hygiene < 25) return T(S_NEEDS_BATH);
  if (pet.energy < 25) return T(S_EXHAUSTED);
  if (pet.joy < 25) return T(S_SAD);
  if (pet.weight > 60) return T(S_CHUBBY);
  if (pet.shiny && pet.ageMinutes < 15) return T(S_IS_SHINY);
  return T(S_HAPPY);
}

// dibuja un mapa de n x n pixeles escalado; silhouette=true lo pinta en tinta
// An 8bpp indexed avatar, same shape as the badge art: 0xFF is transparent.
void drawAvatar(uint8_t which, int x, int y, int s) {
  const AvatarArt &a = AVATARS[which % AVATAR_COUNT];
  for (int r = 0; r < AVATAR_PX; r++)
    for (int c = 0; c < AVATAR_PX; c++) {
      uint8_t v = a.idx[r * AVATAR_PX + c];
      if (v == 0xFF) continue;
      gfx->fillRect(x + c * s, y + r * s, s, s, a.pal[v]);
    }
}

void drawMap(const char *const *map, int n, int x, int y, int s, bool silhouette) {
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      char ch = map[r][c];
      if (ch == '.') continue;
      gfx->fillRect(x + c * s, y + r * s, s, s, silhouette ? INK_K : spriteColor(ch));
    }
  }
}
