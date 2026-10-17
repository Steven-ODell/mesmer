// Concentric spinning rings with gaps. Slip through a gap and the ring
// shatters. Clear them all and it starts over.
#include "../physics.hpp"
#include "../scene.hpp"

namespace {
class Escape : public Scene {
  struct Ring {
    Shape s;
    bool alive = true;
    double flash = 0, phase = 0;
    Rgb col;
  };
  struct Ball {
    V2 p, v, prev;
    double r, cool = 0;
    int id;
  };
  std::vector<Ring> rings_;
  std::vector<Ball> balls_;
  Particles parts_;
  size_t inner_ = 0;
  double done_ = -1;

  Param *rings_p, *gap_, *spacing_, *first_, *spin_, *twist_, *alt_, *sides_, *nballs_, *size_, *grav_, *bounce_,
      *boost_, *align_;

 public:
  Escape() {
    id = "escape";
    title = "Escape rings";
    blurb = "Rings spin with gaps. Slip through one and it shatters. Ascends in pitch.";
    rings_p = &addI("rings", "Rings", 3, 40, 14);
    rings_p->resets = true;
    rings_p->rlo = 6;
    rings_p->rhi = 24;
    gap_ = &addF("gap", "Gap", 10, 120, 42, 1, 0);
    gap_->fmt = [](double v) { return std::to_string((int)v) + "°"; };
    gap_->rlo = 25;
    gap_->rhi = 70;
    spacing_ = &addF("spacing", "Spacing", 0.03, 0.12, 0.055, 0.005, 3);
    spacing_->resets = true;
    first_ = &addF("inner", "Inner ring", 0.1, 0.5, 0.18, 0.01);
    first_->resets = true;
    spin_ = &addF("spin", "Spin", 0, 3, 0.8, 0.05);
    spin_->rlo = 0.3;
    spin_->rhi = 1.6;
    twist_ = &addF("twist", "Spin per ring", -0.2, 0.2, 0.04, 0.01);
    alt_ = &addB("alternate", "Alternate", true);
    sides_ = &addI("sides", "Ring sides", 2, 12, 2);
    sides_->fmt = [](double v) { return v < 2.5 ? std::string("circle") : std::to_string((int)v); };
    nballs_ = &addI("balls", "Balls", 1, 6, 1);
    nballs_->resets = true;
    nballs_->rhi = 3;
    size_ = &addF("size", "Ball size", 0.01, 0.06, 0.022, 0.002, 3);
    size_->resets = true;
    grav_ = &addF("gravity", "Gravity", 0, 2, 0.6, 0.05);
    bounce_ = &addF("bounce", "Bounce", 0.85, 1.05, 1.0, 0.01);
    bounce_->rnd = false;
    boost_ = &addF("boost", "Escape boost", 0, 0.3, 0.04, 0.01);
    align_ = &addE("align", "Gap layout", {"random", "spiral", "aligned"}, 0);
    align_->resets = true;
    finish(0.8, "glass", "pentatonic", 4);
  }

  void resized(Ctx& c) override { reset(c); }

  void reset(Ctx& c) override {
    rings_.clear();
    balls_.clear();
    parts_.clear();
    parts_.gravity = 0.8;
    parts_.drag = 1.2;
    inner_ = 0;
    done_ = -1;
    // On small terminals rings closer than ~4 pixels blur into a disk, so
    // widen the spacing and drop the rings that would land far off screen.
    double sp = std::max(spacing_->v, 4.0 / c.ppu);
    int n = rings_p->i();
    while (n > 3 && first_->v + (n - 1) * sp > std::max(c.hw, c.hh) * 1.1) n--;
    for (int k = 0; k < n; k++) {
      Ring r;
      r.s.R = first_->v + k * sp;
      r.col = c.grad(0.9 * k / std::max(1, n - 1));
      switch (align_->i()) {
        case 0: r.phase = c.rng.uni(0, TAU); break;
        case 1: r.phase = k * 0.45; break;
        default: r.phase = PI / 2; break;
      }
      rings_.push_back(r);
    }
    int nb = nballs_->i();
    for (int i = 0; i < nb; i++) {
      Ball b;
      b.p = b.prev = nb == 1 ? V2{0, 0} : c.rng.inDisk(first_->v * 0.4);
      b.v = c.rng.dir() * 1.3;
      b.r = std::min(size_->v, first_->v * 0.4);
      b.id = i;
      balls_.push_back(b);
    }
  }

