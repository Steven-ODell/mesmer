#include "app.hpp"

#include <sys/stat.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

#include "music.hpp"

namespace {
constexpr double kDt = 1.0 / 240;

constexpr uint32_t C_BORDER = 0xb07cf5, C_TITLE = 0x5ef1ff, C_LABEL = 0xc29cf8, C_VALUE = 0xff5ea0,
                   C_DIM = 0x6b5f8a, C_SELBG = 0x2d2342, C_TRACK = 0x3a3150, C_FILL = 0xb07cf5, C_KEY = 0x5ef1ff,
                   C_TOASTBG = 0x241c36;

double nowSec() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string padRight(const std::string& s, int w) {
  int n = utf8Len(s);
  if (n >= w) {
    // Truncate by codepoints.
    std::string out;
    int k = 0;
    for (size_t i = 0; i < s.size() && k < w; k++) {
      size_t j = i + 1;
      while (j < s.size() && ((unsigned char)s[j] & 0xC0) == 0x80) j++;
      out += s.substr(i, j - i);
      i = j;
    }
    return out;
  }
  return s + std::string(w - n, ' ');
}

std::vector<std::string> wrap(const std::string& s, int w) {
  std::vector<std::string> lines;
  std::istringstream in(s);
  std::string word, line;
  while (in >> word) {
    if (!line.empty() && utf8Len(line) + 1 + utf8Len(word) > w) {
      lines.push_back(line);
      line.clear();
    }
    line += (line.empty() ? "" : " ") + word;
  }
  if (!line.empty()) lines.push_back(line);
  return lines;
}

std::string configPath() {
  const char* x = std::getenv("XDG_CONFIG_HOME");
  const char* h = std::getenv("HOME");
  std::string base = x && *x ? x : std::string(h ? h : ".") + "/.config";
  return base + "/mesmer/settings.conf";
}
}  // namespace

App::App() : scenes_(makeScenes()) { addGlobals(); }

std::vector<std::string> App::sceneList() {
  std::vector<std::string> out;
  for (auto& s : makeScenes()) out.push_back(s->id + "  " + s->title + "  " + s->blurb);
  return out;
}

int App::printParams(const std::string& id) {
  App app;
  if (!app.selectSceneById(id)) {
    std::fprintf(stderr, "no scene %s\n", id.c_str());
    return 1;
  }
  auto show = [](const std::string& prefix, const Param& p) {
    std::string range;
    if (p.kind == Param::Enum) {
      for (auto& o : p.opts) range += (range.empty() ? "" : "|") + o;
    } else if (p.kind == Param::Bool) {
      range = "0|1";
    } else {
      char buf[64];
      std::snprintf(buf, sizeof buf, "%g..%g", p.lo, p.hi);
      range = buf;
    }
    std::printf("%-16s %-14s %-8s %s\n", (prefix + p.key).c_str(), p.label.c_str(), p.text().c_str(), range.c_str());
  };
  for (auto& p : app.scene().params) show("", p);
  for (auto& g : app.globals_)
    if (&g != app.gScene_) show("g.", g);
  return 0;
}

void App::addGlobals() {
  auto add = [&](Param p) -> Param& {
    p.rnd = false;
    p.def = p.v;
    globals_.push_back(p);
    return globals_.back();
  };
  Param p;
  p.key = "scene";
  p.label = "Scene";
  p.kind = Param::Enum;
  for (auto& s : scenes_) p.opts.push_back(s->title);
  p.hi = (double)p.opts.size() - 1;
  gScene_ = &add(p);

  auto e = [](const char* key, const char* label, std::vector<std::string> opts, int v) {
    Param q;
    q.key = key;
    q.label = label;
    q.kind = Param::Enum;
    q.opts = std::move(opts);
    q.hi = (double)q.opts.size() - 1;
    q.v = v;
    q.group = "global";
    return q;
  };
  auto f = [](const char* key, const char* label, double lo, double hi, double v, double step, int dec) {
    Param q;
    q.key = key;
    q.label = label;
    q.kind = Param::Float;
    q.lo = lo;
    q.hi = hi;
    q.v = v;
    q.step = step;
    q.decimals = dec;
    q.group = "global";
    return q;
  };
  auto b = [](const char* key, const char* label, bool v) {
    Param q;
    q.key = key;
    q.label = label;
    q.kind = Param::Bool;
    q.v = v;
    q.hi = 1;
    q.group = "global";
    return q;
  };
  gRender_ = &add(e("render", "Render", {"auto", "braille", "blocks"}, 0));
  gDither_ = &add(b("dither", "Dither", true));
  gPalette_ = &add(e("palette", "Palette", paletteNames(), 0));
  gZoom_ = &add(f("zoom", "Zoom", 0.5, 2.5, 1, 0.05, 2));
  gSpeed_ = &add(f("speed", "Sim speed", 0.1, 4, 1, 0.05, 2));
  gSpeed_->fmt = [](double v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%.2fx", v);
    return std::string(buf);
  };
  gFps_ = &add(e("fps", "Frame rate", {"30", "60", "120"}, 1));
  gSound_ = &add(b("sound", "Sound", true));
  gVolume_ = &add(f("volume", "Volume", 0, 1, 0.7, 0.05, 2));
  gReverb_ = &add(f("reverb", "Reverb", 0, 1, 0.35, 0.05, 2));
  gAuto_ = &add(b("autoplay", "Autoplay", false));
  gEvery_ = &add(f("every", "Switch every", 10, 180, 45, 5, 0));
  gEvery_->fmt = [](double v) { return std::to_string((int)v) + "s"; };
}

