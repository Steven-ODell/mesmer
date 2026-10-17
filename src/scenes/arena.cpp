// Battle royale. Colored balls fight in a spinning arena: by health, by
// eating smaller ones, or by infecting each other. Last color wins.
#include "../physics.hpp"
#include "../scene.hpp"

namespace {
class Arena : public Scene {
  struct F {
    V2 p, v, prev;
    double r, hp = 100, flash = 0;
    int team;
    bool alive = true;
  };
  std::vector<F> fs_;
  Shape shape_;
  Particles parts_;
  int winner_ = -1;
  double winT_ = 0;
  Param *count_, *mode_, *sides_, *spin_, *speed_, *size_, *dmg_, *grav_, *nums_;

  int teams() const { return std::min(count_->i(), (int)teamColors().size()); }
  Rgb tc(int t) const { return teamColors()[t % teamColors().size()].col; }

 public:
  Arena() {
    id = "arena";
    title = "Arena";
    blurb = "Battle royale in a spinning ring. Health, devour or infect. Last color standing wins.";
    count_ = &addI("fighters", "Fighters", 2, 12, 6);
    count_->resets = true;
    count_->rlo = 3;
    count_->rhi = 10;
    mode_ = &addE("mode", "Mode", {"health", "devour", "infect"}, 0);
    mode_->resets = true;
    sides_ = &addI("sides", "Arena sides", 2, 10, 2);
    sides_->fmt = [](double v) { return v < 2.5 ? std::string("circle") : std::to_string((int)v); };
    spin_ = &addF("spin", "Spin", -1.5, 1.5, 0.3, 0.05);
    speed_ = &addF("speed", "Speed", 0.4, 3, 1.3, 0.1);
    size_ = &addF("size", "Size", 0.04, 0.16, 0.085, 0.005, 3);
    size_->resets = true;
    dmg_ = &addF("damage", "Damage", 2, 40, 6, 1, 0);
    grav_ = &addF("gravity", "Gravity", 0, 2, 0, 0.05);
    grav_->rhi = 0.8;
    nums_ = &addB("numbers", "Show HP", true);
    nums_->rnd = false;
    finish(0.6, "pluck", "minor", 4);
  }

  void reset(Ctx& c) override {
    fs_.clear();
    parts_.clear();
    parts_.drag = 1.5;
    winner_ = -1;
    winT_ = 0;
    shape_.R = c.fit() * 0.93;
    int nt = teams();
    int per = mode_->i() == 2 ? 4 : 1;
    for (int t = 0; t < nt; t++)
      for (int k = 0; k < per; k++) {
        F f;
        f.team = t;
        f.r = mode_->i() == 1 ? size_->v * c.rng.uni(0.6, 1.2) : (per > 1 ? size_->v * 0.6 : size_->v);
        for (int tries = 0; tries < 200; tries++) {
          f.p = c.rng.inDisk(shape_.inradius() - f.r * 1.5);
          bool ok = true;
          for (auto& o : fs_)
            if (len(o.p - f.p) < o.r + f.r + 0.01) ok = false;
          if (ok) break;
        }
        f.prev = f.p;
        f.v = c.rng.dir() * speed_->v;
        fs_.push_back(f);
      }
  }

  void kill(Ctx& c, F& f) {
    f.alive = false;
    parts_.burst(c.rng, f.p, 90, 1.8, tc(f.team), 1.2);
    c.note(0, 0.9, f.p.x);
    c.note(-3, 0.7, f.p.x);
  }

