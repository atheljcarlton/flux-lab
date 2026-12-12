#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include <commdlg.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <numeric>
#include <string>
#include <vector>
#include <windows.h>
#include <windowsx.h>
using namespace std;
#include "engine.hpp"
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
using Clock = chrono::steady_clock;
int width = 1440, height = 900, view = 1100, sel = 0, phase = 0, cursor = 0,
    stride = 1, speed = 6, slice = -1, hover = -1, scroll = 0;
bool playing = false, follow = true, all = false, isolate = false, guide = true,
     edit = false, drag = false, shiftPan = false, dirty = true,
     showList = false;
string input, errorMsg;
D yaw = -.36, pitch = .26, scale = 14, goalScale = 14;
V center, goal;
POINT last{}, down{}, mouse{};
HWND win;
HDC dc;
HGLRC rc;
GLuint fonts[4];
using C = unsigned;
const C bg = 0x090f19, panel = 0x101927, border = 0x253246, ink = 0xe6eefb,
        muted = 0x93a8bf, mint = 0x60eac6, blue = 0x6dbdff, gold = 0xffc477,
        pink = 0xff87ad, violet = 0xb69aff;
string num(D x, int p = 17) {
  ostringstream s;
  s << setprecision(p) << x;
  return s.str();
}
string I(int i) { return to_string(i); }
string dims(int t) {
  auto &a = ts[t];
  return I(a.r) + " x " + I(a.c) + (a.d > 1 ? " x " + I(a.d) : "");
}
string label(int id) {
  if (id < 0)
    return "-";
  auto &a = ts[n[id].t];
  int v = id - a.first;
  return a.name + " [" + I(v / (a.c * a.d)) + "," + I(v / a.d % a.c) +
         (a.d > 1 ? "," + I(v % a.d) : "") + "]";
}
string phrase() {
  string s;
  for (int i : ids)
    s += (s.empty() ? "" : " ") + vocab[i];
  return s;
}
C tint(int t) {
  auto &a = ts[t];
  if (a.weight >= 0)
    return gold;
  if (a.center.y < 30)
    return mint;
  if (a.center.y < 104)
    return blue;
  if (a.center.y < 270)
    return a.center.x < 0 ? mint : violet;
  if (a.center.y < 460)
    return pink;
  return blue;
}
void color(C c, D a = 1, D m = 1) {
  glColor4d((c >> 16) * m / 255., ((c >> 8) & 255) * m / 255.,
            (c & 255) * m / 255., a);
}
void rect(int x, int y, int w, int h, C c, D alpha = 1) {
  color(c, alpha);
  glBegin(GL_QUADS);
  glVertex2i(x, y);
  glVertex2i(x + w, y);
  glVertex2i(x + w, y + h);
  glVertex2i(x, y + h);
  glEnd();
}
void text(int x, int y, string s, C c = ink, int f = 0) {
  color(c);
  glRasterPos3i(x, y + array<int, 4>{14, 12, 21, 14}[f], 0);
  glListBase(fonts[f]);
  glCallLists(GLsizei(s.size()), GL_UNSIGNED_BYTE, s.c_str());
}
struct Hit {
  int x, y, w, h;
  function<void()> fn;
};
vector<Hit> hits;
void button(int x, int y, int w, string s, function<void()> fn, bool on = false,
            int h = 30) {
  bool over =
      mouse.x >= x && mouse.x < x + w && mouse.y >= y && mouse.y < y + h;
  rect(x, y, w, h, on ? 0x1b4947 : over ? 0x283c54 : 0x1a283a);
  text(x + 8, y + (h - 16) / 2, s, on ? mint : ink, 0);
  hits.push_back({x, y, w, h, fn});
}
void wrap(int x, int &y, string s, int maxChars = 39, C c = muted) {
  istringstream in(s);
  string w, line;
  while (in >> w) {
    if (line.size() + w.size() > size_t(maxChars)) {
      text(x, y, line, c);
      line = "";
      y += 19;
    }
    line += w + " ";
  }
  if (line.size())
    text(x, y, line, c);
  y += 23;
}
#include "state.hpp"
V ex, ey, ez;
V rotate(V a) { return ex * a.x + ey * a.y + ez * a.z; }
V project(V a) { return rotate(a - center) * scale + V{view * .5, midY(), 0}; }
V unproject(D x, D y) {
  return V{ex.x * x + ex.y * y, ey.x * x + ey.y * y, ez.x * x + ez.y * y} *
         (1 / scale);
}
int total() {
  return phase == 0   ? int(n.size())
         : phase == 1 ? int(rev.size())
                      : int(W.size());
}
#include "construction.hpp"
int plane = 0;
int focus() {
  return phase == 0 ? cursor : phase == 1 ? rev[cursor].from : pars[cursor];
}
void aim(int t, bool close = false) {
  goal = ts[t].center;
  goalScale = min(view / (ts[t].c + ts[t].d * .55 + 7.),
                  (floorY() - 78) / (ts[t].r + ts[t].d * .5 + 8.));
  if (phase == 2) {
    goal.z = 0;
    goalScale =
        min(view / (ts[t].c * 3. + 12), (floorY() - 90) / (ts[t].r + 10.));
    return;
  }
  if (wiring() && !close) {
    V lo = goal, hi = goal;
    for (int p : ts[t].src) {
      auto q = ts[p].center;
      if (abs(q.y - ts[t].center.y) > 35)
        continue;
      lo.x = min(lo.x, q.x);
      lo.y = min(lo.y, q.y);
      lo.z = min(lo.z, q.z);
      hi.x = max(hi.x, q.x);
      hi.y = max(hi.y, q.y);
      hi.z = max(hi.z, q.z);
    }
    goal = (lo + hi) * .5;
    goal.y -= 1.;
    goalScale = min((view - 150) / (hi.x - lo.x + 23.),
                    (floorY() - 85) / (hi.y - lo.y + 18.));
    goalScale = clamp(goalScale, 3., 30.);
    return;
  }
  if (!close)
    goalScale = min(view / 46., (floorY() - 80) / 31.);
  goalScale = clamp(goalScale, 3., 56.);
}
void syncTo(int id) {
  substep = -1;
  if (!phase)
    cursor = id;
  else if (phase == 1) {
    auto it = lower_bound(rev.begin(), rev.end(), id,
                          [](Event a, int v) { return a.from > v; });
    if (it != rev.end() && it->from == id)
      cursor = int(it - rev.begin());
    else {
      auto q = find_if(rev.begin(), rev.end(),
                       [id](const Event &e) { return e.to == id; });
      if (q == rev.end()) {
        phase = 0;
        cursor = id;
      } else
        cursor = int(q - rev.begin());
    }
  } else if (ts[n[id].t].weight >= 0)
    cursor = ts[n[id].t].weight + id - ts[n[id].t].first;
}
void pick(int id, bool zoom = true) {
  if (id < 0)
    return;
  if (phase == 2 && ts[n[id].t].weight < 0)
    phase = 0;
  playing = false;
  if (stride == 2)
    stride = 0;
  sel = id;
  syncTo(id);
  if (zoom)
    aim(n[id].t, true);
  scroll = 0;
  showList = false;
  slice = -1;
}
void gotoT(int t) {
  t = clamp(t, 0, int(ts.size()) - 1);
  if (phase == 2 && ts[t].weight < 0)
    phase = 0;
  pick(ts[t].first);
  aim(t);
}
void setCursor(int c) {
  substep = -1;
  int old = sel <= loss ? n[sel].t : -1;
  cursor = clamp(c, 0, total() - 1);
  sel = focus();
  slice = -1;
  if (follow && (old != n[sel].t || c == 0)) {
    aim(n[sel].t);
    scroll = 0;
  }
}
void mode(int p) {
  playing = false;
  if (stride == 2)
    stride = 0;
  if (stride == 3 && p != 0)
    stride = 0;
  phase = p;
  plane = 0;
  isolate = false;
  setCursor(0);
  if (p == 2)
    aim(n[sel].t);
}
void startDot() {
  Dot dot(focus());
  if (phase || dot.p < 0)
    return;
  stride = 2;
  playing = false;
  dock = 0;
  follow = true;
  setCursor(dot.term(0));
  aim(dot.p);
  speed = 1;
}
void wireSeek(int index) {
  index = clamp(index, 0, int(events.size()) - 1);
  const auto e = events[index];
  setCursor(e.target);
  substep = e.slot == 2 ? -1 : index;
  pulse = waiting() ? 0 : 1;
}
void beginWires(int t) {
  phase = 0;
  stride = 3;
  playing = false;
  buildView = true;
  follow = true;
  isolate = false;
  showList = false;
  if (dock != 4)
    dock = 0;
  wireSeek(ts[t].first ? writeAt[ts[t].first - 1] + 1 : 0);
  aim(t);
}
void stepSize() {
  playing = false;
  substep = -1;
  if (!phase && stride == 0) {
    stride = 3;
    buildView = true;
    int k = cursor ? writeAt[cursor - 1] + 1 : 0;
    wireSeek(k);
  } else
    stride = stride == 1 || stride == 2 ? 0 : 1;
}
void advance(int d) {
  if (wiring()) {
    int next = eventIndex() + d;
    if (next < 0 || next >= int(events.size())) {
      playing = false;
      return;
    }
    wireSeek(next);
    if (atStop() || next == int(events.size()) - 1)
      playing = false;
    return;
  }

  if (stride == 2) {
    Dot dot(focus());
    if (phase || dot.p < 0) {
      stride = 0;
    } else {
      vector<int> seq;
      for (int k = 0; k < ts[dot.p].d; k++)
        seq.push_back(dot.term(k));
      for (int k = 1; k < ts[dot.p].d; k++)
        seq.push_back(dot.sum(k));
      seq.push_back(dot.out());
      int j = int(find(seq.begin(), seq.end(), cursor) - seq.begin()) + d;
      if (j < 0 || j >= int(seq.size())) {
        playing = false;
        return;
      }
      int next = seq[j];
      if (d > 0 && stopPhase == 0 && cursor < stopAt && next >= stopAt) {
        next = stopAt;
        playing = false;
        stride = 0;
      }
      setCursor(next);
      if (j == int(seq.size()) - 1 && d > 0)
        playing = false;
      return;
    }
  }

  int c = cursor + d;
  if (stride == 1) {
    int t = n[focus()].t;
    while (c >= 0 && c < total()) {
      int id = phase == 0 ? c : phase == 1 ? rev[c].from : pars[c];
      if (n[id].t != t)
        break;
      c += d;
    }
    if (c >= 0 && c < total() && d < 0) {
      auto tid = [&](int i) {
        return n[phase == 0 ? i : phase == 1 ? rev[i].from : pars[i]].t;
      };
      while (c > 0 && tid(c - 1) == tid(c))
        c--;
    }
  }
  if (d > 0 && stopPhase == phase && cursor < stopAt && c >= stopAt) {
    c = stopAt;
    playing = false;
  }
  if (c >= total() || c < 0)
    playing = false;
  setCursor(c);
}
void full() {
  if (phase == 2) {
    aim(n[sel].t);
    return;
  }
  if (!live.empty()) {
    goal = {0, ts.back().center.y / 2, 0};
    goalScale = (floorY() - 90) / (ts.back().center.y + 34);
    return;
  }
  goal = {0, 318, 0};
  goalScale = (floorY() - 85) / 670.;
}
void resetCamera() {
  yaw = -.36;
  pitch = .26;
  aim(n[sel].t);
}
void run(int times) {
  playing = false;
  while (times--)
    train();
  mode(2);
}
struct Vertex {
  float x, y, z;
  unsigned char r, g, b, a;
};
vector<Vertex> boxes, lines;
void vert(vector<Vertex> &v, V p, C c, D alpha = 1, D m = 1) {
  v.push_back({float(p.x), float(p.y), float(p.z),
               (unsigned char)((c >> 16) * m),
               (unsigned char)(((c >> 8) & 255) * m),
               (unsigned char)((c & 255) * m), (unsigned char)(alpha * 255)});
}
void line(V a, V b, C c, D alpha) {
  vert(lines, a, c, alpha);
  vert(lines, b, c, alpha);
}
void renderBatch(vector<Vertex> &v, GLenum mode) {
  if (v.empty())
    return;
  glEnableClientState(GL_VERTEX_ARRAY);
  glEnableClientState(GL_COLOR_ARRAY);
  glVertexPointer(3, GL_FLOAT, sizeof(Vertex), v.data());
  glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertex), &v[0].r);
  glDrawArrays(mode, 0, GLsizei(v.size()));
  glDisableClientState(GL_VERTEX_ARRAY);
  glDisableClientState(GL_COLOR_ARRAY);
  v.clear();
}
void cube(V p, D sz, C c, D m) {
  auto face = [&](V a, V b, V d, D shade) {
    V q = p + d * (d.z > 0 ? sz : -sz);
    a = a * sz;
    b = b * sz;
    for (V pt : {q - a - b, q + a - b, q + a + b, q - a + b})
      vert(boxes, pt, c, 1, m * shade);
  };
  face(ex, ey, ez, .94);
  face(ey, ez, ex, .62);
  face(ex, ez, ey, .77);
}
void wire(V a, V b, C c, D opacity, bool active = false, D extent = 1) {
  V prev = a;
  int count = active ? 28 : 8;
  for (int i = 1; i <= count; i++) {
    D t = extent * D(i) / count, u = 1 - t;
    V next = a * (u * u * (1 + 2 * t)) + b * (t * t * (3 - 2 * t));
    next.y = a.y + (b.y - a.y) * t;
    next.z += t * u * min(30., abs(b.y - a.y) * .18);
    if (abs(b.y - a.y) > 60)
      next.x += t * u * (a.x > 0 ? 95 : -95);
    V p = project(prev), q = project(next);
    line(p, q, c, opacity);
    if (active && i == count * 2 / 3) {
      V dir = q - p;
      D k = hypot(dir.x, dir.y);
      if (k > .01) {
        dir = dir * (7 / k);
        V ort = {dir.y * .6, -dir.x * .6, 0};
        line(q, q - dir + ort, c, 1);
        line(q, q - dir - ort, c, 1);
      }
    }
    prev = next;
  }
}
vector<V> screen;
vector<int> shown;
int pickCell(int x, int y) {
  int hit = -1;
  D best = -1e20;
  if (phase == 2) {
    auto &m = ts[n[pars[cursor]].t];
    for (int j = 0; j <= 2; j++)
      for (int i = m.first; i < m.end; i++) {
        V p = project(n[i].pos + V{(j - 1) * (m.c + 3.), 0, 5});
        if (abs(x - p.x) < scale * .53 && abs(y - p.y) < scale * .53 &&
            p.z > best) {
          best = p.z;
          hit = i;
        }
      }
    return hit;
  }
  for (int id : shown) {
    auto p = screen[id];
    D dx = x - p.x, dy = y - p.y, r = max(3., scale * .51);
    if (abs(dx) < r && abs(dy) < r && p.z > best) {
      best = p.z;
      hit = id;
    }
  }
  return hit;
}
#include "bench.hpp"
#include "ancestry.hpp"
bool visible(int id) {
  if (tracing)
    return ancestry.member[id];
  if (growing() && id > built())
    return false;
  auto &a = ts[n[id].t];
  if (slice >= 0 && n[id].t == n[sel].t && (id - a.first) % a.d != slice)
    return false;
  if (!isolate)
    return true;
  if (id == sel || n[sel].a == id || n[sel].b == id || n[id].a == sel ||
      n[id].b == sel)
    return true;
  return phase == 1 && (id == rev[cursor].from || id == rev[cursor].to);
}
void optimizer() {
  int t = n[pars[cursor]].t;
  auto &a = ts[t];
  int p = pars[cursor];
  shown.clear();
  screen.resize(n.size());
  hover = -1;
  auto pos = [&](int i, int j) {
    return n[i].pos + V{(j - 1) * (a.c + 3.), 0, 5};
  };
  for (int j = 0; j < 3; j++) {
    for (int i = a.first; i < a.end; i++) {
      D value = j == 0 ? n[i].v : j == 1 ? n[i].g : n[i].v - eta * n[i].g;
      V q = project(pos(i, j));
      cube(q, .395 * scale,
           p == i      ? ink
           : value < 0 ? violet
                       : array<C, 3>{gold, pink, mint}[j],
           i == p ? 1
                  : .4 + .59 * min(1., sqrt(abs(value) * (j == 1 ? 10 : 1))));
      if (i == p)
        screen[i] = q;
      if (j < 2 && (i == p || all))
        wire(pos(i, j), pos(i, 2), j ? pink : gold, i == p ? 1 : .065, i == p);
    }
    V q = project(pos(a.first, j) + V{0, -1.6, 0});
    text(int(q.x) - 5, int(q.y) - 9,
         array<string, 3>{"Weight", "Gradient", "New weight"}[j],
         array<C, 3>{gold, pink, mint}[j]);
  }
  glEnable(GL_DEPTH_TEST);
  renderBatch(boxes, GL_QUADS);
  glDisable(GL_DEPTH_TEST);
  glLineWidth(2);
  renderBatch(lines, GL_LINES);
  glLineWidth(1);
  if (mouse.x < view && mouse.y < height - 96 && mouse.y > 60) {
    int k = pickCell(mouse.x, mouse.y);
    if (k >= 0) {
      int x = clamp(int(mouse.x), 5, view - 320);
      rect(x, mouse.y - 35, 307, 28, panel);
      text(x + 6, mouse.y - 30, label(k) + "  dL " + num(n[k].g, 9), ink, 3);
    }
  }
}
void scene() {
  D c = cos(yaw), s = sin(yaw), u = cos(pitch), v = sin(pitch);
  ex = {c, s * v, -s * u};
  ey = {0, u, v};
  ez = {s, -c * v, c * u};
  if (phase == 2) {
    optimizer();
    return;
  }
  screen.resize(n.size());
  shown.clear();
  int st = n[sel].t;
  for (int i = 0; i <= loss; i++) {
    V p = screen[i] = project(n[i].pos);
    if (p.x < -scale || p.x > view + scale || p.y < 40 - scale ||
        p.y > height + scale || !visible(i))
      continue;
    shown.push_back(i);
  }
  hover = mouse.x < view && mouse.y > 60 && mouse.y < floorY()
              ? pickCell(mouse.x, mouse.y)
              : -1;
  if (tracing)
    showSlice();
  else if (!isolate) {
    if (all) {
      for (int i = 0; i <= (growing() ? built() : loss); i++)
        for (int j : {n[i].a, n[i].b})
          if (j >= 0)
            wire(n[j].pos, n[i].pos, tint(n[i].t), .11);
    } else
      for (int t = 0; t < int(ts.size()); t++)
        for (int a : ts[t].src) {
          if (growing() && ts[t].end - 1 > built())
            continue;
          V p = ts[a].center, q = ts[t].center;
          if (phase == 1)
            swap(p, q);
          wire(p, q, tint(t), a == st || t == st ? .82 : .32,
               a == st || t == st);
        }
  }
  if (!tracing && !all && !isolate && scale > 4) {
    for (int i : shown) {
      auto &b = n[i];
      for (int j : {b.a, b.b})
        if (j >= 0 && n[j].t != b.t && abs(b.pos.y - n[j].pos.y) < 32) {
          if ((b.pos.z > 0 || ts[b.t].d == 1) && i % 3 == 0)
            wire(n[j].pos, b.pos, tint(b.t), .095);
        }
    }
  }
  glLineWidth(1.4f);
  renderBatch(lines, GL_LINES);
  glEnable(GL_DEPTH_TEST);
  for (int i : shown) {
    auto &a = n[i];
    auto p = screen[i];
    D val = phase == 1 ? liveG[i] : a.v;
    bool lit = i == sel || i == hover, dep = i == n[sel].a || i == n[sel].b,
         used = a.a == sel || a.b == sel;
    if (waiting())
      dep = (i == n[sel].a && attached(0)) || (i == n[sel].b && attached(1));
    C col = lit       ? 0xffffff
            : dep     ? gold
            : used    ? mint
            : val < 0 ? 0xce88ff
                      : tint(a.t);
    D m = lit || dep || used ? 1
          : !isfinite(val)
              ? .22
              : .35 + .65 * min(1., sqrt(abs(val) * (phase == 1 ? 8 : 1)));
    if (!lit && !dep && !used &&
        ((!tracing && !phase && i > cursor) || (phase == 1 && i < focus())))
      m *= .65;
    if (!tracing && !phase && i > cursor && !lit && !used) {
      col = 0x445f80;
      m = .57;
    }
    if (scale < 2) {
      vert(boxes, p, col, 1, m);
    } else
      cube(p, (lit ? .49 : .394) * scale, col, m);
  }
  glPointSize(1);
  renderBatch(boxes, scale < 2 ? GL_POINTS : GL_QUADS);
  glDisable(GL_DEPTH_TEST);
  auto edge = [&](int i, int j, C col) {
    if (i < 0 || j < 0)
      return;
    if (phase == 1)
      swap(i, j);
    wire(n[i].pos, n[j].pos, col, .95, true);
  };
  if (waiting()) {
    auto e = events[substep];
    if (e.slot == 1)
      wire(n[n[cursor].a].pos, n[cursor].pos, mint, .85, true);
    wire(n[e.input].pos, n[cursor].pos, gold, 1, true, pulse);
  } else {
    edge(n[sel].a, sel, gold);
    edge(n[sel].b, sel, gold);
    if (tracing || !growing())
      for (int j : n[sel].uses)
        if (!tracing || ancestry.member[j])
          edge(sel, j, mint);
  }
  if (phase == 1)
    wire(n[rev[cursor].from].pos, n[rev[cursor].to].pos, pink, 1, true);
  glLineWidth(2);
  renderBatch(lines, GL_LINES);
  glLineWidth(1);
  if (scale >= 4 && !isolate) {
    vector<array<int, 4>> occupied;
    for (int l = -1; l < int(ts.size()); l++) {
      int t = l < 0 ? st : l;
      if (l == st)
        continue;
      auto &a = ts[t];
      if (tracing ? !ancestry.tensorMask[t] : growing() && a.first > cursor)
        continue;
      V p = project(a.center);
      int w = 12 + int(a.name.size()) * 7;
      int x = int(p.x) - w / 2,
          y = int(p.y - (a.r * abs(ey.y) + a.d * abs(ez.y) + a.c * abs(ex.y)) *
                            scale * .5) -
              24;
      if (x < 2 || x + w >= view || y < 63 || y > floorY() - 23 ||
          (!phase && y < 95 && x < 750) || (guide && x < 386 && y < 116))
        continue;
      bool overlap = false;
      for (auto r : occupied)
        if (x < r[2] && x + w > r[0] && y < r[3] && y + 20 > r[1])
          overlap = true;
      if (overlap)
        continue;
      occupied.push_back({x, y, x + w, y + 20});
      rect(x, y, w, 20, t == st ? 0x234541 : 0x101b2b, .94);
      text(x + 5, y + 2, a.name, t == st ? mint : ink, 1);
      if (!tracing)
        hits.push_back({x, y, w, 20, [t] { gotoT(t); }});
    }
  }
  if (scale > 54)
    for (int i : shown) {
      auto p = screen[i];
      if ((ts[n[i].t].d == 1 || (slice >= 0 && n[i].t == st)) &&
          pickCell(int(p.x), int(p.y)) == i)
        text(int(p.x) - 17, int(p.y) - 7,
             (!tracing && !phase && i > cursor)
                 ? "..."
                 : num(phase == 1 ? liveG[i] : n[i].v, 2),
             bg, 1);
    }
  if (wiring()) {
    for (int j = 0; j < 2; j++) {
      int p = j ? n[sel].b : n[sel].a;
      if (p < 0 || !attached(j))
        continue;
      auto q = screen[p];
      C c = j ? gold : mint;
      if (q.x < 0 || q.x >= view || q.y < 60 || q.y > floorY())
        continue;
      int x = int(q.x), y = int(q.y), dir = j ? 1 : -1;
      int bx = clamp(x + dir * 30 - (j ? 0 : 94), 2, view - 103),
          by = clamp(y + (j ? 8 : -30), 60, floorY() - 24);
      rect(x - 4, y - 4, 9, 9, c);
      line(q, V{double(bx + (j ? 0 : 94)), double(by + 11), 0}, c, .95);
      renderBatch(lines, GL_LINES);
      rect(bx, by, 94, 22, bg, .95);
      rect(bx, by, 3, 22, c);
      text(bx + 7, by + 3, string(j ? "B " : "A ") + num(n[p].v, 5), c, 3);
    }
  }
  V a = screen[sel];
  if (a.x > 0 && a.x < view && a.y > 55 && a.y < height - 90) {
    int r = int(max(6., scale * .64));
    int x = int(a.x), y = int(a.y);
    for (int h : {-1, 1}) {
      rect(x - r, y + h * r, 2 * r, 2, mint);
      rect(x + h * r, y - r, 2, 2 * r, mint);
    }
  }
  if (hover >= 0) {
    string msg = label(hover) + "   " +
                 ((!tracing && !phase && hover > cursor)
                      ? "pending"
                      : num(phase == 1 ? liveG[hover] : n[hover].v));
    int w = int(msg.size()) * 8 + 20,
        x = clamp(int(mouse.x) + 13, 4, max(5, view - w)),
        y = int(mouse.y) - 33;
    rect(x, y, w, 26, 0x263950);
    text(x + 8, y + 4, msg, ink, 3);
  }
}
void inspector() {
  int x = view + 18, y = 82, w = width - x - 16, t = n[sel].t;
  auto &a = n[sel];
  auto &m = ts[t];
  rect(view, 56, width - view, height - 56, panel);
  rect(view, 56, 1, height, border);
  button(
      x, 70, w / 2 - 3, "Cell inspector", [] { showList = false; }, !showList);
  button(
      x + w / 2 + 3, 70, w / 2 - 3, "Tensor index",
      [] {
        showList = true;
        scroll = 0;
      },
      showList);
  y = 115;
  if (showList) {
    int count = (height - 220) / 31;
    scroll = clamp(scroll, 0, max(0, int(ts.size()) - count));
    for (int j = scroll; j < int(ts.size()) && j < scroll + count;
         j++, y += 31) {
      button(
          x, y, w, I(j + 1) + "   " + ts[j].name, [j] { gotoT(j); }, j == t,
          28);
      text(x + w - 82, y + 6, dims(j), muted, 1);
    }
    return;
  }
  button(x, y, w, "Trace to inputs   [R]", [] { traceStart(sel); }, true, 28);
  y += 36;
  text(x, y,
       "TENSOR " + I(t + 1) + " / " + I(int(ts.size())) + "     " + dims(t),
       tint(t), 1);
  y += 21;
  text(x, y, label(sel), ink, 3);
  y += 26;
  text(x, y, waiting() ? "STATUS" : "VALUE", muted, 1);
  text(x + 80, y, waiting() ? "Not written yet" : num(a.v), ink, 3);
  y += 22;
  text(x, y, phase == 1 ? "dL NOW" : "FINAL dL", muted, 1);
  text(x + 80, y, waiting() ? "--" : num(phase == 1 ? liveG[sel] : a.g), violet,
       3);
  y += 29;
  if (phase == 1) {
    auto &e = rev[cursor];
    text(x, y, "REVERSE   /   " + label(e.to), pink, 1);
    y += 20;
    text(x, y,
         num(e.before, 8) + " + " + num(n[e.from].g, 8) + " x " +
             num(e.local, 8),
         ink, 3);
    y += 20;
    text(x, y, "= " + num(e.after), mint, 3);
    y += 22;
    button(x, y, w, "Inspect accumulator", [=] {
      playing = false;
      sel = e.to;
      aim(n[sel].t, true);
    });
    y += 37;
  }
  if (phase == 2) {
    int p = pars[cursor];
    text(x, y, "PROPOSED   /   " + label(p), gold, 1);
    y += 19;
    text(x, y, "w - lr * dL = " + num(n[p].v - eta * n[p].g), mint, 3);
    y += 26;
  }
  if (t == 0 || t == probs || m.name == "Target probabilities") {
    int row = (sel - m.first) / (m.c * m.d);
    string info = "Word: " + vocab[ids[row]];
    if (t == probs) {
      int j = (sel - m.first) % m.c;
      info += "     next: " + vocab[j];
    }
    if (m.name == "Target probabilities")
      info += "    target: " + vocab[ids[row + 1]];
    text(x, y, info, mint);
    y += 23;
  }
  text(x, y, string("OPERATION    /    ") + a.op, mint, 1);
  y += 20;
  if (guide && (height >= 850 || phase != 1))
    wrap(x, y, m.why, 42);
  for (auto [i, slot] : {pair{a.a, 0}, pair{a.b, 1}})
    if (i >= 0) {
      button(x, y, w, label(i), [i] { pick(i); }, false, 26);
      y += 27;
      text(x + 7, y, attached(slot) ? num(n[i].v) : "Pending wire", gold, 3);
      y += 21;
    }
  if (m.d > 1) {
    button(
        x, y, 57, "Slice -", [=] { slice = slice < 0 ? m.d - 1 : slice - 1; },
        false, 26);
    button(
        x + 62, y, 120, slice < 0 ? "All depths" : "k = " + I(slice),
        [] { slice = -1; }, slice >= 0, 26);
    button(
        x + 187, y, 57, "Slice +", [=] { slice = (slice + 1) % m.d; }, false,
        26);
    y += 32;
  }
  button(x, y, 87, "Code  [V]", [] { switchDock(4); }, dock == 4, 27);
  button(x + 92, y, 119, "Wire tensor", [t] { beginWires(t); }, wiring(), 27);
  button(
      x + 216, y, w - 216, buildView ? "Growing" : "Full graph",
      [] {
        buildView = !buildView;
        if (!buildView && wiring()) {
          substep = -1;
          stride = 0;
        }
      },
      buildView, 27);
  y += 32;
  button(x, y, 85, "Focus", [=] { aim(t, true); });
  if (phase != 2)
    button(x + 90, y, 99, "Local wires", [] { isolate = !isolate; }, isolate);
  button(
      x + 194, y, w - 194, "All edges",
      [] {
        all = !all;
        isolate = false;
      },
      all);
  y += 41;
  if (y < height - 142) {
    text(x, y,
         "CONSUMERS   /   " + I(int(a.uses.size())) + "    SCROLL FOR MORE",
         muted, 1);
    y += 20;
    int count = (height - 97 - y) / 29;
    scroll = clamp(scroll, 0, max(0, int(a.uses.size()) - count));
    for (int k = scroll; k < int(a.uses.size()) && k < scroll + count;
         k++, y += 29) {
      int p = a.uses[k];
      button(x, y, w, label(p), [p] { pick(p); }, false, 26);
    }
  }
}
#include "tour.hpp"
#include "designer.hpp"
void startLearn();
void openModels();
void hud() {
  if (phase != 2)
    rail();
  inspector();
  rect(0, 0, width, 58, panel);
  rect(0, 57, width, 1, border);
  for (int i = 0; i < 3; i++)
    rect(19 + i * 7, 21 - i * 3, 4, 17 + i * 3, mint);
  text(52, 14, "Flux", ink, 2);
  for (int j = 0; j < 3; j++)
    button(
        130 + j * 110, 14, 104,
        array<string, 3>{"1   Forward", "2   Backward", "3   SGD"}[j],
        [j] { mode(j); }, phase == j);
  button(474, 14, 100, "Edit tokens", [] {
    input = phrase();
    edit = true;
    playing = false;
    errorMsg.clear();
  });
  button(584, 14, 116, "Builder   [G]", openBuilder, !live.empty());
  button(707, 14, 69, "Learn", startLearn);
  if (width >= 1200)
    button(784, 14, 88, "Models", openModels);
  text(width - 316, 13, "PASS LOSS   " + num(n[loss].v, 8), mint, 3);
  if (savedVersion == generation)
    text(width - 316, 34,
         "Before " + num(savedLoss, 7) + "   Delta " +
             num(n[loss].v - savedLoss, 6),
         blue, 1);
  else
    text(width - 316, 34,
         "STEP   " + I(steps) + "    |    FP64    |    832 WEIGHTS", muted, 1);
  int bottom = height - 92;
  rect(0, bottom, width, 92, panel);
  rect(0, bottom, width, 1, border);
  int x = 18, y = bottom + 13;
  button(
      x, y, 70, playing ? "Pause" : "Play", [] { playing = !playing; },
      playing);
  button(94, y, 38, "<", [] {
    playing = false;
    advance(-1);
  });
  button(138, y, 38, ">", [] {
    playing = false;
    advance(1);
  });
  button(
      182, y, 80,
      wiring()      ? "Wire"
      : stride == 2 ? "One dot"
      : stride      ? "Tensor"
                    : "Scalar",
      [] { stepSize(); }, !stride);
  button(268, y, 68, num(rate(), 2) + " /s", [] {
    if (wiring()) {
      wireSpeed = (wireSpeed + 1) % 7;
      return;
    }
    speed = speed == 1 ? 6 : speed == 6 ? 30 : speed == 30 ? 300 : 1;
  });
  button(
      342, y, 78, "Follow",
      [] {
        follow = !follow;
        if (follow)
          aim(n[sel].t);
      },
      follow);
  button(426, y, 78, "Fit all", [] { full(); });
  button(510, y, 74, "Home", [] { resetCamera(); });
  button(590, y, 80, "Guide", [] { guide = !guide; }, guide);
  button(width - 340, y, 78, "lr " + num(eta, 2), [] {
    eta = eta == .05 ? .1 : eta == .1 ? .01 : .05;
  });
  button(width - 256, y, 83, "Train 1", [] { run(1); }, true);
  button(width - 167, y, 84, "Train 25", [] { run(25); });
  button(width - 77, y, 66, "Reset", [] {
    init();
    build();
    resetSession();
    mode(0);
  });
  int w = width - 240;
  rect(x, y + 50, w, 5, border);
  rect(x, y + 50, int(w * D(tickPos() + 1) / countTicks()), 5, mint);
  if (stopAt >= 0 && stopPhase == phase)
    rect(x +
             int(w *
                 D(1 + (wiring() ? (stopWire >= 0 ? stopWire : writeAt[stopAt])
                                 : stopAt)) /
                 countTicks()) -
             2,
         y + 45, 4, 16, gold);
  text(width - 203, y + 41,
       I(tickPos() + 1) + " / " + I(countTicks()) + " events", muted, 3);
  hits.push_back({x, y + 40, w, 25, [=] {
                    playing = false;
                    if (stride == 2)
                      stride = 0;
                    if (wiring())
                      wireSeek(int((mouse.x - x) * D(countTicks()) / w));
                    else
                      setCursor(int((mouse.x - x) * D(total()) / w));
                  }});
  if (guide) {
    rect(13, 69, 365, 48, bg, .9);
    text(23, 74,
         "Drag to orbit    /    Right drag to pan    /    Wheel to zoom", muted,
         1);
    text(23, 94,
         "Click a cell    /    F focus    /    Space play    /    H help",
         muted, 1);
    rect(12, bottom - 35, 410, 30, bg, .91);
    text(21, bottom - 29, "INPUT", gold, 1);
    text(80, bottom - 29, "OUTPUT", mint, 1);
    text(153, bottom - 29, "Click a tensor name to travel to it", muted, 1);
  }
  if (!phase) {
    int bx = guide ? 392 : 16;
    button(bx, 68, 118, "B   From start", [] { beginWires(0); }, false, 25);
    button(
        bx + 124, 68, 120, "W   This tensor", [] { beginWires(n[sel].t); },
        false, 25);
    if (wiring() && view > bx + 348)
      button(
          bx + 250, 68, 94, "Slow   5 s", [] { wireSpeed = 0; }, wireSpeed == 0,
          25);
  }
  if (phase == 2 && dock == 3) {
    text(25, 131,
         "SGD   /   " + ts[n[pars[cursor]].t].name +
             "    New weight = weight - learning rate x gradient",
         mint);
    text(25, 156,
         "Click a corresponding cell in any of the three arrays. Train applies "
         "every update together.",
         muted, 1);
  }
  if (phase == 2 && !showList && history.size() && n[sel].uses.size() < 4 &&
      height >= 860) {
    int yy = bottom - 144;
    glPushMatrix();
    glTranslated(view + 6, 0, 0);
    rect(20, yy, 265, 116, panel);
    text(30, yy + 8, "TRAINING LOSS", mint, 1);
    D hi = *max_element(history.begin(), history.end());
    hi = max(hi, n[loss].v);
    glBegin(GL_LINE_STRIP);
    color(mint);
    for (int i = 0; i <= steps; i++) {
      D v = i == steps ? n[loss].v : history[i];
      glVertex2d(32 + 240. * i / steps, yy + 104 - v * 70 / max(hi, .001));
    }
    glEnd();
    glPopMatrix();
  }
  bench();
  if (edit) {
    rect(0, 0, width, height, bg, .85);
    int bx = width / 2 - 300, by = height / 2 - 105;
    rect(bx, by, 600, 210, panel);
    text(bx + 20, by + 15, "Input sequence", mint, 2);
    text(bx + 20, by + 52,
         "Enter 2 to 8 words from the vocabulary. Weights are retained.", ink);
    string s;
    for (auto &w : vocab)
      s += w + " ";
    text(bx + 20, by + 80, s, muted, 1);
    rect(bx + 18, by + 110, 563, 36, bg);
    text(bx + 25, by + 118, input + "_", ink, 3);
    text(bx + 20, by + 161,
         errorMsg.empty()
             ? "Enter applies    /    Esc cancels    /    Ctrl+A clears"
             : errorMsg,
         gold);
  }
}
#include "inference.hpp"
#include "learn.hpp"
#include "models.hpp"
void startLearn() { learn::enter(); }
void paint() {
  view = width - 340;
  hits.clear();
  glViewport(0, 0, width, height);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glOrtho(0, width, height, 0, -100000, 100000);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  glClearColor(.035, .059, .098, 1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  if (learn::open)
    learn::draw();
  else if (big::open)
    big::draw();
  else if (editor)
    drawBuilder();
  else {
    replay();
    scene();
    if (tracing)
      traceHud();
    else
      hud();
  }
  glFlush();
}
void createGL() {
  dc = GetDC(win);
  PIXELFORMATDESCRIPTOR p{};
  p.nSize = sizeof(p);
  p.nVersion = 1;
  p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
  p.iPixelType = PFD_TYPE_RGBA;
  p.cColorBits = 32;
  p.cDepthBits = 24;
  int f = ChoosePixelFormat(dc, &p);
  if (!f || !SetPixelFormat(dc, f, &p) || !(rc = wglCreateContext(dc)) ||
      !wglMakeCurrent(dc, rc))
    throw runtime_error("Could not create an OpenGL context.");
  for (int i = 0; i < 4; i++) {
    auto font = CreateFontA(-array<int, 4>{16, 14, 24, 15}[i], 0, 0, 0,
                            i == 2 ? 700 : 400, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                            CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY,
                            DEFAULT_PITCH, i == 3 ? "Consolas" : "Segoe UI");
    auto old = SelectObject(dc, font);
    fonts[i] = glGenLists(128);
    wglUseFontBitmapsA(dc, 0, 128, fonts[i]);
    SelectObject(dc, old);
    DeleteObject(font);
  }
}
void accept() {
  istringstream in(input);
  vector<int> v;
  string w;
  while (in >> w) {
    auto it = find(vocab.begin(), vocab.end(), w);
    if (it == vocab.end()) {
      errorMsg = "Unknown word: " + w;
      return;
    }
    v.push_back(int(it - vocab.begin()));
  }
  if (v.size() < 2 || v.size() > 8) {
    errorMsg = "Use 2 to 8 words.";
    return;
  }
  ids = v;
  edit = false;
  steps = 0;
  history.clear();
  build();
  lessons();
  resetSession();
  mode(0);
  scroll = 0;
  screen.clear();
  shown.clear();
  hits.clear();
}
LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
  if (learn::open || big::open) {
    if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONDOWN) {
      mouse = {x, y};
      dirty = true;
      if (msg == WM_LBUTTONDOWN)
        for (auto i = hits.rbegin(); i != hits.rend(); ++i)
          if (x >= i->x && x < i->x + i->w && y >= i->y && y < i->y + i->h) {
            auto fn = i->fn;
            fn();
            break;
          }
      return 0;
    }
    if (msg == WM_CHAR) {
      if (big::open && big::editing) {
        if (wp == 8 && !big::draft.empty())
          big::draft.pop_back();
        if (wp == 1)
          big::draft.clear();
        if (wp >= 32 && wp < 127 && big::draft.size() < 350)
          big::draft += char(wp);
        dirty = true;
      }
      return 0;
    }
    if (msg == WM_KEYDOWN) {
      dirty = true;
      if (big::editing) {
        if (wp == VK_ESCAPE)
          big::editing = false;
        if (wp == VK_RETURN)
          big::run(big::draft);
        return 0;
      }
      if (wp == VK_ESCAPE) {
        learn::open = big::open = false;
        return 0;
      }
      int step = wp == VK_LEFT || wp == VK_UP      ? -1
                 : wp == VK_RIGHT || wp == VK_DOWN ? 1
                                                   : 0;
      if (learn::open && step)
        learn::go(learn::chapter + step);
      if (big::open && big::model && step)
        big::select(big::stage + step);
      return 0;
    }
    if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST)
      return 0;
  }
  if (editor && editorEvent(msg, wp, lp))
    return 0;
  if (tracing && msg == WM_KEYDOWN) {
    dirty = true;
    ancestry.autoplay = false;
    if (wp == VK_ESCAPE || wp == 'R')
      traceExit();
    else if (wp == VK_RIGHT || wp == VK_LEFT)
      traceStep(wp == VK_RIGHT ? 1 : -1);
    else if (wp == 'F')
      aim(n[sel].t, true);
    else if (wp == 'V') {
      traceExit();
      switchDock(4);
    } else if (wp == VK_BACK && !ancestry.trail.empty()) {
      int q = ancestry.trail.back();
      ancestry.trail.pop_back();
      traceVisit(q, false);
    }
    return 0;
  }
  switch (msg) {
  case WM_GETMINMAXINFO:
    ((MINMAXINFO *)lp)->ptMinTrackSize = {1080, 790};
    return 0;
  case WM_SIZE:
    if (wp != SIZE_MINIMIZED) {
      width = LOWORD(lp);
      height = HIWORD(lp);
      view = width - 340;
      dirty = true;
    }
    return 0;
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT:
    ValidateRect(h, nullptr);
    dirty = true;
    return 0;
  case WM_CLOSE:
    DestroyWindow(h);
    return 0;
  case WM_DESTROY:
    PostQuitMessage(0);
    return 0;
  case WM_CHAR:
    if (edit) {
      if (wp == 1)
        input.clear();
      else if (wp == 13)
        accept();
      else if (wp == 8 && !input.empty())
        input.pop_back();
      else if ((wp == 32 || isalpha(int(wp) & 255)) && input.size() < 60)
        input += char(tolower(int(wp) & 255));
      dirty = true;
    }
    return 0;
  case WM_KEYDOWN:
    dirty = true;
    if (edit) {
      if (wp == VK_ESCAPE)
        edit = false;
      return 0;
    }
    switch (wp) {
    case 'J':
      learn::enter();
      break;
    case 'O':
      openModels();
      break;
    case 'G':
      openBuilder();
      break;
    case 'R':
      traceStart(sel);
      break;
    case 'V':
      switchDock(dock == 4 ? 0 : 4);
      break;
    case 'W':
      beginWires(n[sel].t);
      break;
    case 'B':
      beginWires(0);
      break;
    case 'P':
      startDot();
      break;
    case 'C':
      switchDock(0);
      break;
    case 'M':
      switchDock(1);
      break;
    case 'E':
      switchDock(2);
      break;
    case 'D':
      switchDock(dock == 3 ? 0 : 3);
      break;
    case VK_SPACE:
      playing = !playing;
      break;
    case VK_LEFT:
    case VK_RIGHT:
      playing = false;
      advance(wp == VK_LEFT ? -1 : 1);
      break;
    case VK_DOWN:
    case VK_UP:
      gotoT(n[sel].t + (wp == VK_UP ? -1 : 1));
      break;
    case 'F':
      aim(n[sel].t, true);
      break;
    case 'H':
      guide = !guide;
      break;
    case 'A':
      all = !all;
      isolate = false;
      break;
    case 'L':
      isolate = !isolate;
      break;
    case 'S':
      stepSize();
      break;
    case 'T':
      run(1);
      break;
    case 'I':
      showList = !showList;
      scroll = 0;
      break;
    case '1':
    case '2':
    case '3':
      mode(int(wp - '1'));
      break;
    case VK_HOME:
      resetCamera();
      break;
    case VK_ESCAPE:
      playing = false;
      isolate = false;
      showList = false;
      slice = -1;
      break;
    }
    return 0;
  case WM_MOUSEWHEEL: {
    POINT p{x, y};
    ScreenToClient(h, &p);
    D amt = GET_WHEEL_DELTA_WPARAM(wp) / 120.;
    if (dock == 4 && p.x < view && p.y >= floorY()) {
      lineShift -= int(amt * 3);
      dirty = true;
      return 0;
    }
    if (tracing && p.x < 210 && p.y < height - 217) {
      ancestry.groupScroll -= int(amt * 2);
      dirty = true;
      return 0;
    }
    if (tracing && p.x >= view) {
      ancestry.offset -= int(amt * 3);
      dirty = true;
      return 0;
    }
    if (p.x >= view)
      scroll -= int(amt * 3);
    else {
      D old = goalScale;
      goalScale = clamp(old * pow(1.19, amt), .35, 175.);
      goal = goal + unproject(p.x - view * .5, p.y - midY()) *
                        (scale / old - scale / goalScale);
    }
    dirty = true;
    return 0;
  }
  case WM_LBUTTONDOWN:
  case WM_RBUTTONDOWN:
    if (edit)
      return 0;
    dirty = true;
    mouse = last = down = {x, y};
    for (auto i = hits.rbegin(); i != hits.rend(); ++i)
      if (x >= i->x && x < i->x + i->w && y >= i->y && y < i->y + i->h) {
        auto invoke = i->fn;
        invoke();
        return 0;
      }
    if (x < view && y > 58 && y < floorY()) {
      drag = true;
      shiftPan = msg == WM_RBUTTONDOWN || (wp & MK_SHIFT);
      SetCapture(h);
    }
    return 0;
  case WM_MOUSEMOVE:
    mouse = {x, y};
    dirty = true;
    if (drag) {
      int dx = x - last.x, dy = y - last.y;
      if (shiftPan)
        center = goal = center - unproject(dx, dy);
      else {
        yaw += dx * .008;
        pitch = clamp(pitch + dy * .008, -1.55, 1.55);
      }
      last = mouse;
    }
    return 0;
  case WM_LBUTTONUP:
  case WM_RBUTTONUP:
    if (drag) {
      drag = false;
      ReleaseCapture();
      dirty = true;
      if (abs(x - down.x) + abs(y - down.y) < 5 && msg == WM_LBUTTONUP) {
        int k = pickCell(x, y);
        if (k >= 0) {
          if (tracing) {
            ancestry.autoplay = false;
            traceVisit(k, true, false);
          } else
            pick(k, false);
        }
      }
    }
    return 0;
  }
  return DefWindowProc(h, msg, wp, lp);
}

