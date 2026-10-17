// Cell grid that diffs against the last frame and emits only what changed.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

class Canvas;

constexpr uint32_t DEF = 0xFF000000u;  // terminal default color
enum Attr : uint8_t { BOLD = 1, DIMA = 2, ITAL = 4 };

struct Cell {
  char32_t ch = U' ';
  uint32_t fg = DEF, bg = DEF;
  uint8_t at = 0;
  bool operator==(const Cell&) const = default;
};

class Screen {
 public:
  int cols = 0, rows = 0;

  void resize(int c, int r);
  void clear();
  void invalidate() { full_ = true; }
  void put(int x, int y, char32_t ch, uint32_t fg = DEF, uint32_t bg = DEF, uint8_t at = 0);
  // Writes UTF-8 text, one cell per codepoint. Returns cells written.
  int text(int x, int y, std::string_view s, uint32_t fg, uint32_t bg = DEF, uint8_t at = 0, int maxw = 1 << 30);
  void fill(int x, int y, int w, int h, uint32_t bg);
  void setBg(int x, int y, int w, uint32_t bg);
  const Cell& at(int x, int y) const { return cur_[(size_t)y * cols + x]; }
  void render(std::string& out);

 private:
  std::vector<Cell> cur_, prev_;
  bool full_ = true;
};

int utf8Len(std::string_view s);
void appendUtf8(std::string& out, char32_t c);

// Canvas -> cells. Braille packs 2x4 pixels per cell; blocks pack 1x2.
void renderBraille(const Canvas& cv, Screen& s, int x0, int y0, int cols, int rows, bool dither);
void renderBlocks(const Canvas& cv, Screen& s, int x0, int y0, int cols, int rows);