const Palette& App::pal() const { return palettes()[gPalette_->i()]; }

Ctx App::ctx() { return Ctx{rng_, pal(), cv_.hw, cv_.hh, cv_.sx, notes_}; }

int App::renderMode() { return gRender_->i() == 0 ? scene().renderPref : gRender_->i() - 1; }

void App::layout() {
  int cols = hcols_, rows = hrows_;
  double pa = 1.0;
  if (!headless_) {
    auto s = term::size();
    cols = s.cols;
    rows = s.rows;
    if (s.xpix > 0 && s.ypix > 0) {
      double cellW = (double)s.xpix / s.cols, cellH = (double)s.ypix / s.rows;
      pa = cellH / (2 * cellW);
    }
  }
  scr_.resize(cols, rows);
  bool side = showUI_ && !headless_ && cols >= 70 && rows >= 14;
  sideW_ = side ? (cols >= 120 ? 40 : 34) : 0;
  sideX_ = cols - sideW_;
  if (showUI_ && !headless_) {
    cx_ = 1;
    cy_ = 1;
    cw_ = std::max(4, cols - sideW_ - 2);
    ch_ = std::max(2, rows - 3);
  } else {
    cx_ = cy_ = 0;
    cw_ = cols;
    ch_ = rows;
  }
  bool braille = renderMode() == 0;
  cpw_ = braille ? 2 : 1;
  cph_ = braille ? 4 : 2;
  cv_.resize(cw_ * cpw_, ch_ * cph_, pa, gZoom_->v);
  Ctx c = ctx();
  scene().resized(c);
}

void App::resetScene() {
  cv_.clearAll();
  Ctx c = ctx();
  scene().reset(c);
  simAcc_ = 0;
}

void App::switchScene(int i) {
  int n = (int)scenes_.size();
  int prevMode = renderMode();
  cur_ = (size_t)(((i % n) + n) % n);
  gScene_->v = (double)cur_;
  sel_ = std::min(sel_, (int)selectable().size() - 1);
  if (renderMode() != prevMode) layout();
  resetScene();
  autoT_ = 0;
}

bool App::selectSceneById(const std::string& id) {
  for (size_t i = 0; i < scenes_.size(); i++)
    if (scenes_[i]->id == id || std::to_string(i + 1) == id) {
      cur_ = i;
      gScene_->v = (double)i;
      return true;
    }
  return false;
}

std::vector<App::Item> App::items() {
  std::vector<Item> v;
  Scene& s = scene();
  v.push_back({Item::PARAM, gScene_, ""});
  int bw = std::max(10, sideW_ - 4);
  for (auto& line : wrap(s.blurb, bw)) v.push_back({Item::TEXT, nullptr, line});
  v.push_back({Item::HEADER, nullptr, "Controls"});
  for (auto& p : s.params)
    if (p.group == "scene") v.push_back({Item::PARAM, &p, ""});
  v.push_back({Item::HEADER, nullptr, "Look"});
  v.push_back({Item::PARAM, s.pTrail, ""});
  for (Param* p : {gRender_, gDither_, gPalette_, gZoom_, gSpeed_, gFps_}) v.push_back({Item::PARAM, p, ""});
  v.push_back({Item::HEADER, nullptr, "Sound"});
  for (Param* p : {s.pInst, s.pScale, s.pRoot, s.pOct, gSound_, gVolume_, gReverb_})
    v.push_back({Item::PARAM, p, ""});
  v.push_back({Item::HEADER, nullptr, "Autoplay"});
  v.push_back({Item::PARAM, gAuto_, ""});
  v.push_back({Item::PARAM, gEvery_, ""});
  return v;
}

