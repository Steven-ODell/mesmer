// Accretion disk around one to three black holes. Particles spiral in, get
// swallowed with a chime and a jet, and the hole grows.
#include "../physics.hpp"
#include "../scene.hpp"

namespace {
class BlackHole : public Scene {
  struct P {
    V2 p, v, prev;
    float u = 0;
  };
  struct Hole {
    V2 p;
    double m, flash = 0;
  };
  std::vector<P> ps_;
  std::vector<Hole> holes_;
  Particles jets_;
  double ang_ = 0, budget_ = 0, rmin_ = 0.2, rmax_ = 1;
  long eaten_ = 0;
  Param *mass_, *count_, *drag_, *nholes_, *orbit_, *jets_p, *grow_, *color_, *refill_, *spin_;

  double rh(const Hole& h) const { return 0.025 + 0.03 * h.m; }
  double totalMass() const {
    double m = 0;
    for (auto& h : holes_) m += h.m;
    return m;
  }

  void spawn(Ctx& c, P& q, bool outer) {
    double r = outer ? rmax_ * c.rng.uni(0.85, 1.0) : std::sqrt(c.rng.uni(rmin_ * rmin_, rmax_ * rmax_));
    double a = c.rng.uni(0, TAU);
    q.p = q.prev = polar(r, a);
    double vc = std::sqrt(totalMass() / r) * spin_->v;
    q.v = perp(norm(q.p)) * (vc * c.rng.uni(0.92, 1.04)) + norm(q.p) * c.rng.uni(-0.05, 0.05);
    q.u = (float)((r - rmin_) / (rmax_ - rmin_));
  }

  void placeHoles() {
    int n = (int)holes_.size();
    if (n == 1) {
      holes_[0].p = {0, 0};
      return;
    }
    double d = orbit_->v;
    for (int k = 0; k < n; k++) holes_[k].p = polar(d * 0.5, ang_ + TAU * k / n);
  }

 public:
  BlackHole() {
    id = "blackhole";
    title = "Black hole";
    blurb = "An accretion disk spirals in. Every swallow chimes, fires a jet and feeds the hole.";
    mass_ = &addF("mass", "Mass", 0.2, 3, 1, 0.05);
    mass_->resets = true;
    count_ = &addI("particles", "Particles", 100, 4000, 1000);
    count_->resets = true;
    count_->rlo = 600;
    count_->rhi = 2500;
    drag_ = &addF("drag", "Inspiral", 0, 0.5, 0.06, 0.01);
    drag_->rlo = 0.02;
    drag_->rhi = 0.2;
    spin_ = &addF("spin", "Disk speed", 0.5, 1.3, 1.0, 0.01);
    spin_->resets = true;
    spin_->rlo = 0.85;
    spin_->rhi = 1.05;
    nholes_ = &addI("holes", "Holes", 1, 3, 1);
    nholes_->resets = true;
    orbit_ = &addF("orbit", "Binary orbit", 0.1, 0.8, 0.35, 0.01);
    jets_p = &addB("jets", "Jets", true);
    grow_ = &addB("grow", "Hole grows", true);
    refill_ = &addB("refill", "Refill disk", true);
    color_ = &addE("color", "Color by", {"radius", "speed", "palette"}, 0);
    finish(0.82, "glass", "hirajoshi", 5);
  }

  void reset(Ctx& c) override {
    holes_.clear();
    jets_.clear();
    jets_.drag = 0.6;
    int nh = nholes_->i();
    for (int k = 0; k < nh; k++) holes_.push_back({{0, 0}, mass_->v / nh});
    ang_ = 0;
    placeHoles();
    rmin_ = nh == 1 ? 0.12 + rh(holes_[0]) * 2 : orbit_->v * 0.9 + 0.1;
    rmax_ = std::max(rmin_ + 0.3, std::max(c.hw, c.hh) * 1.05);
    ps_.assign(count_->i(), {});
    for (auto& q : ps_) spawn(c, q, false);
    eaten_ = 0;
    budget_ = 0;
  }

