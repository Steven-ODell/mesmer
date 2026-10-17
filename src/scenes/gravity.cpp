// N-body planets. When two touch they merge (or bounce), and the merger
// sings lower the heavier it gets. Runs until one body is left.
#include "../physics.hpp"
#include "../scene.hpp"

namespace {
class Gravity : public Scene {
  struct Body {
    V2 p, v, prev;
    double m, r;
    Rgb c;
    double flash = 0;
    bool alive = true, star = false;
  };
  struct Shock {
    V2 p;
    double t;
    Rgb c;
  };
  std::vector<Body> bs_;
  std::vector<Shock> shocks_;
  Particles parts_;
  double m0_ = 1, T_ = 0, end_ = -1;
  Param *count_, *G_, *spin_, *star_, *merge_, *radius_, *size_, *jitter_;

  double radiusFor(double m) const { return size_->v * 0.018 * std::cbrt(m / m0_); }

 public:
  Gravity() {
    id = "gravity";
    title = "Gravity";
    blurb = "Planets pull on each other and merge on contact. Heavier mergers ring lower.";
    count_ = &addI("bodies", "Bodies", 10, 300, 80);
    count_->resets = true;
    count_->rlo = 40;
    count_->rhi = 200;
    G_ = &addF("G", "Gravity", 0.2, 3, 1, 0.05);
    spin_ = &addF("spin", "Spin", 0, 1.4, 1.0, 0.05);
    spin_->resets = true;
    spin_->rlo = 0.6;
    spin_->rhi = 1.1;
    jitter_ = &addF("jitter", "Orbit jitter", 0, 0.3, 0.015, 0.005, 3);
    jitter_->resets = true;
    star_ = &addB("star", "Central star", true);
    star_->resets = true;
    merge_ = &addE("contact", "On contact", {"merge", "bounce", "pass"}, 0);
    radius_ = &addF("radius", "Disk radius", 0.3, 1.0, 0.8, 0.05);
    radius_->resets = true;
    size_ = &addF("size", "Body size", 0.5, 3, 0.8, 0.1);
    finish(0.9, "bell", "minor penta", 4);
  }

  void reset(Ctx& c) override {
    bs_.clear();
    shocks_.clear();
    parts_.clear();
    parts_.drag = 1.5;
    T_ = 0;
    end_ = -1;
    int n = count_->i();
    double Rd = radius_->v * c.fit();
    double total = 0;
    std::vector<double> ms(n);
    for (auto& m : ms) total += (m = std::exp(c.rng.uni(std::log(0.3), std::log(3.0))));
    // With a star the planets are a light disk around it; without one they
    // are the whole system.
    double disk = star_->on() ? 0.05 : 1.0;
    for (auto& m : ms) m *= disk / total;
    m0_ = disk / n;
    double starM = star_->on() ? 1.0 : 0;
    if (star_->on()) {
      Body s;
      s.p = s.prev = {0, 0};
      s.m = starM;
      s.star = true;
      s.r = 0.045;
      s.c = mix(WHITE, c.col(1), 0.25);
      bs_.push_back(s);
    }
    for (int i = 0; i < n; i++) {
      Body b;
      double r = Rd * std::sqrt(c.rng.uni(0.03, 1.0));
      b.p = b.prev = polar(r, c.rng.uni(0, TAU));
      b.m = ms[i];
      b.r = radiusFor(b.m);
      b.c = c.col(i);
      bs_.push_back(b);
    }
    // Circular-ish velocities from the mass inside each radius.
    size_t first = star_->on() ? 1 : 0;
    for (size_t i = first; i < bs_.size(); i++) {
      Body& b = bs_[i];
      double r = len(b.p);
      if (r < 1e-6) continue;
      double inside = starM;
      for (size_t j = first; j < bs_.size(); j++)
        if (j != i && len(bs_[j].p) < r) inside += bs_[j].m;
      double vc = std::sqrt(G_->v * inside / r) * spin_->v * (1 + c.rng.uni(-1, 1) * jitter_->v);
      b.v = perp(b.p / r) * vc + norm(b.p) * (vc * c.rng.uni(-1, 1) * jitter_->v * 0.5);
    }
    V2 mom{0, 0};
    double M = 0;
    for (auto& b : bs_) {
      mom += b.v * b.m;
      M += b.m;
    }
    for (auto& b : bs_) b.v -= mom / M;
  }