std::vector<Param*> App::selectable() {
  std::vector<Param*> out;
  for (auto& it : items())
    if (it.kind == Item::PARAM) out.push_back(it.p);
  return out;
}

void App::toast(const std::string& s) {
  toast_ = s;
  toastUntil_ = now_ + 1.6;
}

void App::changed(Param* p) {
  if (p == gScene_) {
    switchScene(p->i());
    toast(scene().title);
    return;
  }
  if (p == gRender_ || p == gZoom_) layout();
  else if (p == gPalette_) resetScene();
  else if (p->resets) resetScene();
  audio_.volume = (float)gVolume_->v;
  audio_.reverb = (float)gReverb_->v;
  audio_.mute = !gSound_->on();
  if (!sideW_) toast(p->label + "  " + p->text());
}

void App::flushNotes() {
  if (notes_.empty()) return;
  noteCount_ += (long)notes_.size();
  if (!gSound_->on() && !offline_) {
    notes_.clear();
    return;
  }
  // Merge duplicates, then keep the loudest few.
  std::map<int, Note> merged;
  for (auto& n : notes_) {
    auto it = merged.find(n.deg);
    if (it == merged.end()) merged[n.deg] = n;
    else {
      it->second.vel = std::max(it->second.vel, n.vel);
      it->second.pan = (it->second.pan + n.pan) / 2;
    }
  }
  std::vector<Note> list;
  for (auto& [d, n] : merged) list.push_back(n);
  std::sort(list.begin(), list.end(), [](const Note& a, const Note& b) { return a.vel > b.vel; });
  if (list.size() > 10) list.resize(10);
  float k = 1.f / std::sqrt(std::max(1.f, list.size() / 2.f));
  Scene& s = scene();
  for (auto& n : list) {
    NoteMsg m;
    m.freq = (float)degreeToFreq(n.deg, s.pScale->i(), s.pRoot->i(), s.pOct->i());
    m.vel = n.vel * k;
    m.pan = n.pan;
    m.inst = s.pInst->i();
    if (offline_) offline_->play(m);
    else audio_.push(m);
  }
  notes_.clear();
}

void App::tick(double dt) {
  Ctx c = ctx();
  Scene& s = scene();
  if (!paused_) {
    simAcc_ += std::min(dt, 0.1) * gSpeed_->v;
    int steps = 0;
    while (simAcc_ >= kDt && steps < 480) {
      s.step(c, kDt);
      simAcc_ -= kDt;
      steps++;
    }
    if (steps >= 480) simAcc_ = 0;
    cv_.fadeTrail(std::pow(s.pTrail->v, dt * 60));
  }
  cv_.clearLive();
  s.draw(c, cv_);
  cv_.composite();
  flushNotes();
  if (gAuto_->on() && !paused_ && !headless_) {
    autoT_ += dt;
    if (autoT_ >= gEvery_->v) {
      int n = (int)scenes_.size();
      int next = (int)cur_;
      while (n > 1 && next == (int)cur_) next = rng_.irange(0, n - 1);
      for (auto& p : scenes_[next]->params) p.randomize(rng_);
      switchScene(next);
      toast("autoplay: " + scene().title);
    }
  }
}

void App::drawBox(int x, int y, int w, int h, const std::string& title, const std::string& right) {
  if (w < 2 || h < 2) return;
  scr_.put(x, y, U'╭', C_BORDER);
  scr_.put(x + w - 1, y, U'╮', C_BORDER);
  scr_.put(x, y + h - 1, U'╰', C_BORDER);
  scr_.put(x + w - 1, y + h - 1, U'╯', C_BORDER);
  for (int i = x + 1; i < x + w - 1; i++) {
    scr_.put(i, y, U'─', C_BORDER);
    scr_.put(i, y + h - 1, U'─', C_BORDER);
  }
  for (int j = y + 1; j < y + h - 1; j++) {
    scr_.put(x, j, U'│', C_BORDER);
    scr_.put(x + w - 1, j, U'│', C_BORDER);
  }
  if (!title.empty()) scr_.text(x + 2, y, " " + title + " ", C_TITLE, DEF, BOLD, w - 4);
  if (!right.empty()) {
    int n = utf8Len(right) + 2;
    scr_.text(x + w - 2 - n, y, " " + right + " ", C_VALUE, DEF, BOLD);
  }
}

