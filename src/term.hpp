// Raw terminal mode, size, and input decoding (keys + SGR mouse).
#pragma once

#include <csignal>
#include <string>
#include <vector>

enum Key : int {
  K_NONE = 0,
  K_UP = 0x110001,
  K_DOWN,
  K_LEFT,
  K_RIGHT,
  K_PGUP,
  K_PGDN,
  K_HOME,
  K_END,
  K_ESC,
  K_TAB,
  K_BTAB,
  K_ENTER,
  K_BS,
};

struct Event {
  enum Type { KEY, MOUSE } type = KEY;
  int key = 0;
  bool shift = false;
  // mouse: 0-based cell, button 0 left 1 middle 2 right, wheel -1 up / +1 down
  int mx = 0, my = 0, button = 0, wheel = 0;
  bool press = false, drag = false;
};

namespace term {
struct Size {
  int cols = 80, rows = 24, xpix = 0, ypix = 0;
};

extern volatile std::sig_atomic_t resized, quit;

bool init();
void restore();
Size size();
void write(const std::string& s);
std::vector<Event> read(int timeoutMs);
}  // namespace term