  void step(Ctx& c, double dt) override {
    int nh = (int)holes_.size();
    if (nh > 1) {
      double d = orbit_->v;
      ang_ += std::sqrt(totalMass() / (d * d * d)) * dt * 0.7;
    }
    placeHoles();
    budget_ = std::min(3.0, budget_ + dt * 10);
    double keep = std::exp(-drag_->v * dt);
    double far = std::max(c.hw, c.hh) * 4;
    for (auto& q : ps_) {
      // Substep near the holes so close passes stay stable.
      double dmin = 1e9;
      for (auto& h : holes_) dmin = std::min(dmin, len(q.p - h.p));
      int sub = dmin < 0.3 ? 4 : 1;
      double h_dt = dt / sub;
      bool eaten = false;
      for (int s = 0; s < sub && !eaten; s++) {
        V2 a{0, 0};
        for (auto& h : holes_) {
          V2 d = h.p - q.p;
          double r2 = len2(d) + 0.0004;
          a += d * (h.m / (r2 * std::sqrt(r2)));
        }
        q.v += a * h_dt;
        q.p += q.v * h_dt;
        for (auto& h : holes_)
          if (len(q.p - h.p) < rh(h)) {
            eat(c, q, h);
            eaten = true;
            break;
          }
      }
      q.v *= keep;
      if (!eaten && len(q.p) > far) spawn(c, q, true);
    }
    for (auto& h : holes_) h.flash *= std::exp(-dt * 4);
    jets_.step(dt);
  }

  void eat(Ctx& c, P& q, Hole& h) {
    eaten_++;
    h.flash = std::min(1.0, h.flash + 0.35);
    if (grow_->on()) h.m = std::min(h.m + 0.0006, mass_->v * 4);
    if (budget_ >= 1) {
      budget_ -= 1;
      c.note((int)(q.u * 9), 0.35 + 0.4 * c.rng.uni(), h.p.x);
    }
    if (jets_p->on()) {
      for (int s = -1; s <= 1; s += 2)
        for (int k = 0; k < 3; k++) {
          V2 v{c.rng.uni(-0.15, 0.15), s * c.rng.uni(1.8, 3.2)};
          jets_.emit(h.p + V2{0, s * rh(h)}, v, mix(c.col(2), WHITE, c.rng.uni(0.2, 0.7)), c.rng.uni(0.4, 0.9));
        }
    }
    if (refill_->on()) spawn(c, q, true);
    else q.p = q.prev = {1e6, 1e6};
  }

  void draw(Ctx& c, Canvas& cv) override {
    double vref = std::sqrt(totalMass() / 0.25);
    int mode = color_->i();
    for (auto& q : ps_) {
      if (q.p.x > 1e5) continue;
      Rgb col;
      if (mode == 1) {
        double s = std::min(1.0, len(q.v) / vref);
        col = mix(c.col(0) * 0.8, mix(c.col(1), WHITE, 0.4), s);
      } else if (mode == 0) {
        col = c.grad(q.u * 0.85);
      } else {
        col = c.col((int)(q.u * 6));
      }
      cv.line(TRAIL, q.prev, q.p, 1, col * 0.7);
      cv.dot(LIVE, q.p, col);
      q.prev = q.p;
    }
    jets_.draw(cv);
    for (auto& h : holes_) {
      double r = rh(h);
      cv.glow(h.p, r * 5, c.col(1), 0.18 + 0.4 * h.flash);
      cv.ring(LIVE, h.p, r * 1.5, 1.2, mix(WHITE, c.col(2), 0.4), 0.7 + 0.3 * h.flash);
      cv.occlude(h.p, r);
    }
  }

  void overlay(Ctx&, Overlay& o) override {
    o.row(-1, {{std::to_string(eaten_), 0xff5ea0}, {" swallowed", 0x9d8cc0}});
  }

  void click(Ctx& c, V2 w) override {
    // Drop a clump of gas at the click, moving on a rough orbit.
    double r = std::max(0.1, len(w));
    double vc = std::sqrt(totalMass() / r);
    for (int i = 0; i < 80 && !ps_.empty(); i++) {
      P& q = ps_[c.rng.irange(0, (int)ps_.size() - 1)];
      q.p = q.prev = w + c.rng.inDisk(0.05);
      q.v = perp(norm(w)) * vc * c.rng.uni(0.8, 1.0);
      q.u = (float)c.rng.uni();
    }
  }
};
}  // namespace

std::unique_ptr<Scene> makeBlackHole() { return std::make_unique<BlackHole>(); }
