#include "synth.hpp"

#include <algorithm>
#include <cmath>

namespace {
constexpr double TAU = 6.283185307179586;
enum Inst { BELL, MARIMBA, KALIMBA, PLUCK, DROP, GLASS, CHIP, COUNT };
const double kLife[COUNT] = {4.5, 1.6, 3.0, 3.5, 0.5, 6.0, 1.0};
// Evens out loudness: measured peaks on identical note streams.
const float kGain[COUNT] = {0.9f, 1.6f, 1.25f, 2.2f, 2.6f, 0.95f, 5.0f};

inline float s1(double ph) { return (float)std::sin(TAU * ph); }
inline void adv(double& ph, double inc) {
  ph += inc;
  if (ph >= 1) ph -= std::floor(ph);
}
// PolyBLEP step correction for the chip square.
inline double blep(double t, double dt) {
  if (t < dt) {
    t /= dt;
    return t + t - t * t - 1;
  }
  if (t > 1 - dt) {
    t = (t - 1) / dt;
    return t * t + t + t + 1;
  }
  return 0;
}
}  // namespace

const std::vector<std::string>& instrumentNames() {
  static const std::vector<std::string> n = {"bell", "marimba", "kalimba", "pluck", "drop", "glass", "chip"};
  return n;
}

Synth::Synth(int sampleRate) : sr_(sampleRate), dt_(1.0 / sampleRate), voices_(48) {
  for (auto& v : voices_) v.ks.assign(2048, 0);
  const int combs[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
  const int aps[4] = {556, 441, 341, 225};
  double k = sampleRate / 44100.0;
  for (int i = 0; i < 8; i++) {
    combL_[i].buf.assign((size_t)(combs[i] * k), 0);
    combR_[i].buf.assign((size_t)((combs[i] + 23) * k), 0);
  }
  for (int i = 0; i < 4; i++) {
    apL_[i].buf.assign((size_t)(aps[i] * k), 0);
    apR_[i].buf.assign((size_t)((aps[i] + 23) * k), 0);
  }
}

float Synth::noise() {
  noise_ ^= noise_ << 13;
  noise_ ^= noise_ >> 17;
  noise_ ^= noise_ << 5;
  return (float)((noise_ & 0xFFFFFF) / 8388608.0 - 1.0);
}

int Synth::active() const {
  int n = 0;
  for (auto& v : voices_) n += v.on;
  return n;
}

void Synth::play(const NoteMsg& n) {
  // Free voice, else steal the oldest.
  Voice* v = nullptr;
  for (auto& c : voices_)
    if (!c.on) {
      v = &c;
      break;
    }
  if (!v) {
    v = &voices_[0];
    for (auto& c : voices_)
      if (c.serial < v->serial) v = &c;
  }
  int inst = std::clamp(n.inst, 0, COUNT - 1);
  v->on = true;
  v->inst = inst;
  v->f = std::clamp((double)n.freq, 60.0, 8000.0);
  v->t = 0;
  v->life = kLife[inst];
  v->vel = std::clamp(n.vel, 0.f, 1.f);
  float p = (std::clamp(n.pan, -1.f, 1.f) * 0.8f + 1) * (float)(TAU / 8);
  float amp = 0.24f * kGain[inst] * std::pow(v->vel, 1.3f);
  v->gl = std::cos(p) * amp;
  v->gr = std::sin(p) * amp;
  for (double& ph : v->ph) ph = 0;
  v->lp = 0;
  v->serial = ++serial_;
  if (inst == PLUCK) {
    // Karplus-Strong: delay line of length sr/f, tuned with an allpass.
    double L = sr_ / v->f;
    int N = std::clamp((int)std::floor(L - 0.5), 2, 2047);
    double d = std::clamp(L - 0.5 - N, 0.05, 0.95);
    v->ksLen = N;
    v->ksPos = 0;
    v->apC = (float)((1 - d) / (1 + d));
    v->apX = v->apY = 0;
    float bright = 0.35f + 0.6f * v->vel, lp = 0;
    for (int i = 0; i < N; i++) {
      lp += (noise() - lp) * bright;
      v->ks[i] = lp;
    }
  }
}

float Synth::sample(Voice& v) {
  const double t = v.t, f = v.f, dt = dt_;
  float s = 0;
  float atk = (float)std::min(1.0, t / 0.0015);
  switch (v.inst) {
    case BELL: {
      double idx = 0.25 + 2.4 * std::exp(-t / 0.22);
      s = (float)std::sin(TAU * v.ph[0] + idx * std::sin(TAU * v.ph[1])) * (float)std::exp(-t / 1.5);
      s += 0.22f * s1(v.ph[2]) * (float)std::exp(-t / 0.5);
      adv(v.ph[0], f * dt);
      adv(v.ph[1], f * 3.5 * dt);
      adv(v.ph[2], f * 2.0 * dt);
      s *= atk;
      break;
    }
    case MARIMBA: {
      double tau = std::clamp(0.5 * std::sqrt(440 / f), 0.18, 0.9);
      s = s1(v.ph[0]) * (float)std::exp(-t / tau);
      s += 0.32f * s1(v.ph[1]) * (float)std::exp(-t / 0.07);
      if (f * 10.7 < 20000) s += 0.1f * s1(v.ph[2]) * (float)std::exp(-t / 0.015);
      adv(v.ph[0], f * dt);
      adv(v.ph[1], f * 3.93 * dt);
      adv(v.ph[2], f * 10.7 * dt);
      s *= atk;
      break;
    }
    case KALIMBA: {
      s = s1(v.ph[0]) * (float)std::exp(-t / 0.8);
      if (f * 5.95 < 20000) s += 0.35f * s1(v.ph[1]) * (float)std::exp(-t / 0.04);
      s += 0.15f * s1(v.ph[2]) * (float)std::exp(-t / 0.3);
      adv(v.ph[0], f * dt);
      adv(v.ph[1], f * 5.95 * dt);
      adv(v.ph[2], f * 2.0 * dt);
      s *= atk;
      break;
    }
    case PLUCK: {
      int N = v.ksLen, i = v.ksPos, j = (i + 1) % N;
      float out = v.ks[i];
      float avg = 0.4985f * (v.ks[i] + v.ks[j]);
      float ap = v.apC * avg + v.apX - v.apC * v.apY;
      v.apX = avg;
      v.apY = ap;
      v.ks[i] = ap;
      v.ksPos = j;
      s = out * 1.3f;
      break;
    }
    case DROP: {
      double fi = f * (1 + 0.9 * (1 - std::exp(-t / 0.012)));
      s = s1(v.ph[0]) * (float)std::exp(-t / 0.075) * (float)std::min(1.0, t / 0.001);
      adv(v.ph[0], fi * dt);
      break;
    }
    case GLASS: {
      float a = (float)std::min(1.0, t / 0.008);
      s = s1(v.ph[0]) + 0.3f * s1(v.ph[1]) * (float)std::exp(-t / 0.4);
      if (f * 3.01 < 20000) s += 0.12f * s1(v.ph[2]) * (float)std::exp(-t / 0.4);
      s *= (float)std::exp(-t / 1.8) * a * 0.9f;
      adv(v.ph[0], f * dt);
      adv(v.ph[1], f * 2.0 * dt);
      adv(v.ph[2], f * 3.01 * dt);
      break;
    }
    case CHIP: {
      double inc = f * dt, p = v.ph[0];
      double sq = (p < 0.5 ? 1.0 : -1.0) + blep(p, inc) - blep(std::fmod(p + 0.5, 1.0), inc);
      v.lp += ((float)sq - v.lp) * 0.55f;
      s = v.lp * 0.42f * (float)std::exp(-t / 0.16) * atk;
      adv(v.ph[0], inc);
      break;
    }
  }
  v.t += dt;
  if (v.t > v.life) v.on = false;
  return s;
}

void Synth::render(float* out, int frames) {
  const float room = 0.86f, damp = 0.28f;
  const float wet = reverb * 0.9f, vol = volume;
  const float rel = (float)std::exp(-1.0 / (0.12 * sr_));
  for (int n = 0; n < frames; n++) {
    float L = 0, R = 0;
    for (auto& v : voices_) {
      if (!v.on) continue;
      float s = sample(v);
      L += s * v.gl;
      R += s * v.gr;
    }
    // Reverb on the mono sum.
    float in = (L + R) * 0.015f;
    float rl = 0, rr = 0;
    for (int i = 0; i < 8; i++) {
      auto proc = [&](Comb& c) {
        float o = c.buf[c.i];
        c.store = o * (1 - damp) + c.store * damp;
        c.buf[c.i] = in + c.store * room;
        if (++c.i >= c.buf.size()) c.i = 0;
        return o;
      };
      rl += proc(combL_[i]);
      rr += proc(combR_[i]);
    }
    for (int i = 0; i < 4; i++) {
      auto proc = [](Allpass& a, float x) {
        float b = a.buf[a.i];
        a.buf[a.i] = x + b * 0.5f;
        if (++a.i >= a.buf.size()) a.i = 0;
        return b - x;
      };
      rl = proc(apL_[i], rl);
      rr = proc(apR_[i], rr);
    }
    L = (L + rl * wet * 3) * vol;
    R = (R + rr * wet * 3) * vol;
    float pk = std::max(std::fabs(L), std::fabs(R));
    env_ = pk > env_ ? pk : env_ * rel + pk * (1 - rel);
    float g = env_ > 0.85f ? 0.85f / env_ : 1.f;
    out[2 * n] = std::clamp(L * g, -1.f, 1.f);
    out[2 * n + 1] = std::clamp(R * g, -1.f, 1.f);
  }
}
