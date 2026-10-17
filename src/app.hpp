// The application: owns the scenes, the canvas, the UI and the main loop.
#pragma once

#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "audio.hpp"
#include "canvas.hpp"
#include "scene.hpp"
#include "screen.hpp"
#include "synth.hpp"
#include "term.hpp"

class App {
 public:
  App();
  int run(const std::string& startScene);
  // Headless: simulate and write a PPM picture of the canvas cells.
  int shot(const std::string& scene, double seconds, const std::string& out, int cols, int rows,
           const std::vector<std::string>& overrides);
  // Headless: simulate and render the audio to a WAV file.
  int wav(const std::string& scene, double seconds, const std::string& out, const std::vector<std::string>& overrides);
  static std::vector<std::string> sceneList();
  static int printParams(const std::string& scene);

 private:
  struct Item {
    enum Kind { PARAM, HEADER, TEXT, BLANK } kind;
    Param* p = nullptr;
    std::string text;
  };
  struct RowHit {
    int y;
    Param* p;
    int x0, x1;  // value area
  };

  std::vector<std::unique_ptr<Scene>> scenes_;
  size_t cur_ = 0;
  std::deque<Param> globals_;
  Param *gScene_, *gRender_, *gDither_, *gPalette_, *gSpeed_, *gZoom_, *gFps_, *gVolume_, *gReverb_, *gSound_,
      *gAuto_, *gEvery_;

  Canvas cv_;
  Screen scr_;
  Rng rng_{(uint64_t)0x6d65736d};
  std::vector<Note> notes_;
  long noteCount_ = 0;
  AudioOut audio_;
  std::unique_ptr<Synth> offline_;

  bool headless_ = false, running_ = true, showUI_ = true, paused_ = false, help_ = false;
  int hcols_ = 160, hrows_ = 48;
  int sel_ = 0, scroll_ = 0;
  int cx_ = 0, cy_ = 0, cw_ = 1, ch_ = 1, cpw_ = 2, cph_ = 4;  // canvas region in cells
  int sideX_ = 0, sideW_ = 0;
  double simAcc_ = 0, autoT_ = 0, now_ = 0, lastClick_ = 0, fps_ = 60;
  std::string toast_;
  double toastUntil_ = 0;
  std::vector<RowHit> hits_;
  Param* dragParam_ = nullptr;

  Scene& scene() { return *scenes_[cur_]; }
  const Palette& pal() const;
  Ctx ctx();
  int renderMode();
  std::vector<Item> items();
  std::vector<Param*> selectable();

  void addGlobals();
  void layout();
  void switchScene(int i);
  void resetScene();
  void tick(double dt);
  void compose();
  void flushNotes();
  void changed(Param* p);
  void toast(const std::string& s);

  void onKey(const Event& e);
  void onMouse(const Event& e);

  void drawBox(int x, int y, int w, int h, const std::string& title, const std::string& right);
  void drawSidebar();
  void drawStatus();
  void drawHelp();
  void drawParamRow(int x, int y, int w, Param& p, bool selected);

  void load();
  void save();
  bool applyOverride(const std::string& kv);
  bool selectSceneById(const std::string& id);
};
