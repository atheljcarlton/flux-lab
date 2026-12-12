// Synchronized numeric views into the same graph as the 3D renderer.
void trip(int id) {
  phase = 0;
  pick(id, false);
  aim(n[id].t);
  stride = 0;
}
void chip(int x, int y, int w, int id, bool active, C c, string tag = "") {
  bool pending = phase == 0 && id > built();
  bool hot =
      mouse.x >= x && mouse.x < x + w && mouse.y >= y && mouse.y < y + 23;
  rect(x, y, w, 23,
       active    ? 0x235046
       : hot     ? 0x2b3e55
       : pending ? 0x131e2d
                 : 0x1c2b3d);
  string value = tag.empty() ? (pending ? "..."
                                        : num(n[id].v, w >= 88   ? 6
                                                       : w >= 65 ? 4
                                                                 : 2))
                             : tag;
  if (int(value.size()) * 8 > w - 6)
    value = num(n[id].v, 2);
  if (int(value.size()) * 8 > w - 4)
    value = "open";
  text(x + 4, y + 3, value, active ? mint : pending ? muted : c, 3);
  hits.push_back({x, y, w, 23, [id] { trip(id); }});
}
void switchDock(int k) {
  dock = k;
  playing = false;
  if (dock == 2 && candidate() >= 0) {
    pin = candidate();
    checkedAt = -1;
  }
  aim(n[sel].t);
}
void tableView(int top) {
  int id = focus();
  auto &a = n[id];
  Dot d(id);
  int w = (view - 32) / 3;
  vector<int> block;
  if (phase == 2)
    block = {id, id, id};
  else if (phase == 1)
    block = {id, rev[cursor].to, rev[cursor].to};
  else if (d.p >= 0) {
    auto &term = n[d.term(d.k)];
    block = {term.a, term.b, d.out()};
  } else
    block = {a.a, a.b, id};
  for (int u = 0; u < 3; u++) {
    int v = block[u], x = 16 + w * u;
    if (v < 0) {
      text(x, top + 16, "No " + string(u ? "second" : "first") + " tensor",
           muted);
      continue;
    }
    auto &m = ts[n[v].t];
    int k = (v - m.first) % m.d;
    string title = m.name;
    if (phase == 1)
      title = array<string, 3>{"Incoming dL", "Before", "After"}[u];
    if (phase == 2)
      title = array<string, 3>{"Weight", "Gradient", "Proposed"}[u];
    if (title.length() > 21)
      title = title.substr(0, 19) + "..";
    text(x, top,
         title + "   " + I(m.r) + "x" + I(m.c) + (m.d > 1 ? "  k=" + I(k) : ""),
         u == 2 ? mint : gold, 1);
    int size = min({21, (w - 22) / m.c, 114 / m.r});
    for (int i = 0; i < m.r; i++)
      for (int j = 0; j < m.c; j++) {
        int q = cell(n[v].t, i, j, k), xx = x + j * size,
            yy = top + 20 + i * size;
        bool path = false;
        if (!phase && d.p >= 0 && u < 2)
          for (int z = 0; z < ts[d.p].d; z++) {
            auto &b = n[d.term(z)];
            if (q == (u ? b.b : b.a))
              path = true;
          }
        D val = n[q].v;
        if (phase == 2)
          val = u == 0 ? val : u == 1 ? n[q].g : val - eta * n[q].g;
        if (phase == 1) {
          val = liveG[q];
          if (u == 1 && q == rev[cursor].to)
            val = rev[cursor].before;
        }
        bool future = !phase && q > built();
        rect(xx, yy, size - 1, size - 1,
             v == q    ? ink
             : path    ? gold
             : future  ? 0x223145
             : val < 0 ? violet
                       : mint,
             v == q || path || future ? 1
             : !isfinite(val)         ? .09
                                      : .16 + .8 * min(1., sqrt(abs(val))));
        if (mouse.x >= xx && mouse.x < xx + size && mouse.y >= yy &&
            mouse.y < yy + size)
          text(x, top + 139, future ? "Pending  " + label(q) : num(val), ink,
               3);
        hits.push_back({xx, yy, size, size, [q] {
                          if (phase == 2)
                            pick(q, false);
                          else if (phase == 1)
                            pick(q);
                          else
                            trip(q);
                        }});
      }
  }
}
void experiment(int y) {
  int p = pars[pin], c = candidate();
  button(
      16, y, 124, "Save baseline",
      [] {
        baseline.store();
        playing = false;
      },
      false, 27);
  button(
      146, y, 92, "Restore",
      [] {
        playing = false;
        baseline.restore();
      },
      false, 27);
  button(
      244, y, 132, c < 0 ? "Pick a weight" : "Pin selection",
      [] {
        if (candidate() >= 0) {
          pin = candidate();
          checkedAt = -1;
        }
      },
      false, 27);
  button(
      382, y, 92, "- " + num(delta, 3), [] { changeWeight(W[pin] - delta); },
      false, 27);
  button(
      480, y, 92, "+ " + num(delta, 3), [] { changeWeight(W[pin] + delta); },
      false, 27);
  button(578, y, 72, "Zero", [] { changeWeight(0); }, false, 27);
  button(
      656, y, 67, "Size",
      [] { delta = delta == .05  ? .5
                   : delta == .5 ? .001
                                 : .05; }, false, 27);
  int col = (view - 40) / 3;
  y += 36;
  text(16, y, "MEASURE", muted, 1);
  text(col, y, "BASELINE", muted, 1);
  text(col * 2 - 56, y, "NOW", mint, 1);
  text(col * 2 + col / 2 - 35, y, "CHANGE", blue, 1);
  auto row = [&](string name, D b, D v) {
    y += 21;
    text(16, y, name, ink, 3);
    text(col, y, num(b, 10), muted, 3);
    text(col * 2 - 56, y, num(v, 10), mint, 3);
    text(col * 2 + col / 2 - 35, y,
         isfinite(v) && isfinite(b) ? num(v - b, 9) : "n/a", blue, 3);
  };
  row(label(p), baseline.weights[pin], W[pin]);
  row("Loss", baseline.values[loss], n[loss].v);
  row("dL / d weight", baseline.grad[p], n[p].g);
  if (!waiting())
    row("Selected value", baseline.values[sel], n[sel].v);
  else {
    y += 21;
    text(16, y, "Awaiting output", muted);
  }
  y += 29;
  button(16, y, 128, "Check gradient", [] { gradientTest(); }, false, 26);
  button(150, y, 106, "Find weight", [p] { trip(p); }, false, 26);
  text(268, y + 4,
       checkedAt == generation
           ? checkMsg
           : "Nudge the pinned weight, then inspect any downstream cell.",
       muted, 1);
}
void arithmetic(int y) {
  int id = focus(), t = n[id].t;
  auto &a = n[id];
  auto &m = ts[t];
  Dot d(id);
  if (phase == 1) {
    auto &e = rev[cursor];
    text(18, y,
         "dL/d " + label(e.to) + "  +=  dL/d " + label(e.from) +
             "  *  local derivative",
         ink, 3);
    text(18, y + 24,
         num(e.before, 12) + " + (" + num(n[e.from].g, 12) + ") * (" +
             num(e.local, 12) + ") = " + num(e.after),
         mint, 3);
    text(18, y + 52, "FORWARD RULE    /    " + string(a.op), muted, 1);
    text(18, y + 73, scalarExpr(id), gold, 3);
    text(18, y + 104,
         "Contribution    " + num(n[e.from].g * e.local) +
             "         Final accumulator    " + num(n[e.to].g),
         ink, 3);
    button(
        18, y + 133, 167, "Go to forward rule", [id] { trip(id); }, false, 25);
    button(
        193, y + 133, 171, "Next contribution",
        [=] {
          playing = false;
          for (int k = cursor + 1; k < int(rev.size()); k++)
            if (rev[k].to == e.to) {
              setCursor(k);
              break;
            }
        },
        false, 25);
    return;
  }
  if (phase == 2) {
    text(18, y, "W_new = W - learning rate * dL/dW     [" + dims(t) + "]", ink,
         3);
    text(18, y + 27, label(id) + "   /   proposed update", gold, 3);
    text(18, y + 53,
         num(a.v) + " - " + num(eta, 4) + " * (" + num(a.g) +
             ") = " + num(a.v - eta * a.g),
         mint, 3);
    text(18, y + 83, "Change    " + num(-eta * a.g), blue, 3);
    text(18, y + 113,
         "Preview only. Train 1 writes all 832 proposed values together and "
         "computes the next pass.",
         muted);
    return;
  }
  text(18, y, tensorExpr(id), blue, 3);
  if (d.p >= 0 && view > 955) {
    string dest = label(d.out());
    text(view - 320, y, "Output  " + dest, mint, 3);
  }
  text(18, y + 23, scalarExpr(id), ink, 3);
  if (d.p >= 0) {
    auto &products = ts[d.p];
    int K = products.d;
    int w = (view - 141) / K;
    text(18, y + 50, "k", muted, 1);
    for (int k = 0; k < K; k++) {
      int x = 117 + k * w;
      auto &b = n[d.term(k)];
      text(x + 5, y + 50, I(k), k == d.k ? mint : muted, 1);
      chip(x, y + 68, w - 3, b.a, false, gold);
      chip(x, y + 93, w - 3, b.b, false, gold);
      chip(x, y + 118, w - 3, d.term(k), id == d.term(k), blue);
      chip(x, y + 143, w - 3, d.sum(k),
           id == d.sum(k) || id == d.out() && k == K - 1, mint);
    }
    text(18, y + 71, "Left", gold, 1);
    text(18, y + 96, "Right", gold, 1);
    text(18, y + 121, "Product", blue, 1);
    text(18, y + 146, "Running sum", mint, 1);
    if (view > 900)
      button(
          view - 276, y - 59, 116, "Trace one dot", [] { startDot(); },
          stride == 2, 22);
    if (view <= 900)
      button(
          view - 107, y - 59, 103, "Trace dot", [] { startDot(); }, stride == 2,
          22);
    if (view > 900)
      button(
          view - 152, y - 59, 136, "Jump to result",
          [=]() mutable { trip(d.out()); }, false, 22);
  } else {
    int row = (id - m.first) / (m.c * m.d), j = (id - m.first) / m.d % m.c;
    bool depth = m.d > 1;
    int count = depth ? m.d : m.c;
    text(18, y + 54,
         (depth ? "Reduction depth" : "Output row " + I(row)) +
             string("   /   click any entry to replay its write"),
         muted, 1);
    int w = min(145, (view - 42) / count);
    for (int q = 0; q < count; q++) {
      int v = depth ? cell(t, row, j, q) : cell(t, row, q);
      text(20 + q * w, y + 77, I(q), v == id ? mint : muted, 1);
      chip(18 + q * w, y + 97, w - 3, v, v == id, mint);
    }
    int yy = y + 127;
    wrap(18, yy, m.why, (view - 60) / 8, muted);
  }
}
void bench() {
  int top = floorY(), x = 14;
  rect(0, top, view, dockHeight(), 0x0e1928);
  rect(0, top, view, 1, border);
  hits.push_back({0, top, view, dockHeight(), [] {}});
  for (int j = 0; j < 4; j++) {
    int w = array<int, 4>{110, 96, 106, 62}[j];
    button(
        x, top + 6, w,
        array<string, 4>{"Calculation", "Tensors", "Experiment", "Hide"}[j],
        [j] { switchDock(j); }, dock == j, 27);
    x += w + 5;
  }
  bool marked = atStop();
  button(
      x, top + 6, 119, marked ? "Clear stop" : "Set stop",
      [] {
        if (atStop())
          stopAt = -1;
        else {
          stopAt = cursor;
          stopWire = wiring() ? eventIndex() : -1;
          stopPhase = phase;
        }
      },
      marked, 27);
  text(x + 132, top + 11,
       playing  ? "PLAYING"
       : marked ? "BREAKPOINT"
                : "PAUSED",
       playing ? mint : gold, 1);
  if (dock == 4) {
    sourceView(top);
    return;
  }
  if (dock == 3)
    return;
  int id = focus(), t = n[id].t;
  auto &m = ts[t];
  string stage = stageName();
  text(18, top + 41, stage + "   " + label(id) + "    /    " + n[id].op,
       phase == 1 ? pink : mint, 3);
  if (!phase)
    text(view - 200, top + 41,
         I(id - m.first + int(!waiting())) + " / " + I(m.end - m.first) +
             " in tensor",
         muted, 1);
  if (dock == 0 && waiting())
    wirePanel(top + 65);
  else if (dock == 0)
    arithmetic(top + 65);
  if (dock == 1) {
    if (!phase)
      text(18, top + 60, tensorExpr(id), blue, 3);
    tableView(top + (!phase ? 80 : 64));
  }
  if (dock == 2)
    experiment(top + 64);
}
