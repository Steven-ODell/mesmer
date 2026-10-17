// Small math and color types shared by everything.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>

constexpr double PI = 3.14159265358979323846;
constexpr double TAU = 2 * PI;

struct V2 {
  double x = 0, y = 0;
  constexpr V2() = default;
  constexpr V2(double x, double y) : x(x), y(y) {}
  V2 operator+(V2 o) const { return {x + o.x, y + o.y}; }
  V2 operator-(V2 o) const { return {x - o.x, y - o.y}; }
  V2 operator*(double s) const { return {x * s, y * s}; }
  V2 operator/(double s) const { return {x / s, y / s}; }
  V2 operator-() const { return {-x, -y}; }
  V2& operator+=(V2 o) { x += o.x; y += o.y; return *this; }
  V2& operator-=(V2 o) { x -= o.x; y -= o.y; return *this; }
  V2& operator*=(double s) { x *= s; y *= s; return *this; }
};
inline V2 operator*(double s, V2 v) { return v * s; }
inline double dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
inline double cross(V2 a, V2 b) { return a.x * b.y - a.y * b.x; }
inline double len2(V2 a) { return dot(a, a); }
inline double len(V2 a) { return std::sqrt(len2(a)); }
inline V2 norm(V2 a) {
  double l = len(a);
  return l > 1e-12 ? a / l : V2{1, 0};
}
inline V2 perp(V2 a) { return {-a.y, a.x}; }
inline V2 rot(V2 a, double ang) {
  double c = std::cos(ang), s = std::sin(ang);
  return {a.x * c - a.y * s, a.x * s + a.y * c};
}
inline V2 polar(double r, double ang) { return {r * std::cos(ang), r * std::sin(ang)}; }
// Wraps to (-PI, PI].
inline double wrapAngle(double a) {
  a = std::fmod(a + PI, TAU);
  if (a < 0) a += TAU;
  return a - PI;
}
inline double wrap01(double a) { return a - std::floor(a); }
inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
inline double clamp01(double x) { return std::clamp(x, 0.0, 1.0); }
inline double smooth(double t) { return t * t * (3 - 2 * t); }

struct Rgb {
  float r = 0, g = 0, b = 0;
  constexpr Rgb() = default;
  constexpr Rgb(float r, float g, float b) : r(r), g(g), b(b) {}
  Rgb operator+(Rgb o) const { return {r + o.r, g + o.g, b + o.b}; }
  Rgb operator*(double s) const {
    float f = (float)s;
    return {r * f, g * f, b * f};
  }
  float lum() const { return std::max(r, std::max(g, b)); }
};
constexpr Rgb hex(uint32_t h) {
  return {((h >> 16) & 255) / 255.f, ((h >> 8) & 255) / 255.f, (h & 255) / 255.f};
}
inline Rgb mix(Rgb a, Rgb b, double t) { return a * (1 - t) + b * t; }
constexpr Rgb WHITE{1, 1, 1};
inline Rgb hsv(double h, double s, double v) {
  h = wrap01(h) * 6;
  int i = (int)h;
  double f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  switch (i % 6) {
    case 0: return {(float)v, (float)t, (float)p};
    case 1: return {(float)q, (float)v, (float)p};
    case 2: return {(float)p, (float)v, (float)t};
    case 3: return {(float)p, (float)q, (float)v};
    case 4: return {(float)t, (float)p, (float)v};
    default: return {(float)v, (float)p, (float)q};
  }
}
inline uint32_t pack(Rgb c) {
  auto ch = [](float x) { return (uint32_t)std::lround(std::clamp(x, 0.f, 1.f) * 255); };
  return (ch(c.r) << 16) | (ch(c.g) << 8) | ch(c.b);
}

class Rng {
 public:
  explicit Rng(uint64_t seed = 0x5eed) : g_(seed) {}
  void seed(uint64_t s) { g_.seed(s); }
  double uni() { return std::uniform_real_distribution<double>(0, 1)(g_); }
  double uni(double a, double b) { return a + (b - a) * uni(); }
  int irange(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(g_); }
  double normal() { return std::normal_distribution<double>(0, 1)(g_); }
  bool chance(double p) { return uni() < p; }
  V2 dir() { return polar(1, uni(0, TAU)); }
  V2 inDisk(double r) { return polar(r * std::sqrt(uni()), uni(0, TAU)); }

 private:
  std::mt19937_64 g_;
};
