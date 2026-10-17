// Raindrops on a still pond. Each drop is a note and a set of rings that
// cross and brighten where they overlap.
#include "../scene.hpp"

namespace {
class Rain : public Scene {
  struct Ripple {
    V2 p;
    double t = 0, amp;
    Rgb c;
  };
  std::vector<Ripple> rs_;
  double acc_ = 0;
  int last_ = 0;
  Param *rate_, *speed_, *rings_, *life_, *melody_, *size_;

  void drop(Ctx& c, V2 p, double amp) {
    rs_.push_back({p, 0, amp, c.grad(c.rng.uni())});
    int deg;
    if (melody_->on()) {
      // A gentle random walk sounds more like a tune than random notes.
      last_ = std::clamp(last_ + c.rng.irange(-2, 2), 0, 12);
      deg = last_;
    } else {
      deg = c.rng.irange(0, 12);
    }
    c.note(deg, 0.55 + 0.45 * amp, p.x);
  }

 public:
  Rain() {
    id = "rain";
    title = "Rain";
    blurb = "Raindrops on a still pond. Rings cross and brighten where they meet.";
    rate_ = &addF("rate", "Drops / sec", 0.2, 12, 1.6, 0.1, 1);
    rate_->rhi = 4;
    speed_ = &addF("speed", "Ripple speed", 0.1, 1.2, 0.35, 0.05);
    rings_ = &addI("rings", "Rings", 1, 6, 3);
    life_ = &addF("life", "Ripple life", 1, 8, 3.5, 0.5, 1);
    size_ = &addF("width", "Ring width", 1, 3, 1.2, 0.2, 1);
    size_->rnd = false;
    melody_ = &addB("melody", "Melodic walk", true);
    finish(0.55, "drop", "pentatonic", 5);
  }

  void reset(Ctx&) override {
    rs_.clear();
    acc_ = 0;
    last_ = 5;
  }

  void step(Ctx& c, double dt) override {
    acc_ += rate_->v * dt * c.rng.uni(0.4, 1.6);
    while (acc_ >= 1) {
      acc_ -= 1;
      drop(c, {c.rng.uni(-c.hw, c.hw) * 0.92, c.rng.uni(-c.hh, c.hh) * 0.92}, c.rng.uni(0.4, 1.0));
    }
    for (auto& r : rs_) r.t += dt;
    double life = life_->v;
    rs_.erase(std::remove_if(rs_.begin(), rs_.end(), [&](const Ripple& r) { return r.t > life; }), rs_.end());
  }

  void draw(Ctx&, Canvas& cv) override {
    double life = life_->v;
    for (auto& r : rs_) {
      double fade = std::pow(1 - r.t / life, 1.5) * r.amp;
      if (r.t < 0.15) cv.glow(r.p, 0.04, WHITE, (1 - r.t / 0.15) * 0.9);
      for (int k = 0; k < rings_->i(); k++) {
        double tk = r.t - k * 0.18;
        if (tk <= 0) continue;
        double rad = speed_->v * tk;
        double a = fade * (1 - 0.25 * k);
        cv.ring(GLOW, r.p, rad, size_->v, r.c, a * 0.8);
        cv.ring(TRAIL, r.p, rad, 1, r.c * 0.6, a);
      }
    }
  }

  void click(Ctx& c, V2 w) override { drop(c, w, 1.0); }
};
}  // namespace

std::unique_ptr<Scene> makeRain() { return std::make_unique<Rain>(); }
