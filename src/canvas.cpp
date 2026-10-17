#include "canvas.hpp"

#include <cstring>

void Canvas::resize(int w_, int h_, double pa, double zoom) {
  w = std::max(1, w_);
  h = std::max(1, h_);
  sx = zoom * std::min(w / 2.0, h * pa / 2.0);
  sy = sx / pa;
  ox = w / 2.0;
  oy = h / 2.0;
  hw = ox / sx;
  hh = oy / sy;
  size_t n = (size_t)w * h;
  trail_.assign(n, {});
  live_.assign(n, {});
  out_.assign(n, {});
  alpha_.assign(n, 0);
  occ_.assign(n, 0);
}

void Canvas::clearAll() {
  std::fill(trail_.begin(), trail_.end(), Rgb{});
  clearLive();
}

void Canvas::clearLive() {
  std::fill(live_.begin(), live_.end(), Rgb{});
  std::fill(alpha_.begin(), alpha_.end(), 0.f);
  std::fill(occ_.begin(), occ_.end(), 0.f);
}

void Canvas::fadeTrail(double keep) {
  float k = (float)keep;
  for (auto& c : trail_) {
    c = c * k;
    if (c.lum() < 0.004f) c = {};
  }
}

void Canvas::composite() {
  for (size_t i = 0; i < out_.size(); i++) {
    float a = alpha_[i];
    Rgb c = trail_[i] * (1 - a) + live_[i];
    if (occ_[i] > 0) c = c * (1 - occ_[i]);
    out_[i] = c;
  }
}

void Canvas::plot(Layer L, size_t i, Rgb col, float a) {
  switch (L) {
    case LIVE:
      live_[i] = live_[i] * (1 - a) + col * a;
      alpha_[i] = alpha_[i] * (1 - a) + a;
      break;
    case GLOW:
      live_[i] = live_[i] + col * a;
      break;
    case TRAIL: {
      Rgb& t = trail_[i];
      t.r = std::max(t.r, col.r * a);
      t.g = std::max(t.g, col.g * a);
      t.b = std::max(t.b, col.b * a);
      break;
    }
  }
}

template <class F>
void Canvas::raster(Layer L, V2 lo, V2 hi, Rgb col, double a, F cov) {
  int x0 = std::max(0, (int)std::floor(ox + lo.x * sx) - 1);
  int x1 = std::min(w - 1, (int)std::ceil(ox + hi.x * sx) + 1);
  int y0 = std::max(0, (int)std::floor(oy + lo.y * sy) - 1);
  int y1 = std::min(h - 1, (int)std::ceil(oy + hi.y * sy) + 1);
  for (int y = y0; y <= y1; y++) {
    double wy = (y + 0.5 - oy) / sy;
    for (int x = x0; x <= x1; x++) {
      double wx = (x + 0.5 - ox) / sx;
      double c = cov(wx, wy);
      if (c > 0.002) plot(L, (size_t)y * w + x, col, (float)(std::min(c, 1.0) * a));
    }
  }
}

void Canvas::disk(Layer L, V2 c, double r, Rgb col, double a) {
  double re = std::max(r, 0.6 / sx);
  double s = sx;
  raster(L, {c.x - re, c.y - re}, {c.x + re, c.y + re}, col, a, [&](double x, double y) {
    double d = std::hypot(x - c.x, y - c.y);
    return clamp01((re - d) * s + 0.5);
  });
}

void Canvas::capsule(Layer L, V2 a, V2 b, double r, Rgb col, double alpha) {
  double re = std::max(r, 0.5 / sx);
  V2 ab = b - a;
  double l2 = len2(ab);
  double s = sx;
  V2 lo{std::min(a.x, b.x) - re, std::min(a.y, b.y) - re};
  V2 hi{std::max(a.x, b.x) + re, std::max(a.y, b.y) + re};
  raster(L, lo, hi, col, alpha, [&](double x, double y) {
    V2 p{x, y};
    double t = l2 > 1e-14 ? std::clamp(::dot(p - a, ab) / l2, 0.0, 1.0) : 0;
    double d = len(p - (a + ab * t));
    double cv = (re - d) * s + 0.5;
    // Thin lines get a coverage boost so they stay connected after dithering.
    if (re * s < 1.0) cv *= 1.7;
    return clamp01(cv);
  });
}

void Canvas::line(Layer L, V2 a, V2 b, double px, Rgb col, double alpha) {
  capsule(L, a, b, px * 0.5 / sx, col, alpha);
}

