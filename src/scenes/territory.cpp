// Pong-wars style territory fight. Each team's ball can only travel through
// its own color; touching enemy ground flips that cell and bounces it back.
#include "../scene.hpp"

namespace {
class Territory : public Scene {
  struct Ball {
    V2 p, v, prev;
    int team;
    double cool = 0;
  };
  int gc_ = 0, gr_ = 0;
  double cs_ = 0.05;
  V2 org_;
  std::vector<int8_t> cell_;
  std::vector<float> flash_;
  std::vector<Ball> balls_;
  std::vector<int> counts_;
  Param *teams_, *grid_, *nballs_, *speed_, *jitter_, *size_, *score_;

  int teamAt(int x, int y, int nt) const {
    if (nt == 2) return x * 2 / gc_;
    if (nt == 3) return std::min(2, x * 3 / gc_);
    return (x * 2 / gc_) + 2 * (y * 2 / gr_);
  }
  bool cellOf(V2 p, int& x, int& y) const {
    x = (int)std::floor((p.x - org_.x) / cs_);
    y = (int)std::floor((p.y - org_.y) / cs_);
    return x >= 0 && y >= 0 && x < gc_ && y < gr_;
  }
  double radius() const { return cs_ * size_->v; }

 public:
  Territory() {
    id = "territory";
    title = "Territory";
    blurb = "Pong wars. Each ball only moves through its own color and steals enemy cells on contact.";
    renderPref = 1;
    teams_ = &addI("teams", "Teams", 2, 4, 2);
    teams_->resets = true;
    grid_ = &addI("grid", "Grid rows", 10, 60, 22);
    grid_->resets = true;
    grid_->rlo = 16;
    grid_->rhi = 40;
    nballs_ = &addI("balls", "Balls / team", 1, 5, 2);
    nballs_->resets = true;
    nballs_->rhi = 3;
    speed_ = &addF("speed", "Speed", 0.3, 5, 2.2, 0.1);
    speed_->rlo = 1;
    speed_->rhi = 3;
    jitter_ = &addF("jitter", "Jitter", 0, 0.3, 0.04, 0.01);
    size_ = &addF("size", "Ball size", 0.3, 1.5, 0.5, 0.05);
    size_->rnd = false;
    score_ = &addB("score", "Show score", true);
    score_->rnd = false;
    finish(0.0, "chip", "pentatonic", 4);
  }

  void reset(Ctx& c) override {
    gr_ = grid_->i();
    cs_ = 2 * c.hh * 0.98 / gr_;
    gc_ = std::max(4, (int)std::floor(2 * c.hw * 0.98 / cs_));
    org_ = {-gc_ * cs_ / 2, -gr_ * cs_ / 2};
    int nt = teams_->i();
    cell_.assign((size_t)gc_ * gr_, 0);
    flash_.assign(cell_.size(), 0);
    counts_.assign(nt, 0);
    for (int y = 0; y < gr_; y++)
      for (int x = 0; x < gc_; x++) {
        int t = teamAt(x, y, nt);
        cell_[(size_t)y * gc_ + x] = (int8_t)t;
        counts_[t]++;
      }
    balls_.clear();
    for (int t = 0; t < nt; t++)
      for (int k = 0; k < nballs_->i(); k++) {
        // Random cell of this team, away from the border.
        for (int tries = 0; tries < 500; tries++) {
          int x = c.rng.irange(1, gc_ - 2), y = c.rng.irange(1, gr_ - 2);
          bool ok = true;
          for (int dy = -1; dy <= 1 && ok; dy++)
            for (int dx = -1; dx <= 1; dx++)
              if (cell_[(size_t)(y + dy) * gc_ + x + dx] != t) ok = false;
          if (!ok) continue;
          Ball b;
          b.p = b.prev = org_ + V2{(x + 0.5) * cs_, (y + 0.5) * cs_};
          b.v = polar(speed_->v, PI / 4 + PI / 2 * c.rng.irange(0, 3) + c.rng.uni(-0.3, 0.3));
          b.team = t;
          balls_.push_back(b);
          break;
        }
      }
  }

