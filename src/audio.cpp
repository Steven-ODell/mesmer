#include "audio.hpp"

#include <SDL3/SDL.h>

namespace {
constexpr int kRate = 48000;
void quietLog(void*, int, SDL_LogPriority, const char*) {}
}  // namespace

AudioOut::~AudioOut() { close(); }

bool AudioOut::open() {
  SDL_SetLogOutputFunction(quietLog, nullptr);
  SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
  SDL_SetHint(SDL_HINT_APP_NAME, "mesmer");
  if (!SDL_Init(SDL_INIT_AUDIO)) return false;
  synth_ = std::make_unique<Synth>(kRate);
  SDL_AudioSpec spec{SDL_AUDIO_F32, 2, kRate};
  stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, callback, this);
  if (!stream_) {
    SDL_Quit();
    return false;
  }
  SDL_ResumeAudioStreamDevice(stream_);
  return true;
}

void AudioOut::close() {
  if (stream_) {
    SDL_DestroyAudioStream(stream_);
    stream_ = nullptr;
    SDL_Quit();
  }
}

void AudioOut::push(const NoteMsg& n) {
  uint32_t h = head_.load(std::memory_order_relaxed);
  if (h - tail_.load(std::memory_order_acquire) >= ring_.size()) return;  // full, drop
  ring_[h % ring_.size()] = n;
  head_.store(h + 1, std::memory_order_release);
}

void AudioOut::callback(void* self, SDL_AudioStream* s, int additional, int) {
  static_cast<AudioOut*>(self)->fill(s, additional);
}

void AudioOut::fill(SDL_AudioStream* s, int bytes) {
  uint32_t t = tail_.load(std::memory_order_relaxed);
  uint32_t h = head_.load(std::memory_order_acquire);
  bool m = mute.load();
  for (; t != h; t++)
    if (!m) synth_->play(ring_[t % ring_.size()]);
  tail_.store(t, std::memory_order_release);
  synth_->volume = volume.load();
  synth_->reverb = reverb.load();
  int frames = bytes / 8;
  if (frames <= 0) return;
  buf_.resize((size_t)frames * 2);
  synth_->render(buf_.data(), frames);
  voices.store(synth_->active());
  SDL_PutAudioStreamData(s, buf_.data(), frames * 8);
}