void App::drawParamRow(int x, int y, int w, Param& p, bool selected) {
  uint32_t bg = selected ? C_SELBG : DEF;
  scr_.fill(x, y, w, 1, bg);
  scr_.put(x, y, selected ? U'▌' : U' ', C_VALUE, bg);
  const int lw = std::min(13, w / 2 - 1);
  scr_.text(x + 1, y, padRight(p.label, lw), selected ? 0xf0e4ff : C_LABEL, bg, selected ? BOLD : 0);
  int vx = x + 2 + lw, vw = w - lw - 3;
  hits_.push_back({y, &p, vx, vx + vw});
  std::string val = p.text();
  if (p.kind == Param::Enum) {
    std::string inner = padRight(val, std::max(1, vw - 4));
    scr_.text(vx, y, "◂ ", selected ? C_VALUE : C_DIM, bg);
    scr_.text(vx + 2, y, inner, selected ? C_VALUE : C_LABEL, bg, selected ? BOLD : 0);
    scr_.text(vx + vw - 2, y, " ▸", selected ? C_VALUE : C_DIM, bg);
  } else if (p.kind == Param::Bool) {
    if (p.on()) scr_.text(vx, y, "● on", C_TITLE, bg, BOLD);
    else scr_.text(vx, y, "○ off", C_DIM, bg);
  } else {
    int tw = 6;
    int sw = std::max(3, vw - tw - 1);
    int pos = (int)std::lround(p.frac() * (sw - 1));
    for (int i = 0; i < sw; i++) {
      if (i < pos) scr_.put(vx + i, y, U'━', selected ? C_VALUE : C_FILL, bg);
      else if (i == pos) scr_.put(vx + i, y, U'●', selected ? 0xffffff : C_VALUE, bg);
      else scr_.put(vx + i, y, U'─', C_TRACK, bg);
    }
    std::string t = val;
    int tn = utf8Len(t);
    if (tn > tw) t = t.substr(0, tw);
    scr_.text(vx + sw + 1 + std::max(0, tw - tn), y, t, selected ? C_VALUE : C_LABEL, bg, BOLD);
    hits_.back().x1 = vx + sw;
  }
}

void App::drawSidebar() {
  int x = sideX_, w = sideW_, h = scr_.rows - 1;
  drawBox(x, 0, w, h, "mesmer", std::to_string(cur_ + 1) + "/" + std::to_string(scenes_.size()));
  auto its = items();
  auto sel = selectable();
  sel_ = std::clamp(sel_, 0, (int)sel.size() - 1);
  int selLine = 0, k = 0;
  for (int i = 0; i < (int)its.size(); i++)
    if (its[i].kind == Item::PARAM) {
      if (k == sel_) selLine = i;
      k++;
    }
  int avail = h - 2;
  if (selLine - scroll_ > avail - 2) scroll_ = selLine - avail + 2;
  if (selLine - scroll_ < 1) scroll_ = selLine - 1;
  scroll_ = std::clamp(scroll_, 0, std::max(0, (int)its.size() - avail));
  hits_.clear();
  k = 0;
  for (int i = 0; i < (int)its.size(); i++) {
    bool isSel = false;
    if (its[i].kind == Item::PARAM) isSel = (k++ == sel_);
    int y = 1 + i - scroll_;
    if (y < 1 || y > avail) continue;
    auto& it = its[i];
    switch (it.kind) {
      case Item::PARAM: drawParamRow(x + 1, y, w - 2, *it.p, isSel); break;
      case Item::HEADER: {
        std::string t = " " + it.text + " ";
        scr_.text(x + 2, y, t, C_TITLE, DEF, BOLD);
        for (int c = x + 2 + utf8Len(t); c < x + w - 2; c++) scr_.put(c, y, U'─', 0x3a3150);
        break;
      }
      case Item::TEXT: scr_.text(x + 3, y, it.text, C_DIM, DEF, ITAL, w - 4); break;
      case Item::BLANK: break;
    }
  }
  if (scroll_ > 0) scr_.put(x + w - 2, 1, U'▴', C_DIM);
  if ((int)its.size() - scroll_ > avail) scr_.put(x + w - 2, avail, U'▾', C_DIM);
}

