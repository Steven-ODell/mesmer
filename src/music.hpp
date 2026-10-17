// Scales and scale degree -> frequency. Scenes emit degrees, never raw
// frequencies, so everything stays in key.
#pragma once

#include <cmath>
#include <string>
#include <vector>

struct ScaleDef {
  const char* name;
  std::vector<int> steps;
};

inline const std::vector<ScaleDef>& scaleDefs() {
  static const std::vector<ScaleDef> s = {
      {"pentatonic", {0, 2, 4, 7, 9}},
      {"minor penta", {0, 3, 5, 7, 10}},
      {"major", {0, 2, 4, 5, 7, 9, 11}},
      {"minor", {0, 2, 3, 5, 7, 8, 10}},
      {"dorian", {0, 2, 3, 5, 7, 9, 10}},
      {"lydian", {0, 2, 4, 6, 7, 9, 11}},
      {"hirajoshi", {0, 2, 3, 7, 8}},
      {"whole tone", {0, 2, 4, 6, 8, 10}},
      {"harm minor", {0, 2, 3, 5, 7, 8, 11}},
      {"chromatic", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}},
  };
  return s;
}

inline std::vector<std::string> scaleNames() {
  std::vector<std::string> n;
  for (auto& s : scaleDefs()) n.push_back(s.name);
  return n;
}

inline const std::vector<std::string>& rootNames() {
  static const std::vector<std::string> r = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return r;
}

inline double degreeToFreq(int deg, int scale, int root, int octave) {
  const auto& st = scaleDefs()[scale].steps;
  int n = (int)st.size();
  int oct = deg >= 0 ? deg / n : -((-deg + n - 1) / n);
  int idx = deg - oct * n;
  int semis = root + 12 * (octave - 4) + 12 * oct + st[idx];
  double f = 261.6256 * std::pow(2.0, semis / 12.0);
  while (f > 4200) f /= 2;  // keep bells and partials under Nyquist
  while (f < 110) f *= 2;
  return f;
}
