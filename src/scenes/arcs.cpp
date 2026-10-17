// The polyrhythm: dots on nested arcs, each a little slower than the one
// inside it, chiming whenever they touch the line. Every so often they all
// line up again.
#include "../scene.hpp"

namespace {
class Arcs : public Scene {
  double T_ = 0;
  std::vector<long> last_;
  std::vector<double> flash_;
  std::vector<V2> prev_;
  Param *lines_, *cycle_, *fastest_, *mode_, *dot_, *pitch_;

  int n() const { return lines_->i(); }
  double loops(int i) const { return std::max(1, fastest_->i() - i); }
  double phase(int i) const { return loops(i) * T_ / cycle_->v; }
  long hitIndex(int i) const {
    double ph = phase(i);
    return mode_->i() == 2 ? (long)std::floor(ph) : (long)std::floor(2 * ph);
  }

  // Geometry depends on the mode and the screen.
  struct Geo {
    V2 c;
    double r0, dr, base;
  };
  Geo geo(const Ctx& c) const {
    Geo g;
    int m = mode_->i();
    if (m == 0) {
      g.c = {0, c.hh * 0.6};
      double rmax = std::min(c.hw * 0.95, (c.hh * 1.6) * 0.95);
      g.r0 = rmax * 0.1;
      g.dr = (rmax - g.r0) / std::max(1, n() - 1);
    } else if (m == 1) {
      g.c = {0, 0};
      double rmax = c.fit() * 0.95;
      g.r0 = rmax * 0.1;
      g.dr = (rmax - g.r0) / std::max(1, n() - 1);
    } else {
      g.c = {0, c.hh * 0.85};
      g.r0 = -c.hw * 0.9;
      g.dr = 1.8 * c.hw / std::max(1, n() - 1);
    }
    g.base = g.c.y;
    return g;
  }

  V2 pos(const Ctx& c, const Geo& g, int i) const {
    double ph = phase(i);
    switch (mode_->i()) {
      case 0: {
        double tri = 1 - std::fabs(1 - 2 * wrap01(ph));
        return g.c + polar(g.r0 + i * g.dr, PI + PI * tri);
      }
      case 1: return g.c + polar(g.r0 + i * g.dr, PI + TAU * ph);
      default: {
        double u = wrap01(ph);
        double h = c.hh * 1.6;
        return {g.r0 + i * g.dr, g.base - h * 4 * u * (1 - u)};
      }
    }
  }

 public:
  Arcs() {
    id = "arcs";
    title = "Polyrhythm";
    blurb = "Each dot is a little slower than the last. They chime on the line and realign once per cycle.";
    lines_ = &addI("lines", "Lines", 3, 48, 21);
    lines_->resets = true;
    lines_->rlo = 8;
    lines_->rhi = 32;
    cycle_ = &addF("cycle", "Cycle", 10, 900, 180, 5, 0);
    cycle_->fmt = [](double v) {
      int s = (int)v;
      return std::to_string(s / 60) + ":" + (s % 60 < 10 ? "0" : "") + std::to_string(s % 60);
    };
    cycle_->resets = true;
    cycle_->rlo = 60;
    cycle_->rhi = 300;
    fastest_ = &addI("fastest", "Fastest loops", 10, 120, 50);
    fastest_->resets = true;
    fastest_->rlo = 30;
    fastest_->rhi = 80;
    mode_ = &addE("mode", "Mode", {"arcs", "circles", "bars"}, 0);
    mode_->resets = true;
    dot_ = &addF("dot", "Dot size", 0.006, 0.04, 0.016, 0.001, 3);
    pitch_ = &addE("pitch", "Pitch", {"inner high", "inner low"}, 0);
    finish(0.75, "bell", "pentatonic", 4);
  }

  void reset(Ctx&) override {
    T_ = 0;
    last_.assign(n(), 0);
    flash_.assign(n(), 0);
    prev_.clear();
    for (int i = 0; i < n(); i++) last_[i] = hitIndex(i);
  }

  void step(Ctx& c, double dt) override {
    T_ += dt;
    Geo g = geo(c);
    for (int i = 0; i < n(); i++) {
      long k = hitIndex(i);
      if (k != last_[i]) {
        last_[i] = k;
        flash_[i] = 1;
        int deg = pitch_->i() == 0 ? n() - 1 - i : i;
        c.note(deg, 0.5, pos(c, g, i).x);
      }
      flash_[i] *= std::exp(-dt * 2.5);
    }
  }

  void draw(Ctx& c, Canvas& cv) override {
    Geo g = geo(c);
    int m = mode_->i();
    if ((int)prev_.size() != n()) {
      prev_.resize(n());
      for (int i = 0; i < n(); i++) prev_[i] = pos(c, g, i);
    }
    // Baseline
    double half = m == 2 ? c.hw * 0.97 : g.r0 + (n() - 1) * g.dr + 0.04;
    cv.line(LIVE, {g.c.x - half, g.base}, {g.c.x + half, g.base}, 1, c.col(0) * 0.7);
    for (int i = 0; i < n(); i++) {
      Rgb col = c.grad(0.85 * i / std::max(1, n() - 1));
      double f = flash_[i];
      Rgb line = col * (0.3 + 0.7 * f);
      double r = g.r0 + i * g.dr;
      if (m == 0) cv.arc(LIVE, g.c, r, PI, TAU, 1 + f, line);
      else if (m == 1) cv.ring(LIVE, g.c, r, 1 + f, line);
      else cv.line(LIVE, {r, g.base}, {r, g.base - c.hh * 1.6}, 1, col * (0.12 + 0.4 * f));
      V2 p = pos(c, g, i);
      Rgb dc = mix(col, WHITE, 0.35 + 0.4 * f);
      cv.capsule(TRAIL, prev_[i], p, dot_->v * 0.7, col * 0.8);
      cv.disk(LIVE, p, dot_->v * (1 + 0.5 * f), dc);
      if (f > 0.05) cv.glow(p, dot_->v * 5, col, f * 0.5);
      prev_[i] = p;
    }
  }

  void overlay(Ctx&, Overlay& o) override {
    double left = cycle_->v - std::fmod(T_, cycle_->v);
    int s = (int)std::ceil(left);
    std::string t = std::to_string(s / 60) + ":" + (s % 60 < 10 ? "0" : "") + std::to_string(s % 60);
    o.row(-1, {{"realign in ", 0x9d8cc0}, {t, 0x5ef1ff}});
  }
};
}  // namespace

std::unique_ptr<Scene> makeArcs() { return std::make_unique<Arcs>(); }
