// Double pendulums started a hair apart. For a few seconds they move as one,
// then chaos fans them out into a rainbow.
#include "../scene.hpp"

namespace {
class Chaos : public Scene {
  struct DP {
    double a1, a2, w1 = 0, w2 = 0;
    long flips = 0;
    V2 prev;
    double cool = 0;
  };
  std::vector<DP> ps_;
  Param *count_, *spread_, *angle_, *g_, *arms_, *damp_, *ratio_, *bob_;

  double L1() const { return 1.0; }
  double L2() const { return ratio_->v; }
  double scale(const Ctx& c) const { return c.fit() * 0.95 / (L1() + L2()); }
  V2 pivot() const { return {0, 0}; }

  void deriv(double a1, double a2, double w1, double w2, double& d1, double& d2) const {
    const double m1 = 1, m2 = 1, l1 = L1(), l2 = L2(), g = g_->v;
    double d = a1 - a2, den = 2 * m1 + m2 - m2 * std::cos(2 * a1 - 2 * a2);
    d1 = (-g * (2 * m1 + m2) * std::sin(a1) - m2 * g * std::sin(a1 - 2 * a2) -
          2 * std::sin(d) * m2 * (w2 * w2 * l2 + w1 * w1 * l1 * std::cos(d))) /
         (l1 * den);
    d2 = (2 * std::sin(d) * (w1 * w1 * l1 * (m1 + m2) + g * (m1 + m2) * std::cos(a1) + w2 * w2 * l2 * m2 * std::cos(d))) /
         (l2 * den);
  }

  void rk4(DP& p, double h) const {
    double k1a, k1b, k2a, k2b, k3a, k3b, k4a, k4b;
    deriv(p.a1, p.a2, p.w1, p.w2, k1a, k1b);
    deriv(p.a1 + p.w1 * h / 2, p.a2 + p.w2 * h / 2, p.w1 + k1a * h / 2, p.w2 + k1b * h / 2, k2a, k2b);
    double w1b = p.w1 + k1a * h / 2, w2b = p.w2 + k1b * h / 2;
    deriv(p.a1 + w1b * h / 2, p.a2 + w2b * h / 2, p.w1 + k2a * h / 2, p.w2 + k2b * h / 2, k3a, k3b);
    double w1c = p.w1 + k2a * h / 2, w2c = p.w2 + k2b * h / 2;
    deriv(p.a1 + w1c * h, p.a2 + w2c * h, p.w1 + k3a * h, p.w2 + k3b * h, k4a, k4b);
    double w1d = p.w1 + k3a * h, w2d = p.w2 + k3b * h;
    p.a1 += h / 6 * (p.w1 + 2 * w1b + 2 * w1c + w1d);
    p.a2 += h / 6 * (p.w2 + 2 * w2b + 2 * w2c + w2d);
    p.w1 += h / 6 * (k1a + 2 * k2a + 2 * k3a + k4a);
    p.w2 += h / 6 * (k1b + 2 * k2b + 2 * k3b + k4b);
  }

  void bobs(const Ctx& c, const DP& p, V2& b1, V2& b2) const {
    double s = scale(c);
    b1 = pivot() + V2{std::sin(p.a1), std::cos(p.a1)} * (L1() * s);
    b2 = b1 + V2{std::sin(p.a2), std::cos(p.a2)} * (L2() * s);
  }

 public:
  Chaos() {
    id = "chaos";
    title = "Chaos pendulums";
    blurb = "Double pendulums a hair apart. They move as one, then fan out into a rainbow.";
    count_ = &addI("count", "Pendulums", 1, 120, 48);
    count_->resets = true;
    count_->rlo = 16;
    count_->rhi = 80;
    spread_ = &addF("spread", "Start gap", -9, -1, -6, 0.5, 1);
    spread_->fmt = [](double v) {
      char b[16];
      std::snprintf(b, sizeof b, "1e%d", (int)std::lround(v));
      return std::string(b);
    };
    spread_->resets = true;
    spread_->rlo = -6;
    spread_->rhi = -2;
    angle_ = &addF("angle", "Start angle", 30, 180, 125, 5, 0);
    angle_->fmt = [](double v) { return std::to_string((int)v) + "°"; };
    angle_->resets = true;
    angle_->rlo = 90;
    angle_->rhi = 170;
    g_ = &addF("gravity", "Gravity", 2, 25, 9.8, 0.2, 1);
    ratio_ = &addF("ratio", "Arm ratio", 0.4, 1.6, 1, 0.05);
    ratio_->resets = true;
    damp_ = &addF("damping", "Damping", 0, 0.2, 0, 0.01);
    damp_->rnd = false;
    arms_ = &addE("arms", "Draw arms", {"all", "first", "none"}, 0);
    bob_ = &addF("bob", "Bob size", 0, 0.03, 0.01, 0.002, 3);
    finish(0.93, "pluck", "lydian", 4);
  }

  void reset(Ctx& c) override {
    ps_.clear();
    int n = count_->i();
    double eps = std::pow(10.0, spread_->v), a = angle_->v * PI / 180;
    for (int i = 0; i < n; i++) {
      DP p;
      p.a1 = a + i * eps;
      p.a2 = a + i * eps;
      V2 b1;
      bobs(c, p, b1, p.prev);
      ps_.push_back(p);
    }
  }

  void step(Ctx& c, double dt) override {
    int n = (int)ps_.size();
    double keep = std::exp(-damp_->v * dt);
    for (int i = 0; i < n; i++) {
      DP& p = ps_[i];
      rk4(p, dt / 2);
      rk4(p, dt / 2);
      p.w1 *= keep;
      p.w2 *= keep;
      p.cool -= dt;
      long f = (long)std::floor((p.a2 - PI) / TAU);
      if (f != p.flips) {
        p.flips = f;
        if (p.cool <= 0) {
          V2 b1, b2;
          bobs(c, p, b1, b2);
          c.note(i * 14 / std::max(1, n), 0.5, b2.x);
          p.cool = 0.25;
        }
      }
    }
  }

  void draw(Ctx& c, Canvas& cv) override {
    int n = (int)ps_.size();
    int arms = arms_->i();
    for (int i = n - 1; i >= 0; i--) {
      DP& p = ps_[i];
      Rgb col = c.grad(0.9 * i / std::max(1, n));
      V2 b1, b2;
      bobs(c, p, b1, b2);
      cv.line(TRAIL, p.prev, b2, 1, col);
      if (arms == 0 || (arms == 1 && i == 0)) {
        cv.line(LIVE, pivot(), b1, 1, col * 0.55, 0.8);
        cv.line(LIVE, b1, b2, 1, col * 0.75, 0.9);
      }
      if (bob_->v > 0) cv.disk(LIVE, b2, bob_->v, mix(col, WHITE, 0.4));
      p.prev = b2;
    }
    cv.disk(LIVE, pivot(), 0.012, WHITE * 0.8);
  }
};
}  // namespace

std::unique_ptr<Scene> makeChaos() { return std::make_unique<Chaos>(); }
