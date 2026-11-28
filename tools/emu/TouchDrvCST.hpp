// Touch stub: the SDL layer writes mouse state into these globals and the
// sketch consumes the same multi-point API exposed by SensorLib.
#pragma once
#include "Arduino.h"

extern volatile int g_touchX, g_touchY;
extern volatile bool g_touchDown;

struct TouchPoint {
  int16_t x = 0;
  int16_t y = 0;
};

class TouchPoints {
public:
  bool hasPoints() const { return count_ != 0; }
  uint8_t getPointCount() const { return count_; }
  const TouchPoint &getPoint(uint8_t) const { return point_; }
  void set(bool down, int16_t x, int16_t y) {
    count_ = down ? 1 : 0;
    point_ = {x, y};
  }
private:
  uint8_t count_ = 0;
  TouchPoint point_;
};

class TouchDrvCST92xx {
public:
  void setPins(int, int) {}
  bool begin(class FakeWire &, uint8_t, int, int) { return true; }
  void reset() {}
  void setMaxCoordinates(int, int) {}
  void setMirrorXY(bool, bool) {}
  const TouchPoints &getTouchPoints() {
    points_.set(g_touchDown, (int16_t)g_touchX, (int16_t)g_touchY);
    return points_;
  }
private:
  TouchPoints points_;
};
