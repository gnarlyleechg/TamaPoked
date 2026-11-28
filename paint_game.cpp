#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "i18n.h"
#include "paint_game.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(TAMAPOKE_EMULATOR)
#include <errno.h>
#else
#include <FS.h>
#include <SD_MMC.h>
#endif

extern Arduino_Canvas *gfx;
extern bool sdReady;

bool paintOpen = false;

namespace {
constexpr int PAINT_CX = 233;
constexpr int PAINT_CY = 228;
constexpr int PAINT_R = 160;
constexpr uint16_t PAINT_BG = 0xF77C;       // same warm background as the game
constexpr uint16_t PAINT_INK = 0x2946;
constexpr uint16_t PAINT_TRACK = 0xDE97;
constexpr uint16_t PAINT_OK = 0x5DCD;
constexpr uint16_t PAINT_WHITE = 0xFFFF;
constexpr uint16_t PAINT_BLACK = 0x0000;
constexpr uint16_t PAINT_MAX_STROKES = 160;
constexpr uint16_t PAINT_MAX_SEGMENTS = 1200;
constexpr uint8_t PAINT_FILE_VERSION = 1;

struct PaintStroke { uint16_t first, count; };
struct PaintSegment {
  int16_t x0, y0, x1, y1;
  uint16_t color;
  uint8_t width, tool;
};
static_assert(sizeof(PaintStroke) == 4, "Paint save stroke layout");
static_assert(sizeof(PaintSegment) == 12, "Paint save segment layout");

PaintStroke paintStrokes[PAINT_MAX_STROKES];
PaintSegment paintSegments[PAINT_MAX_SEGMENTS];
uint16_t paintStrokeCount = 0;
uint16_t paintSegmentCount = 0;
uint8_t paintColorIndex = 0;
uint8_t paintBrushSize = 6;
uint8_t paintTool = 0;
uint8_t paintDialog = 0;      // 1 clear warning, 2 final clear, 3 Home confirmation
uint8_t paintNotice = 0;      // 1 saved, 2 no SD, 3 save error, 4 full
bool paintDirty = true;
bool paintHasChanges = false;
bool paintDrawing = false;
bool paintPaletteOpen = false;
int16_t paintLastX = 0, paintLastY = 0;
uint32_t paintNoticeUntil = 0;

const uint32_t PAINT_COLOR_RGB[22] = {
  0xef5b89, 0xff884d, 0xffd45a, 0x58bf82, 0x35b7b1, 0x4d93e6,
  0x9064d7, 0xd56bb8, 0x433649, 0xffffff, 0xffd1dc, 0xe83e5b,
  0xffb38a, 0xe2a400, 0xa6d84a, 0x28724b, 0x83d8ff, 0x254c8c,
  0xb69aff, 0x8b5a3c, 0xa6a1ad, 0x19151f
};
const int16_t PAINT_TOOL_X[7] = {84, 133, 184, 233, 282, 333, 382};
const int16_t PAINT_TOOL_Y[7] = {373, 398, 417, 423, 417, 398, 373};

uint16_t paintColor565(uint32_t rgb) {
  const uint8_t r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
  return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}
uint16_t paintColor(uint8_t index) {
  return paintColor565(PAINT_COLOR_RGB[index < 22 ? index : 0]);
}
bool paintInsideCanvas(int x, int y) {
  const int dx = x - PAINT_CX, dy = y - PAINT_CY;
  return dx * dx + dy * dy <= PAINT_R * PAINT_R;
}
void paintSetNotice(uint8_t note) {
  paintNotice = note;
  paintNoticeUntil = millis() + 1800;
  paintDirty = true;
}
uint32_t paintExpectedBytes(uint16_t strokes, uint16_t segments) {
  return 9UL + (uint32_t)strokes * sizeof(PaintStroke) +
         (uint32_t)segments * sizeof(PaintSegment);
}
void paintBuildHeader(uint8_t header[9]) {
  header[0] = 'P'; header[1] = 'A'; header[2] = 'W'; header[3] = '1';
  header[4] = PAINT_FILE_VERSION;
  header[5] = (uint8_t)paintStrokeCount;
  header[6] = (uint8_t)(paintStrokeCount >> 8);
  header[7] = (uint8_t)paintSegmentCount;
  header[8] = (uint8_t)(paintSegmentCount >> 8);
}
bool paintValidateData(uint16_t strokes, uint16_t segments) {
  if (strokes > PAINT_MAX_STROKES || segments > PAINT_MAX_SEGMENTS) return false;
  uint32_t expectedFirst = 0;
  for (uint16_t i = 0; i < strokes; ++i) {
    const PaintStroke &stroke = paintStrokes[i];
    if (stroke.first != expectedFirst || stroke.count == 0 ||
        expectedFirst > segments || (uint32_t)stroke.count > segments - expectedFirst)
      return false;
    expectedFirst += stroke.count;
  }
  if (expectedFirst != segments) return false;
  for (uint16_t i = 0; i < segments; ++i) {
    const PaintSegment &s = paintSegments[i];
    if (s.tool > 3 || s.width == 0 || s.width > 40 ||
        s.x0 < 0 || s.x0 >= 466 || s.x1 < 0 || s.x1 >= 466 ||
        s.y0 < 0 || s.y0 >= 466 || s.y1 < 0 || s.y1 >= 466)
      return false;
  }
  return true;
}

#if defined(TAMAPOKE_EMULATOR)
bool paintReadFile() {
  FILE *f = fopen("pawpaint.bin", "rb");
  if (!f) return false;
  uint8_t header[9];
  bool ok = fread(header, 1, sizeof(header), f) == sizeof(header) &&
            memcmp(header, "PAW1", 4) == 0 && header[4] == PAINT_FILE_VERSION;
  uint16_t strokes = ok ? (uint16_t)(header[5] | (header[6] << 8)) : 0;
  uint16_t segments = ok ? (uint16_t)(header[7] | (header[8] << 8)) : 0;
  if (ok && (strokes > PAINT_MAX_STROKES || segments > PAINT_MAX_SEGMENTS)) ok = false;
  if (ok) {
    const long body = (long)paintExpectedBytes(strokes, segments) - 9;
    if (fseek(f, 0, SEEK_END) != 0 || ftell(f) != body + 9 ||
        fseek(f, 9, SEEK_SET) != 0) ok = false;
  }
  if (ok && fread(paintStrokes, sizeof(PaintStroke), strokes, f) != strokes) ok = false;
  if (ok && fread(paintSegments, sizeof(PaintSegment), segments, f) != segments) ok = false;
  fclose(f);
  if (!ok || !paintValidateData(strokes, segments)) return false;
  paintStrokeCount = strokes;
  paintSegmentCount = segments;
  return true;
}
bool paintWriteTemp() {
  uint8_t header[9]; paintBuildHeader(header);
  FILE *f = fopen("pawpaint.tmp", "wb");
  if (!f) return false;
  bool ok = fwrite(header, 1, sizeof(header), f) == sizeof(header) &&
            fwrite(paintStrokes, sizeof(PaintStroke), paintStrokeCount, f) == paintStrokeCount &&
            fwrite(paintSegments, sizeof(PaintSegment), paintSegmentCount, f) == paintSegmentCount;
  if (fclose(f) != 0) ok = false;
  if (!ok) { ::remove("pawpaint.tmp"); return false; }
  f = fopen("pawpaint.tmp", "rb");
  if (!f) return false;
  ok = fseek(f, 0, SEEK_END) == 0 && ftell(f) == (long)paintExpectedBytes(paintStrokeCount, paintSegmentCount);
  fclose(f);
  return ok;
}
bool paintCommitTemp() {
  return ::rename("pawpaint.tmp", "pawpaint.bin") == 0;
}
bool paintDeleteSaved() {
  if (::remove("pawpaint.bin") == 0) return true;
  return errno == ENOENT;
}
#else
bool paintReadFile() {
  if (!sdReady) return false;
  File f = SD_MMC.open("/pawpaint.bin", FILE_READ);
  if (!f) return false;
  uint8_t header[9];
  bool ok = f.size() >= sizeof(header) &&
            f.read(header, sizeof(header)) == sizeof(header) &&
            memcmp(header, "PAW1", 4) == 0 && header[4] == PAINT_FILE_VERSION;
  uint16_t strokes = ok ? (uint16_t)(header[5] | (header[6] << 8)) : 0;
  uint16_t segments = ok ? (uint16_t)(header[7] | (header[8] << 8)) : 0;
  if (ok && (strokes > PAINT_MAX_STROKES || segments > PAINT_MAX_SEGMENTS ||
             f.size() != paintExpectedBytes(strokes, segments))) ok = false;
  if (ok && f.read((uint8_t *)paintStrokes, sizeof(PaintStroke) * strokes) != sizeof(PaintStroke) * strokes) ok = false;
  if (ok && f.read((uint8_t *)paintSegments, sizeof(PaintSegment) * segments) != sizeof(PaintSegment) * segments) ok = false;
  f.close();
  if (!ok || !paintValidateData(strokes, segments)) return false;
  paintStrokeCount = strokes;
  paintSegmentCount = segments;
  return true;
}
bool paintWriteTemp() {
  if (!sdReady) return false;
  const char *tmp = "/pawpaint.tmp";
  if (SD_MMC.exists(tmp)) SD_MMC.remove(tmp);
  uint8_t header[9]; paintBuildHeader(header);
  File f = SD_MMC.open(tmp, FILE_WRITE);
  if (!f) return false;
  bool ok = f.write(header, sizeof(header)) == sizeof(header) &&
            f.write((const uint8_t *)paintStrokes, sizeof(PaintStroke) * paintStrokeCount) ==
              sizeof(PaintStroke) * paintStrokeCount &&
            f.write((const uint8_t *)paintSegments, sizeof(PaintSegment) * paintSegmentCount) ==
              sizeof(PaintSegment) * paintSegmentCount;
  f.close();
  if (!ok) { SD_MMC.remove(tmp); return false; }
  File v = SD_MMC.open(tmp, FILE_READ);
  ok = v && v.size() == paintExpectedBytes(paintStrokeCount, paintSegmentCount);
  if (v) v.close();
  return ok;
}
bool paintCommitTemp() {
  const char *tmp = "/pawpaint.tmp", *path = "/pawpaint.bin", *old = "/pawpaint.bak";
  if (SD_MMC.exists(old) && !SD_MMC.remove(old)) return false;
  const bool hadOld = SD_MMC.exists(path);
  if (hadOld && !SD_MMC.rename(path, old)) return false;
  if (!SD_MMC.rename(tmp, path)) {
    if (hadOld) SD_MMC.rename(old, path);
    return false;
  }
  if (hadOld) SD_MMC.remove(old);
  return true;
}
bool paintDeleteSaved() {
  if (!sdReady) return true;
  const char *path = "/pawpaint.bin", *tmp = "/pawpaint.tmp", *old = "/pawpaint.bak";
  if (SD_MMC.exists(path) && !SD_MMC.remove(path)) return false;
  if (SD_MMC.exists(tmp)) SD_MMC.remove(tmp);
  if (SD_MMC.exists(old)) SD_MMC.remove(old);
  return true;
}
#endif

int paintReadStatus() {
#if defined(TAMAPOKE_EMULATOR)
  if (!sdReady) return -2;
  FILE *f = fopen("pawpaint.bin", "rb");
  if (!f) return 0;
  fclose(f);
  return paintReadFile() ? 1 : -1;
#else
  if (!sdReady) return -2;
  if (!SD_MMC.exists("/pawpaint.bin")) return 0;
  return paintReadFile() ? 1 : -1;
#endif
}
void paintSaveError() {
#if defined(TAMAPOKE_EMULATOR)
  paintSetNotice(3);
#else
  paintSetNotice(sdReady ? 3 : 2);
#endif
}
bool paintSave() {
  if (!sdReady) { paintSetNotice(2); return false; }
  if (!paintWriteTemp() || !paintCommitTemp()) {
    paintSaveError();
    return false;
  }
  paintHasChanges = false;
  paintSetNotice(1);
  return true;
}

void paintDrawStamp(int x, int y, uint8_t width, uint16_t color) {
  const int r = width > 1 ? width / 2 : 0;
  const int rr = r * r;
  for (int dy = -r; dy <= r; ++dy) {
    for (int dx = -r; dx <= r; ++dx) {
      if (dx * dx + dy * dy > rr) continue;
      const int px = x + dx, py = y + dy;
      if (paintInsideCanvas(px, py)) gfx->drawPixel(px, py, color);
    }
  }
}
void paintDrawSegment(const PaintSegment &s) {
  const uint16_t color = s.tool == 3 ? PAINT_WHITE : s.color;
  const int dx = s.x1 - s.x0, dy = s.y1 - s.y0;
  const int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
  if (!steps) { paintDrawStamp(s.x0, s.y0, s.width, color); return; }
  for (int i = 0; i <= steps; ++i) {
    const int x = s.x0 + dx * i / steps, y = s.y0 + dy * i / steps;
    paintDrawStamp(x, y, s.width, color);
  }
}
void paintAppendPoint(int16_t x, int16_t y, bool newStroke) {
  if (newStroke) {
    if (paintStrokeCount >= PAINT_MAX_STROKES) { paintSetNotice(4); return; }
    paintStrokes[paintStrokeCount] = {paintSegmentCount, 0};
    ++paintStrokeCount;
  }
  if (!paintStrokeCount || paintSegmentCount >= PAINT_MAX_SEGMENTS) {
    paintSetNotice(4);
    paintDrawing = false;
    return;
  }
  PaintStroke &stroke = paintStrokes[paintStrokeCount - 1];
  uint8_t width = paintBrushSize;
  if (paintTool == 1) width = (uint8_t)(paintBrushSize * 2);
  else if (paintTool == 2) width = (uint8_t)(paintBrushSize + 4);
  else if (paintTool == 3) width = (uint8_t)(paintBrushSize * 3);
  if (width > 40) width = 40;
  PaintSegment segment = {paintLastX, paintLastY, x, y,
                          paintColor(paintColorIndex), width, paintTool};
  paintSegments[paintSegmentCount++] = segment;
  ++stroke.count;
  paintHasChanges = true;
  paintDrawSegment(segment);
  paintLastX = x; paintLastY = y;
  paintDirty = false;
  gfx->flush();
}
void paintUndo() {
  if (!paintStrokeCount) return;
  paintSegmentCount = paintStrokes[paintStrokeCount - 1].first;
  --paintStrokeCount;
  paintHasChanges = true;
  paintDirty = true;
}

void paintDrawHomeIcon(int x, int y) {
  gfx->drawLine(x - 10, y, x, y - 10, PAINT_INK);
  gfx->drawLine(x, y - 10, x + 10, y, PAINT_INK);
  gfx->drawRoundRect(x - 7, y - 1, 14, 12, 2, PAINT_INK);
  gfx->drawRect(x - 2, y + 4, 4, 7, PAINT_INK);
}
void paintDrawToolIcon(uint8_t i, int x, int y, bool active) {
  const uint16_t border = active ? PAINT_OK : PAINT_TRACK;
  gfx->fillCircle(x, y, 18, PAINT_WHITE);
  gfx->drawCircle(x, y, 18, border);
  if (i == 0) {
    gfx->drawLine(x - 8, y + 7, x + 7, y - 8, PAINT_INK);
    gfx->drawLine(x - 7, y + 8, x + 8, y - 7, paintColor(paintColorIndex));
  } else if (i == 1) {
    gfx->drawLine(x - 9, y + 6, x + 9, y - 6, paintColor(paintColorIndex));
    gfx->drawLine(x - 9, y + 8, x + 9, y - 4, paintColor(paintColorIndex));
  } else if (i == 2) {
    gfx->drawLine(x - 8, y + 5, x + 5, y - 8, PAINT_INK);
    gfx->fillCircle(x + 7, y - 9, 3, paintColor(paintColorIndex));
  } else if (i == 3) {
    gfx->fillRoundRect(x - 9, y - 5, 18, 11, 4, PAINT_TRACK);
    gfx->drawLine(x - 7, y - 3, x + 7, y + 3, PAINT_INK);
  } else if (i == 4) {
    gfx->drawLine(x + 8, y - 7, x - 7, y, PAINT_INK);
    gfx->drawLine(x - 7, y, x + 8, y + 7, PAINT_INK);
    gfx->drawFastHLine(x - 7, y, 15, PAINT_INK);
  } else if (i == 5) {
    gfx->drawLine(x - 6, y - 6, x + 6, y + 6, PAINT_INK);
    gfx->drawLine(x - 6, y + 6, x + 6, y - 6, PAINT_INK);
  } else {
    gfx->drawRoundRect(x - 8, y - 9, 16, 18, 2, PAINT_INK);
    gfx->fillRect(x - 4, y - 5, 8, 4, paintColor(paintColorIndex));
    gfx->fillRect(x - 4, y + 2, 8, 4, PAINT_WHITE);
  }
}
void paintDrawControls() {
  gfx->fillRoundRect(181, 337, 104, 31, 15, PAINT_WHITE);
  gfx->drawRoundRect(181, 337, 104, 31, 15, PAINT_TRACK);
  gfx->setTextSize(2);
  gfx->setTextColor(PAINT_INK);
  gfx->setCursor(190, 345); gfx->print("-");
  gfx->setCursor(272, 345); gfx->print("+");
  char size[4]; snprintf(size, sizeof(size), "%u", paintBrushSize);
  gfx->setTextSize(1); gfx->setCursor(232 - (int)strlen(size) * 3, 348); gfx->print(size);

  for (uint8_t i = 0; i < 7; ++i) paintDrawToolIcon(i, PAINT_TOOL_X[i], PAINT_TOOL_Y[i], i == paintTool && i < 4);
}
void paintDrawCanvas() {
  gfx->fillCircle(PAINT_CX, PAINT_CY, PAINT_R, PAINT_WHITE);
  gfx->drawCircle(PAINT_CX, PAINT_CY, PAINT_R, PAINT_TRACK);
  for (uint16_t i = 0; i < paintSegmentCount; ++i) paintDrawSegment(paintSegments[i]);
}
void paintDrawNotice() {
  if (!paintNotice || millis() > paintNoticeUntil) { paintNotice = 0; return; }
  const StrId ids[] = {S_PAINT_SAVED, S_PAINT_NO_SD, S_PAINT_ERROR, S_PAINT_FULL};
  const char *message = T(ids[paintNotice - 1]);
  const int w = (int)strlen(message) * 6 + 18;
  gfx->fillRoundRect(PAINT_CX - w / 2, 105, w, 23, 10, PAINT_WHITE);
  gfx->setTextSize(1); gfx->setTextColor(PAINT_INK);
  gfx->setCursor(PAINT_CX - (int)strlen(message) * 3, 113);
  gfx->print(message);
}
void paintDrawScreen() {
  gfx->fillScreen(PAINT_BLACK);
  gfx->fillCircle(PAINT_CX, PAINT_CY + 9, 231, PAINT_BG);
  paintDrawCanvas();

  gfx->fillCircle(88, 90, 23, PAINT_WHITE);
  gfx->drawCircle(88, 90, 23, PAINT_TRACK);
  paintDrawHomeIcon(88, 88);

  gfx->fillRoundRect(170, 26, 126, 38, 20, PAINT_WHITE);
  gfx->drawRoundRect(170, 26, 126, 38, 20, PAINT_TRACK);
  gfx->fillCircle(190, 45, 10, paintColor(paintColorIndex));
  gfx->setTextSize(1); gfx->setTextColor(PAINT_INK);
  const char *colorLabel = T(S_PAINT_COLOR);
  gfx->setCursor(208, 41); gfx->print(colorLabel);

  paintDrawControls();
  paintDrawNotice();
  gfx->flush();
  paintDirty = false;
}
void paintDrawPalette() {
  gfx->fillScreen(PAINT_BLACK);
  gfx->fillCircle(PAINT_CX, PAINT_CY + 9, 231, PAINT_BG);
  gfx->fillRoundRect(50, 99, 366, 246, 20, PAINT_WHITE);
  gfx->drawRoundRect(50, 99, 366, 246, 20, PAINT_INK);
  const char *title = T(S_PAINT_PICK);
  gfx->setTextSize(2); gfx->setTextColor(PAINT_INK);
  gfx->setCursor(PAINT_CX - (int)strlen(title) * 6, 108); gfx->print(title);
  for (uint8_t i = 0; i < 22; ++i) {
    const int x = 94 + (i % 6) * 56, y = 144 + (i / 6) * 42;
    gfx->fillCircle(x, y, 16, paintColor(i));
    gfx->drawCircle(x, y, 16, PAINT_TRACK);
    if (i == paintColorIndex) gfx->drawCircle(x, y, 19, PAINT_OK);
  }
  gfx->fillRoundRect(180, 312, 106, 26, 13, PAINT_TRACK);
  gfx->drawRoundRect(180, 312, 106, 26, 13, PAINT_INK);
  const char *done = T(S_PAINT_DONE);
  gfx->setTextSize(1); gfx->setTextColor(PAINT_INK);
  gfx->setCursor(PAINT_CX - (int)strlen(done) * 3, 321); gfx->print(done);
  gfx->flush();
  paintDirty = false;
}
void paintDrawDialog() {
  const StrId q = paintDialog == 1 ? S_PAINT_CLEAR_Q1 :
                  paintDialog == 2 ? S_PAINT_CLEAR_Q2 : S_PAINT_HOME_Q;
  const StrId left = paintDialog == 1 ? S_PAINT_CLEAR_CANCEL :
                     paintDialog == 2 ? S_PAINT_CLEAR_KEEP : S_PAINT_HOME_STAY;
  const StrId right = paintDialog == 1 ? S_PAINT_CLEAR_NEXT :
                      paintDialog == 2 ? S_PAINT_CLEAR_NOW : S_PAINT_HOME_EXIT;
  gfx->fillScreen(PAINT_BLACK);
  gfx->fillCircle(PAINT_CX, PAINT_CY + 9, 231, PAINT_BG);
  gfx->fillRoundRect(64, 168, 338, 174, 20, PAINT_WHITE);
  gfx->drawRoundRect(64, 168, 338, 174, 20, PAINT_INK);
  const char *question = T(q);
  gfx->setTextSize(2); gfx->setTextColor(PAINT_INK);
  gfx->setCursor(PAINT_CX - (int)strlen(question) * 6, 202); gfx->print(question);
  gfx->fillRoundRect(128, 274, 98, 48, 13, PAINT_TRACK);
  gfx->drawRoundRect(128, 274, 98, 48, 13, PAINT_INK);
  gfx->fillRoundRect(240, 274, 98, 48, 13, PAINT_OK);
  gfx->drawRoundRect(240, 274, 98, 48, 13, PAINT_INK);
  const char *a = T(left), *b = T(right);
  gfx->setTextSize(1); gfx->setTextColor(PAINT_INK);
  gfx->setCursor(177 - (int)strlen(a) * 3, 293); gfx->print(a);
  gfx->setTextColor(PAINT_WHITE);
  gfx->setCursor(289 - (int)strlen(b) * 3, 293); gfx->print(b);
  gfx->flush();
  paintDirty = false;
}
void paintOpenDialog(uint8_t dialog) {
  paintDialog = dialog;
  paintDirty = true;
}
void paintTapAction(int16_t x, int16_t y) {
  if (paintDialog) {
    if (x < 105 || x > 361 || y < 248 || y > 350) {
      paintDialog = 0; paintDirty = true; return;
    }
    if (x < 233) {
      paintDialog = 0;
      paintDirty = true;
      return;
    }
    const uint8_t dialog = paintDialog;
    if (dialog == 1) {
      paintDialog = 2;
      paintDirty = true;
      return;
    }
    if (dialog == 2) {
      if (!paintDeleteSaved()) {
        paintSetNotice(sdReady ? 3 : 2);
        paintDialog = 0;
        paintDirty = true;
        return;
      }
      paintStrokeCount = paintSegmentCount = 0;
      paintDrawing = false;
      paintHasChanges = false;
      paintNotice = 0;
      paintDialog = 0;
      paintDirty = true;
      return;
    }
    if (paintHasChanges && !paintSave()) {
      paintDialog = 0;
      paintDirty = true;
      return;
    }
    paintOpen = false;
    paintPaletteOpen = false;
    paintDialog = 0;
    paintDrawing = false;
    paintDirty = true;
    return;
  }
  if (paintPaletteOpen) {
    for (uint8_t i = 0; i < 22; ++i) {
      const int cx = 94 + (i % 6) * 56, cy = 144 + (i / 6) * 42;
      const int dx = x - cx, dy = y - cy;
      if (dx * dx + dy * dy <= 20 * 20) { paintColorIndex = i; break; }
    }
    paintPaletteOpen = false;
    paintDirty = true;
    return;
  }
  if (x >= 58 && x <= 118 && y >= 60 && y <= 120) {
    paintOpenDialog(3);
    return;
  }
  if (x >= 165 && x <= 301 && y >= 22 && y <= 70) {
    paintPaletteOpen = true;
    paintDirty = true;
    return;
  }
  if (x >= 179 && x <= 225 && y >= 332 && y <= 373) {
    paintBrushSize = paintBrushSize > 2 ? paintBrushSize - 2 : 2;
    paintDirty = true;
    return;
  }
  if (x >= 241 && x <= 288 && y >= 332 && y <= 373) {
    paintBrushSize = paintBrushSize < 18 ? paintBrushSize + 2 : 20;
    paintDirty = true;
    return;
  }
  for (uint8_t i = 0; i < 7; ++i) {
    const int dx = x - PAINT_TOOL_X[i], dy = y - PAINT_TOOL_Y[i];
    if (dx * dx + dy * dy > 22 * 22) continue;
    if (i < 4) paintTool = i;
    else if (i == 4) paintUndo();
    else if (i == 5) paintOpenDialog(1);
    else paintSave();
    paintDirty = true;
    return;
  }
}

} // namespace