  void shatter(Ctx& c, size_t k) {
    Ring& r = rings_[k];
    r.alive = false;
    auto pts = r.s.outline(c.ppu);
    size_t want = std::min<size_t>(500, 120 + k * 12);
    for (size_t i = 0; i < want; i++) {
      size_t a = c.rng.irange(0, (int)pts.size() - 2);
      V2 p = mix2(pts[a], pts[a + 1], c.rng.uni());
      V2 out = norm(p - r.s.c);
      parts_.emit(p, out * c.rng.uni(0.2, 1.4) + c.rng.dir() * 0.3, mix(r.col, WHITE, c.rng.uni(0, 0.4)),
                  c.rng.uni(0.6, 1.8));
    }
    int d = (int)k;
    c.note(d, 0.9, 0);
    c.note(d + 2, 0.7, -0.5);
    c.note(d + 4, 0.7, 0.5);
  }

  static V2 mix2(V2 a, V2 b, double t) { return a + (b - a) * t; }

  void step(Ctx& c, double dt) override {
    int n = (int)rings_.size();
    for (int k = 0; k < n; k++) {
      Ring& r = rings_[k];
      double dir = (alt_->on() && (k & 1)) ? -1 : 1;
      r.s.omega = spin_->v * (1 + twist_->v * k) * dir;
      r.phase += r.s.omega * dt;
      r.s.rot = r.phase;
      r.s.gapAt = 0;
      r.s.gapHalf = gap_->v * PI / 360;
      r.s.sides = sides_->i() < 3 ? 0 : sides_->i();
      r.flash *= std::exp(-dt * 6);
    }
    for (auto& b : balls_) {
      b.v.y += grav_->v * dt;
      b.p += b.v * dt;
      b.cool -= dt;
      for (size_t k = inner_; k < std::min(rings_.size(), inner_ + 2); k++) {
        Ring& r = rings_[k];
        if (!r.alive) continue;
        if (k == inner_ || !escaped(r.s, b.p, 0)) {
          Hit h = collideInside(r.s, b.p, b.v, b.r, bounce_->v);
          if (h.hit && h.impulse > 0.2) {
            r.flash = 1;
            if (b.cool <= 0) {
              c.note((int)k, std::clamp(h.impulse / 3, 0.25, 0.9), b.p.x);
              b.cool = 0.06;
            }
          }
        }
      }
      if (inner_ < rings_.size() && escaped(rings_[inner_].s, b.p, b.r * 0.2)) {
        shatter(c, inner_);
        inner_++;
        b.v *= 1 + boost_->v;
        if (inner_ >= rings_.size()) done_ = 3.5;
      }
      double sp = len(b.v);
      if (sp > 5) b.v *= 5 / sp;
      if (inner_ >= rings_.size()) {
        // Free ball bounces off the screen edges until the restart.
        double ex = c.hw - b.r, ey = c.hh - b.r;
        if (std::fabs(b.p.x) > ex) { b.p.x = std::copysign(ex, b.p.x); b.v.x = -b.v.x; }
        if (std::fabs(b.p.y) > ey) { b.p.y = std::copysign(ey, b.p.y); b.v.y = -b.v.y; }
      }
    }
    parts_.step(dt);
    if (done_ > 0) {
      done_ -= dt;
      if (done_ <= 0) reset(c);
    }
  }

  void draw(Ctx& c, Canvas& cv) override {
    for (size_t k = inner_; k < rings_.size(); k++) {
      Ring& r = rings_[k];
      if (!r.alive) continue;
      auto pts = r.s.outline(c.ppu);
      double a = 0.75 + 0.25 * r.flash;
      // Tightly packed rings (small terminals) need hairlines to stay apart.
      double px = spacing_->v * c.ppu < 5 ? 0.8 : 1.3;
      cv.polyline(LIVE, pts, r.s.gapHalf <= 0, px + r.flash, mix(r.col * 0.8, WHITE, r.flash * 0.5), a);
    }
    for (auto& b : balls_) {
      Rgb col = mix(c.col(b.id + 2), WHITE, 0.5);
      cv.capsule(TRAIL, b.prev, b.p, b.r * 0.8, col * 0.9);
      cv.disk(LIVE, b.p, b.r, col);
      cv.glow(b.p, b.r * 3, col, 0.25);
      b.prev = b.p;
    }
    parts_.draw(cv);
  }

  void overlay(Ctx&, Overlay& o) override {
    size_t left = rings_.size() - std::min(inner_, rings_.size());
    o.row(-1, {{std::to_string(left), 0x5ef1ff}, {" / " + std::to_string(rings_.size()) + " rings", 0x9d8cc0}});
  }

  void click(Ctx& c, V2 w) override {
    // Pull the balls toward the click.
    for (auto& b : balls_) b.v += norm(w - b.p) * 1.5;
    (void)c;
  }
};
}  // namespace

std::unique_ptr<Scene> makeEscape() { return std::make_unique<Escape>(); }
