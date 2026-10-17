// Light rays bouncing inside a mirrored polygon, leaving star patterns.
// Each wall is a note.
#include "../physics.hpp"
#include "../scene.hpp"

namespace {
class Mirror : public Scene {
  struct Ray {
    V2 p, v, prev;
    std::vector<V2> path;
    int id;
  };
  Shape shape_;
  std::vector<Ray> rays_;
  double flash_[24] = {};
  Param *sides_, *nrays_, *speed_, *spin_, *spread_, *grav_, *width_, *size_;

 public:
  Mirror() {
    id = "mirror";
    title = "Mirror";
    blurb = "Light rays in a mirrored shape. Long trails draw stars; every wall rings.";
    sides_ = &addI("sides", "Sides", 2, 12, 5);
    sides_->fmt = [](double v) { return v < 2.5 ? std::string("circle") : std::to_string((int)v); };
    nrays_ = &addI("rays", "Rays", 1, 8, 3);
    nrays_->resets = true;
    nrays_->rhi = 5;
    speed_ = &addF("speed", "Speed", 0.3, 6, 2.2, 0.1, 1);
    speed_->rhi = 3.5;
    spin_ = &addF("spin", "Spin", -0.6, 0.6, 0.06, 0.01);
    spin_->rlo = -0.15;
    spin_->rhi = 0.15;
    spread_ = &addF("spread", "Ray spread", 0, 0.3, 0.03, 0.005, 3);
    spread_->resets = true;
    grav_ = &addF("gravity", "Gravity", 0, 2, 0, 0.05);
    grav_->rhi = 0.5;
    width_ = &addF("width", "Line width", 1, 3, 1, 0.5, 1);
    width_->rnd = false;
    size_ = &addF("shape", "Shape size", 0.5, 1, 0.93, 0.01);
    size_->rnd = false;
    finish(0.985, "glass", "lydian", 5);
  }

  void reset(Ctx& c) override {
    rays_.clear();
    shape_.rot = -PI / 2;
    double base = c.rng.uni(0, TAU);
    V2 start = c.rng.inDisk(0.2);
    for (int i = 0; i < nrays_->i(); i++) {
      Ray r;
      r.p = r.prev = start;
      r.v = polar(speed_->v, base + i * spread_->v);
      r.id = i;
      rays_.push_back(r);
    }
  }

  void step(Ctx& c, double dt) override {
    shape_.R = size_->v * c.fit();
    shape_.sides = sides_->i() < 3 ? 0 : sides_->i();
    shape_.rot += spin_->v * dt;
    shape_.omega = spin_->v;
    const int sub = 4;
    for (auto& r : rays_) {
      for (int s = 0; s < sub; s++) {
        r.v.y += grav_->v * dt / sub;
        r.p += r.v * (dt / sub);
        Hit h = collideInside(shape_, r.p, r.v, 0.0, 1.0, false);
        if (h.hit) {
          r.path.push_back(r.p);
          int fi = shape_.circle() ? std::min(23, (int)(h.angle / TAU * 24)) : h.side;
          flash_[fi] = 1;
          c.note(shape_.circle() ? fi / 2 : h.side, 0.4, r.p.x);
        }
      }
      if (grav_->v < 0.01) r.v = norm(r.v) * speed_->v;
      if (escaped(shape_, r.p, 0.02)) {
        r.p = r.prev = {0, 0};
        r.path.clear();
      }
    }
    for (auto& f : flash_) f *= std::exp(-dt * 4);
  }

  void draw(Ctx& c, Canvas& cv) override {
    Rgb base = c.col(0) * 0.4;
    if (shape_.circle()) {
      cv.ring(LIVE, shape_.c, shape_.R, 1, base);
      for (int i = 0; i < 24; i++)
        if (flash_[i] > 0.03) {
          double a0 = shape_.rot + TAU * i / 24;
          cv.arc(LIVE, shape_.c, shape_.R, a0, a0 + TAU / 24, 1.5, mix(base, WHITE, flash_[i]));
        }
    } else {
      for (int i = 0; i < shape_.sides; i++)
        cv.line(LIVE, shape_.vertex(i), shape_.vertex(i + 1), 1 + flash_[i], mix(base, WHITE, flash_[i] * 0.8));
    }
    for (auto& r : rays_) {
      Rgb col = c.col(r.id * 2 + 1);
      V2 a = r.prev;
      for (V2 q : r.path) {
        cv.line(TRAIL, a, q, width_->v, col);
        a = q;
      }
      cv.line(TRAIL, a, r.p, width_->v, col);
      cv.glow(r.p, 0.04, col, 0.6);
      cv.disk(LIVE, r.p, 0.008, WHITE);
      r.path.clear();
      r.prev = r.p;
    }
  }
};
}  // namespace

std::unique_ptr<Scene> makeMirror() { return std::make_unique<Mirror>(); }