void App::drawStatus() {
  int y = scr_.rows - 1;
  int x = 1;
  auto seg = [&](const std::string& s, uint32_t c, uint8_t a = 0) { x += scr_.text(x, y, s, c, DEF, a); };
  seg(paused_ ? "❚❚ " : "▶ ", paused_ ? C_VALUE : C_TITLE, BOLD);
  seg(std::to_string((int)std::lround(fps_)) + " fps", C_LABEL);
  seg("  ♪ " + std::to_string(audio_.ok() ? audio_.voices.load() : 0), gSound_->on() ? C_LABEL : C_DIM);
  if (!audio_.ok()) seg(" (no audio)", C_DIM);
  if (gAuto_->on()) {
    int left = (int)std::ceil(gEvery_->v - autoT_);
    seg("  auto " + std::to_string(std::max(0, left)) + "s", C_VALUE);
  }
  seg("   ", C_DIM);
  const std::pair<const char*, const char*> keys[] = {
      {"←→", "adjust"}, {"↑↓", "select"}, {"n/p", "scene"}, {"space", "pause"}, {"r", "restart"},
      {"R", "random"},  {"a", "auto"},    {"tab", "hide"},  {"?", "help"},     {"q", "quit"}};
  for (auto& [k, d] : keys) {
    int need = utf8Len(k) + utf8Len(d) + 3;
    if (x + need >= scr_.cols) break;
    seg(k, C_KEY, BOLD);
    seg(std::string(" ") + d + "  ", C_DIM);
  }
}

void App::drawHelp() {
  std::vector<std::pair<std::string, std::string>> rows = {
      {"↑↓  j k", "select a setting"},
      {"←→  h l", "adjust it (shift or H/L: big steps)"},
      {"click/drag", "sliders in the panel; poke the canvas"},
      {"wheel", "panel: adjust   canvas: zoom"},
      {"n p  [ ]", "next / previous scene"},
      {"1-9 0", "jump to scene"},
      {"space  .", "pause, step one frame"},
      {"r  R  d", "restart, randomize, defaults"},
      {"m  c  i", "render mode, palette, instrument"},
      {"s  a", "sound on/off, autoplay"},
      {"+ -  < >", "zoom, sim speed"},
      {"tab  f", "hide the panel (fullscreen)"},
      {"q", "quit (esc closes this)"},
  };
  int w = std::min(scr_.cols - 4, 62), h = std::min(scr_.rows - 2, (int)rows.size() + 5 + ((int)scenes_.size() + 1) / 2);
  int x = (scr_.cols - w) / 2, y = (scr_.rows - h) / 2;
  scr_.fill(x, y, w, h, 0x15111f);
  drawBox(x, y, w, h, "keys", "");
  for (int i = 0; i < h; i++) scr_.setBg(x, y + i, w, 0x15111f);
  int r = y + 1;
  for (auto& [k, d] : rows) {
    if (r >= y + h - 1) break;
    scr_.text(x + 2, r, padRight(k, 12), C_KEY, 0x15111f, BOLD);
    scr_.text(x + 15, r, d, C_LABEL, 0x15111f, 0, w - 17);
    r++;
  }
  r++;
  for (size_t i = 0; i < scenes_.size() && r < y + h - 1; i += 2) {
    for (size_t j = 0; j < 2 && i + j < scenes_.size(); j++) {
      size_t k = i + j;
      std::string key = k < 9 ? std::to_string(k + 1) : (k == 9 ? "0" : " ");
      int cx = x + 2 + (int)j * (w / 2);
      scr_.text(cx, r, key, C_VALUE, 0x15111f, BOLD);
      scr_.text(cx + 2, r, scenes_[k]->title, k == cur_ ? C_TITLE : C_LABEL, 0x15111f, k == cur_ ? BOLD : 0,
                w / 2 - 4);
    }
    r++;
  }
}

void App::compose() {
  scr_.clear();
  if (renderMode() == 0) renderBraille(cv_, scr_, cx_, cy_, cw_, ch_, gDither_->on());
  else renderBlocks(cv_, scr_, cx_, cy_, cw_, ch_);
  Ctx c = ctx();
  Overlay o{scr_, cv_, cx_, cy_, cw_, ch_, cpw_, cph_};
  scene().overlay(c, o);
  if (showUI_ && !headless_) {
    std::string title = std::to_string(cur_ + 1) + " · " + scene().title;
    drawBox(0, 0, cw_ + 2, ch_ + 2, title, paused_ ? "paused" : "");
    if (sideW_) drawSidebar();
    drawStatus();
  }
  if (now_ < toastUntil_ && !toast_.empty()) {
    std::string t = "  " + toast_ + "  ";
    int n = utf8Len(t);
    int x = cx_ + std::max(0, (cw_ - n) / 2);
    scr_.text(x, cy_ + (showUI_ ? 0 : 1), t, C_TITLE, C_TOASTBG, BOLD);
  }
  if (help_) drawHelp();
}

