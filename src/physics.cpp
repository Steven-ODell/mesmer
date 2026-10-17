#include "physics.hpp"

int Shape::edgeAt(double phi) const {
  double u = wrap01(phi / TAU);
  return std::min(sides - 1, (int)(u * sides));
}

V2 Shape::boundary(double phi) const {
  if (circle()) return c + polar(R, phi + rot);
  int e = edgeAt(phi);
  double na = (2 * e + 1) * PI / sides;
  double d = inradius() / std::cos(phi - na);
  return c + polar(d, phi + rot);
}

std::vector<V2> Shape::outline(double ppu) const {
  std::vector<V2> pts;
  if (gapHalf <= 0) {
    if (circle()) {
      int n = std::clamp((int)(TAU * R * ppu / 2.5), 24, 900);
      for (int i = 0; i < n; i++) pts.push_back(c + polar(R, rot + TAU * i / n));
    } else {
      for (int i = 0; i < sides; i++) pts.push_back(vertex(i));
    }
    return pts;
  }
  double a0 = gapAt + gapHalf, a1 = gapAt - gapHalf + TAU;
  if (circle()) {
    int n = std::clamp((int)((a1 - a0) * R * ppu / 2.5), 8, 900);
    for (int i = 0; i <= n; i++) pts.push_back(boundary(a0 + (a1 - a0) * i / n));
    return pts;
  }
  pts.push_back(boundary(a0));
  // Vertices strictly between a0 and a1, walking forward.
  double step = TAU / sides;
  double first = std::ceil(a0 / step + 1e-9) * step;
  for (double a = first; a < a1 - 1e-9; a += step) pts.push_back(boundary(a));
  pts.push_back(boundary(a1));
  return pts;
}

namespace {
void respond(const Shape& s, V2& v, V2 n, V2 cp, double e, bool moveWall, Hit& h, int side, double ang) {
  V2 vw = moveWall ? perp(cp - s.c) * s.omega : V2{0, 0};
  V2 vr = v - vw;
  double vn = dot(vr, n);
  if (vn <= 0) return;
  vr -= n * ((1 + e) * vn);
  v = vr + vw;
  if ((1 + e) * vn > h.impulse) {
    h.hit = true;
    h.impulse = (1 + e) * vn;
    h.side = side;
    h.angle = ang;
    h.point = cp;
    h.normal = n;
  }
}
}  // namespace

Hit collideInside(const Shape& s, V2& p, V2& v, double r, double e, bool moveWall) {
  Hit h;
  if (s.circle()) {
    V2 d = p - s.c;
    double dist = len(d);
    if (dist + r > s.R && dist > 1e-9) {
      V2 n = d / dist;
      double ang = wrap01((std::atan2(n.y, n.x) - s.rot) / TAU) * TAU;
      if (!s.inGap(ang)) {
        p -= n * (dist + r - s.R);
        respond(s, v, n, s.c + n * s.R, e, moveWall, h, std::min(11, (int)(ang / TAU * 12)), ang);
      }
    }
  } else {
    double a = s.inradius();
    for (int i = 0; i < s.sides; i++) {
      double na = (2 * i + 1) * PI / s.sides;
      V2 nl = polar(1, na);
      V2 pl = rot(p - s.c, -s.rot);
      double di = dot(pl, nl);
      double pen = di + r - a;
      if (pen <= 0) continue;
      V2 cpl = pl - nl * (di - a);
      double ang = wrap01(std::atan2(cpl.y, cpl.x) / TAU) * TAU;
      if (s.inGap(ang)) continue;
      // Only the part of the line that is actually this edge.
      double half = s.R * std::sin(PI / s.sides);
      V2 tl = perp(nl);
      if (std::fabs(dot(cpl, tl)) > half + r) continue;
      V2 nw = rot(nl, s.rot);
      p -= nw * pen;
      respond(s, v, nw, s.c + rot(cpl, s.rot), e, moveWall, h, i, ang);
    }
  }
  // Gap ends behave like posts.
  if (s.gapHalf > 0) {
    for (int k = -1; k <= 1; k += 2) {
      double ga = s.gapAt + k * s.gapHalf;
      V2 E = s.boundary(ga);
      V2 d = p - E;
      double dl = len(d);
      if (dl < r && dl > 1e-9) {
        V2 n = d / dl;
        p = E + n * r;
        respond(s, v, -n, E, e, moveWall, h, s.circle() ? 0 : s.edgeAt(ga), ga);
      }
    }
  }
  return h;
}

bool escaped(const Shape& s, V2 p, double margin) {
  if (s.circle()) return len(p - s.c) > s.R + margin;
  V2 pl = rot(p - s.c, -s.rot);
  double a = s.inradius();
  for (int i = 0; i < s.sides; i++)
    if (dot(pl, polar(1, (2 * i + 1) * PI / s.sides)) > a + margin) return true;
  return false;
}

double collideBalls(V2& p1, V2& v1, double r1, double m1, V2& p2, V2& v2, double r2, double m2, double e) {
  V2 d = p2 - p1;
  double dist2 = len2(d), rs = r1 + r2;
  if (dist2 >= rs * rs || dist2 < 1e-14) return 0;
  double dist = std::sqrt(dist2);
  V2 n = d / dist;
  double pen = rs - dist;
  double inv = 1 / (m1 + m2);
  p1 -= n * (pen * m2 * inv);
  p2 += n * (pen * m1 * inv);
  double vn = dot(v1 - v2, n);
  if (vn <= 0) return 0;
  double j = (1 + e) * vn * m1 * m2 * inv;
  v1 -= n * (j / m1);
  v2 += n * (j / m2);
  return (1 + e) * vn;
}

void Particles::burst(Rng& rng, V2 at, int n, double speed, Rgb col, double life, double size) {
  for (int i = 0; i < n; i++) {
    V2 v = rng.dir() * (speed * rng.uni(0.2, 1.0));
    emit(at, v, mix(col, WHITE, rng.uni(0, 0.35)), life * rng.uni(0.5, 1.0), size);
  }
}

void Particles::emit(V2 at, V2 vel, Rgb col, double life, double size) {
  if (list.size() > 6000) return;
  Particle p;
  p.p = p.prev = at;
  p.v = vel;
  p.c = col;
  p.life = p.max = (float)life;
  p.size = (float)size;
  list.push_back(p);
}

void Particles::step(double dt) {
  double k = std::exp(-drag * dt);
  for (auto& p : list) {
    p.v.y += gravity * dt;
    p.v *= k;
    p.p += p.v * dt;
    p.life -= (float)dt;
  }
  list.erase(std::remove_if(list.begin(), list.end(), [](const Particle& p) { return p.life <= 0; }), list.end());
}

void Particles::draw(Canvas& cv) {
  for (auto& p : list) {
    double a = std::clamp(p.life / p.max, 0.f, 1.f);
    if (p.size > 0) cv.disk(LIVE, p.p, p.size * (0.4 + 0.6 * a), p.c, a);
    else cv.dot(LIVE, p.p, p.c, a);
    cv.line(TRAIL, p.prev, p.p, 1, p.c, a * 0.6);
    p.prev = p.p;
  }
}