void Canvas::ring(Layer L, V2 c, double r, double px, Rgb col, double a) {
  double hwid = std::max(px * 0.5, 0.5) / sx;
  double ro = r + hwid + 1.0 / sx, ri = std::max(0.0, r - hwid - 1.0 / sx);
  int y0 = std::max(0, (int)std::floor(oy + (c.y - ro) * sy));
  int y1 = std::min(h - 1, (int)std::ceil(oy + (c.y + ro) * sy));
  for (int y = y0; y <= y1; y++) {
    double wy = (y + 0.5 - oy) / sy, dy = wy - c.y;
    double xo2 = ro * ro - dy * dy;
    if (xo2 < 0) continue;
    double xo = std::sqrt(xo2), xi2 = ri * ri - dy * dy;
    double xi = xi2 > 0 ? std::sqrt(xi2) : -1;
    // Two spans per row: left and right of the hole (one span if no hole).
    for (int side = 0; side < 2; side++) {
      double lo = side == 0 ? c.x - xo : (xi > 0 ? c.x + xi : c.x - xo);
      double hi = side == 0 ? (xi > 0 ? c.x - xi : c.x + xo) : c.x + xo;
      if (side == 1 && xi <= 0) break;
      int x0 = std::max(0, (int)std::floor(ox + lo * sx)), x1 = std::min(w - 1, (int)std::ceil(ox + hi * sx));
      for (int x = x0; x <= x1; x++) {
        double wx = (x + 0.5 - ox) / sx;
        double d = std::hypot(wx - c.x, dy);
        double cv = clamp01((hwid - std::fabs(d - r)) * sx + 0.5);
        if (cv > 0.002) plot(L, (size_t)y * w + x, col, (float)(cv * a));
      }
    }
  }
}

void Canvas::arc(Layer L, V2 c, double r, double a0, double a1, double px, Rgb col, double a) {
  int n = std::clamp((int)(std::fabs(a1 - a0) * r * sx / 3), 3, 720);
  V2 prev = c + polar(r, a0);
  for (int i = 1; i <= n; i++) {
    V2 p = c + polar(r, a0 + (a1 - a0) * i / n);
    line(L, prev, p, px, col, a);
    prev = p;
  }
}

void Canvas::polyline(Layer L, const std::vector<V2>& pts, bool closed, double px, Rgb col, double a) {
  if (pts.size() < 2) return;
  for (size_t i = 0; i + 1 < pts.size(); i++) line(L, pts[i], pts[i + 1], px, col, a);
  if (closed) line(L, pts.back(), pts.front(), px, col, a);
}

void Canvas::rect(Layer L, V2 lo, V2 hi, Rgb col, double a) {
  double s = sx, t = sy;
  raster(L, lo, hi, col, a, [&](double x, double y) {
    double cx = std::min(x - lo.x, hi.x - x) * s + 0.5;
    double cy = std::min(y - lo.y, hi.y - y) * t + 0.5;
    return clamp01(std::min(cx, cy));
  });
}

void Canvas::fill(Layer L, V2 lo, V2 hi, Rgb col, double a) {
  int x0 = std::max(0, (int)std::lround(ox + lo.x * sx)), x1 = std::min(w, (int)std::lround(ox + hi.x * sx));
  int y0 = std::max(0, (int)std::lround(oy + lo.y * sy)), y1 = std::min(h, (int)std::lround(oy + hi.y * sy));
  for (int y = y0; y < y1; y++)
    for (int x = x0; x < x1; x++) plot(L, (size_t)y * w + x, col, (float)a);
}

void Canvas::glow(V2 c, double r, Rgb col, double a) {
  double e = r * 1.6;
  raster(GLOW, {c.x - e, c.y - e}, {c.x + e, c.y + e}, col, a, [&](double x, double y) {
    double d2 = ((x - c.x) * (x - c.x) + (y - c.y) * (y - c.y)) / (r * r);
    return std::exp(-d2 * 2.2);
  });
}

void Canvas::dot(Layer L, V2 p, Rgb col, double a) {
  int x = (int)std::floor(ox + p.x * sx), y = (int)std::floor(oy + p.y * sy);
  if (x < 0 || y < 0 || x >= w || y >= h) return;
  plot(L, (size_t)y * w + x, col, (float)a);
}

