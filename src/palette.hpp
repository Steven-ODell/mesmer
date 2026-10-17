// Color palettes. Scenes ask for "color i" or "a point along the gradient".
#pragma once

#include <string>
#include <vector>

#include "core.hpp"

struct Palette {
  std::string name;
  std::vector<Rgb> cols;

  Rgb at(int i) const {
    int n = (int)cols.size();
    return cols[((i % n) + n) % n];
  }
  // Cyclic gradient through every color, u in [0,1).
  Rgb grad(double u) const {
    double x = wrap01(u) * cols.size();
    int i = (int)x;
    return mix(at(i), at(i + 1), smooth(x - i));
  }
};

inline const std::vector<Palette>& palettes() {
  static const std::vector<Palette> p = {
      {"cyber", {hex(0xb07cf5), hex(0xff5ea0), hex(0x5ef1ff), hex(0x5eff6c), hex(0xd65eff), hex(0x5ea1ff)}},
      {"vapor", {hex(0xff71ce), hex(0x01cdfe), hex(0xb967ff), hex(0x05ffa1), hex(0x7a5cff)}},
      {"ice", {hex(0xe0f7ff), hex(0x8be9fd), hex(0x5ec8ff), hex(0x7aa2f7), hex(0xb4f9f8)}},
      {"aurora", {hex(0x5eff6c), hex(0x2de2c8), hex(0x5ef1ff), hex(0x7a8cff), hex(0xb07cf5), hex(0xff5ea0)}},
      {"rose", {hex(0xff5ea0), hex(0xff8fc8), hex(0xd65eff), hex(0xffb3e6), hex(0xb07cf5)}},
      {"mono", {hex(0xb07cf5), hex(0xd8bcff), hex(0x8a5ed8), hex(0xf0e4ff), hex(0x9d6cf0)}},
      {"rainbow",
       {hsv(0.0, 0.75, 1), hsv(0.08, 0.75, 1), hsv(0.16, 0.75, 1), hsv(0.3, 0.75, 1), hsv(0.45, 0.75, 1),
        hsv(0.58, 0.75, 1), hsv(0.7, 0.75, 1), hsv(0.82, 0.75, 1)}},
  };
  return p;
}

inline std::vector<std::string> paletteNames() {
  std::vector<std::string> n;
  for (auto& p : palettes()) n.push_back(p.name);
  return n;
}

// Fixed, named team colors for scenes that announce a winner.
struct Named {
  const char* name;
  Rgb col;
};
inline const std::vector<Named>& teamColors() {
  static const std::vector<Named> t = {
      {"PINK", hex(0xff5ea0)},  {"CYAN", hex(0x5ef1ff)},   {"PURPLE", hex(0xb07cf5)}, {"GREEN", hex(0x5eff6c)},
      {"BLUE", hex(0x5e8cff)},  {"MAGENTA", hex(0xff5ef1)}, {"MINT", hex(0x9dffd8)},  {"VIOLET", hex(0x8a5eff)},
      {"SKY", hex(0x9ad8ff)},   {"ROSE", hex(0xffa8d0)},    {"LIME", hex(0xc0ff5e)},  {"WHITE", hex(0xf0f0ff)},
  };
  return t;
}