void App::onKey(const Event& e) {
  int k = e.key;
  if (help_) {
    help_ = false;
    if (k == '?' || k == K_ESC) return;
  }
  auto sel = selectable();
  auto adjust = [&](int dir, bool big) {
    if (sel.empty()) return;
    Param* p = sel[std::clamp(sel_, 0, (int)sel.size() - 1)];
    p->nudge(dir, big);
    changed(p);
  };
  auto cycle = [&](Param* p) {
    p->nudge(1, false);
    changed(p);
    toast(p->label + "  " + p->text());
  };
  switch (k) {
    case 'q': case 3: running_ = false; break;
    case K_UP: case 'k': sel_ = (sel_ - 1 + (int)sel.size()) % (int)sel.size(); break;
    case K_DOWN: case 'j': sel_ = (sel_ + 1) % (int)sel.size(); break;
    case K_HOME: sel_ = 0; break;
    case K_END: sel_ = (int)sel.size() - 1; break;
    case K_LEFT: case 'h': adjust(-1, e.shift); break;
    case K_RIGHT: case 'l': adjust(1, e.shift); break;
    case 'H': adjust(-1, true); break;
    case 'L': adjust(1, true); break;
    case 'n': case ']': case K_PGDN:
      switchScene((int)cur_ + 1);
      toast(scene().title);
      break;
    case 'p': case '[': case K_PGUP:
      switchScene((int)cur_ - 1);
      toast(scene().title);
      break;
    case ' ':
      paused_ = !paused_;
      toast(paused_ ? "paused" : "playing");
      break;
    case '.':
      if (paused_) {
        Ctx c = ctx();
        for (int i = 0; i < 4; i++) scene().step(c, kDt);
      }
      break;
    case 'r':
      resetScene();
      toast("restart");
      break;
    case 'R':
      for (auto& p : scene().params) p.randomize(rng_);
      resetScene();
      toast("randomized");
      break;
    case 'd':
      for (auto& p : scene().params) p.v = p.def;
      resetScene();
      toast("defaults");
      break;
    case 's': cycle(gSound_); break;
    case 'm': cycle(gRender_); break;
    case 'c': cycle(gPalette_); break;
    case 'i': cycle(scene().pInst); break;
    case 'a':
      cycle(gAuto_);
      autoT_ = 0;
      break;
    case K_TAB: case 'f':
      showUI_ = !showUI_;
      layout();
      scr_.invalidate();
      break;
    case '?': help_ = true; break;
    case '+': case '=':
      gZoom_->nudge(1, false);
      changed(gZoom_);
      break;
    case '-': case '_':
      gZoom_->nudge(-1, false);
      changed(gZoom_);
      break;
    case '>': case '.' + 0x100:
      gSpeed_->nudge(1, false);
      toast("speed " + gSpeed_->text());
      break;
    case '<':
      gSpeed_->nudge(-1, false);
      toast("speed " + gSpeed_->text());
      break;
    default:
      if (k >= '1' && k <= '9') {
        switchScene(k - '1');
        toast(scene().title);
      } else if (k == '0') {
        switchScene(9);
        toast(scene().title);
      }
  }
}

void App::onMouse(const Event& e) {
  bool inSide = sideW_ && e.mx >= sideX_;
  if (e.wheel) {
    if (inSide) {
      for (auto& h : hits_)
        if (h.y == e.my) {
          auto sel = selectable();
          for (size_t i = 0; i < sel.size(); i++)
            if (sel[i] == h.p) sel_ = (int)i;
          h.p->nudge(-e.wheel, false);
          changed(h.p);
        }
    } else {
      gZoom_->nudge(-e.wheel, false);
      changed(gZoom_);
    }
    return;
  }
  if (e.button != 0 || !e.press) {
    if (!e.press) dragParam_ = nullptr;
    return;
  }
  if (inSide) {
    for (auto& h : hits_) {
      if (h.y != e.my && !(e.drag && h.p == dragParam_)) continue;
      if (e.drag && h.p != dragParam_) continue;
      auto sel = selectable();
      for (size_t i = 0; i < sel.size(); i++)
        if (sel[i] == h.p) sel_ = (int)i;
      Param* p = h.p;
      if (p->kind == Param::Float || p->kind == Param::Int) {
        if (e.mx >= h.x0 - 1 && e.mx <= h.x1 + 1) {
          double f = (double)(e.mx - h.x0) / std::max(1, h.x1 - h.x0 - 1);
          double before = p->v;
          p->setFrac(f);
          dragParam_ = p;
          if (p->v != before) changed(p);
        }
      } else if (!e.drag && e.mx >= h.x0) {
        if (p->kind == Param::Enum) p->nudge(e.mx < (h.x0 + h.x1) / 2 ? -1 : 1, false);
        else p->nudge(1, false);
        changed(p);
      }
      break;
    }
    return;
  }
  if (e.mx >= cx_ && e.mx < cx_ + cw_ && e.my >= cy_ && e.my < cy_ + ch_) {
    if (e.drag && now_ - lastClick_ < 0.06) return;
    lastClick_ = now_;
    V2 w = cv_.toWorld((e.mx - cx_ + 0.5) * cpw_, (e.my - cy_ + 0.5) * cph_);
    Ctx c = ctx();
    scene().click(c, w);
  }
}

