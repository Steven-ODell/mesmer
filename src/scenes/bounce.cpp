// Balls bouncing inside a spinning polygon. Optional grow-on-hit and
// split-on-hit modes, the two classic shorts formats.
#include "../physics.hpp"
#include "../scene.hpp"

namespace {
class Bounce : public Scene {
  struct Ball {
    V2 p, v, prev;
    double r = 0.05, cool = 0;
    int id = 0;
  };
  std::vector<Ball> balls_;
  Shape shape_;
  Particles parts_;
  double flash_[24] = {};
  Rgb flashCol_[24];
  int climb_ = 0, climbDir_ = 1, nextId_ = 0;
  double popWait_ = 0;

  Param *sides_, *spin_, *count_, *size_, *grav_, *bounce_, *shapeR_, *grow_, *growth_, *split_, *max_, *collide_,
      *notes_, *speed_;

 public:
  Bounce() {
    id = "bounce";
    title = "Bounce";
    blurb = "Balls in a spinning shape. Every wall plays a note. Try grow or split.";
    sides_ = &addI("sides", "Sides", 2, 16, 6);
    sides_->fmt = [](double v) { return v < 2.5 ? std::string("circle") : std::to_string((int)v); };
    spin_ = &addF("spin", "Spin", -3, 3, 0.5, 0.05);
    spin_->rlo = -1.5;
    spin_->rhi = 1.5;
    count_ = &addI("balls", "Balls", 1, 16, 1);
    count_->resets = true;
    count_->rlo = 1;
    count_->rhi = 5;
    size_ = &addF("size", "Ball size", 0.02, 0.3, 0.06, 0.005, 3);
    size_->resets = true;
    size_->rhi = 0.12;
    size_->rlo = 0.03;
    grav_ = &addF("gravity", "Gravity", 0, 4, 1.5, 0.05);
    grav_->rhi = 2.5;
    bounce_ = &addF("bounce", "Bounce", 0.6, 1.1, 1.0, 0.01);
    bounce_->rlo = 0.95;
    bounce_->rhi = 1.03;
    speed_ = &addF("speed", "Launch speed", 0, 4, 2.2, 0.1);
    speed_->resets = true;
    shapeR_ = &addF("shape", "Shape size", 0.4, 1.0, 0.92, 0.01);
    shapeR_->rnd = false;
    grow_ = &addB("grow", "Grow on hit", false);
    growth_ = &addF("growth", "Growth", 0.001, 0.03, 0.006, 0.001, 3);
    split_ = &addB("split", "Split on hit", false);
    max_ = &addI("max", "Max balls", 4, 400, 80);
    max_->rnd = false;
    collide_ = &addB("collide", "Ball collide", true);
    notes_ = &addE("notes", "Notes", {"side", "climb", "ball", "height"}, 0);
    finish(0.86, "kalimba", "pentatonic", 4);
  }

  void spawn(Ctx& c, V2 at, V2 vel) {
    Ball b;
    b.p = b.prev = at;
    b.v = vel;
    b.r = size_->v;
    b.id = nextId_++;
    balls_.push_back(b);
    (void)c;
  }

  void reset(Ctx& c) override {
    balls_.clear();
    parts_.clear();
    parts_.gravity = 1.2;
    nextId_ = 0;
    climb_ = 0;
    popWait_ = 0;
    for (auto& f : flash_) f = 0;
    shape_.rot = 0;
    int n = count_->i();
    for (int i = 0; i < n; i++) {
      V2 at = n == 1 ? V2{0, -0.2} : c.rng.inDisk(0.3);
      spawn(c, at, c.rng.dir() * speed_->v);
    }
  }

  int degreeFor(const Ball& b, const Hit& h) {
    switch (notes_->i()) {
      case 0: return h.side;
      case 1: {
        int d = climb_;
        climb_ += climbDir_;
        if (climb_ >= 14 || climb_ <= 0) climbDir_ = -climbDir_;
        return d;
      }
      case 2: return b.id % 10;
      default: return (int)std::lround((1 - (b.p.y + shape_.R) / (2 * shape_.R)) * 12);
    }
  }

  void pop(Ctx& c, Ball& b) {
    parts_.burst(c.rng, b.p, 160, 2.5, c.col(b.id), 1.4);
    for (int k = 0; k < 3; k++) c.note(k * 2, 0.9, b.p.x);
    b.r = size_->v;
  }