int test() {
  ofstream f("checks.txt");
  f << setprecision(16);
  init();
  build();
  f << "Nodes " << n.size() << " tensors " << ts.size() << " reverse edges "
    << rev.size() << " loss " << n[loss].v << endl;
  if (abs(n[loss].v - 2.5310436427298226) > 1e-10)
    return 1;
  for (int j : {1, 131, 196, 260, 322, 390, 457, 577, 710}) {
    D g = n[pars[j]].g, v = W[j];
    W[j] = v + 1e-5;
    build();
    D a = n[loss].v;
    W[j] = v - 1e-5;
    build();
    D b = n[loss].v;
    W[j] = v;
    build();
    D err = abs(g - (a - b) / 2e-5);
    f << "weight " << j << " error " << err << endl;
    if (err > 1e-7)
      return 2;
  }
  for (int j = 0; j < 25; j++)
    train();
  f << "loss after 25 " << n[loss].v << endl;
  if (abs(n[loss].v - .7998034823258348) > 1e-8)
    return 3;
  for (int j = 2; j <= 8; j++) {
    ids.resize(j, 1);
    build();
    for (int k = 0; k <= loss; k++) {
      auto &x = n[k];
      if (x.a >= k || x.b >= k || !isfinite(x.g))
        return 4;
    }
    for (int k = 0; k < j; k++) {
      D sum = 0;
      for (int l = 0; l < j; l++) {
        D v = n[cell(att, k, l)].v;
        if (l > k && v != 0)
          return 5;
        sum += v;
      }
      if (abs(sum - 1) > 1e-10)
        return 6;
    }
  }

  ids = {0, 1, 2, 3, 0, 4};
  init();
  build();
  resetSession();
  mode(1);
  for (int j = 0; j < int(rev.size()); j++) {
    cursor = j;
    replay();
    if (liveG[rev[j].to] != rev[j].after)
      return 7;
  }
  for (int i = 0; i <= loss; i++)
    if (n[i].g != liveG[i])
      return 8;
  cursor = 0;
  replay();
  if (liveG[rev[0].to] != rev[0].after)
    return 9;
  mode(0);
  int cnt = 0;
  for (int t = 0; t < int(ts.size()); t++)
    if (ts[t].name.ends_with(" / products")) {
      for (int i = 0; i < ts[t].r; i++)
        for (int j = 0; j < ts[t].c; j++) {
          setCursor(cell(t, i, j, 0));
          startDot();
          D sum = 0;
          for (int k = 0; k < ts[t].d; k++) {
            if (cursor != cell(t, i, j, k))
              return 10;
            sum += n[cursor].v;
            advance(1);
          }
          for (int k = 1; k < ts[t].d; k++) {
            if (cursor != cell(t + 1, i, j, k - 1))
              return 11;
            advance(1);
          }
          if (cursor != cell(t + 2, i, j) || n[cursor].v != sum)
            return 12;
          cnt++;
        }
    }
  f << "Reverse replay and " << cnt << " dot products verified" << endl;
  D before = n[loss].v;
  changeWeight(W[pin] + .05);
  gradientTest();
  f << "Perturbed loss " << n[loss].v << " " << checkMsg << endl;
  baseline.restore();
  if (n[loss].v != before)
    return 13;
  stride = 1;
  cursor = 0;
  stopPhase = 0;
  stopAt = 10;
  advance(1);
  advance(1);
  if (cursor != 10)
    return 14;
  f << "Baseline restoration and breakpoint verified" << endl;

  init();
  ids = {0, 1, 2, 3, 0, 4};
  build();
  resetSession();
  for (int length = 2; length <= 8; length++) {
    ids.resize(length, 1);
    build();
    beginWires(0);
    if (events.size() != n.size() + rev.size())
      return 20;
    for (auto &m : ts) {
      if (m.definition <= 0 || m.definition >= int(sourceLines.size()) ||
          sourceLines[m.definition].find("makeT(") == string::npos) {
        f << "bad definition " << m.name << " " << m.definition << endl;
        return 21;
      }
      if (m.invocation <= 0 || m.invocation >= int(sourceLines.size()))
        return 22;
    }
    int pos = 0;
    for (int id = 0; id <= loss; id++) {
      for (int p : {n[id].a, n[id].b, -1}) {
        if (p < 0)
          continue;
        auto &e = events[pos];
        if (e.input != p || e.target != id || built() != id - 1 ||
            eventIndex() != pos || visible(id))
          return 23;
        advance(1);
        pos++;
      }
      if (waiting() || built() != id || eventIndex() != pos || !visible(id))
        return 24;
      advance(1);
      pos++;
    }
    for (int j = int(events.size()) - 1; j >= 0; j--) {
      if (eventIndex() != j)
        return 25;
      advance(-1);
    }
    f << length << " tokens: " << events.size()
      << " wire/write events verified in both directions, " << ts.size()
      << " definition lines resolved." << endl;
  }

  ids = {0, 1, 2, 3, 0, 4};
  init();
  build();
  vector<D> ref;
  for (int j : pars)
    ref.push_back(n[j].g);
  D oldLoss = n[loss].v;
  ancestry.collect(cell(firstQ, 2, 3));
  f << "Q[2,3] trace: " << ancestry.nodes.size() << " nodes, " << ancestry.edges
    << " edges" << endl;
  if (ancestry.tokens.size() != 1 || ancestry.tokens[0] != 2)
    return 31;
  ancestry.collect(loss);
  for (int j = 0; j <= loss; j++)
    if (ancestry.derivative[j] != n[j].g)
      return 32;
  for (int i = 0; i < 4; i++) {
    live = sample(i);
    auto p = validate(live);
    if (!p.error.empty()) {
      f << p.error << endl;
      return 33;
    }
    init();
    build();
    D start = n[loss].v;
    if (i == 3) {
      D maxErr = 0;
      for (int k = 0; k < int(pars.size()); k++)
        maxErr = max(maxErr, abs(n[pars[k]].g - ref[k]));
      f << "Decoder equivalence: loss difference " << abs(start - oldLoss)
        << " max gradient error " << maxErr << endl;
      if (maxErr > 1e-10 || abs(start - oldLoss) > 1e-12)
        return 34;
    }
    for (int m = 0; m < 5; m++)
      train();
    f << "Template " << i << " loss " << start << " -> " << n[loss].v << endl;
    if (!isfinite(n[loss].v) || n[loss].v >= start)
      return 35;
    for (int l = 2; l <= 8; l++) {
      ids.resize(l, 1);
      build();
      for (auto &t : ts)
        if (sourceLines[t.definition].find("makeT(") == string::npos)
          return 36;
      for (int r = 0; r < N; r++) {
        ancestry.collect(cell(probs, r, 0));
        for (int j = r + 1; j < N; j++)
          for (int d = 0; d < 8; d++)
            if (ancestry.derivative[cell(5, j, d)] != 0)
              return 37;
        if (r + 1 < N) {
          vector<D> before;
          for (int col = 0; col < 16; col++)
            before.push_back(n[cell(probs, r, col)].v);
          int old = ids[r + 1];
          ids[r + 1] = (old + 1) % 16;
          build();
          for (int col = 0; col < 16; col++)
            if (n[cell(probs, r, col)].v != before[col])
              return 43;
          ids[r + 1] = old;
          build();
        }
      }
    }
    ids = {0, 1, 2, 3, 0, 4};
  }
  Graph bad = sample(1);
  bad[5].a = 6;
  if (validate(bad).error.empty())
    return 38;
  bad = sample(1);
  bad[1].a = -1;
  if (validate(bad).error.empty())
    return 39;
  bad = sample(1);
  bad[2].kind = EXPAND;
  if (validate(bad).error.empty())
    return 40;
  live = sample(0);
  live.push_back({TANHOP, 0, 0, 0});
  live.push_back({TIMES, 0, 0, 0, 2});
  live[1].a = 3;
  if (!validate(live).error.empty())
    return 41;
  build();
  D g = n[pars[0]].g;
  D saved = W[0];
  W[0] += 1e-5;
  build();
  D plusLoss = n[loss].v;
  W[0] = saved - 1e-5;
  build();
  if (abs(g - (plusLoss - n[loss].v) / 2e-5) > 1e-7)
    return 42;
  f << "Custom tanh gate, causal dependencies, malformed graphs and trace "
       "derivatives verified"
    << endl;

  for (auto file : {"Gate.flux", "Unmasked.flux"}) {
    ifstream in(file);
    if (!in)
      continue;
    int count;
    string magic;
    in >> magic >> count;
    if (!in || magic != "FLUX1" || count < 2 || count > 64)
      return 45;
    Graph fixture(count);
    for (auto &b : fixture)
      if (!(in >> b.kind >> b.x >> b.y >> b.a >> b.b >> b.factor))
        return 46;
    auto plan = validate(fixture);
    if (!plan.error.empty())
      return 47;
    init();
    live = fixture;
    build();
    f << file << " loss " << n[loss].v << endl;
    if (plan.future) {
      D initial = n[cell(probs, 2, 3)].v;
      ids[3] = 5;
      build();
      D changed = n[cell(probs, 2, 3)].v;
      if (initial == changed)
        return 48;
      f << "Unmasked p(on | sat at index 2) before and after changing position "
           "3: "
        << initial << " " << changed << endl;
      ids[3] = 3;
    }
  }
  large::Model lm;
  lm.load(big::bundled());
  lm.run(lm.parse("cat red dog blue bird green cat"));
  ifstream refFile("reference.txt");
  double err = 0, vref;
  for (float v : lm.logits) {
    if (!(refFile >> vref))
      return 90;
    err = max(err, abs(v - vref));
  }
  f << "Recall parameters " << lm.count << " PyTorch maximum logit error "
    << err << endl;
  if (err > 1e-4 || lm.word(lm.ranking[0]) != "red")
    return 91;
  for (auto &block : lm.layers)
    for (int i = 0; i < lm.cfg.h * lm.T; i++) {
      double sum = 0;
      for (int j = 0; j < lm.T; j++) {
        float p = block.A[i * lm.T + j];
        if (j > i % lm.T && p != 0)
          return 92;
        sum += p;
      }
      if (abs(sum - 1) > 1e-5)
        return 93;
    }
  auto baseline = lm.logits;
  double best = 0;
  int bestL = 0, bestH = 0;
  for (int l = 0; l < lm.cfg.L; l++)
    for (int h = 0; h < lm.cfg.h; h++) {
      lm.run(lm.seq, l, h);
      double delta = abs(lm.logits[15] - baseline[15]);
      if (delta > best) {
        best = delta;
        bestL = l;
        bestH = h;
      }
    }
  lm.run(lm.seq);
  if (lm.logits != baseline || best < 1e-6)
    return 96;
  f << "Largest absolute change in red logit " << best << " layer " << bestL + 1
    << " head " << bestH + 1 << endl;
  lm.run(lm.parse("cat red dog blue bird green bird"));
  f << "Bird prediction " << lm.word(lm.ranking[0]) << endl;
  if (lm.word(lm.ranking[0]) != "green")
    return 94;
  f << "PASS" << endl;
  return 0;
}
void capture() {
  paint();
  glFinish();
  ofstream f("frame.rgb", ios::binary);
  vector<unsigned char> buf(size_t(width) * height * 3);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, buf.data());
  f.write((char *)buf.data(), buf.size());
  ofstream meta("frame.txt");
  meta << width << " " << height << " " << glGetString(GL_RENDERER) << " "
       << glGetError() << endl;
}
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR cmd, int) {
  bool shot = strstr(cmd, "--capture") != nullptr;
  try {
    loadSource();
    if (strstr(cmd, "--test"))
      return test();
    SetProcessDPIAware();
    init();
    build();
    WNDCLASSA wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = "Flux3D";
    RegisterClassA(&wc);
    win = CreateWindowA("Flux3D", "Flux Lab   /   Transformer in 3D",
                        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1440,
                        920, nullptr, nullptr, inst, nullptr);
    if (!win)
      throw runtime_error("Could not create window.");
    resetSession();
    createGL();
    lessons();
    lesson(3);
    stride = 3;
    aim(firstQ - 2);
    center = goal;
    scale = goalScale;
    if (shot) {
      if (strstr(cmd, "check")) {
        for (int i = 0; i < int(path.size()); i++) {
          lesson(i);
          center = goal;
          scale = goalScale;
          paint();
        }
        for (int p = 0; p < 3; p++) {
          mode(p);
          for (int j = 0; j < total(); j += max(1, total() / 6)) {
            setCursor(j);
            center = goal;
            scale = goalScale;
            paint();
          }
        }
        mode(1);
        all = true;
        paint();
        all = false;
        input = "the cat";
        accept();
        paint();
        input = "the cat sat on the mat";
        accept();
        lesson(3);
        center = goal;
        scale = goalScale;
      }
      if (strstr(cmd, "check")) {
        for (int t = 0; t < int(ts.size()); t++) {
          beginWires(t);
          dock = 4;
          codePage = t % 4;
          center = goal;
          scale = goalScale;
          paint();
        }
        dock = 0;
        codePage = 0;
        lesson(3);
        aim(firstQ - 2);
        center = goal;
        scale = goalScale;
      }
      if (strstr(cmd, "smoke")) {
        openBuilder();
        selectSample(0);
        paint();
        addNode(TANHOP);
        draft[2].x = 190;
        draft[2].y = 0;
        paint();
        auto dragWire = [](int i, int j) {
          editorEvent(WM_LBUTTONDOWN, 0,
                      MAKELPARAM(nodeX(i) + nw(), jack(i, -1)));
          editorEvent(WM_LBUTTONUP, 0, MAKELPARAM(nodeX(j), jack(j, 0)));
        };
        dragWire(0, 2);
        dragWire(2, 1);
        if (draft[2].a != 0 || draft[1].a != 2 ||
            !validate(draft).error.empty())
          return 71;
        applyGraph(false);
        paint();
        if (editor || live.size() != 3)
          return 72;
        traceStart(cell(probs, 2, 3));
        paint();
        traceStep(1);
        paint();
        traceExit();
        for (int i = 0; i < 4; i++) {
          openBuilder();
          selectSample(i);
          paint();
          applyGraph(false);
          paint();
          if (editor)
            return 73;
          run(1);
          paint();
          mode(1);
          paint();
          traceStart(loss);
          paint();
          traceExit();
        }
        applyGraph(true);
        paint();
        if (glGetError() != GL_NO_ERROR)
          return 74;
      }
      if (strstr(cmd, "editor")) {
        openBuilder();
        if (strstr(cmd, "fit"))
          frameNodes(true);
      }
      if (strstr(cmd, "deep")) {
        traceStart(cell(probs, 2, 3));
        center = goal;
        scale = goalScale;
      }
      if (strstr(cmd, "trace")) {
        traceStart(cell(firstQ, 2, 3));
        center = goal;
        scale = goalScale;
      }
      if (strstr(cmd, "custom")) {
        selectSample(1);
        chosen = 6;
        applyGraph(false);
      }
      if (strstr(cmd, "dot")) {
        startDot();
        for (int j = 0; j < 12; j++)
          advance(1);
        center = goal;
        scale = goalScale;
      }
      if (strstr(cmd, "full")) {
        startDot();
        for (int j = 0; j < 15; j++)
          advance(1);
        center = goal;
        scale = goalScale;
      }
      if (strstr(cmd, "wire")) {
        beginWires(firstQ - 2);
        wireSeek(writeAt[cell(firstQ - 2, 2, 3, 7)] - 1);
        pulse = 1;
        center = goal;
        scale = goalScale;
      }
      if (strstr(cmd, "code")) {
        dock = 4;
        aim(n[sel].t);
        center = goal;
        scale = goalScale;
      }
      if (strstr(cmd, "matrix"))
        dock = 1;
      if (strstr(cmd, "experiment")) {
        dock = 2;
        changeWeight(W[pin] + delta);
        gradientTest();
      }
      if (strstr(cmd, "backward")) {
        mode(1);
        setCursor(1);
        center = goal;
        scale = goalScale;
      }
      if (strstr(cmd, "sgd")) {
        run(1);
        center = goal;
        scale = goalScale;
      }
      if (strstr(cmd, "school")) {
        learn::enter();
        ofstream log("school.txt");
        for (int j = 0; j < int(learn::steps.size()); j++) {
          learn::go(j);
          log << learn::steps[j].title << endl;
          paint();
          if (learn::steps[j].key.empty())
            for (int p = 0; p < 6; p++) {
              learn::pattern = p;
              paint();
            }
        }
        learn::open = false;
        openModels();
        if (!big::model)
          return 95;
        for (int j = 0; j < 19; j++) {
          big::select(j);
          paint();
        }
        big::open = false;
        log << "PASS " << glGetError() << endl;
      }
      if (strstr(cmd, "learn"))
        learn::enter(3);
      if (strstr(cmd, "broadcast"))
        learn::enter(1);
      if (strstr(cmd, "project"))
        learn::enter(5);
      if (strstr(cmd, "large"))
        openModels();
      SetWindowPos(win, nullptr, 0, 0, 1460, 957, SWP_NOZORDER | SWP_NOMOVE);
      width = 1440;
      height = 900;
      capture();
      return 0;
    }
    ShowWindow(win, SW_MAXIMIZE);
    lesson(3);
    aim(firstQ - 2);
    center = goal;
    scale = goalScale;
    learn::enter();
    auto lastFrame = Clock::now();
    D acc = 0;
    for (;;) {
      MSG m;
      while (PeekMessage(&m, nullptr, 0, 0, PM_REMOVE)) {
        if (m.message == WM_QUIT)
          return 0;
        TranslateMessage(&m);
        DispatchMessage(&m);
      }
      auto now = Clock::now();
      D dt = min(.15, chrono::duration<D>(now - lastFrame).count());
      lastFrame = now;
      if (waiting() && pulse < 1) {
        pulse = min(1., pulse + dt * max(2.5, rate() * 1.8));
        dirty = true;
      }
      if (learn::open && learn::animate && learn::focusID >= 0) {
        Dot dot(learn::focusID);
        learn::clockTime += dt;
        if (dot.p >= 0 && learn::clockTime > .95) {
          learn::clockTime = 0;
          learn::term = (learn::term + 1) % ts[dot.p].d;
          dirty = true;
        }
      }
      if (tracing && ancestry.autoplay) {
        acc += dt * 3;
        if (acc >= 1) {
          acc -= 1;
          traceStep(-1);
          dirty = true;
        }
      } else if (playing) {
        acc += dt * rate();
        while (acc >= 1 && playing) {
          advance(1);
          acc -= 1;
        }
        dirty = true;
      } else
        acc = 0;
      D k = 1 - exp(-dt * 11);
      V d = goal - center;
      if ((abs(d.x) + abs(d.y) + abs(d.z)) * scale > .05 ||
          abs(goalScale - scale) > .001) {
        center = center + d * k;
        scale += (goalScale - scale) * k;
        dirty = true;
      }
      if (dirty && !IsIconic(win)) {
        paint();
        SwapBuffers(dc);
        dirty = false;
      }
      MsgWaitForMultipleObjects(0, nullptr, FALSE, playing || dirty ? 2 : 10,
                                QS_ALLINPUT);
    }
  } catch (exception &e) {
    if (shot)
      ofstream("frame.txt") << e.what();
    else
      MessageBoxA(nullptr, e.what(), "Flux", MB_ICONERROR);
    return 9;
  }
}