bool App::applyOverride(const std::string& kv) {
  auto eq = kv.find('=');
  if (eq == std::string::npos) return false;
  std::string k = kv.substr(0, eq), v = kv.substr(eq + 1);
  Param* p = nullptr;
  if (k.rfind("g.", 0) == 0) {
    for (auto& g : globals_)
      if (g.key == k.substr(2)) p = &g;
  } else {
    p = scene().find(k);
  }
  if (!p) return false;
  if (p->kind == Param::Enum) {
    for (size_t i = 0; i < p->opts.size(); i++)
      if (p->opts[i] == v) {
        p->set((double)i);
        return true;
      }
  }
  p->set(std::atof(v.c_str()));
  return true;
}

void App::load() {
  std::ifstream in(configPath());
  std::string line;
  std::string sceneId;
  while (std::getline(in, line)) {
    auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    std::string k = line.substr(0, eq);
    double v = std::atof(line.c_str() + eq + 1);
    if (k == "scene") {
      sceneId = line.substr(eq + 1);
      continue;
    }
    auto dot = k.find('.');
    if (dot == std::string::npos) continue;
    std::string owner = k.substr(0, dot), key = k.substr(dot + 1);
    if (owner == "g") {
      for (auto& g : globals_)
        if (g.key == key) g.set(v);
      continue;
    }
    for (auto& s : scenes_)
      if (s->id == owner)
        if (Param* p = s->find(key)) p->set(v);
  }
  gAuto_->v = 0;  // autoplay always starts off
  if (!sceneId.empty()) selectSceneById(sceneId);
}

void App::save() {
  std::string path = configPath();
  std::string dir = path.substr(0, path.rfind('/'));
  std::string parent = dir.substr(0, dir.rfind('/'));
  ::mkdir(parent.c_str(), 0755);
  ::mkdir(dir.c_str(), 0755);
  std::ofstream out(path);
  if (!out) return;
  out << "scene=" << scene().id << "\n";
  for (auto& g : globals_)
    if (&g != gScene_) out << "g." << g.key << "=" << g.v << "\n";
  for (auto& s : scenes_)
    for (auto& p : s->params) out << s->id << "." << p.key << "=" << p.v << "\n";
}

int App::run(const std::string& startScene) {
  load();
  if (!startScene.empty() && !selectSceneById(startScene)) {
    std::fprintf(stderr, "mesmer: no scene '%s' (try --list)\n", startScene.c_str());
    return 1;
  }
  if (!term::init()) {
    std::fprintf(stderr, "mesmer: needs an interactive terminal\n");
    return 1;
  }
  // Library chatter on stderr would scribble over the screen.
  if (const char* h = std::getenv("HOME")) {
    std::string log = std::string(h) + "/.cache/mesmer.log";
    if (!std::freopen(log.c_str(), "w", stderr)) std::freopen("/dev/null", "w", stderr);
  }
  audio_.open();
  audio_.volume = (float)gVolume_->v;
  audio_.reverb = (float)gReverb_->v;
  audio_.mute = !gSound_->on();
  layout();
  resetScene();
  double last = nowSec(), next = last, fpsAcc = 0;
  int fpsN = 0;
  std::string out;
  while (running_ && !term::quit) {
    now_ = nowSec();
    double dt = now_ - last;
    last = now_;
    fpsAcc += dt;
    if (++fpsN >= 20) {
      fps_ = fpsN / fpsAcc;
      fpsAcc = 0;
      fpsN = 0;
    }
    if (term::resized) {
      term::resized = 0;
      layout();
    }
    tick(dt);
    compose();
    out.clear();
    scr_.render(out);
    term::write(out);
    double frame = 1.0 / std::atof(gFps_->opts[gFps_->i()].c_str());
    next += frame;
    double t = nowSec();
    if (next < t - frame) next = t;
    // Wait for the next frame, handling input as it arrives.
    while (running_) {
      t = nowSec();
      int ms = (int)((next - t) * 1000);
      auto evs = term::read(std::max(0, ms));
      for (auto& e : evs) {
        now_ = nowSec();
        if (e.type == Event::KEY) onKey(e);
        else onMouse(e);
      }
      if (nowSec() >= next || term::resized || term::quit) break;
    }
  }
  save();
  audio_.close();
  term::restore();
  return 0;
}

