// Two planets on resonant orbits with a line drawn between them at regular
// intervals, like the Venus-Earth flower. Each planet ticks a note as it
// passes the top, so the a:b ratio is also a polyrhythm.
#include <numeric>

#include "../scene.hpp"

namespace {
class Resonance : public Scene {
  double s_ = 0;
  int a_ = 13, b_ = 8, c3_ = 5;
  long lastLine_ = 0, lastA_ = 0, lastB_ = 0, lastC_ = 0, lastConj_ = 0;
  double fade_ = 0, flashA_ = 0, flashB_ = 0;
  struct Seg {
    V2 p, q;
    double u;
  };
  std::vector<Seg> segs_;
  Param *a_p, *b_p, *ratio_, *lines_, *dur_, *third_, *cycle_, *orbits_;

  double R(const Ctx& c) const { return c.fit() * 0.92; }
  V2 posA(const Ctx& c, double s) const { return polar(R(c) * ratio_->v, TAU * a_ * s - PI / 2); }
  V2 posB(const Ctx& c, double s) const { return polar(R(c), TAU * b_ * s - PI / 2); }
  V2 posC(const Ctx& c, double s) const { return polar(R(c) * ratio_->v * 0.55, TAU * c3_ * s - PI / 2); }

 public:
  Resonance() {
    id = "resonance";
    title = "Resonance";
    blurb = "Two planets in orbital resonance, joined by a line every beat. The flower is the rhythm.";
    a_p = &addI("a", "Inner orbits", 1, 21, 13);
    a_p->resets = true;
    a_p->rlo = 3;
    a_p->rhi = 17;
    b_p = &addI("b", "Outer orbits", 1, 21, 8);
    b_p->resets = true;
    b_p->rlo = 2;
    b_p->rhi = 13;
    ratio_ = &addF("ratio", "Inner radius", 0.15, 0.95, 0.72, 0.01);
    ratio_->resets = true;
    lines_ = &addI("lines", "Lines", 30, 600, 220);
    lines_->resets = true;
    dur_ = &addF("duration", "Pattern time", 10, 240, 50, 5, 0);
    dur_->fmt = [](double v) { return std::to_string((int)v) + "s"; };
    third_ = &addB("third", "Third planet", false);
    third_->resets = true;
    cycle_ = &addB("cycle", "Auto next", true);
    orbits_ = &addB("orbits", "Show orbits", true);
    finish(0.998, "bell", "major", 4);
  }

  void reset(Ctx& c) override {
    a_ = a_p->i();
    b_ = b_p->i();
    c3_ = std::max(1, (a_ + b_) / 3);
    s_ = 0;
    lastLine_ = lastA_ = lastB_ = lastC_ = lastConj_ = 0;
    segs_.clear();
    (void)c;
  }

  void step(Ctx& c, double dt) override {
    s_ += dt / dur_->v;
    long ln = (long)std::floor(s_ * lines_->i());
    while (lastLine_ < ln) {
      lastLine_++;
      double s = (double)lastLine_ / lines_->i();
      segs_.push_back({posA(c, s), posB(c, s), s});
      if (third_->on()) {
        segs_.push_back({posB(c, s), posC(c, s), s + 0.3});
        segs_.push_back({posC(c, s), posA(c, s), s + 0.6});
      }
    }
    long ka = (long)std::floor(s_ * a_), kb = (long)std::floor(s_ * b_);
    if (ka != lastA_) {
      lastA_ = ka;
      flashA_ = 1;
      c.note(7, 0.7, posA(c, s_).x);
    }
    if (kb != lastB_) {
      lastB_ = kb;
      flashB_ = 1;
      c.note(2, 0.8, posB(c, s_).x);
    }
    if (third_->on()) {
      long kc = (long)std::floor(s_ * c3_);
      if (kc != lastC_) {
        lastC_ = kc;
        c.note(4, 0.65, posC(c, s_).x);
      }
    }
    if (a_ != b_) {
      long kj = (long)std::floor(s_ * std::abs(a_ - b_));
      if (kj != lastConj_) {
        lastConj_ = kj;
        c.note(9, 0.75, 0);
        c.note(11, 0.6, 0);
      }
    }
    flashA_ *= std::exp(-dt * 4);
    flashB_ *= std::exp(-dt * 4);
    if (s_ >= 1) {
      if (cycle_->on()) {
        do {
          a_ = c.rng.irange(3, 17);
          b_ = c.rng.irange(2, 13);
        } while (a_ == b_ || std::gcd(a_, b_) != 1);
        c3_ = std::max(1, (a_ + b_) / 3);
      }
      s_ = 0;
      lastLine_ = lastA_ = lastB_ = lastC_ = lastConj_ = 0;
      fade_ = 1.5;
    }
  }

  void draw(Ctx& c, Canvas& cv) override {
    // The trail is the ink here; fade it out quickly between patterns.
    if (fade_ > 0) {
      fade_ -= 1.0 / 60;
      cv.fadeTrail(0.93);
    }
    for (auto& g : segs_) cv.line(TRAIL, g.p, g.q, 1, c.grad(g.u * 0.9), 0.85);
    segs_.clear();
    if (orbits_->on()) {
      cv.ring(LIVE, {0, 0}, R(c), 1, c.col(0) * 0.22);
      cv.ring(LIVE, {0, 0}, R(c) * ratio_->v, 1, c.col(0) * 0.22);
      if (third_->on()) cv.ring(LIVE, {0, 0}, R(c) * ratio_->v * 0.55, 1, c.col(0) * 0.22);
    }
    V2 A = posA(c, s_), B = posB(c, s_);
    cv.line(LIVE, A, B, 1, WHITE * 0.5);
    cv.disk(LIVE, A, 0.022, mix(c.col(1), WHITE, flashA_ * 0.6));
    cv.disk(LIVE, B, 0.026, mix(c.col(2), WHITE, flashB_ * 0.6));
    cv.glow(A, 0.08, c.col(1), 0.3 + 0.5 * flashA_);
    cv.glow(B, 0.09, c.col(2), 0.3 + 0.5 * flashB_);
    if (third_->on()) cv.disk(LIVE, posC(c, s_), 0.018, c.col(3));
    cv.disk(LIVE, {0, 0}, 0.03, mix(WHITE, c.col(1), 0.3));
  }

  void overlay(Ctx&, Overlay& o) override {
    o.row(-1, {{std::to_string(a_) + " : " + std::to_string(b_), 0x5ef1ff}});
  }
};
}  // namespace

std::unique_ptr<Scene> makeResonance() { return std::make_unique<Resonance>(); }
