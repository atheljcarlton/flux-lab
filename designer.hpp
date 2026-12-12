// Native graph editor. Drafts stay independent of the currently executing
// model.
bool editor = false;
Graph draft;
vector<Graph> undoStack;
int chosen = 0, plug = -1, moving = -1, pressed = -1, dragX, dragY;
bool panning = false;
D zoom = 1, panX = 0, panY = 0;
string notice;
D savedLoss = 0;
int savedVersion = -1;
Graph sample(int type) {
  Graph g;
  auto put = [&](int kind, int x, int y, int a = -1, int b = -1, D s = .5) {
    g.push_back({kind, x * 192., y * 64., a, b, s});
    return int(g.size()) - 1;
  };
  int x = put(EMBED_IN, 0, 2);
  if (type == 0) {
    put(PREDICT, 2, 2, x);
    return g;
  }
  int z = put(NORM, 1, 2, x), v = z, col = 2;
  if (type == 1 || type == 3) {
    int q = put(QUERY, 2, 0, z), k = put(KEYMAP, 2, 2, z),
        values = put(VALUE, 2, 4, z);
    if (type == 1) {
      int sc = put(SCORES, 3, 1, q, k),
          scaled = put(SCALE, 4, 1, sc, -1, 1 / sqrt(8.));
      int mask = put(MASK, 5, 1, scaled), sm = put(SOFT, 6, 1, mask);
      v = put(MIXVAL, 7, 2, sm, values);
      col = 8;
    } else {
      int h[2];
      for (int j = 0; j < 2; j++) {
        int r = j ? 5 : -2, s = j ? RIGHT4 : LEFT4;
        int lq = put(s, 3, r, q), lk = put(s, 3, r + 2, k),
            lv = put(s, 3, r + 4, values);
        int scores = put(SCORES, 4, r + 1, lq, lk),
            scaleNode = put(SCALE, 5, r + 1, scores),
            mask = put(MASK, 6, r + 1, scaleNode),
            sm = put(SOFT, 7, r + 1, mask);
        h[j] = put(MIXVAL, 8, r + 2, sm, lv);
      }
      v = put(JOIN, 9, 2, h[0], h[1]);
      col = 10;
    }
    int o = put(OUTMAP, col++, 2, v);
    v = put(PLUS, col++, 2, x, o);
    if (type == 3) {
      x = v;
      v = put(NORM, col++, 2, v);
    }
  }
  if (type == 2 || type == 3) {
    int wide = put(EXPAND, col++, 2, v);
    int rel = put(RELU, col++, 2, wide);
    int narrowLayer = put(CONTRACT, col++, 2, rel);
    v = put(PLUS, col++, 2, x, narrowLayer);
  }
  int y = put(NORM, col++, 2, v);
  put(PREDICT, col, 2, y);
  if (type == 1) {
    int xy[][2] = {{0, 1}, {1, 1}, {2, 0}, {2, 2}, {2, 5}, {3, 1}, {4, 1},
                   {5, 1}, {3, 4}, {4, 5}, {5, 5}, {3, 8}, {4, 8}, {5, 8}};
    for (int i = 0; i < 14; i++) {
      g[i].x = xy[i][0] * 194.;
      g[i].y = xy[i][1] * 67.;
    }
  }
  if (type == 2)
    g[0].y -= 140;

  return g;
}
int nodeX(int i) { return int(206 + panX + draft[i].x * zoom); }
int nodeY(int i) { return int(78 + panY + draft[i].y * zoom); }
int nw() { return int(160 * zoom); }
int nh() { return int(98 * zoom); }
int jack(int i, int slot) {
  return nodeY(i) + int((slot < 0 ? 59 : slot == 0 ? 43 : 77) * zoom);
}
C nodeColor(int kind) {
  if (kind == EMBED_IN || kind == PREDICT)
    return mint;
  if (kind >= QUERY && kind <= CONTRACT)
    return gold;
  if (kind >= SCORES && kind <= MIXVAL)
    return violet;
  if (kind == PLUS || kind == TIMES || kind == JOIN)
    return pink;
  return blue;
}
void frameNodes(bool fit) {
  D l = 1e8, r = -1e8, b = -1e8, t = 1e8;
  for (auto &a : draft) {
    l = min(l, a.x);
    r = max(r, a.x + 160);
    b = max(b, a.y + 98);
    t = min(t, a.y);
  }
  zoom = fit ? clamp(min((width - 507.) / (r - l), (height - 188.) / (b - t)),
                     .12, 1.25)
             : 1.;
  panX = fit ? (width - 437 - (r + l) * zoom) * .5 : 22 - l;
  panY = (height - 147 - (t + b) * zoom) * .5;
}
void recordDraft() {
  if (!draft.empty())
    undoStack.push_back(draft);
  if (undoStack.size() > 48)
    undoStack.erase(undoStack.begin());
  notice.clear();
}
void selectSample(int k) {
  recordDraft();
  draft = sample(k);
  chosen = 0;
  plug = -1;
  frameNodes(k != 3);
}
void openBuilder() {
  playing = false;
  editor = true;
  drag = false;
  plug = -1;
  moving = -1;
  pressed = -1;
  panning = false;
  if (draft.empty()) {
    selectSample(1);
    chosen = 5;
  }
  notice.clear();
}
void addNode(int k) {
  if (draft.size() >= 64) {
    notice = "Limit of 64 blocks reached.";
    return;
  }
  recordDraft();
  D xx = ((width - 440) * .5 - panX) / zoom - 80,
    yy = ((height - 140) * .5 - panY) / zoom - 49;
  for (int j = 0; j < 10; j++) {
    bool overlap = false;
    for (auto &a : draft)
      if (abs(a.x - xx) < 155 && abs(a.y - yy) < 96)
        overlap = true;
    if (!overlap)
      break;
    yy += 112;
    if (yy * zoom + panY > height - 256) {
      yy = (16 - panY) / zoom;
      xx += 60;
    }
  }
  draft.push_back({k, xx, yy});
  chosen = int(draft.size()) - 1;
  plug = -1;
}
void eraseBlock() {
  if (chosen < 0 || draft[chosen].kind == EMBED_IN ||
      draft[chosen].kind == PREDICT) {
    notice = "Embeddings and Predict stay in place.";
    return;
  }
  recordDraft();
  draft.erase(draft.begin() + chosen);
  for (auto &b : draft)
    for (int *q : {&b.a, &b.b})
      if (*q == chosen)
        *q = -1;
      else if (*q > chosen)
        --*q;
  plug = -1;
  chosen = 0;
}
void undoDraft() {
  if (undoStack.empty())
    return;
  draft = undoStack.back();
  undoStack.pop_back();
  chosen = 0;
  plug = -1;
  notice.clear();
}
void connectPort(int dest, int slot, int src) {
  if (src == dest) {
    notice = "A block cannot feed itself.";
    return;
  }
  recordDraft();
  (slot ? draft[dest].b : draft[dest].a) = src;
  chosen = dest;
  plug = -1;
}
void fileGraph(bool save) {
  wchar_t name[MAX_PATH] = L"experiment.flux";
  OPENFILENAMEW o{};
  o.lStructSize = sizeof o;
  o.hwndOwner = win;
  o.lpstrFilter = L"Flux architecture\0*.flux\0\0";
  o.lpstrFile = name;
  o.nMaxFile = MAX_PATH;
  o.lpstrDefExt = L"flux";
  o.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
            (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
  if (save) {
    if (!GetSaveFileNameW(&o))
      return;
    ofstream f(name);
    f << "FLUX1 " << draft.size() << "\n" << setprecision(17);
    for (auto &v : draft)
      f << v.kind << " " << v.x << " " << v.y << " " << v.a << " " << v.b << " "
        << v.factor << "\n";
    f.close();
    notice = f ? "Architecture saved." : "Save failed.";
  } else {
    if (!GetOpenFileNameW(&o))
      return;
    ifstream f(name);
    string tag;
    int size = 0;
    notice = "Invalid architecture file.";
    if (!(f >> tag >> size) || tag != "FLUX1" || size < 2 || size > 64)
      return;
    Graph g(size);
    int ins = 0, outs = 0;
    for (auto &v : g) {
      if (!(f >> v.kind >> v.x >> v.y >> v.a >> v.b >> v.factor) ||
          v.kind < 0 || v.kind >= KIND_COUNT || v.a >= size || v.b >= size ||
          v.a < -1 || v.b < -1 ||
          !(abs(v.x) < 100000 && abs(v.y) < 100000 && abs(v.factor) <= 4))
        return;
      ins += v.kind == EMBED_IN;
      outs += v.kind == PREDICT;
    }
    if (ins != 1 || outs != 1)
      return;
    recordDraft();
    draft = move(g);
    chosen = 0;
    plug = -1;
    frameNodes(true);
    notice = validate(draft).future
                 ? "Unmasked attention can see future targets."
                 : "";
  }
}
void applyGraph(bool original) {
  if (!original) {
    auto plan = validate(draft);
    if (!plan.error.empty()) {
      notice = plan.error;
      return;
    }
  }
  auto old = live;
  D prev = n[loss].v;
  live = original ? Graph{} : draft;
  build();
  bool bad = !isfinite(n[loss].v);
  for (auto &q : n)
    if (!isfinite(q.g) || isnan(q.v))
      bad = true;
  if (bad) {
    live = old;
    build();
    notice = "Numerical overflow. Reduce scaling.";
    return;
  }
  steps = 0;
  history.clear();
  lessons();
  resetSession();
  showList = false;
  scroll = 0;
  dock = 0;
  follow = true;
  stride = 0;
  editor = false;
  notice.clear();
  playing = false;
  buildView = false;
  mode(0);
  int t = original ? firstQ : mapping[chosen];
  if (!original && draft[chosen].kind == PREDICT)
    t = probs;
  if (!original && draft[chosen].kind == EMBED_IN)
    t = probs;
  gotoT(t);
  savedLoss = prev;
  savedVersion = generation;
  center = goal;
  scale = goalScale;
  shown.clear();
  screen.clear();
  hits.clear();
}
void circle(int x, int y, int r, C col) {
  color(col);
  glBegin(GL_TRIANGLE_FAN);
  glVertex2i(x, y);
  for (int j = 0; j <= 20; j++)
    glVertex2d(x + r * cos(j * .31415926536), y + r * sin(j * .31415926536));
  glEnd();
}
void cable(int x, int y, int u, int v, C c, bool hot) {
  D dx = u < x ? min(55., zoom * 60) : max(12., abs(u - x) * .48);
  glLineWidth(hot ? 3.f : 2.f);
  color(c, hot ? 1 : .75);
  glBegin(GL_LINE_STRIP);
  if (u > x + 200 * zoom && v > y + 300 * zoom) {
    glVertex2i(x, y);
    glVertex2d(x + 14 * zoom, y);
    glVertex2d(x + 14 * zoom, v - 12 * zoom);
    glVertex2d(x + 25 * zoom, v);
    glVertex2i(u, v);
  } else if (u < x && v > y + 100 * zoom) {
    D mid = (y + v) * .5;
    glVertex2i(x, y);
    glVertex2d(x + 18 * zoom, y);
    glVertex2d(x + 26 * zoom, y + 10 * zoom);
    glVertex2d(x + 26 * zoom, mid - 10 * zoom);
    glVertex2d(x + 16 * zoom, mid);
    glVertex2d(u - 16 * zoom, mid);
    glVertex2d(u - 26 * zoom, mid + 10 * zoom);
    glVertex2d(u - 26 * zoom, v - 10 * zoom);
    glVertex2d(u - 16 * zoom, v);
    glVertex2i(u, v);
  } else
    for (int k = 0; k <= 40; k++) {
      D a = k / 40., b = 1 - a, h = a * a * (3 - 2 * a);
      glVertex2d(x + (u - x) * h + 3 * dx * a * b * (b - a), y + (v - y) * h);
    }
  glEnd();
  glLineWidth(1);
}
string shapeName(int w) {
  if (w == 0)
    return "?";
  if (w == -1)
    return "scores";
  if (w == -2)
    return "masked";
  if (w == -3)
    return "weights";
  return I(N) + " x " + I(w);
}
void drawBuilder() {
  auto p = validate(draft);
  int pane = width - 226;
  rect(0, 0, width, height, bg);
  glEnable(GL_SCISSOR_TEST);
  glScissor(202, 62, pane - 202, height - 130);
  int grid = max(12, int(30 * zoom));
  for (int x = 200 + int(panX) % grid; x < pane; x += grid)
    for (int y = 70 + int(panY) % grid; y < height; y += grid)
      rect(x, y, 2, 2, 0x202c3c);
  for (int i = 0; i < int(draft.size()); i++) {
    auto &b = draft[i];
    for (int j = 0; j < ports(b.kind); j++) {
      int src = j ? b.b : b.a;
      if (src >= 0)
        cable(nodeX(src) + nw(), jack(src, -1), nodeX(i), jack(i, j),
              nodeColor(draft[src].kind), i == chosen || src == chosen);
    }
  }
  if (plug >= 0)
    cable(nodeX(plug) + nw(), jack(plug, -1), mouse.x, mouse.y, mint, true);
  for (int i = 0; i < int(draft.size()); i++) {
    int x = nodeX(i), y = nodeY(i), w = nw(), h = nh(), k = draft[i].kind;
    if (x > pane || x + w < 203 || y > height - 50 || y + h < 68)
      continue;
    C c = nodeColor(k);
    rect(x - 2, y - 2, w + 4, h + 4, i == chosen ? mint : 0x34435a);
    rect(x, y, w, h, 0x151f30);
    rect(x, y, w, int(25 * zoom), c, .18);
    rect(x, y, w, 3, c);
    if (zoom >= .59) {
      text(x + 6, y + 4, names[k], c, 1);
      if (zoom >= .86)
        text(x + w - 32, y + 4, "#" + I(i + 1), muted, 1);
      text(x + w - 61, jack(i, -1) - 8, shapeName(p.shape[i]), ink, 1);
    } else if (zoom > .28)
      text(x + 3, y + 4, names[k].substr(0, max(2, w / 8 - 1)), c, 1);
    for (int j = 0; j < ports(k); j++) {
      int yy = jack(i, j);
      circle(x, yy, 7, bg);
      circle(x, yy, 5, (j ? draft[i].b : draft[i].a) < 0 ? pink : blue);
      if (zoom >= .63)
        text(x + 10, yy - 8, j ? "B" : "A", muted, 1);
    }
    if (k != PREDICT) {
      circle(x + w, jack(i, -1), 8, bg);
      circle(x + w, jack(i, -1), 6, i == plug ? ink : c);
    }
  }
  glDisable(GL_SCISSOR_TEST);
  rect(0, 0, width, 68, panel);
  rect(0, 68, 202, height - 68, panel);
  rect(pane, 68, 226, height - 68, panel);
  text(17, 18, "Flux", ink, 2);
  text(84, 23, "ARCHITECTURE", mint, 1);
  button(216, 18, 80, "3D view", [] { editor = false; });
  button(302, 18, 72, "Undo", undoDraft);
  button(380, 18, 80, "Fit all", [] { frameNodes(true); });
  button(466, 18, 78, "100%", [] { frameNodes(false); });
  button(550, 18, 68, "Save", [] { fileGraph(true); });
  button(624, 18, 68, "Load", [] { fileGraph(false); });
  button(width - 351, 18, 146, "Original model", [] { applyGraph(true); });
  button(
      width - 197, 18, 178, "Run in 3D   /   Enter", [] { applyGraph(false); },
      true);
  text(16, 81, "ADD A PRIMITIVE", muted, 1);
  int dy = min(32, (height - 175) / (KIND_COUNT - 2));
  for (int k = 1; k < PREDICT; k++) {
    int y = 106 + (k - 1) * dy;
    button(16, y, 170, "   " + names[k], [k] { addNode(k); }, false, dy - 3);
    rect(22, y + 6, 3, max(3, dy - 15), nodeColor(k));
  }
  int x = pane + 15;
  text(x, 83, "STARTING GRAPHS", muted, 1);
  for (int i = 0; i < 4; i++)
    button(x, 108 + i * 35, 196,
           array<string, 4>{"Empty path", "One attention head", "Residual MLP",
                            "Two-head decoder"}[i],
           [i] { selectSample(i); });
  auto &selBlock = draft[chosen];
  int k = selBlock.kind;
  text(x, 271, "SELECTED   /   #" + I(chosen + 1), muted, 1);
  text(x, 296, names[k], nodeColor(k), 2);
  int y = 332;
  wrap(x, y, tips[k], 25);
  y += 6;
  for (int j = 0; j < ports(k); j++) {
    int id = j ? selBlock.b : selBlock.a;
    text(x, y,
         string(j ? "B   " : "A   ") +
             (id < 0 ? "unwired"
                     : "#" + I(id + 1) + "   " + names[draft[id].kind]),
         id < 0 ? pink : ink, 1);
    y += 22;
  }
  if (k == SCALE) {
    button(x, y, 196, "Factor   " + num(selBlock.factor, 6), [] {
      recordDraft();
      auto &v = draft[chosen].factor;
      v = v == .5             ? 1 / sqrt(8.)
          : v == 1 / sqrt(8.) ? .25
          : v == .25          ? 1
          : v == 1            ? 2
                              : .5;
    });
    y += 38;
  }
  if (k != EMBED_IN && k != PREDICT)
    button(x, y, 196, "Remove   /   Del", eraseBlock);
  y = height - 194;
  text(x, y, "INTERACTION", muted, 1);
  y += 23;
  wrap(x, y,
       "Drag output to input. Right-click a port to disconnect. Drag empty "
       "space to pan. Wheel to zoom.",
       26);
  rect(0, height - 62, width, 62, 0x111e2c);
  string status = !notice.empty() ? notice
                  : plug >= 0
                      ? "Select a destination port. Esc cancels the wire."
                  : !p.error.empty() ? p.error
                  : p.future ? "Unmasked attention can see future targets."
                             : "Ready to run   /   next-word prediction";
  text(18, height - 52, status, p.error.empty() && !p.future ? mint : gold);
  text(18, height - 28,
       I(int(draft.size())) + " blocks    |    " + I(int(zoom * 100)) +
           "%    |    Repeated projection blocks share weights. Run preserves "
           "weights and resets the training curve.",
       muted, 1);
}

bool editorEvent(UINT msg, WPARAM wp, LPARAM lp) {
  int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
  if (msg == WM_KEYDOWN) {
    if (moving >= 0 || pressed >= 0 || panning) {
      moving = pressed = plug = -1;
      panning = false;
      ReleaseCapture();
    }
    dirty = true;
    if (wp == VK_ESCAPE) {
      if (plug >= 0)
        plug = -1;
      else
        editor = false;
    }
    if (wp == VK_RETURN)
      applyGraph(false);
    if (wp == VK_DELETE)
      eraseBlock();
    if (wp == 'Z' && GetKeyState(VK_CONTROL) < 0)
      undoDraft();
    if (wp == 'F')
      frameNodes(true);
    if (wp == 'G')
      editor = false;
    return true;
  }
  if (msg == WM_MOUSEWHEEL) {
    POINT p{x, y};
    ScreenToClient(win, &p);
    D old = zoom;
    zoom = clamp(zoom * pow(1.15, GET_WHEEL_DELTA_WPARAM(wp) / 120.), .12, 1.6);
    panX = p.x - 206 - (p.x - 206 - panX) * zoom / old;
    panY = p.y - 78 - (p.y - 78 - panY) * zoom / old;
    dirty = true;
    return true;
  }
  if (msg == WM_MOUSEMOVE) {
    mouse = {x, y};
    dirty = true;
    if (moving >= 0 && moving < int(draft.size())) {
      draft[moving].x += (x - dragX) / zoom;
      draft[moving].y += (y - dragY) / zoom;
    }
    if (panning) {
      panX += x - dragX;
      panY += y - dragY;
    }
    dragX = x;
    dragY = y;
    return true;
  }
  if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN) {
    dirty = true;
    mouse = {x, y};
    dragX = x;
    dragY = y;
    if (msg == WM_LBUTTONDOWN)
      for (auto i = hits.rbegin(); i != hits.rend(); ++i)
        if (x >= i->x && x < i->x + i->w && y >= i->y && y < i->y + i->h) {
          auto fn = i->fn;
          fn();
          return true;
        }
    if (x < 202 || x >= width - 226 || y < 68 || y > height - 62)
      return true;
    for (int i = int(draft.size()) - 1; i >= 0; i--) {
      int xx = nodeX(i), yy = nodeY(i), kind = draft[i].kind;
      for (int j = 0; j < ports(kind); j++)
        if (abs(x - xx) <= 12 && abs(y - jack(i, j)) <= 12) {
          if (msg == WM_RBUTTONDOWN)
            connectPort(i, j, -1);
          else if (plug >= 0)
            connectPort(i, j, plug);
          else {
            chosen = i;
            notice = "Start at the right-hand output port.";
          }
          return true;
        }
      if (kind != PREDICT && abs(x - xx - nw()) < 12 &&
          abs(y - jack(i, -1)) < 12) {
        if (msg == WM_RBUTTONDOWN) {
          recordDraft();
          for (auto &v : draft) {
            if (v.a == i)
              v.a = -1;
            if (v.b == i)
              v.b = -1;
          }
          plug = -1;
          return true;
        }
        plug = pressed = chosen = i;
        notice.clear();
        SetCapture(win);
        return true;
      }
      if (x >= xx && x <= xx + nw() && y >= yy && y <= yy + nh()) {
        chosen = i;
        plug = -1;
        recordDraft();
        moving = i;
        SetCapture(win);
        return true;
      }
    }
    plug = -1;
    panning = true;
    SetCapture(win);
    return true;
  }
  if (msg == WM_LBUTTONUP || msg == WM_RBUTTONUP) {
    if (pressed >= 0 && plug >= 0)
      for (int i = int(draft.size()) - 1; i >= 0 && plug >= 0; i--)
        for (int j = 0; j < ports(draft[i].kind); j++)
          if (abs(nodeX(i) - x) < 14 && abs(jack(i, j) - y) < 14) {
            connectPort(i, j, plug);
            break;
          }
    moving = pressed = -1;
    panning = false;
    ReleaseCapture();
    dirty = true;
    return true;
  }
  return false;
}
