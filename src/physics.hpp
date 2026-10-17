// Shared physics: balls inside spinning polygons/circles (with optional gaps),
// ball-ball collisions, and a simple spark particle system.
#pragma once

#include <vector>

#include "canvas.hpp"
#include "core.hpp"

// Regular polygon (sides >= 3) or circle (sides < 3) centered at c.
// Angles in "local" space are measured from the shape's rotation.
struct Shape {
  V2 c{0, 0};
  double R = 1;
  int sides = 0;
  double rot = 0, omega = 0;
  double gapAt = 0, gapHalf = 0;  // gap center (local angle) and half width; 0 = closed

  bool circle() const { return sides < 3; }
  double inradius() const { return circle() ? R : R * std::cos(PI / sides); }
  int edgeAt(double phi) const;  // local angle -> edge index
  V2 boundary(double phi) const;  // local angle -> world point on the outline
  bool inGap(double phi) const { return gapHalf > 0 && std::fabs(wrapAngle(phi - gapAt)) < gapHalf; }
  std::vector<V2> outline(double pxPerUnit) const;  // open polyline when there is a gap
  V2 vertex(int i) const { return c + polar(R, rot + TAU * i / sides); }
};

struct Hit {
  bool hit = false;
  int side = 0;       // edge index, or 1 of 12 sectors for circles
  double angle = 0;   // local angle of the contact
  double impulse = 0; // normal speed change
  V2 point, normal;
};

// Keeps a ball of radius r inside s. e is restitution. With moveWall the
// spinning wall's velocity is transferred to the ball.
Hit collideInside(const Shape& s, V2& p, V2& v, double r, double e, bool moveWall = true);
// Ball center is outside the shape by more than margin.
bool escaped(const Shape& s, V2 p, double margin);
// Elastic-ish collision between two balls. Returns impulse (0 if none).
double collideBalls(V2& p1, V2& v1, double r1, double m1, V2& p2, V2& v2, double r2, double m2, double e);

struct Particle {
  V2 p, v, prev;
  Rgb c;
  float life = 1, max = 1, size = 0;
};

class Particles {
 public:
  std::vector<Particle> list;
  double gravity = 0, drag = 0.8;

  void burst(Rng& rng, V2 at, int n, double speed, Rgb col, double life, double size = 0);
  void emit(V2 at, V2 vel, Rgb col, double life, double size = 0);
  void step(double dt);
  void draw(Canvas& cv);
  void clear() { list.clear(); }
};