void paintTap(int16_t x, int16_t y) {
  paintDrawing = false;
  paintTapAction(x, y);
}

void paintLoadAtEntry() {
  paintStrokeCount = 0;
  paintSegmentCount = 0;
  paintHasChanges = false;
  paintDrawing = false;
  paintPaletteOpen = false;
  paintDialog = 0;
  paintNotice = 0;
  const int status = paintReadStatus();
  if (status == -2) paintSetNotice(2);
  else if (status < 0) paintSetNotice(3);
  paintDirty = true;
}
void renderPaint() {
  if (paintNotice && millis() > paintNoticeUntil) paintDirty = true;
  if (paintDialog) { if (paintDirty) paintDrawDialog(); return; }
  if (paintPaletteOpen) { if (paintDirty) paintDrawPalette(); return; }
  if (paintDirty) paintDrawScreen();
}
void paintTouch(int16_t x, int16_t y, bool pressed, bool wasPressed) {
  if (!pressed) { if (wasPressed) paintDrawing = false; return; }
  if (!wasPressed) {
    if (!paintInsideCanvas(x, y)) { paintTapAction(x, y); return; }
    if (paintDialog || paintPaletteOpen) { paintTapAction(x, y); return; }
    if (x >= 58 && x <= 118 && y >= 60 && y <= 120) { paintTapAction(x, y); return; }
    if (x >= 165 && x <= 301 && y >= 22 && y <= 70) { paintTapAction(x, y); return; }
    if ((y >= 332 && y <= 373 && x >= 179 && x <= 288) ||
        (y >= 350 && x < 120) || (y >= 350 && x > 350)) {
      paintTapAction(x, y); return;
    }
    for (uint8_t i = 0; i < 7; ++i) {
      const int dx = x - PAINT_TOOL_X[i], dy = y - PAINT_TOOL_Y[i];
      if (dx * dx + dy * dy <= 22 * 22) { paintTapAction(x, y); return; }
    }
    if (!paintInsideCanvas(x, y)) return;
    paintDrawing = true;
    paintLastX = x; paintLastY = y;
    paintAppendPoint(x, y, true);
    return;
  }
  if (paintDrawing) {
    if (!paintInsideCanvas(x, y)) {
      // Touch hardware may report the first sample beyond the circle during a
      // fast drag. Clip that final segment to the last in-bounds point instead
      // of dropping it, while keeping every stored coordinate on the canvas.
      int lo = 0, hi = 1024;
      int clippedX = paintLastX, clippedY = paintLastY;
      while (lo < hi) {
        const int mid = (lo + hi + 1) / 2;
        const int px = paintLastX + ((int)x - paintLastX) * mid / 1024;
        const int py = paintLastY + ((int)y - paintLastY) * mid / 1024;
        if (paintInsideCanvas(px, py)) {
          lo = mid;
          clippedX = px;
          clippedY = py;
        } else {
          hi = mid - 1;
        }
      }
      if (clippedX != paintLastX || clippedY != paintLastY)
        paintAppendPoint((int16_t)clippedX, (int16_t)clippedY, false);
      paintDrawing = false;
      return;
    }
    if (abs(x - paintLastX) > 1 || abs(y - paintLastY) > 1) {
      paintAppendPoint(x, y, false);
    }
  }
}