int App::shot(const std::string& id, double seconds, const std::string& path, int cols, int rows,
              const std::vector<std::string>& overrides) {
  headless_ = true;
  showUI_ = false;
  hcols_ = cols;
  hrows_ = rows;
  if (!selectSceneById(id)) {
    std::fprintf(stderr, "no scene %s\n", id.c_str());
    return 1;
  }
  for (auto& o : overrides)
    if (!applyOverride(o)) std::fprintf(stderr, "ignored override %s\n", o.c_str());
  layout();
  resetScene();
  int frames = (int)(seconds * 60);
  for (int i = 0; i < frames; i++) {
    now_ = i / 60.0;
    tick(1.0 / 60);
  }
  compose();
  // Each cell becomes 8x16 pixels; braille dots are 3x3 squares.
  const int CW = 8, CH = 16;
  int W = scr_.cols * CW, H = scr_.rows * CH;
  std::vector<uint8_t> img((size_t)W * H * 3, 0);
  auto setPx = [&](int x, int y, uint32_t c) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    size_t i = ((size_t)y * W + x) * 3;
    img[i] = (c >> 16) & 255;
    img[i + 1] = (c >> 8) & 255;
    img[i + 2] = c & 255;
  };
  auto rectPx = [&](int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++)
      for (int k = x; k < x + w; k++) setPx(k, j, c);
  };
  for (int y = 0; y < scr_.rows; y++)
    for (int x = 0; x < scr_.cols; x++) {
      const Cell& c = scr_.at(x, y);
      int px = x * CW, py = y * CH;
      uint32_t fg = c.fg == DEF ? 0xc0c0c0 : c.fg;
      if (c.bg != DEF) rectPx(px, py, CW, CH, c.bg);
      if (c.ch >= 0x2800 && c.ch <= 0x28FF) {
        int m = (int)(c.ch - 0x2800);
        const int bits[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
        for (int dy = 0; dy < 4; dy++)
          for (int dx = 0; dx < 2; dx++)
            if (m & bits[dy][dx]) rectPx(px + 1 + dx * 4, py + 1 + dy * 4, 3, 3, fg);
      } else if (c.ch == U'▀') {
        rectPx(px, py, CW, CH / 2, fg);
      } else if (c.ch == U'▄') {
        rectPx(px, py + CH / 2, CW, CH / 2, fg);
      } else if (c.ch != U' ') {
        rectPx(px + 1, py + 3, CW - 2, CH - 6, fg);
      }
    }
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return 1;
  std::fprintf(f, "P6\n%d %d\n255\n", W, H);
  std::fwrite(img.data(), 1, img.size(), f);
  std::fclose(f);
  std::printf("%s: %d frames, canvas %dx%d px, world %.2fx%.2f, notes %ld\n", scene().id.c_str(), frames, cv_.w,
              cv_.h, cv_.hw * 2, cv_.hh * 2, noteCount_);
  return 0;
}

int App::wav(const std::string& id, double seconds, const std::string& path,
             const std::vector<std::string>& overrides) {
  headless_ = true;
  showUI_ = false;
  if (!selectSceneById(id)) return 1;
  for (auto& o : overrides) applyOverride(o);
  offline_ = std::make_unique<Synth>(48000);
  offline_->volume = (float)gVolume_->v;
  offline_->reverb = (float)gReverb_->v;
  layout();
  resetScene();
  int frames = (int)(seconds * 60);
  std::vector<float> buf(800 * 2);
  std::vector<int16_t> pcm;
  pcm.reserve((size_t)frames * 1600);
  for (int i = 0; i < frames; i++) {
    tick(1.0 / 60);
    offline_->render(buf.data(), 800);
    for (float s : buf) pcm.push_back((int16_t)std::lround(std::clamp(s, -1.f, 1.f) * 32767));
  }
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return 1;
  auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
  auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
  uint32_t data = (uint32_t)(pcm.size() * 2);
  std::fwrite("RIFF", 1, 4, f);
  u32(36 + data);
  std::fwrite("WAVEfmt ", 1, 8, f);
  u32(16);
  u16(1);
  u16(2);
  u32(48000);
  u32(48000 * 4);
  u16(4);
  u16(16);
  std::fwrite("data", 1, 4, f);
  u32(data);
  std::fwrite(pcm.data(), 2, pcm.size(), f);
  std::fclose(f);
  return 0;
}