  void step(Ctx& c, double dt) override {
    shape_.sides = sides_->i() < 3 ? 0 : sides_->i();
    shape_.omega = spin_->v;
    shape_.rot += spin_->v * dt;
    shape_.R = c.fit() * 0.93;
    int mode = mode_->i();
    for (auto& f : fs_) {
      if (!f.alive) continue;
      f.v.y += grav_->v * dt;
      f.p += f.v * dt;
      f.flash *= std::exp(-dt * 6);
      if (mode == 0) f.r = size_->v * (0.45 + 0.55 * std::max(0.0, f.hp) / 100);
      Hit h = collideInside(shape_, f.p, f.v, f.r, 1.0);
      if (h.hit && h.impulse > 0.3) c.note(4 + h.side % 5, 0.3, f.p.x);
      double s = len(f.v);
      if (grav_->v < 0.01 && s > 1e-6) f.v *= 1 + (speed_->v / s - 1) * std::min(1.0, dt * 3);
    }
    for (size_t i = 0; i < fs_.size(); i++)
      for (size_t j = i + 1; j < fs_.size(); j++) {
        F &a = fs_[i], &b = fs_[j];
        if (!a.alive || !b.alive) continue;
        double imp = collideBalls(a.p, a.v, a.r, a.r * a.r, b.p, b.v, b.r, b.r * b.r, 1.0);
        if (imp <= 0) continue;
        if (mode == 0) {
          double k = std::clamp(imp / speed_->v, 0.3, 2.0);
          a.hp -= dmg_->v * k * c.rng.uni(0.5, 1.5);
          b.hp -= dmg_->v * k * c.rng.uni(0.5, 1.5);
          a.flash = b.flash = 1;
          c.note(5 + a.team % 7, 0.8, (a.p.x + b.p.x) / 2);
          if (a.hp <= 0) kill(c, a);
          if (b.hp <= 0) kill(c, b);
        } else if (mode == 1) {
          if (a.team == b.team) continue;
          F& big = a.r >= b.r ? a : b;
          F& small = a.r >= b.r ? b : a;
          big.r = std::min(0.45, std::sqrt(big.r * big.r + small.r * small.r * 0.8));
          big.flash = 1;
          kill(c, small);
          c.note(std::clamp(10 - (int)(big.r * 40), 0, 10), 0.7, big.p.x);
        } else if (a.team != b.team) {
          bool aWins = c.rng.chance(len(a.v) / (len(a.v) + len(b.v) + 1e-9));
          F& w = aWins ? a : b;
          F& l = aWins ? b : a;
          l.team = w.team;
          l.flash = w.flash = 1;
          parts_.burst(c.rng, l.p, 20, 0.8, tc(w.team), 0.6);
          c.note(w.team % 8 + 2, 0.6, l.p.x);
        }
      }
    parts_.step(dt);
    if (winner_ < 0) {
      int t = -1;
      bool one = true;
      int alive = 0;
      for (auto& f : fs_)
        if (f.alive) {
          alive++;
          if (t < 0) t = f.team;
          else if (f.team != t) one = false;
        }
      if (alive > 0 && one) {
        winner_ = t;
        winT_ = 0;
        for (int k = 0; k < 4; k++) c.note(k * 2 + 5, 0.9, 0);
      }
    } else {
      winT_ += dt;
      if (winT_ > 4.5) reset(c);
    }
  }

  void draw(Ctx& c, Canvas& cv) override {
    auto pts = shape_.outline(c.ppu);
    cv.polyline(LIVE, pts, true, 1.5, c.col(0) * 0.65);
    for (auto& f : fs_) {
      if (!f.alive) continue;
      Rgb col = tc(f.team);
      cv.capsule(TRAIL, f.prev, f.p, f.r * 0.7, col * 0.6);
      cv.disk(LIVE, f.p, f.r, mix(col, WHITE, f.flash * 0.6));
      if (f.flash > 0.1) cv.glow(f.p, f.r * 2.2, col, f.flash * 0.4);
      f.prev = f.p;
    }
    parts_.draw(cv);
    if (winner_ >= 0) {
      std::string name = teamColors()[winner_ % teamColors().size()].name;
      std::string msg = name + " WINS";
      double px = std::min(0.05, 1.7 * c.fit() / (msg.size() * 6.0));
      double a = std::min(1.0, winT_ * 3);
      cv.text(LIVE, {0, 0}, px, msg, mix(tc(winner_), WHITE, 0.15), a);
    }
  }

  void overlay(Ctx&, Overlay& o) override {
    if (mode_->i() == 0 && nums_->on() && winner_ < 0) {
      for (auto& f : fs_)
        if (f.alive) {
          int hp = (int)std::ceil(std::max(0.0, f.hp));
          o.at(f.p, std::to_string(hp), 0x12101a, pack(tc(f.team)));
        }
    }
    // Team tally across the bottom.
    std::vector<int> n(teamColors().size(), 0);
    for (auto& f : fs_)
      if (f.alive) n[f.team]++;
    std::vector<std::pair<std::string, uint32_t>> segs;
    for (int t = 0; t < teams(); t++) {
      if (!n[t]) continue;
      if (!segs.empty()) segs.push_back({"  ", DEF});
      segs.push_back({"● " + std::to_string(n[t]), pack(tc(t))});
    }
    o.row(-1, segs);
  }
};
}  // namespace

std::unique_ptr<Scene> makeArena() { return std::make_unique<Arena>(); }