  void step(Ctx& c, double dt) override {
    shape_.R = shapeR_->v;
    shape_.sides = sides_->i() < 3 ? 0 : sides_->i();
    shape_.omega = spin_->v;
    shape_.rot += spin_->v * dt;
    double g = grav_->v, e = bounce_->v;
    std::vector<Ball> born;
    for (auto& b : balls_) {
      b.v.y += g * dt;
      b.p += b.v * dt;
      b.cool -= dt;
      Hit h = collideInside(shape_, b.p, b.v, b.r, e);
      if (h.hit && h.impulse > 0.25) {
        int fi = shape_.circle() ? std::min(23, (int)(h.angle / TAU * 24)) : h.side;
        flash_[fi] = 1;
        flashCol_[fi] = c.col(b.id);
        if (b.cool <= 0) {
          c.note(degreeFor(b, h), std::clamp(h.impulse / 4, 0.2, 1.0), b.p.x);
          b.cool = 0.05;
        }
        if (grow_->on()) b.r += growth_->v;
        if (split_->on() && (int)(balls_.size() + born.size()) < max_->i()) {
          Ball nb = b;
          nb.id = nextId_++;
          nb.v = rot(b.v, 0.35);
          b.v = rot(b.v, -0.35);
          nb.p -= h.normal * 0.002;
          born.push_back(nb);
        }
      }
      double sp = len(b.v);
      if (sp > 7) b.v *= 7 / sp;
      double limit = shape_.inradius() * 0.92;
      if (b.r > limit) pop(c, b);
    }
    for (auto& nb : born) balls_.push_back(nb);
    if (collide_->on()) {
      for (size_t i = 0; i < balls_.size(); i++)
        for (size_t j = i + 1; j < balls_.size(); j++) {
          Ball &a = balls_[i], &b = balls_[j];
          double imp = collideBalls(a.p, a.v, a.r, a.r * a.r, b.p, b.v, b.r, b.r * b.r, 0.98);
          if (imp > 0.6 && a.cool <= 0 && balls_.size() < 24) {
            c.note(5 + a.id % 5, std::min(1.0, imp / 6), a.p.x);
            a.cool = 0.08;
          }
        }
    }
    for (auto& f : flash_) f *= std::exp(-dt * 5);
    parts_.step(dt);
  }

  void draw(Ctx& c, Canvas& cv) override {
    Rgb base = c.col(0) * 0.55;
    if (shape_.circle()) {
      cv.ring(LIVE, shape_.c, shape_.R, 1.4, base);
      for (int i = 0; i < 24; i++)
        if (flash_[i] > 0.02) {
          double a0 = shape_.rot + TAU * i / 24, a1 = a0 + TAU / 24;
          cv.arc(LIVE, shape_.c, shape_.R, a0, a1, 2, mix(base, flashCol_[i], flash_[i]), 1);
          cv.glow(shape_.c + polar(shape_.R, (a0 + a1) / 2), 0.08, flashCol_[i], flash_[i] * 0.5);
        }
    } else {
      for (int i = 0; i < shape_.sides; i++) {
        V2 a = shape_.vertex(i), b = shape_.vertex(i + 1);
        double f = flash_[i];
        cv.line(LIVE, a, b, 1.4 + f, mix(base, flashCol_[i], f));
        if (f > 0.05) cv.glow((a + b) * 0.5, 0.12, flashCol_[i], f * 0.45);
      }
    }
    for (auto& b : balls_) {
      Rgb col = c.col(b.id);
      cv.capsule(TRAIL, b.prev, b.p, b.r * 0.85, col * 0.8);
      cv.disk(LIVE, b.p, b.r, col);
      cv.disk(LIVE, b.p - V2{b.r * 0.3, b.r * 0.3}, b.r * 0.35, mix(col, WHITE, 0.6), 0.8);
      b.prev = b.p;
    }
    parts_.draw(cv);
  }

  void overlay(Ctx&, Overlay& o) override {
    if (balls_.size() > 1 || split_->on())
      o.row(-1, {{std::to_string(balls_.size()) + " balls", 0x9d8cc0}});
  }

  void click(Ctx& c, V2 w) override {
    if ((int)balls_.size() < max_->i()) spawn(c, w, c.rng.dir() * speed_->v);
  }
};
}  // namespace

std::unique_ptr<Scene> makeBounce() { return std::make_unique<Bounce>(); }
