// Galton board. Balls rattle down a triangle of pegs, each peg is a note
// from low (left) to high (right), and the bins fill into a bell curve.
#include "../physics.hpp"
#include "../scene.hpp"

namespace {
class Plinko : public Scene {
  struct Ball {
    V2 p, v, prev;
    double r;
    Rgb c;
    int lastPeg = -1;
    double lastT = -1;
  };
  struct Peg {
    V2 p;
    double flash = 0;
    int col;
  };
  std::vector<Peg> pegs_;
  std::vector<int> rowStart_;
  std::vector<Ball> balls_;
  std::vector<double> bins_;
  std::vector<double> dividers_;
  double y0_ = 0, dy_ = 0.1, dx_ = 0.1, binTop_ = 0.5, floor_ = 0.9, acc_ = 0, T_ = 0;
  long dropped_ = 0;
  Param *rows_, *rate_, *size_, *pegR_, *bounce_, *grav_, *spread_, *collide_, *max_, *curve_;

  void layout(Ctx& c) {
    int R = rows_->i();
    double height = 2 * c.hh * 0.62;
    dy_ = height / R;
    dx_ = dy_ * 1.15;
    if ((R + 1) * dx_ > 2 * c.hw * 0.95) {
      dx_ = 2 * c.hw * 0.95 / (R + 1);
      dy_ = dx_ / 1.15;
    }
    y0_ = -c.hh * 0.86;
    pegs_.clear();
    rowStart_.clear();
    for (int k = 0; k < R; k++) {
      rowStart_.push_back((int)pegs_.size());
      for (int j = 0; j <= k + 2; j++) {
        Peg g;
        g.p = {(j - (k + 2) / 2.0) * dx_, y0_ + k * dy_};
        g.col = (int)std::lround(g.p.x / dx_ + (R + 1) / 2.0);
        pegs_.push_back(g);
      }
    }
    rowStart_.push_back((int)pegs_.size());
    binTop_ = y0_ + (R - 1) * dy_ + dy_ * 0.5;
    floor_ = c.hh * 0.96;
    dividers_.clear();
    for (int j = 0; j <= R + 1; j++) dividers_.push_back((j - (R + 1) / 2.0) * dx_);
    bins_.assign(R + 1, 0);
  }

 public:
  Plinko() {
    id = "plinko";
    title = "Plinko";
    blurb = "A Galton board. Pegs play left-to-right up the scale while the bins grow a bell curve.";
    rows_ = &addI("rows", "Rows", 5, 20, 12);
    rows_->resets = true;
    rows_->rlo = 8;
    rows_->rhi = 16;
    rate_ = &addF("rate", "Drop rate", 0.5, 25, 4, 0.5, 1);
    rate_->rhi = 10;
    size_ = &addF("size", "Ball size", 0.008, 0.04, 0.016, 0.001, 3);
    pegR_ = &addF("pegs", "Peg size", 0.004, 0.03, 0.012, 0.001, 3);
    bounce_ = &addF("bounce", "Bounce", 0.1, 0.9, 0.5, 0.05);
    grav_ = &addF("gravity", "Gravity", 0.5, 5, 2.2, 0.1);
    spread_ = &addF("spread", "Drop spread", 0, 0.1, 0.01, 0.005, 3);
    collide_ = &addB("collide", "Ball collide", false);
    max_ = &addI("max", "Max balls", 20, 600, 220);
    max_->rnd = false;
    curve_ = &addB("curve", "Bell curve", true);
    finish(0.7, "marimba", "pentatonic", 4);
  }

  void reset(Ctx& c) override {
    balls_.clear();
    acc_ = 0;
    T_ = 0;
    dropped_ = 0;
    layout(c);
  }
  void resized(Ctx& c) override { reset(c); }

  void drop(Ctx& c, double x) {
    Ball b;
    b.p = b.prev = {x, y0_ - dy_ * 0.9};
    b.v = {c.rng.uni(-0.04, 0.04), 0};
    b.r = size_->v;
    b.c = c.grad(dropped_ * 0.011);
    dropped_++;
    balls_.push_back(b);
  }

