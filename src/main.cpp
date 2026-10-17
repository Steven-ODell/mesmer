// mesmer: mesmerizing physics toys with sound, in the terminal.
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "app.hpp"

namespace {
void usage() {
  std::puts(
      "usage: mesmer [scene]\n"
      "       mesmer --list\n"
      "       mesmer --params <scene>\n"
      "       mesmer --shot <scene> <seconds> <out.ppm> [cols rows] [key=value ...]\n"
      "       mesmer --wav  <scene> <seconds> <out.wav> [key=value ...]\n"
      "\n"
      "scene is an id from --list or a number. key=value overrides a scene param,\n"
      "g.key=value a global one (g.palette, g.render, g.zoom ...).");
}
}  // namespace

int main(int argc, char** argv) {
  std::vector<std::string> a(argv + 1, argv + argc);
  if (!a.empty() && (a[0] == "-h" || a[0] == "--help")) {
    usage();
    return 0;
  }
  if (!a.empty() && a[0] == "--list") {
    int i = 1;
    for (auto& s : App::sceneList()) std::printf("%2d  %s\n", i++, s.c_str());
    return 0;
  }
  if (a.size() >= 2 && a[0] == "--params") return App::printParams(a[1]);
  if (!a.empty() && a[0] == "--shot") {
    if (a.size() < 4) {
      usage();
      return 1;
    }
    int cols = 160, rows = 48;
    size_t k = 4;
    if (a.size() >= 6 && std::isdigit((unsigned char)a[4][0]) && std::isdigit((unsigned char)a[5][0])) {
      cols = std::atoi(a[4].c_str());
      rows = std::atoi(a[5].c_str());
      k = 6;
    }
    App app;
    return app.shot(a[1], std::atof(a[2].c_str()), a[3], cols, rows, {a.begin() + (long)k, a.end()});
  }
  if (!a.empty() && a[0] == "--wav") {
    if (a.size() < 4) {
      usage();
      return 1;
    }
    App app;
    return app.wav(a[1], std::atof(a[2].c_str()), a[3], {a.begin() + 4, a.end()});
  }
  App app;
  return app.run(a.empty() ? "" : a[0]);
}
