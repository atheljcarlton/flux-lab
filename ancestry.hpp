// A backward slice follows every recorded operand, regardless of its
// derivative.
struct Slice {
  int groupScroll = 0;
  vector<int> groups;
  int root = -1, at = -1, filter = 0, offset = 0, idx = 0, edges = 0,
      tensors = 0;
  bool autoplay = false, forward = false, exact = false;
  vector<unsigned char> member, tensorMask;
  vector<D> derivative;
  vector<int> nodes, rows, trail;
  vector<int> tokens, weights, constants;
  string status;
  void collect(int id) {
    root = id;
    at = id;
    filter = offset = idx = edges = tensors = 0;
    groups.clear();
    groupScroll = 0;
    trail.clear();
    nodes.clear();
    tokens.clear();
    weights.clear();
    constants.clear();
    tensorMask.assign(ts.size(), 0);
    member.assign(n.size(), 0);
    derivative.assign(n.size(), 0);
    member[id] = 1;
    derivative[id] = 1;
    int lastT = -1;
    for (int i = id; i >= 0; --i)
      if (member[i]) {
        auto &a = n[i];
        nodes.push_back(i);
        tensorMask[a.t] = 1;
        if (a.t != lastT) {
          lastT = a.t;
          groups.push_back(i);
          tensors++;
        }
        if (a.a < 0) {
          if (a.t == 0)
            tokens.push_back(i);
          else if (ts[a.t].weight >= 0)
            weights.push_back(i);
          else
            constants.push_back(i);
        }
        for (auto [p, d] : {pair{a.a, a.da}, pair{a.b, a.db}})
          if (p >= 0) {
            member[p] = 1;
            edges++;
            derivative[p] += derivative[i] * d;
          }
      }
    rows = nodes;
    forward = autoplay = false;
    exact = edges <= 1200;
    status.clear();
  }
} ancestry;