  void step(Ctx& c, double dt) override {
    T_ += dt;
    acc_ += rate_->v * dt;
    while (acc_ >= 1) {
      acc_ -= 1;
      if ((int)balls_.size() < max_->i()) drop(c, c.rng.uni(-spread_->v, spread_->v));
    }
    int R = rows_->i();
    double pr = pegR_->v, e = bounce_->v;
    for (auto& b : balls_) {
      b.v.y += grav_->v * dt;
      b.p += b.v * dt;
      b.r = size_->v;
      int k0 = (int)std::floor((b.p.y - y0_) / dy_);
      for (int k = std::max(0, k0 - 1); k <= std::min(R - 1, k0 + 1); k++) {
        int jc = (int)std::lround(b.p.x / dx_ + (k + 2) / 2.0);
        for (int j = std::max(0, jc - 1); j <= std::min(k + 2, jc + 1); j++) {
          int idx = rowStart_[k] + j;
          Peg& g = pegs_[idx];
          V2 d = b.p - g.p;
          double dl = len(d), rs = b.r + pr;
          if (dl >= rs || dl < 1e-9) continue;
          V2 n = d / dl;
          b.p = g.p + n * rs;
          double vn = dot(b.v, n);
          if (vn >= 0) continue;
          b.v -= n * ((1 + e) * vn);
          b.v += perp(n) * c.rng.uni(-0.02, 0.02);
          double imp = -vn * (1 + e);
          g.flash = 1;
          if (imp > 0.12 && (b.lastPeg != idx || T_ - b.lastT > 0.2)) {
            c.note(g.col, std::clamp(imp / 4.5, 0.1, 0.5), g.p.x);
            b.lastPeg = idx;
            b.lastT = T_;
          }
        }
      }
      // The board's slanted side walls, just outside the outer pegs.
      if (b.p.y > y0_ - dy_ && b.p.y < binTop_) {
        double k = std::max(0.0, (b.p.y - y0_) / dy_);
        double half = (k + 2) / 2 * dx_ + dx_ * 0.45;
        if (std::fabs(b.p.x) > half) {
          b.p.x = std::copysign(half, b.p.x);
          b.v.x = -b.v.x * 0.5;
        }
      }
      // Divider walls between bins.
      if (b.p.y > binTop_) {
        for (double x : dividers_) {
          if (std::fabs(b.p.x - x) < b.r) {
            b.p.x = x + std::copysign(b.r, b.p.x - x);
            b.v.x = -b.v.x * 0.5;
          }
        }
      }
    }
    if (collide_->on())
      for (size_t i = 0; i < balls_.size(); i++)
        for (size_t j = i + 1; j < balls_.size(); j++)
          collideBalls(balls_[i].p, balls_[i].v, balls_[i].r, 1, balls_[j].p, balls_[j].v, balls_[j].r, 1, 0.4);
    // Landed
    for (auto& b : balls_) {
      if (b.p.y < floor_) continue;
      int bin = (int)std::floor((b.p.x - dividers_.front()) / dx_);
      bin = std::clamp(bin, 0, (int)bins_.size() - 1);
      bins_[bin] += 1;
      b.p.y = 1e9;
    }
    balls_.erase(std::remove_if(balls_.begin(), balls_.end(), [](const Ball& b) { return b.p.y > 1e8; }),
                 balls_.end());
    // Keep the histogram from growing forever: past 400 balls, shrink it.
    double total = 0;
    for (double v : bins_) total += v;
    if (total > 400)
      for (auto& v : bins_) v *= 0.75;
    for (auto& g : pegs_) g.flash *= std::exp(-dt * 6);
  }

  void draw(Ctx& c, Canvas& cv) override {
    Rgb pegCol = c.col(0) * 0.85;
    for (auto& g : pegs_) {
      cv.disk(LIVE, g.p, pegR_->v, mix(pegCol, WHITE, g.flash * 0.8));
      if (g.flash > 0.05) cv.glow(g.p, pegR_->v * 5, c.col(2), g.flash * 0.4);
    }
    for (double x : dividers_) cv.line(LIVE, {x, binTop_}, {x, floor_}, 1, c.col(0) * 0.35);
    cv.line(LIVE, {dividers_.front(), floor_}, {dividers_.back(), floor_}, 1, c.col(0) * 0.35);
    int nb = (int)bins_.size();
    double total = 0;
    for (double v : bins_) total += v;
    // Bars autoscale so the tallest fills most of the bin height.
    double room = floor_ - binTop_ - 0.02;
    double mx = std::max(8.0, *std::max_element(bins_.begin(), bins_.end()));
    double unit = room * 0.85 / mx;
    for (int j = 0; j < nb; j++) {
      double h = bins_[j] * unit;
      if (h <= 0) continue;
      V2 lo{dividers_[j] + dx_ * 0.12, floor_ - h}, hi{dividers_[j + 1] - dx_ * 0.12, floor_};
      cv.fill(LIVE, lo, hi, c.grad(0.85 * j / std::max(1, nb - 1)) * 0.8);
    }
    if (curve_->on() && total > 10) {
      // Normal curve fitted to the bins so far.
      double mean = 0, var = 0;
      for (int j = 0; j < nb; j++) mean += j * bins_[j];
      mean /= total;
      for (int j = 0; j < nb; j++) var += (j - mean) * (j - mean) * bins_[j];
      double sd = std::max(0.5, std::sqrt(var / total));
      std::vector<V2> pts;
      for (int k = 0; k <= nb * 6; k++) {
        double j = k / 6.0 - 0.5;
        double p = std::exp(-0.5 * (j - mean) * (j - mean) / (sd * sd)) / (sd * std::sqrt(TAU));
        double x = dividers_.front() + (j + 0.5) * dx_;
        pts.push_back({x, floor_ - std::min(room, p * total * unit)});
      }
      cv.polyline(LIVE, pts, false, 1, WHITE * 0.7);
    }
    for (auto& b : balls_) {
      cv.capsule(TRAIL, b.prev, b.p, b.r * 0.7, b.c * 0.7);
      cv.disk(LIVE, b.p, b.r, b.c);
      b.prev = b.p;
    }
  }

  void overlay(Ctx&, Overlay& o) override {
    o.row(0, {{std::to_string(dropped_), 0x5ef1ff}, {" dropped", 0x9d8cc0}});
  }

  void click(Ctx& c, V2 w) override {
    if ((int)balls_.size() < max_->i()) drop(c, std::clamp(w.x, -dx_, dx_));
  }
};
}  // namespace

std::unique_ptr<Scene> makePlinko() { return std::make_unique<Plinko>(); }