void Canvas::occlude(V2 c, double r) {
  double s = sx;
  int x0 = std::max(0, (int)std::floor(ox + (c.x - r) * sx) - 1);
  int x1 = std::min(w - 1, (int)std::ceil(ox + (c.x + r) * sx) + 1);
  int y0 = std::max(0, (int)std::floor(oy + (c.y - r) * sy) - 1);
  int y1 = std::min(h - 1, (int)std::ceil(oy + (c.y + r) * sy) + 1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      double wx = (x + 0.5 - ox) / sx, wy = (y + 0.5 - oy) / sy;
      float cov = (float)clamp01((r - std::hypot(wx - c.x, wy - c.y)) * s + 0.5);
      float& o = occ_[(size_t)y * w + x];
      o = std::max(o, cov);
    }
}

// 5x7 font, one string of 35 chars per glyph ('#' = lit), row by row.
namespace {
struct Glyph {
  char c;
  const char* rows;
};
const Glyph kFont[] = {
    {'A', ".###.#...##...#######...##...##...#"},
    {'B', "####.#...##...#####.#...##...#####."},
    {'C', ".###.#...##....#....#....#...#.###."},
    {'D', "####.#...##...##...##...##...#####."},
    {'E', "######....#....####.#....#....#####"},
    {'F', "######....#....####.#....#....#...."},
    {'G', ".###.#...##....#.####...##...#.####"},
    {'H', "#...##...##...#######...##...##...#"},
    {'I', ".###...#....#....#....#....#...###."},
    {'J', "..###...#....#....#....#.#..#..##.."},
    {'K', "#...##..#.#.#..##...#.#..#..#.#...#"},
    {'L', "#....#....#....#....#....#....#####"},
    {'M', "#...###.###.#.##.#.##...##...##...#"},
    {'N', "#...##...###..##.#.##..###...##...#"},
    {'O', ".###.#...##...##...##...##...#.###."},
    {'P', "####.#...##...#####.#....#....#...."},
    {'Q', ".###.#...##...##...##.#.##..#..##.#"},
    {'R', "####.#...##...#####.#.#..#..#.#...#"},
    {'S', ".#####....#.....###.....#....#####."},
    {'T', "#####..#....#....#....#....#....#.."},
    {'U', "#...##...##...##...##...##...#.###."},
    {'V', "#...##...##...##...##...#.#.#...#.."},
    {'W', "#...##...##...##.#.##.#.##.#.#.#.#."},
    {'X', "#...##...#.#.#...#...#.#.#...##...#"},
    {'Y', "#...##...#.#.#...#....#....#....#.."},
    {'Z', "#####....#...#...#...#...#....#####"},
    {'0', ".###.#...##..###.#.###..##...#.###."},
    {'1', "..#...##....#....#....#....#...###."},
    {'2', ".###.#...#....#...#...#...#...#####"},
    {'3', "#####...#...#.....#.....##...#.###."},
    {'4', "...#...##..#.#.#..#.#####...#....#."},
    {'5', "######....####.....#....##...#.###."},
    {'6', "..##..#...#....####.#...##...#.###."},
    {'7', "#####....#...#...#...#....#....#..."},
    {'8', ".###.#...##...#.###.#...##...#.###."},
    {'9', ".###.#...##...#.####....#...#..##.."},
    {'!', "..#....#....#....#....#.........#.."},
    {':', ".......#...................#......."},
    {'-', "................###................"},
    {'/', "....#...#....#...#...#....#...#...."},
};
const char* glyphRows(char c) {
  if (c >= 'a' && c <= 'z') c = (char)(c - 32);
  for (auto& g : kFont)
    if (g.c == c) return g.rows;
  return nullptr;
}
}  // namespace

void Canvas::text(Layer L, V2 c, double px, const std::string& s, Rgb col, double a) {
  double w0 = textWidth(s, px);
  V2 origin{c.x - w0 / 2, c.y - 3.5 * px};
  for (size_t k = 0; k < s.size(); k++) {
    const char* rows = glyphRows(s[k]);
    if (!rows) continue;
    size_t n = std::strlen(rows);
    for (int y = 0; y < 7; y++)
      for (int x = 0; x < 5; x++) {
        size_t idx = (size_t)y * 5 + x;
        if (idx < n && rows[idx] == '#') {
          V2 lo = origin + V2{(k * 6.0 + x) * px, y * px};
          rect(L, lo, lo + V2{px * 0.92, px * 0.92}, col, a);
        }
      }
  }
}