void traceVisit(int id, bool remember = true, bool fly = true) {
  auto &tr = ancestry;
  if (id < 0 || id >= int(n.size()) || !tr.member[id])
    return;
  if (remember && id != tr.at)
    tr.trail.push_back(tr.at);
  tr.at = sel = cursor = id;
  substep = -1;
  slice = -1;
  tr.idx =
      int(lower_bound(tr.nodes.begin(), tr.nodes.end(), id, greater<int>()) -
          tr.nodes.begin());
  if (!tr.filter)
    tr.offset = max(0, tr.idx - 2);
  if (fly)
    aim(n[id].t);
}
void traceStart(int id) {
  playing = false;
  phase = 0;
  stride = 0;
  isolate = false;
  showList = false;
  dock = 0;
  tracing = true;
  ancestry.collect(id);
  traceVisit(id, false);
  if (ancestry.nodes.size() <= 250) {
    D lo = 1e9, hi = -1e9, l = 1e9, r = -1e9;
    for (int q : ancestry.nodes) {
      auto p = n[q].pos;
      lo = min(lo, p.y);
      hi = max(hi, p.y);
      l = min(l, p.x);
      r = max(r, p.x);
    }
    goal = {(l + r) / 2, (lo + hi) / 2, 0};
    goalScale =
        clamp(min((view - 140) / (r - l + 11), (height - 330) / (hi - lo + 10)),
              .4, 42.);
  }
}
void traceExit() {
  tracing = false;
  ancestry.autoplay = false;
  aim(n[sel].t);
}
void traceStep(int d) {
  auto &s = ancestry;
  int to = s.idx + d;
  if (to < 0 || to >= int(s.nodes.size())) {
    s.autoplay = false;
    return;
  }
  traceVisit(s.nodes[to], false, follow && n[s.at].t != n[s.nodes[to]].t);
}
void traceExport() {
  wchar_t filename[MAX_PATH] = L"scalar-trace.csv";
  OPENFILENAMEW o{};
  o.lStructSize = sizeof o;
  o.hwndOwner = win;
  o.lpstrFile = filename;
  o.nMaxFile = MAX_PATH;
  o.lpstrFilter = L"Trace CSV\0*.csv\0\0";
  o.lpstrDefExt = L"csv";
  o.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;
  if (!GetSaveFileNameW(&o))
    return;
  ofstream f(filename);
  f << setprecision(17)
    << "node,label,operation,value,input_a,input_b,local_a,local_b,d_root_d_"
       "node,token,definition_line\n";
  auto &s = ancestry;
  for (auto it = s.nodes.rbegin(); it != s.nodes.rend(); ++it) {
    int id = *it;
    auto &a = n[id];
    f << id << ",\"" << label(id) << "\"," << a.op << "," << a.v << "," << a.a
      << "," << a.b << "," << a.da << "," << a.db << "," << s.derivative[id]
      << "," << (a.t == 0 ? vocab[int(a.v)] : "") << "," << ts[a.t].definition
      << "\n";
  }
  f.close();
  s.status = f ? "CSV saved." : "Could not save CSV.";
}
void showSlice() {
  auto &s = ancestry;
  int last = -1;
  for (int i : s.nodes) {
    auto &a = n[i];
    if (s.exact) {
      for (int j : {a.a, a.b})
        if (j >= 0)
          wire(n[j].pos, a.pos, tint(a.t), .20);
    } else if (a.t != last) {
      last = a.t;
      set<int> incoming;
      for (int j = ts[last].first; j < ts[last].end; j++)
        if (s.member[j])
          for (int p : {n[j].a, n[j].b})
            if (p >= 0 && n[p].t != last)
              incoming.insert(n[p].t);
      for (int j : incoming)
        wire(ts[j].center, ts[last].center, tint(last), .55);
    }
  }
}
void traceHud() {
  auto &s = ancestry;
  int id = s.at;
  auto &a = n[id];
  int x = view + 15, w = width - x - 14;
  rect(0, 0, width, 68, panel);
  rect(view, 68, width - view, height - 68, panel);
  button(14, 17, 110, "<  3D view", traceExit);
  text(146, 10,
       "VALUE TRACE   /   " + I(int(s.nodes.size())) + " SCALARS   /   " +
           I(s.edges) + " EDGES   /   " + I(s.tensors) + " TENSORS",
       mint, 1);
  text(145, 30, label(s.root) + "   =   " + num(n[s.root].v), ink, 3);
  button(width - 348, 18, 105, "Root", [&] {
    s.autoplay = false;
    traceVisit(s.root);
  });
  button(width - 237, 18, 108, "New root", [id] { traceStart(id); });
  button(width - 123, 18, 106, "Save CSV", traceExport);
  text(x, 87, "DEPENDENCIES", muted, 1);
  int bx = x;
  for (int j = 0; j < 4; j++) {
    int bw = array<int, 4>{48, 73, 87, 83}[j];
    button(
        bx, 111, bw,
        array<string, 4>{"All", "Tokens", "Weights", "Constants"}[j],
        [j] {
          auto &z = ancestry;
          z.filter = j;
          z.offset = 0;
          z.rows = j == 1   ? z.tokens
                   : j == 2 ? z.weights
                   : j == 3 ? z.constants
                            : z.nodes;
        },
        s.filter == j, 27);
    bx += bw + 4;
  }
  int count = (height - 243) / 43;
  s.offset = clamp(s.offset, 0, max(0, int(s.rows.size()) - count));
  text(x, 150, I(int(s.rows.size())) + " entries   /   scroll to explore",
       muted, 1);
  for (int i = s.offset; i < min(int(s.rows.size()), s.offset + count); i++) {
    int j = s.rows[i], y = 175 + (i - s.offset) * 43;
    string tag = label(j);
    if (n[j].t == 0)
      tag += "   '" + vocab[int(n[j].v)] + "'";
    rect(x, y, w, 40, j == id ? 0x1c443f : 0x152133);
    text(x + 7, y + 2, tag.substr(0, 37), j == id ? mint : ink, 3);
    text(x + 7, y + 21, string(n[j].op) + "    " + num(n[j].v, 11), muted, 1);
    hits.push_back({x, y, w, 40, [j] {
                      ancestry.autoplay = false;
                      traceVisit(j);
                    }});
  }
  text(x, height - 61, "Recorded tokens, including zero paths", muted, 1);
  string sentence;
  for (auto it = s.tokens.rbegin(); it != s.tokens.rend(); ++it)
    sentence += vocab[int(n[*it].v)] + " ";
  text(x, height - 37, sentence.empty() ? "No token dependency" : sentence,
       mint, 0);
  int top = 85;
  int visibleCount = (height - 367) / 24;
  s.groupScroll =
      clamp(s.groupScroll, 0, max(0, int(s.groups.size()) - visibleCount));
  rect(12, top, 200, visibleCount * 24 + 45, panel, .95);
  text(23, top + 10, "TENSORS   /   ROOT TO INPUT", muted, 1);
  for (int j = s.groupScroll;
       j < min(int(s.groups.size()), s.groupScroll + visibleCount); j++) {
    int q = s.groups[j], t = n[q].t, l = top + 34 + (j - s.groupScroll) * 24;
    if (t == a.t)
      rect(18, l, 188, 23, 0x19433f);
    rect(22, l + 6, 5, 10, tint(t));
    text(34, l + 3, ts[t].name.substr(0, 25), t == a.t ? mint : ink, 1);
    hits.push_back({18, l, 188, 23, [q] {
                      ancestry.autoplay = false;
                      traceVisit(q);
                    }});
  }
  if (view >= 980 && n[s.root].t >= 5) {
    int sx = view - 226, sy = 88;
    rect(sx, sy, 212, 90 + N * 27, panel, .96);
    text(sx + 11, sy + 10, "INPUT SENSITIVITY", muted, 1);
    text(sx + 11, sy + 32, "L2 norm of d(root) / dX[i]", blue, 1);
    vector<D> normRow(N);
    D hi = 1e-18;
    for (int i = 0; i < N; i++) {
      for (int j = 0; j < 8; j++) {
        D z = s.derivative[cell(5, i, j)];
        normRow[i] += z * z;
      }
      normRow[i] = sqrt(normRow[i]);
      hi = max(hi, normRow[i]);
    }
    for (int i = 0; i < N; i++) {
      int yy = sy + 57 + 27 * i;
      text(sx + 11, yy, I(i) + " " + vocab[ids[i]], ink, 1);
      rect(sx + 70, yy + 4, 60, 7, border);
      rect(sx + 70, yy + 4, int(normRow[i] / hi * 60), 7, mint);
      text(sx + 138, yy, num(normRow[i], 3), normRow[i] ? mint : muted, 1);
    }
    text(sx + 11, sy + 59 + N * 27, "Zero can include masked wires.", muted, 1);
  }
  int y = height - 217;
  rect(0, y, view, 217, 0x0e1928);
  text(16, y + 11, "INSPECTING    /    " + label(id) + "    /    " + a.op, blue,
       3);
  text(16, y + 36, scalarExpr(id), ink, 3);
  text(16, y + 61, "d(root) / d(cell) = " + num(s.derivative[id]), violet, 3);
  int ww = (view - 42) / 2;
  for (int j = 0; j < 2; j++) {
    int p = j ? a.b : a.a, l = 14 + j * (ww + 12);
    if (p >= 0) {
      button(
          l, y + 88, ww, string(j ? "B    " : "A    ") + label(p),
          [p] {
            ancestry.autoplay = false;
            traceVisit(p);
          },
          false, 30);
      text(l + 8, y + 121, num(n[p].v) + "    local " + num(j ? a.db : a.da, 6),
           gold, 3);
    } else if (!j && a.a < 0)
      text(l, y + 96,
           a.t == 0 ? "Token '" + vocab[int(a.v)] +
                          "' selects a row. Its integer ID is discrete."
           : ts[a.t].weight >= 0
               ? "Learned parameter. This branch ends here."
               : "Constant from the causal mask. This branch ends here.",
           gold);
  }
  button(14, y + 151, 65, "Back", [] {
    auto &z = ancestry;
    z.autoplay = false;
    if (!z.trail.empty()) {
      int p = z.trail.back();
      z.trail.pop_back();
      traceVisit(p, false);
    }
  });
  button(85, y + 151, 57, "Prev", [] {
    ancestry.autoplay = false;
    traceStep(-1);
  });
  button(148, y + 151, 57, "Next", [] {
    ancestry.autoplay = false;
    traceStep(1);
  });
  button(
      211, y + 151, 75, s.autoplay ? "Pause" : "Replay",
      [] {
        auto &z = ancestry;
        z.forward = true;
        if (!z.autoplay && z.idx == 0)
          traceVisit(z.nodes.back(), false);
        z.autoplay = !z.autoplay;
      },
      s.autoplay);
  button(
      292, y + 151, 110, "All wires", [] { ancestry.exact = !ancestry.exact; },
      s.exact);
  button(408, y + 151, 84, "Focus", [id] { aim(n[id].t, true); });
  button(498, y + 151, 75, "Code", [] {
    traceExit();
    switchDock(4);
  });
  button(579, y + 151, 123, "Fit trace", [] {
    auto &z = ancestry;
    D low = 1e9, high = -1e9, l = 1e9, r = -1e9;
    for (int p : z.nodes) {
      auto q = n[p].pos;
      low = min(low, q.y);
      high = max(high, q.y);
      l = min(l, q.x);
      r = max(r, q.x);
    }
    goal = {(l + r) * .5, (low + high) * .5, 0};
    goalScale = clamp(
        min((view - 110) / (r - l + 11), (height - 320) / (high - low + 12)),
        .15, 42.);
  });
  text(15, y + 191,
       s.status.empty() ? "Next walks toward inputs. Replay follows "
                          "construction order. Click A or B to follow a branch."
                        : s.status,
       muted, 1);
}
