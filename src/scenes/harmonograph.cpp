// A damped harmonograph: two pendulums per axis draw a slowly decaying
// figure, then it picks new ratios and draws the next one.
#include "../scene.hpp"

namespace {
class Harmonograph : public Scene {
  struct Osc {
    double f, p, a;
  };
  Osc ox_[2], oy_[2];
  double T_ = 0, decay_ = 0;
  int rx_ = 3, ry_ = 2;
  std::vector<V2> pts_;
  V2 last_;
  double lastVx_ = 0;
  Param *rx_p, *ry_p, *detune_, *damp_, *speed_, *rotary_, *auto_, *width_, *rot_;

  V2 at(double t) const {
    double e = std::exp(-decay_ * t);
    V2 p{0, 0};
    for (auto& o : ox_) p.x += o.a * std::sin(o.f * t + o.p);
    for (auto& o : oy_) p.y += o.a * std::sin(o.f * t + o.p);
    p *= e;
    if (rotary_->on()) p += polar(0.18 * e, 1.0 * t * rx_);
    return rot(p, t * rot_->v * 0.05);
  }

  void build(Ctx& c) {
    double w0 = TAU * 0.5, dt = detune_->v;
    double A = c.fit() * (rotary_->on() ? 0.75 : 0.93);
    ox_[0] = {rx_ * w0, c.rng.uni(0, TAU), A * 0.62};
    ox_[1] = {rx_ * w0 * (1 + dt), c.rng.uni(0, TAU), A * 0.38};
    oy_[0] = {ry_ * w0 * (1 - dt * 0.7), c.rng.uni(0, TAU), A * 0.62};
    oy_[1] = {ry_ * w0 * (1 + dt * 0.4), c.rng.uni(0, TAU), A * 0.38};
    decay_ = damp_->v;
    T_ = 0;
    last_ = at(0);
    pts_.clear();
    pts_.push_back(last_);
  }

 public:
  Harmonograph() {
    id = "harmonograph";
    title = "Harmonograph";
    blurb = "Damped pendulums drawing a slowly fading figure. Then new ratios, new figure.";
    rx_p = &addI("rx", "X ratio", 1, 9, 3);
    rx_p->resets = true;
    rx_p->rhi = 6;
    ry_p = &addI("ry", "Y ratio", 1, 9, 2);
    ry_p->resets = true;
    ry_p->rhi = 6;
    detune_ = &addF("detune", "Detune", 0, 0.03, 0.005, 0.001, 3);
    detune_->resets = true;
    damp_ = &addF("damping", "Damping", 0.002, 0.08, 0.012, 0.002, 3);
    damp_->resets = true;
    damp_->rhi = 0.03;
    speed_ = &addF("speed", "Pen speed", 0.2, 4, 1, 0.1, 1);
    rotary_ = &addB("rotary", "Rotary arm", false);
    rotary_->resets = true;
    rot_ = &addF("turn", "Paper turn", -2, 2, 0, 0.1, 1);
    auto_ = &addB("auto", "Auto next", true);
    width_ = &addF("width", "Line width", 1, 3, 1, 0.5, 1);
    width_->rnd = false;
    finish(0.997, "glass", "pentatonic", 4);
  }

  void reset(Ctx& c) override {
    rx_ = rx_p->i();
    ry_ = ry_p->i();
    build(c);
  }

  void step(Ctx& c, double dt) override {
    double h = dt * speed_->v;
    T_ += h;
    V2 p = at(T_);
    double vx = (p.x - last_.x) / std::max(h, 1e-9);
    if (lastVx_ * vx < 0 && std::exp(-decay_ * T_) > 0.1) {
      int deg = (int)std::lround((1 - (p.y / c.fit() + 1) / 2) * 12);
      c.note(deg, 0.5 * std::exp(-decay_ * T_ * 0.5) + 0.25, p.x);
    }
    lastVx_ = vx;
    last_ = p;
    pts_.push_back(p);
    if (auto_->on() && std::exp(-decay_ * T_) < 0.05) {
      do {
        rx_ = c.rng.irange(1, 6);
        ry_ = c.rng.irange(1, 6);
      } while (rx_ == ry_);
      build(c);
    }
  }

  void draw(Ctx& c, Canvas& cv) override {
    if (pts_.size() >= 2) {
      Rgb col = c.grad(T_ * 0.015);
      for (size_t i = 0; i + 1 < pts_.size(); i++) cv.line(TRAIL, pts_[i], pts_[i + 1], width_->v, col);
      cv.glow(pts_.back(), 0.05, col, 0.7);
      cv.disk(LIVE, pts_.back(), 0.008, WHITE);
    }
    if (!pts_.empty()) pts_.erase(pts_.begin(), pts_.end() - 1);
  }

  void overlay(Ctx&, Overlay& o) override {
    o.row(-1, {{std::to_string(rx_) + " : " + std::to_string(ry_), 0x5ef1ff}});
  }
};
}  // namespace

std::unique_ptr<Scene> makeHarmonograph() { return std::make_unique<Harmonograph>(); }
