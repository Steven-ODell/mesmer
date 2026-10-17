#include "../scene.hpp"

std::unique_ptr<Scene> makeBounce();
std::unique_ptr<Scene> makeEscape();
std::unique_ptr<Scene> makeArcs();
std::unique_ptr<Scene> makePendulums();
std::unique_ptr<Scene> makeBlackHole();
std::unique_ptr<Scene> makeGravity();
std::unique_ptr<Scene> makeTerritory();
std::unique_ptr<Scene> makeArena();
std::unique_ptr<Scene> makePlinko();
std::unique_ptr<Scene> makeChaos();
std::unique_ptr<Scene> makeMirror();
std::unique_ptr<Scene> makeHarmonograph();
std::unique_ptr<Scene> makeResonance();
std::unique_ptr<Scene> makeRain();

std::vector<std::unique_ptr<Scene>> makeScenes() {
  std::vector<std::unique_ptr<Scene>> s;
  s.push_back(makeBounce());
  s.push_back(makeEscape());
  s.push_back(makeArcs());
  s.push_back(makePendulums());
  s.push_back(makeBlackHole());
  s.push_back(makeGravity());
  s.push_back(makeTerritory());
  s.push_back(makeArena());
  s.push_back(makePlinko());
  s.push_back(makeChaos());
  s.push_back(makeMirror());
  s.push_back(makeHarmonograph());
  s.push_back(makeResonance());
  s.push_back(makeRain());
  return s;
}