  void resized(Ctx& c) override { reset(c); }

  void step(Ctx& c, double dt) override {
    double r = radius();
    for (auto& b : balls_) {
      b.p += b.v * dt;
      b.cool -= dt;
      bool fx = false, fy = false;
      for (int k = 0; k < 8; k++) {
        double a = k * PI / 4;
        V2 q = b.p + polar(r, a);
        int x, y;
        if (!cellOf(q, x, y)) continue;
        size_t i = (size_t)y * gc_ + x;
        if (cell_[i] == b.team) continue;
        counts_[cell_[i]]--;
        cell_[i] = (int8_t)b.team;
        counts_[b.team]++;
        flash_[i] = 1;
        double ca = std::cos(a), sa = std::sin(a);
        if (std::fabs(ca) > std::fabs(sa) + 1e-6) {
          if (!fx) b.v.x = -std::copysign(std::fabs(b.v.x), ca);
          fx = true;
        } else if (std::fabs(sa) > std::fabs(ca) + 1e-6) {
          if (!fy) b.v.y = -std::copysign(std::fabs(b.v.y), sa);
          fy = true;
        } else if (!fx && !fy) {
          b.v.x = -std::copysign(std::fabs(b.v.x), ca);
          b.v.y = -std::copysign(std::fabs(b.v.y), sa);
          fx = fy = true;
        }
        if (b.cool <= 0) {
          int deg = b.team * 3 + (int)(4.0 * y / gr_);
          c.note(deg, 0.45, q.x);
          b.cool = 0.07;
        }
      }
      if (fx || fy) b.v = rot(b.v, c.rng.uni(-jitter_->v, jitter_->v));
      // Field edges
      V2 lo = org_ + V2{r, r}, hi = org_ + V2{gc_ * cs_ - r, gr_ * cs_ - r};
      if (b.p.x < lo.x) { b.p.x = lo.x; b.v.x = std::fabs(b.v.x); }
      if (b.p.x > hi.x) { b.p.x = hi.x; b.v.x = -std::fabs(b.v.x); }
      if (b.p.y < lo.y) { b.p.y = lo.y; b.v.y = std::fabs(b.v.y); }
      if (b.p.y > hi.y) { b.p.y = hi.y; b.v.y = -std::fabs(b.v.y); }
      // Keep the heading diagonal-ish so balls keep reaching the front line.
      double sp = speed_->v, minc = 0.42 * sp;
      b.v = norm(b.v) * sp;
      if (std::fabs(b.v.x) < minc) b.v.x = std::copysign(minc, b.v.x == 0 ? 1.0 : b.v.x);
      if (std::fabs(b.v.y) < minc) b.v.y = std::copysign(minc, b.v.y == 0 ? 1.0 : b.v.y);
      b.v = norm(b.v) * sp;
    }
    for (auto& f : flash_) f *= (float)std::exp(-dt * 5);
  }

  void draw(Ctx& c, Canvas& cv) override {
    for (int y = 0; y < gr_; y++)
      for (int x = 0; x < gc_; x++) {
        size_t i = (size_t)y * gc_ + x;
        Rgb col = c.col(cell_[i]);
        V2 lo = org_ + V2{x * cs_, y * cs_};
        cv.fill(LIVE, lo, lo + V2{cs_, cs_}, mix(col * 0.28, WHITE, flash_[i] * 0.5));
      }
    for (auto& b : balls_) {
      Rgb col = mix(c.col(b.team), WHITE, 0.3);
      cv.disk(LIVE, b.p, radius(), col);
      b.prev = b.p;
    }
  }

  void overlay(Ctx& c, Overlay& o) override {
    if (!score_->on()) return;
    std::vector<std::pair<std::string, uint32_t>> segs;
    for (size_t t = 0; t < counts_.size(); t++) {
      if (t) segs.push_back({"   ", DEF});
      segs.push_back({"■ " + std::to_string(counts_[t]), pack(c.col((int)t))});
    }
    o.row(-1, segs);
  }
};
}  // namespace

std::unique_ptr<Scene> makeTerritory() { return std::make_unique<Territory>(); }
