// Pendulum wave: pendulum i swings (base + i) times per cycle, so the row
// drifts through snakes, braids and chaos before snapping back into a line.
#include "../scene.hpp"

namespace {
class Pendulums : public Scene {
  double T_ = 0;
  std::vector<long> last_;
  std::vector<double> flash_;
  std::vector<V2> prev_;
  Param *count_, *cycle_, *base_, *amp_, *view_, *trig_, *bob_, *snake_;

  int n() const { return count_->i(); }
  double phase(int i) const { return (base_->i() + i) * T_ / cycle_->v; }
  long hitIndex(int i) const {
    double ph = phase(i);
    return trig_->i() == 0 ? (long)std::floor(2 * ph + 0.5) : (long)std::floor(2 * ph);
  }
  V2 pivot(const Ctx& c) const { return {0, -c.hh * 0.92}; }
  double maxLen(const Ctx& c) const { return c.hh * 1.8; }
  double length(const Ctx& c, int i) const {
    double r = (double)base_->i() / (base_->i() + i);
    return maxLen(c) * r * r;
  }
  V2 bob(const Ctx& c, int i) const {
    double s = std::cos(TAU * phase(i));
    if (view_->i() == 0) {
      double y = -c.hh * 0.85 + 1.7 * c.hh * i / std::max(1, n() - 1);
      return {s * amp_->v * c.hw * 0.88, y};
    }
    double th = s * amp_->v * 0.75;
    return pivot(c) + V2{std::sin(th), std::cos(th)} * length(c, i);
  }

 public:
  Pendulums() {
    id = "pendulums";
    title = "Pendulum wave";
    blurb = "Each pendulum swings once more per cycle than the last. Snakes, braids, then back in line.";
    count_ = &addI("count", "Pendulums", 6, 40, 18);
    count_->resets = true;
    count_->rlo = 10;
    count_->rhi = 30;
    cycle_ = &addF("cycle", "Cycle", 15, 240, 60, 5, 0);
    cycle_->fmt = [](double v) { return std::to_string((int)v) + "s"; };
    cycle_->resets = true;
    base_ = &addI("base", "Base swings", 6, 60, 30);
    base_->resets = true;
    base_->rlo = 15;
    base_->rhi = 45;
    amp_ = &addF("amp", "Amplitude", 0.2, 1.0, 0.85, 0.05);
    view_ = &addE("view", "View", {"top", "side"}, 0);
    trig_ = &addE("trigger", "Chime at", {"center", "edges"}, 0);
    bob_ = &addF("bob", "Bob size", 0.01, 0.06, 0.028, 0.002, 3);
    snake_ = &addB("snake", "Snake line", true);
    finish(0.7, "marimba", "minor penta", 4);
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
    for (int i = 0; i < n(); i++) {
      long k = hitIndex(i);
      if (k != last_[i]) {
        last_[i] = k;
        flash_[i] = 1;
        c.note(i, 0.3, bob(c, i).x);
      }
      flash_[i] *= std::exp(-dt * 3);
    }
  }

  void draw(Ctx& c, Canvas& cv) override {
    if ((int)prev_.size() != n()) {
      prev_.resize(n());
      for (int i = 0; i < n(); i++) prev_[i] = bob(c, i);
    }
    bool top = view_->i() == 0;
    if (top) {
      cv.line(LIVE, {0, -c.hh * 0.95}, {0, c.hh * 0.95}, 1, c.col(0) * 0.25);
    } else {
      cv.line(LIVE, pivot(c) - V2{0.1, 0}, pivot(c) + V2{0.1, 0}, 2, c.col(0) * 0.7);
    }
    std::vector<V2> pts;
    for (int i = 0; i < n(); i++) {
      Rgb col = c.grad(0.85 * i / std::max(1, n() - 1));
      V2 p = bob(c, i);
      pts.push_back(p);
      double f = flash_[i];
      if (top) {
        double y = p.y, w = amp_->v * c.hw * 0.88;
        cv.line(LIVE, {-w, y}, {w, y}, 1, col * 0.12);
      } else {
        cv.line(LIVE, pivot(c), p, 1, col * 0.25);
      }
      cv.capsule(TRAIL, prev_[i], p, bob_->v * 0.6, col * 0.7);
      cv.disk(LIVE, p, bob_->v, mix(col, WHITE, 0.25 + 0.5 * f));
      if (f > 0.05) cv.glow(p, bob_->v * 4, col, f * 0.5);
      prev_[i] = p;
    }
    if (snake_->on()) cv.polyline(LIVE, pts, false, 1, c.col(2) * 0.45);
  }
};
}  // namespace

std::unique_ptr<Scene> makePendulums() { return std::make_unique<Pendulums>(); }
