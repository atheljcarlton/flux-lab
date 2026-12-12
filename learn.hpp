namespace learn {
bool open = false;
int chapter = 0, row = 2, col = 3, term = 0, pattern = 0, batch = 0,
    answer = -1, focusID = -1;
bool animate = false;
D clockTime = 0;
struct Stop {
  string title, key, headline, story, question, a, b, reason;
  int correct;
};
vector<Stop> steps;
void prepare() {
  steps.clear();
  auto add = [](Stop l) {
    if (!l.key.empty() &&
        none_of(ts.begin(), ts.end(), [&](auto &t) { return t.name == l.key; }))
      return;
    steps.push_back(l);
  };
  add({"Read the axes", "X / embeddings",
       "A row is a token. A column is a feature.",
       "Start on the right. Pick one result. The blue square is one learned "
       "word feature. The orange square adds information about its position. "
       "Both inputs have the same shape.",
       "If I move one column right, what changes?", "The word", "The feature",
       "Words are rows. Column j always denotes feature j at this stage.", 1});
  add({"Broadcast lab", "", "One value can feed many outputs",
       "Broadcasting reuses numbers along axes of length one. Pick a result, "
       "then change the shape of B. Follow the orange source. A shape lists "
       "axis lengths, from outermost to innermost.",
       "Which axis can stretch to any length?", "An axis of size 1",
       "Any shorter axis",
       "Compare axes from the right. Their lengths must match or one must be "
       "1. Missing leading axes act like size 1.",
       0});
  add({"Reduce a row", "LN1 mean", "Eight features become one mean",
       "Add the eight numbers in one row. Divide by eight. Keeping the reduced "
       "axis at length one makes the next operation easy. Select a different "
       "output row to see a different mean.",
       "Which axis shrinks?", "The token axis", "The feature axis",
       "The number of rows stays the same. Each row gets its own mean.", 1});
  add({"Reuse the mean", "LN1 centered", "Subtract one mean across a whole row",
       "Click across a row of C. The blue input changes each time. The same "
       "orange mean is subtracted from all eight features in that row. Move "
       "down to get another token's mean.",
       "How many outputs reuse one mean?", "8", "1",
       "Every feature in that row needs the mean. The engine reads the same "
       "scalar ID eight times.",
       0});
  add({"Normalize", "LN1 output", "Multiply each row by one scale",
       "Square the centered values and average them to get the variance. Add a "
       "small epsilon, take the reciprocal square root, then reuse that number "
       "across the row. This is elementwise multiplication.",
       "How many input pairs make one product here?", "Eight pairs", "One pair",
       "The reciprocal standard deviation is reused. No summation is needed "
       "for the final multiply.",
       1});
  add({"Project Q", "Q", "One row meets one column",
       "A query describes what one token will look for. Pair its eight "
       "normalized features with a column of WQ. Multiply matching pairs and "
       "add. Move k to see each pair. K and V use their own learned matrices.",
       "Which axis disappears in a matrix product?", "The shared inner axis",
       "Both outer axes",
       "The shared length is summed over. The left row and right column "
       "indices survive.",
       0});
  add({"Project K", "K", "Same input, different weights",
       "A key describes a token for comparison with queries. The same "
       "normalized rows enter WK. Compare one cell here with the same "
       "coordinates in Q.",
       "Does K take Q as input?", "Yes", "No",
       "Q, K and V all read the same normalized features. The projections are "
       "separate branches.",
       1});
  add({"Project V", "V", "Values hold the features to mix",
       "V uses another weighted sum of features from one token. Attention "
       "later decides how much each token contributes. Columns 0 to 3 belong "
       "to head 1 and 4 to 7 to head 2.",
       "Has information crossed token rows yet?", "No", "Yes",
       "Each row has only used its own features and shared learned weights.",
       0});
  add({"Compare tokens", "H1 QK^T", "A query row meets a key row",
       "For head 1 use four features. The transpose means that a column of the "
       "transposed K is a row in the stored K. Output [i,j] compares query "
       "token i with key token j.",
       "What is column j of the score matrix?", "A feature number",
       "A source token",
       "Both axes now refer to tokens. Four products contribute to each score.",
       1});
  add({"Scale scores", "H1 scaled", "Divide by the square root of head width",
       "A head has four features. Divide every score by sqrt(4), which is 2. "
       "Scaling helps keep large dot products from overwhelming the softmax.",
       "Does the score matrix change shape?", "No", "Yes",
       "Every score is multiplied by the same constant 0.5.", 0});
  add({"Block the future", "H1 causal mask",
       "A token cannot read the answer ahead",
       "If column j is greater than row i, replace the score with negative "
       "infinity. The exponential of that entry is zero. Pick a cell above the "
       "diagonal to see it happen.",
       "Can row 0 use token 1?", "Yes", "No",
       "Row 0 can see only itself. The diagonal is allowed.", 1});
  add({"Softmax", "H1 probabilities", "One row becomes a distribution",
       "First subtract the row maximum, then exponentiate. The blue matrix "
       "holds these positive values and masked zeros. Broadcast the reciprocal "
       "row sum across every column. Each output row now sums to one.",
       "What sums to one?", "A row of weights", "A column of weights",
       "Each query divides its own attention among available source tokens.",
       0});
  add({"Mix values", "H1 AV", "Each token receives a weighted sum",
       "Now the shared index k names a source token. Multiply its attention "
       "weight by one of its V features. Add across tokens. Click another "
       "column to mix a different feature with the same weights.",
       "What is being summed over?", "Features", "Source tokens",
       "Each output row combines information from multiple input rows. Future "
       "terms have zero weight.",
       1});
  add({"Skip connection", "Residual I", "Add the original representation back",
       "The mixed heads have been joined and projected to width eight. Add the "
       "original embedding at the same coordinates. This gives features a "
       "second route across the block.",
       "Are any dimensions summed away?", "No", "Yes",
       "Residual addition pairs matching coordinates and preserves the shape.",
       0});
  add({"Nonlinearity", "ReLU", "Keep positive values, replace negatives",
       "The feed-forward layer first expands each row from eight to sixteen "
       "features. ReLU compares each number with zero. No other token "
       "participates.",
       "What happens to a negative number?", "It changes sign",
       "It becomes zero",
       "The output is max(0,x), independently at every index.", 1});
  add({"Predict a word", "Vocabulary probabilities",
       "The columns now stand for words",
       "After the residual, normalization and readout, softmax gives a row of "
       "probabilities over the vocabulary. Row i predicts the word at i+1. The "
       "last row predicts a continuation.",
       "Does the last row have a target in this sentence?", "No", "Yes",
       "Training uses the other rows. The last row has no next word supplied.",
       0});
  add({"Backward reuse", "LN1 centered",
       "Forward reuse becomes backward addition",
       "For C[i,j] = X[i,j] - mean[i,0], the local derivative with respect to "
       "the mean is -1. Each output sends a contribution back. Sum the eight "
       "contributions to get the gradient of the shared mean.",
       "How do the eight contributions combine?", "Average", "Sum",
       "The chain rule adds every path into the reused value. This is why "
       "broadcasting is reversed by a sum.",
       1});
}
int tensor(string name) {
  for (int i = 0; i < int(ts.size()); i++)
    if (ts[i].name == name)
      return i;
  return -1;
}
void go(int j) {
  chapter = clamp(j, 0, int(steps.size()) - 1);
  answer = -1;
  term = 0;
  animate = false;
  pattern = 0;
  batch = 0;
  clockTime = 0;
  col = 3;
  row = min(2, N - 1);
}
void enter(int j = 0) {
  prepare();
  go(j);
  playing = false;
  open = true;
}
struct Grid {
  string name;
  int h, w;
  vector<D> v;
  vector<int> selected;
  int hot = -1;
  void mark(int i, int j) { selected.push_back(i * w + j); }
  void pick(int i, int j) { hot = i * w + j; }
};
Grid load(int t, string title) {
  auto &m = ts[t];
  Grid a{title, m.r, m.c};
  for (int i = m.first; i < m.end; i++)
    a.v.push_back(n[i].v);
  return a;
}
string at(int i, int j) { return "[" + I(i) + "," + I(j) + "]"; }
string shape(const Grid &g) { return "[" + I(g.h) + ", " + I(g.w) + "]"; }
string nice(D x) {
  if (!isfinite(x))
    return "-inf";
  ostringstream s;
  s << fixed << setprecision(2) << x;
  return s.str();
}
void grid(Grid &g, int x, int y, int w, int h, C color, bool output = false) {
  text(x, y, g.name, color, 0);
  text(x, y + 23, shape(g), muted, 3);
  int cw = min((w - 22) / g.w, 66), rh = min((h - 78) / g.h, 40);
  int sx = x + 19 + (w - 21 - g.w * cw) / 2, sy = y + 67;
  for (int j = 0; j < g.w; j++)
    text(sx + j * cw + cw / 2 - 5, sy - 20, I(j), muted, 1);
  for (int i = 0; i < g.h; i++) {
    text(sx - 18, sy + i * rh + rh / 2 - 8, I(i), muted, 1);
    for (int j = 0; j < g.w; j++) {
      int q = i * g.w + j, x0 = sx + j * cw, y0 = sy + i * rh;
      bool lit = g.hot == q,
           tag = find(g.selected.begin(), g.selected.end(), q) !=
                 g.selected.end(),
           hover = mouse.x >= x0 && mouse.x < x0 + cw && mouse.y >= y0 &&
                   mouse.y < y0 + rh;
      D v = g.v[q];
      rect(x0, y0, cw - 3, rh - 3,
           lit            ? color
           : tag          ? color
           : !isfinite(v) ? 0x182030
           : v < 0        ? 0x976bf0
                          : 0x52c0eb,
           lit            ? 1
           : tag          ? .44
           : !isfinite(v) ? 1
                          : .12 + .23 * min(1., abs(v)));
      if (hover && output)
        rect(x0, y0, cw - 3, 2, ink);
      if (cw >= 35 && rh >= 17) {
        string s = nice(v);
        if (cw < 42 && s.size() > 4 && s.starts_with("-0."))
          s.erase(1, 1);
        if (s.size() * 6 < cw)
          text(x0 + (cw - int(s.size()) * 6) / 2 - 2, y0 + rh / 2 - 9, s,
               lit ? bg : ink, 1);
      }
      if (hover)
        text(x, y + h - 5, at(i, j) + "  " + num(v, 9), color, 3);
      if (output)
        hits.push_back({x0, y0, cw, rh, [i, j] {
                          row = i;
                          col = j;
                          term = 0;
                          animate = false;
                        }});
    }
  }
}
void draw() {
  auto &s = steps[chapter];
  int start = 221, available = width - start - 20;
  rect(0, 0, width, 65, panel);
  rect(0, 65, 200, height - 65, 0x0e1724);
  text(18, 18, "Flux", ink, 2);
  text(86, 24, "LEARN", mint, 1);
  button(219, 17, 118, "3D model", [] { open = false; });
  button(345, 17, 139, "Larger models", [] {
    open = false;
    openModels();
  });
  text(width - 292, 24,
       "LESSON   " + I(chapter + 1) + " / " + I(int(steps.size())), muted, 1);
  button(width - 168, 17, 68, "Back", [] { go(chapter - 1); });
  button(
      width - 93, 17, 78, "Next", [] { go((chapter + 1) % int(steps.size())); },
      true);
  int dy = min(39, (height - 131) / int(steps.size()));
  for (int i = 0; i < int(steps.size()); i++) {
    int y = 85 + i * dy;
    if (i == chapter)
      rect(10, y, 180, dy - 3, 0x163d3b);
    text(18, y + dy / 2 - 9, I(i + 1), i == chapter ? mint : muted, 1);
    text(44, y + dy / 2 - 10, steps[i].title, i == chapter ? mint : ink);
    hits.push_back({10, y, 180, dy, [i] { go(i); }});
  }
  text(start, 86, s.headline, ink, 2);
  int ty = 124;
  wrap(start, ty, s.story, (available - 28) / 8, muted);
  int yy = 193;
  int bottom = height - 260;
  Grid A, B, Cg;
  string symbol, formula, detail, rule;
  int id = -1;
  focusID = -1;
  bool canMove = false;
  if (s.key.empty()) {
    const string patterns[] = {"Column", "Row",   "Scalar",
                               "Cross",  "Batch", "Mismatch"};
    for (int i = 0; i < 6; i++)
      button(
          start + i * 102, yy - 14, 96, patterns[i],
          [i] {
            pattern = i;
            col = 2;
            row = 1;
            batch = 0;
          },
          pattern == i, 26);
    if (pattern == 4)
      button(
          start + 618, yy - 14, 119, "Batch " + I(batch),
          [] { batch = 1 - batch; }, false, 26);
    yy += 24;
    int ha = 3, wa = pattern == 3 ? 1 : 4,
        hb = pattern == 0   ? 3
             : pattern == 5 ? 2
                            : 1,
        wb = pattern == 0 || pattern == 2 ? 1 : 4;
    A = {"A    /    input", ha, wa};
    B = {"B    /    addend", hb, wb};
    Cg = {"C    /    click an output", 3, 4};
    for (int i = 0; i < ha * wa; i++)
      A.v.push_back(i + 1 + batch * 12);
    for (int i = 0; i < hb * wb; i++)
      B.v.push_back((i + 1) * 10);
    symbol = "+";
    row = clamp(row, 0, 2);
    col = clamp(col, 0, 3);
    if (pattern == 5) {
      Cg.v.assign(12, -INFINITY);
      formula = "No output. 3 and 2 disagree on the row axis. Neither is 1.";
      detail = "Compare from the right. 4 matches 4, then 3 conflicts with 2. "
               "Try Column instead.";
    } else {
      for (int i = 0; i < 3; i++)
        for (int j = 0; j < 4; j++) {
          int ai = i * wa + (wa == 1 ? 0 : j),
              bi = (hb == 1 ? 0 : i) * wb + (wb == 1 ? 0 : j);
          Cg.v.push_back(A.v[ai] + B.v[bi]);
          if (bi == (hb == 1 ? 0 : row) * wb + (wb == 1 ? 0 : col))
            Cg.mark(i, j);
        }
      int j = wa == 1 ? 0 : col, u = hb == 1 ? 0 : row, v = wb == 1 ? 0 : col;
      A.pick(row, j);
      B.pick(u, v);
      Cg.pick(row, col);
      string prefix = pattern == 4 ? "Batch " + I(batch) + "   " : "";
      formula = prefix + "C" + at(row, col) + " = A" + at(row, j) + " + B" +
                at(u, v) + " = " + num(A.v[A.hot]) + " + " + num(B.v[B.hot]) +
                " = " + num(Cg.v[Cg.hot]);
      detail = "The orange value feeds " +
               I(int(Cg.selected.size()) * (pattern == 4 ? 2 : 1)) +
               " outputs. Highlighted cells share it. " +
               (pattern == 4 ? "A is [2,3,4]. B is [4], aligned as [1,1,4]."
                             : "A size-one axis always reads index 0.");
      if (pattern == 4) {
        A.name = "A    /    batch " + I(batch);
        B.name = "B    /    shared across batches";
      }
    }
  } else {
    int t = tensor(s.key);
    auto &m = ts[t];
    row = clamp(row, 0, m.r - 1);
    col = clamp(col, 0, m.c - 1);
    id = cell(t, row, col);
    focusID = id;
    auto &a = n[id];
    Dot dot(id);
    Cg = load(t, "C    /    " + s.key);
    Cg.pick(row, col);
    if (s.title == "Backward reuse" || s.title == "Reduce a row") {
      bool grad = s.title == "Backward reuse";
      int src = grad ? t : 5;
      int mean = tensor("LN1 mean");
      col = 0;
      A = load(src, grad ? "Incoming gradients" : "A    /    embeddings");
      B = {grad ? "Local derivative" : "Divide by width",
           1,
           1,
           {grad ? -1. : 8.}};
      B.pick(0, 0);
      Cg = load(mean, grad ? "Gradient of mean" : "Row mean");
      Cg.pick(row, 0);
      focusID = cell(mean, row);
      if (grad) {
        for (int k = 0; k < int(A.v.size()); k++)
          A.v[k] = n[ts[src].first + k].g;
        for (int k = 0; k < N; k++)
          Cg.v[k] = n[cell(mean, k)].g;
      }
      for (int j = 0; j < 8; j++)
        A.mark(row, j);
      symbol = grad ? "*" : "/";
      D total = 0;
      for (int j = 0; j < 8; j++)
        total += A.v[row * 8 + j];
      formula = "sum(row " + I(row) + ") " + symbol + " " + num(B.v[0]) +
                " = " + num(total, 10) + " " + symbol + " " + num(B.v[0]) +
                " = " + num(Cg.v[row], 10);
      detail = grad ? "The orange factor comes from differentiating x - mean "
                      "with respect to mean."
                    : "The sum consumes eight values. Dividing by 8 turns it "
                      "into one average for this token.";
    } else if (dot.p >= 0) {
      int K = ts[dot.p].d;
      term = clamp(term, 0, K - 1);
      canMove = true;
      auto &q = n[dot.term(term)];
      A = load(n[q.a].t, "A    /    " + ts[n[q.a].t].name);
      B = load(n[q.b].t, "B    /    " + ts[n[q.b].t].name);
      for (int j = 0; j < K; j++) {
        auto &v = n[dot.term(j)];
        A.selected.push_back(v.a - ts[n[v.a].t].first);
        B.selected.push_back(v.b - ts[n[v.b].t].first);
      }
      A.hot = A.selected[term];
      B.hot = B.selected[term];
      symbol = s.key == "H1 QK^T" ? "@ T" : "@";
      formula = "k = " + I(term) + "    A" + at(A.hot / A.w, A.hot % A.w) +
                " * B" + at(B.hot / B.w, B.hot % B.w) + " = " +
                num(n[q.a].v, 6) + " * " + num(n[q.b].v, 6) + " = " +
                num(q.v, 7);
      detail = "Running sum after " + I(term + 1) + " of " + I(K) +
               " terms = " + num(n[dot.sum(term)].v, 7) + "     Final C" +
               at(row, col) + " = " + num(a.v, 8);
    } else if (s.key == "H1 causal mask" || s.key == "ReLU" ||
               s.key == "H1 scaled") {
      A = load(t - 1, "A    /    " + ts[t - 1].name);
      A.pick(row, col);
      if (s.key == "H1 causal mask") {
        B = {"Rule    /    1 keeps the score", N, N};
        for (int i = 0; i < N; i++)
          for (int j = 0; j < N; j++)
            B.v.push_back(j <= i);
        B.pick(row, col);
        symbol = "if";
      } else {
        B = {"Constant", 1, 1, {s.key == "ReLU" ? 0. : .5}};
        B.hot = 0;
        symbol = s.key == "ReLU" ? "max" : "*";
      }
      formula = scalarExpr(id);
      detail = "C" + at(row, col) + " uses row " + I(row) + " and column " +
               I(col) + ". Select any result to follow its inputs.";
    } else {
      A = load(n[a.a].t, "A    /    " + ts[n[a.a].t].name);
      B = load(n[a.b].t, "B    /    " + ts[n[a.b].t].name);
      A.hot = a.a - ts[n[a.a].t].first;
      B.hot = a.b - ts[n[a.b].t].first;
      for (int k = m.first; k < m.end; k++)
        if (n[k].b == a.b)
          Cg.selected.push_back(k - m.first);
      symbol = string(a.op) == "multiply"   ? "*"
               : string(a.op) == "subtract" ? "-"
                                            : "+";
      formula = "C" + at(row, col) + " = A" + at(A.hot / A.w, A.hot % A.w) +
                " " + symbol + " B" + at(B.hot / B.w, B.hot % B.w) + " = " +
                num(n[a.a].v, 6) + " " + symbol + " (" + num(n[a.b].v, 6) +
                ") = " + num(a.v, 7);
      detail = "Row " + I(row) + " is '" + vocab[ids[row]] + "'. " +
               (B.w == 1 ? "B has only column 0. This cell is used " +
                               I(int(Cg.selected.size())) + " times."
                         : "Both inputs use exactly the same indices.");
      if (t == probs)
        detail += "  Column " + I(col) + " predicts '" + vocab[col] + "'.";
    }
  }
  int gw = (available - 95) / 3, gh = bottom - yy - 16;
  for (int j = 0; j < 3; j++) {
    int xx = start + j * (gw + 45);
    rect(xx, yy, gw, gh + 10, panel);
    if (j == 2 && s.key.empty() && pattern == 5)
      text(xx + 16, yy + 74, "Incompatible shapes", pink, 2);
    else
      grid(j == 0   ? A
           : j == 1 ? B
                    : Cg,
           xx + 10, yy + 6, gw - 20, gh - 13,
           j == 0   ? blue
           : j == 1 ? gold
                    : mint,
           j == 2);
    if (j < 2)
      text(xx + gw + 9, yy + gh / 2, j == 0 ? symbol : "=", ink, 2);
  }
  rect(start, bottom, available, 107, 0x122331);
  text(start + 14, bottom + 9, formula, ink, 3);
  text(start + 14, bottom + 34, detail, mint, 0);
  if (canMove) {
    button(start + 13, bottom + 65, 90, "Prev k", [] {
      animate = false;
      term = max(0, term - 1);
    });
    button(start + 111, bottom + 65, 88, "Next k", [id] {
      animate = false;
      term = (term + 1) % ts[Dot(id).p].d;
    });
    button(
        start + 207, bottom + 65, 114, animate ? "Pause" : "Play terms",
        [] {
          animate = !animate;
          clockTime = 0;
        },
        animate);
  }
  if (focusID >= 0) {
    button(width - 325, bottom + 65, 142, "Inspect in 3D", [] {
      open = false;
      buildView = false;
      trip(focusID);
    });
    button(
        width - 173, bottom + 65, 132, "Trace inputs",
        [] {
          open = false;
          traceStart(focusID);
        },
        true);
  } else
    text(start + 14, bottom + 67,
         "Rule    Match trailing axes. They must be equal, or one must be 1. "
         "Missing leading axes count as 1.",
         gold);
  int qy = height - 132;
  text(start, qy, "CHECK YOUR UNDERSTANDING", muted, 1);
  text(start, qy + 24, s.question, ink, 0);
  for (int k = 0; k < 2; k++)
    button(
        start + k * 236, qy + 51, 225, k ? s.b : s.a, [k] { answer = k; },
        answer == k);
  if (answer >= 0)
    text(start, qy + 93,
         string(answer == s.correct ? "Correct.  " : "Try again.  ") + s.reason,
         answer == s.correct ? mint : gold);
}
} // namespace learn