  void step(Ctx& c, double dt) override {
    T_ += dt;
    size_t n = bs_.size();
    std::vector<V2> acc(n, {0, 0});
    double G = G_->v;
    for (size_t i = 0; i < n; i++)
      for (size_t j = i + 1; j < n; j++) {
        V2 d = bs_[j].p - bs_[i].p;
        double r2 = len2(d) + 0.0009;
        V2 f = d * (G / (r2 * std::sqrt(r2)));
        acc[i] += f * bs_[j].m;
        acc[j] -= f * bs_[i].m;
      }
    for (size_t i = 0; i < n; i++) {
      bs_[i].v += acc[i] * dt;
      bs_[i].p += bs_[i].v * dt;
      bs_[i].flash *= std::exp(-dt * 4);
      if (!bs_[i].star) bs_[i].r = radiusFor(bs_[i].m);
    }
    int mode = merge_->i();
    if (mode != 2) {
      for (size_t i = 0; i < n; i++)
        for (size_t j = i + 1; j < n; j++) {
          Body &a = bs_[i], &b = bs_[j];
          if (!a.alive || !b.alive) continue;
          // Bodies glow wider than their solid core, so contact uses the core.
          double rs = (a.r + b.r) * 0.25;
          if (len2(a.p - b.p) > rs * rs) continue;
          double rel = len(a.v - b.v);
          if (mode == 0) {
            Body& big = a.m >= b.m ? a : b;
            Body& small = a.m >= b.m ? b : a;
            if (big.star) {
              // Swallowed by the star: a flare, no growth to speak of.
              big.m += small.m;
              big.flash = 1;
              small.alive = false;
              parts_.burst(c.rng, small.p, 24, 0.8, small.c, 0.8);
              c.note(0, 0.5, small.p.x);
              continue;
            }
            double M = big.m + small.m;
            big.p = (big.p * big.m + small.p * small.m) / M;
            big.v = (big.v * big.m + small.v * small.m) / M;
            big.c = mix(big.c, small.c, small.m / M * 0.5);
            big.m = M;
            big.flash = 1;
            small.alive = false;
            shocks_.push_back({big.p, 0, big.c});
            parts_.burst(c.rng, big.p, 14, 0.6, small.c, 0.6);
            int deg = std::clamp(14 - (int)std::lround(std::log2(M / m0_) * 2.5), 0, 16);
            c.note(deg, std::clamp(0.35 + rel * 0.3, 0.3, 1.0), big.p.x);
          } else {
            double imp = collideBalls(a.p, a.v, a.r, a.m, b.p, b.v, b.r, b.m, 0.9);
            if (imp > 0.2) {
              a.flash = b.flash = 1;
              c.note(std::clamp(12 - (int)std::lround(std::log2((a.m + b.m) / m0_) * 2), 0, 14),
                     std::min(1.0, imp * 0.5), a.p.x);
            }
          }
        }
      bs_.erase(std::remove_if(bs_.begin(), bs_.end(), [](const Body& b) { return !b.alive; }), bs_.end());
    }
    double far = 4 * std::max(c.hw, c.hh);
    bs_.erase(std::remove_if(bs_.begin(), bs_.end(), [&](const Body& b) { return len(b.p) > far; }), bs_.end());
    for (auto& s : shocks_) s.t += dt;
    shocks_.erase(std::remove_if(shocks_.begin(), shocks_.end(), [](const Shock& s) { return s.t > 0.8; }),
                  shocks_.end());
    parts_.step(dt);
    if (end_ < 0 && (bs_.size() <= 4 || T_ > 100)) end_ = 4;
    if (end_ > 0) {
      end_ -= dt;
      if (end_ <= 0) reset(c);
    }
  }

  void draw(Ctx&, Canvas& cv) override {
    for (auto& b : bs_) {
      cv.capsule(TRAIL, b.prev, b.p, std::max(b.r * 0.5, 0.004), b.c * 0.75);
      cv.glow(b.p, b.r * 3.5, b.c, 0.12 + 0.5 * b.flash);
      cv.disk(LIVE, b.p, b.r, mix(b.c, WHITE, 0.15 + 0.5 * b.flash));
      b.prev = b.p;
    }
    for (auto& s : shocks_) cv.ring(GLOW, s.p, 0.02 + s.t * 0.35, 1, s.c, (1 - s.t / 0.8) * 0.8);
    parts_.draw(cv);
  }

  void overlay(Ctx&, Overlay& o) override {
    o.row(-1, {{std::to_string(bs_.size()), 0x5ef1ff}, {" bodies", 0x9d8cc0}});
  }

  void click(Ctx& c, V2 w) override {
    Body b;
    b.p = b.prev = w;
    b.m = m0_ * 4;
    b.r = radiusFor(b.m);
    b.c = c.col((int)bs_.size());
    double r = std::max(0.05, len(w));
    b.v = perp(w / r) * std::sqrt(G_->v * 0.5 / r) * 0.8;
    bs_.push_back(b);
  }
};
}  // namespace

std::unique_ptr<Scene> makeGravity() { return std::make_unique<Gravity>(); }
