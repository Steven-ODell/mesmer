// Polyphonic impact synth: a handful of percussive voices, a Freeverb-style
// reverb and a peak limiter. Pure DSP; audio.cpp feeds it to SDL and the
// --wav mode renders it offline.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

struct NoteMsg {
  float freq = 440, vel = 0.7f, pan = 0;
  int inst = 0;
};

const std::vector<std::string>& instrumentNames();

class Synth {
 public:
  explicit Synth(int sampleRate);
  void play(const NoteMsg& n);
  // Interleaved stereo, overwrites out.
  void render(float* out, int frames);
  int active() const;

  float volume = 0.7f;
  float reverb = 0.3f;

 private:
  struct Voice {
    bool on = false;
    int inst = 0;
    double f = 440, t = 0, life = 2;
    float vel = 1, gl = 0, gr = 0;
    double ph[4] = {0, 0, 0, 0};
    float lp = 0;
    std::vector<float> ks;
    int ksLen = 0, ksPos = 0;
    float apX = 0, apY = 0, apC = 0;
    uint64_t serial = 0;
  };
  struct Comb {
    std::vector<float> buf;
    size_t i = 0;
    float store = 0;
  };
  struct Allpass {
    std::vector<float> buf;
    size_t i = 0;
  };

  int sr_;
  double dt_;
  std::vector<Voice> voices_;
  uint64_t serial_ = 0;
  uint32_t noise_ = 0x12345678;
  std::array<Comb, 8> combL_, combR_;
  std::array<Allpass, 4> apL_, apR_;
  float env_ = 0;

  float sample(Voice& v);
  float noise();
};
