// Scene interface. A scene owns its params, simulates at a fixed timestep,
// draws into the canvas once per frame and emits notes as scale degrees.
#pragma once

#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "canvas.hpp"
#include "palette.hpp"
#include "param.hpp"
#include "screen.hpp"

struct Note {
  int deg;
  float vel, pan;
};

struct Ctx {
  Rng& rng;
  const Palette& pal;
  double hw, hh;     // visible world half extents
  double ppu;        // canvas pixels per world unit
  std::vector<Note>& notes;

  void note(int deg, double vel, double x) const {
    notes.push_back({deg, (float)clamp01(vel), (float)std::clamp(x / std::max(hw, 0.1), -1.0, 1.0)});
  }
  Rgb col(int i) const { return pal.at(i); }
  Rgb grad(double u) const { return pal.grad(u); }
  double fit() const { return std::min(hw, hh); }
};

// Text drawn over the canvas, in terminal cells.
struct Overlay {
  Screen& scr;
  const Canvas& cv;
  int x0, y0, cols, rows, cpw, cph;  // region and pixels per cell

  bool cellOf(V2 w, int& cx, int& cy) const {
    V2 p = cv.toPixel(w);
    cx = (int)std::floor(p.x / cpw);
    cy = (int)std::floor(p.y / cph);
    return cx >= 0 && cy >= 0 && cx < cols && cy < rows;
  }
  void at(V2 w, const std::string& s, uint32_t fg, uint32_t bg = DEF, uint8_t attr = BOLD) const {
    int cx, cy;
    if (!cellOf(w, cx, cy)) return;
    int n = utf8Len(s);
    scr.text(x0 + std::clamp(cx - n / 2, 0, std::max(0, cols - n)), y0 + cy, s, fg, bg, attr, cols);
  }
  // Centered row of colored segments; row < 0 counts from the bottom.
  void row(int r, const std::vector<std::pair<std::string, uint32_t>>& segs) const {
    int total = 0;
    for (auto& s : segs) total += utf8Len(s.first);
    int y = r < 0 ? rows + r : r;
    int x = x0 + std::max(0, (cols - total) / 2);
    for (auto& s : segs) x += scr.text(x, y0 + y, s.first, s.second, DEF, BOLD, x0 + cols - x);
  }
};

class Scene {
 public:
  virtual ~Scene() = default;

  std::string id, title, blurb;
  int renderPref = 0;  // 0 braille, 1 blocks
  std::deque<Param> params;
  Param *pTrail = nullptr, *pInst = nullptr, *pScale = nullptr, *pRoot = nullptr, *pOct = nullptr;

  virtual void reset(Ctx&) = 0;
  virtual void step(Ctx&, double dt) = 0;
  virtual void draw(Ctx&, Canvas&) = 0;
  virtual void overlay(Ctx&, Overlay&) {}
  virtual void click(Ctx&, V2) {}
  virtual void resized(Ctx&) {}

  Param* find(const std::string& key) {
    for (auto& p : params)
      if (p.key == key) return &p;
    return nullptr;
  }

 protected:
  Param& addF(const std::string& key, const std::string& label, double lo, double hi, double def, double step,
              int decimals = 2);
  Param& addI(const std::string& key, const std::string& label, int lo, int hi, int def);
  Param& addB(const std::string& key, const std::string& label, bool def);
  Param& addE(const std::string& key, const std::string& label, std::vector<std::string> opts, int def);
  // Adds the shared look and sound params. Call last in the constructor.
  void finish(double trail, const char* inst, const char* scale, int octave, int root = 0);
};

std::vector<std::unique_ptr<Scene>> makeScenes();
