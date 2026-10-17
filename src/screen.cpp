#include "screen.hpp"

#include <algorithm>

#include "canvas.hpp"

void appendUtf8(std::string& o, char32_t c) {
  if (c < 0x80) o += (char)c;
  else if (c < 0x800) {
    o += (char)(0xC0 | (c >> 6));
    o += (char)(0x80 | (c & 0x3F));
  } else if (c < 0x10000) {
    o += (char)(0xE0 | (c >> 12));
    o += (char)(0x80 | ((c >> 6) & 0x3F));
    o += (char)(0x80 | (c & 0x3F));
  } else {
    o += (char)(0xF0 | (c >> 18));
    o += (char)(0x80 | ((c >> 12) & 0x3F));
    o += (char)(0x80 | ((c >> 6) & 0x3F));
    o += (char)(0x80 | (c & 0x3F));
  }
}

namespace {
// Decodes one codepoint starting at s[i], advancing i.
char32_t decode(std::string_view s, size_t& i) {
  unsigned char c = (unsigned char)s[i++];
  if (c < 0x80) return c;
  int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
  char32_t cp = c & (0x3F >> extra);
  for (int k = 0; k < extra && i < s.size(); k++) cp = (cp << 6) | ((unsigned char)s[i++] & 0x3F);
  return cp;
}

void appendInt(std::string& o, int v) {
  char buf[12];
  int n = 0;
  if (v == 0) buf[n++] = '0';
  while (v > 0) {
    buf[n++] = (char)('0' + v % 10);
    v /= 10;
  }
  while (n) o += buf[--n];
}

void appendColor(std::string& o, bool fg, uint32_t c) {
  if (c == DEF) {
    o += fg ? "\x1b[39m" : "\x1b[49m";
    return;
  }
  o += fg ? "\x1b[38;2;" : "\x1b[48;2;";
  appendInt(o, (c >> 16) & 255);
  o += ';';
  appendInt(o, (c >> 8) & 255);
  o += ';';
  appendInt(o, c & 255);
  o += 'm';
}
}  // namespace

int utf8Len(std::string_view s) {
  int n = 0;
  for (size_t i = 0; i < s.size();) {
    decode(s, i);
    n++;
  }
  return n;
}

void Screen::resize(int c, int r) {
  cols = std::max(1, c);
  rows = std::max(1, r);
  cur_.assign((size_t)cols * rows, {});
  prev_ = cur_;
  full_ = true;
}

void Screen::clear() { std::fill(cur_.begin(), cur_.end(), Cell{}); }

void Screen::put(int x, int y, char32_t ch, uint32_t fg, uint32_t bg, uint8_t at) {
  if (x < 0 || y < 0 || x >= cols || y >= rows) return;
  cur_[(size_t)y * cols + x] = {ch, fg, bg, at};
}

int Screen::text(int x, int y, std::string_view s, uint32_t fg, uint32_t bg, uint8_t at, int maxw) {
  int n = 0;
  for (size_t i = 0; i < s.size() && n < maxw;) {
    char32_t c = decode(s, i);
    put(x + n, y, c, fg, bg, at);
    n++;
  }
  return n;
}

void Screen::fill(int x, int y, int w, int h, uint32_t bg) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) put(i, j, U' ', DEF, bg);
}

void Screen::setBg(int x, int y, int w, uint32_t bg) {
  if (y < 0 || y >= rows) return;
  for (int i = std::max(0, x); i < std::min(cols, x + w); i++) cur_[(size_t)y * cols + i].bg = bg;
}

void Screen::render(std::string& o) {
  o += "\x1b[?2026h";
  if (full_) o += "\x1b[0m\x1b[2J";
  uint32_t cf = DEF, cb = DEF;
  uint8_t ca = 0;
  int lx = -2, ly = -1;
  for (int y = 0; y < rows; y++)
    for (int x = 0; x < cols; x++) {
      size_t i = (size_t)y * cols + x;
      const Cell& c = cur_[i];
      if (!full_ && c == prev_[i]) continue;
      if (y != ly || x != lx + 1) {
        o += "\x1b[";
        appendInt(o, y + 1);
        o += ';';
        appendInt(o, x + 1);
        o += 'H';
      }
      if (c.at != ca) {
        o += "\x1b[0";
        if (c.at & BOLD) o += ";1";
        if (c.at & DIMA) o += ";2";
        if (c.at & ITAL) o += ";3";
        o += 'm';
        ca = c.at;
        cf = cb = DEF;
      }
      if (c.fg != cf) appendColor(o, true, cf = c.fg);
      if (c.bg != cb) appendColor(o, false, cb = c.bg);
      appendUtf8(o, c.ch);
      lx = x;
      ly = y;
    }
  o += "\x1b[0m\x1b[?2026l";
  prev_ = cur_;
  full_ = false;
}

namespace {
const int kBits[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
const float kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
}  // namespace

void renderBraille(const Canvas& cv, Screen& s, int x0, int y0, int cols, int rows, bool dither) {
  for (int cy = 0; cy < rows; cy++)
    for (int cx = 0; cx < cols; cx++) {
      int mask = 0, n = 0;
      float r = 0, g = 0, b = 0, maxL = 0;
      for (int dy = 0; dy < 4; dy++)
        for (int dx = 0; dx < 2; dx++) {
          int px = cx * 2 + dx, py = cy * 4 + dy;
          if (px >= cv.w || py >= cv.h) continue;
          const Rgb& c = cv.at(px, py);
          float L = c.lum();
          float thr = dither ? 0.05f + 0.55f * (kBayer[py & 3][px & 3] + 0.5f) / 16.f : 0.22f;
          // Solid current-frame drawing stays crisp; only fading light is dithered.
          bool solid = cv.cover(px, py) > 0.45f && L > 0.04f;
          if (solid || L > thr) {
            mask |= kBits[dy][dx];
            r += c.r;
            g += c.g;
            b += c.b;
            n++;
            maxL = std::max(maxL, L);
          }
        }
      if (!mask) {
        s.put(x0 + cx, y0 + cy, U' ');
        continue;
      }
      Rgb avg{r / n, g / n, b / n};
      float m = std::max(avg.lum(), 1e-4f);
      Rgb col = avg * ((0.42f + 0.58f * std::min(1.f, maxL)) / m);
      s.put(x0 + cx, y0 + cy, (char32_t)(0x2800 + mask), pack(col));
    }
}

void renderBlocks(const Canvas& cv, Screen& s, int x0, int y0, int cols, int rows) {
  const float thr = 0.035f;
  for (int cy = 0; cy < rows; cy++)
    for (int cx = 0; cx < cols; cx++) {
      if (cx >= cv.w || cy * 2 + 1 >= cv.h) continue;
      const Rgb& t = cv.at(cx, cy * 2);
      const Rgb& b = cv.at(cx, cy * 2 + 1);
      bool ton = t.lum() > thr, bon = b.lum() > thr;
      if (!ton && !bon) s.put(x0 + cx, y0 + cy, U' ');
      else if (ton && bon) s.put(x0 + cx, y0 + cy, U'▀', pack(t), pack(b));
      else if (ton) s.put(x0 + cx, y0 + cy, U'▀', pack(t));
      else s.put(x0 + cx, y0 + cy, U'▄', pack(b));
    }
}
