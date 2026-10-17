// One adjustable setting: a slider, a toggle or a list of choices.
#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "core.hpp"

struct Param {
  enum Kind { Float, Int, Bool, Enum };

  std::string key, label, group = "scene";
  Kind kind = Float;
  double v = 0, def = 0, lo = 0, hi = 1, step = 0.1;
  double rlo = 0, rhi = -1;  // randomize range when rhi > rlo
  int decimals = 2;
  std::vector<std::string> opts;
  std::function<std::string(double)> fmt;
  bool resets = false;  // changing it restarts the scene
  bool rnd = true;      // R (randomize) and autoplay may touch it

  int i() const { return (int)std::lround(v); }
  bool on() const { return v > 0.5; }
  double frac() const {
    if (kind == Enum) return opts.size() > 1 ? (double)i() / (opts.size() - 1) : 0;
    return hi > lo ? (v - lo) / (hi - lo) : 0;
  }

  void set(double x) {
    if (kind == Enum) {
      int n = (int)opts.size(), k = (int)std::lround(x);
      v = n ? ((k % n) + n) % n : 0;
      return;
    }
    v = std::clamp(x, lo, hi);
    if (kind != Float) v = std::round(v);
  }

  void setFrac(double f) {
    f = clamp01(f);
    if (kind == Enum) set(std::round(f * (opts.size() - 1)));
    else if (kind == Bool) set(f > 0.5);
    else {
      double x = lo + f * (hi - lo);
      if (kind == Float) x = std::round(x / step) * step;
      set(x);
    }
  }

  void nudge(int dir, bool big) {
    switch (kind) {
      case Bool: v = on() ? 0 : 1; break;
      case Enum: set(i() + dir); break;
      case Int: set(v + dir * (big ? std::max(1.0, std::round((hi - lo) / 10)) : step)); break;
      case Float: set(std::round((v + dir * step * (big ? 10 : 1)) / step) * step); break;
    }
  }

  std::string text() const {
    if (fmt) return fmt(v);
    switch (kind) {
      case Bool: return on() ? "on" : "off";
      case Enum: return opts.empty() ? "" : opts[i()];
      case Int: return std::to_string(i());
      case Float: {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.*f", decimals, v);
        return buf;
      }
    }
    return "";
  }

  void randomize(Rng& r) {
    if (!rnd) return;
    double a = rhi > rlo ? rlo : lo, b = rhi > rlo ? rhi : hi;
    switch (kind) {
      case Bool: v = r.chance(0.5); break;
      case Enum: set(r.irange(0, (int)opts.size() - 1)); break;
      case Int: set(r.irange((int)a, (int)b)); break;
      case Float: set(std::round(r.uni(a, b) / step) * step); break;
    }
  }
};
