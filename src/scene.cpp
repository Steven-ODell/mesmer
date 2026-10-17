#include "scene.hpp"

#include "music.hpp"
#include "synth.hpp"

namespace {
int indexOf(const std::vector<std::string>& v, const char* s) {
  for (size_t i = 0; i < v.size(); i++)
    if (v[i] == s) return (int)i;
  return 0;
}
}  // namespace

Param& Scene::addF(const std::string& key, const std::string& label, double lo, double hi, double def, double step,
                   int decimals) {
  Param p;
  p.key = key;
  p.label = label;
  p.kind = Param::Float;
  p.lo = lo;
  p.hi = hi;
  p.v = p.def = def;
  p.step = step;
  p.decimals = decimals;
  params.push_back(p);
  return params.back();
}

Param& Scene::addI(const std::string& key, const std::string& label, int lo, int hi, int def) {
  Param p;
  p.key = key;
  p.label = label;
  p.kind = Param::Int;
  p.lo = lo;
  p.hi = hi;
  p.v = p.def = def;
  p.step = 1;
  params.push_back(p);
  return params.back();
}

Param& Scene::addB(const std::string& key, const std::string& label, bool def) {
  Param p;
  p.key = key;
  p.label = label;
  p.kind = Param::Bool;
  p.lo = 0;
  p.hi = 1;
  p.v = p.def = def;
  p.step = 1;
  params.push_back(p);
  return params.back();
}

Param& Scene::addE(const std::string& key, const std::string& label, std::vector<std::string> opts, int def) {
  Param p;
  p.key = key;
  p.label = label;
  p.kind = Param::Enum;
  p.opts = std::move(opts);
  p.lo = 0;
  p.hi = (double)p.opts.size() - 1;
  p.v = p.def = def;
  p.step = 1;
  params.push_back(p);
  return params.back();
}

void Scene::finish(double trail, const char* inst, const char* scale, int octave, int root) {
  pTrail = &addF("trail", "Trails", 0, 0.998, trail, 0.005, 3);
  pTrail->group = "look";
  pTrail->rnd = false;
  pInst = &addE("inst", "Instrument", instrumentNames(), indexOf(instrumentNames(), inst));
  pInst->group = "sound";
  pInst->rnd = false;
  pScale = &addE("scale", "Scale", scaleNames(), indexOf(scaleNames(), scale));
  pScale->group = "sound";
  pRoot = &addE("root", "Key", rootNames(), root);
  pRoot->group = "sound";
  pOct = &addI("octave", "Octave", 3, 6, octave);
  pOct->group = "sound";
  pOct->rnd = false;
}
