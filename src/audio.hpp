// SDL3 playback device driving a Synth on the audio thread. Notes cross
// threads through a single-producer single-consumer ring.
#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "synth.hpp"

struct SDL_AudioStream;

class AudioOut {
 public:
  ~AudioOut();
  bool open();
  void close();
  bool ok() const { return stream_ != nullptr; }
  void push(const NoteMsg& n);

  std::atomic<float> volume{0.7f}, reverb{0.3f};
  std::atomic<bool> mute{false};
  std::atomic<int> voices{0};

 private:
  static void callback(void* self, SDL_AudioStream* s, int additional, int total);
  void fill(SDL_AudioStream* s, int bytes);

  SDL_AudioStream* stream_ = nullptr;
  std::unique_ptr<Synth> synth_;
  std::array<NoteMsg, 256> ring_{};
  std::atomic<uint32_t> head_{0}, tail_{0};
  std::vector<float> buf_;
};
