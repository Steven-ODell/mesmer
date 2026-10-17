// Float pixel canvas in world coordinates.
//
// World units are square, y points down, and the origin is the center of the
// canvas. The shorter side always spans at least [-1, 1] (divided by zoom);
// hw and hh give the actual visible half extents.
//
// Two layers: LIVE is cleared every frame and holds crisp current-frame
// drawing; TRAIL persists and fades, which is where streaks and ink go.
// GLOW adds light on top of LIVE without covering what is underneath.
#pragma once

#include <string>
#include <vector>

#include "core.hpp"

enum Layer { LIVE, GLOW, TRAIL };

class Canvas {
 public:
  int w = 0, h = 0;
  double sx = 1, sy = 1;  // pixels per world unit
  double ox = 0, oy = 0;  // pixel position of the world origin
  double hw = 1, hh = 1;  // visible world half extents

  void resize(int w, int h, double pixAspect, double zoom);
  void clearAll();
  void clearLive();
  void fadeTrail(double keep);
  void composite();

  void disk(Layer, V2 c, double r, Rgb col, double a = 1);
  void capsule(Layer, V2 a, V2 b, double r, Rgb col, double alpha = 1);
  void line(Layer, V2 a, V2 b, double px, Rgb col, double alpha = 1);
  void ring(Layer, V2 c, double r, double px, Rgb col, double a = 1);
  void arc(Layer, V2 c, double r, double a0, double a1, double px, Rgb col, double a = 1);
  void polyline(Layer, const std::vector<V2>& pts, bool closed, double px, Rgb col, double a = 1);
  void rect(Layer, V2 lo, V2 hi, Rgb col, double a = 1);
  void glow(V2 c, double r, Rgb col, double a = 1);
  void dot(Layer, V2 p, Rgb col, double a = 1);
  void occlude(V2 c, double r);
  // Big blocky text centered at c; px is the size of one font pixel.
  void text(Layer, V2 c, double px, const std::string& s, Rgb col, double a = 1);
  static double textWidth(const std::string& s, double px) { return (s.size() * 6.0 - 1) * px; }

  const Rgb& at(int x, int y) const { return out_[(size_t)y * w + x]; }
  // How solidly LIVE covered the pixel this frame (0 = trail only).
  float cover(int x, int y) const { return alpha_[(size_t)y * w + x]; }
  // Pixel-snapped rectangle without anti-aliasing, for tiled grids.
  void fill(Layer, V2 lo, V2 hi, Rgb col, double a = 1);
  // Scale the trail layer right now (scenes use it to wipe between patterns).
  void dimTrail(double k) { fadeTrail(k); }
  V2 toWorld(double px, double py) const { return {(px - ox) / sx, (py - oy) / sy}; }
  V2 toPixel(V2 p) const { return {ox + p.x * sx, oy + p.y * sy}; }

 private:
  std::vector<Rgb> trail_, live_, out_;
  std::vector<float> alpha_, occ_;

  void plot(Layer, size_t i, Rgb col, float a);
  template <class F>
  void raster(Layer, V2 lo, V2 hi, Rgb col, double a, F cov);
};
