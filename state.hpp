// Playback is an inclusive cursor over the actual forward and reverse tapes.
bool tracing = false;
int dock = 0;
int dockHeight() {
  return dock == 3 ? 40 : dock == 4 ? min(360, height / 2 - 62) : 244;
}
int floorY() { return tracing ? height - 217 : height - 92 - dockHeight(); }
double midY() { return (floorY() + 58) * .5; }
vector<D> liveG;
int replayed = -1, versionSeen = -1;
void replay() {
  if (phase != 1)
    return;
  if (versionSeen != generation || cursor < replayed) {
    liveG.assign(n.size(), 0);
    liveG[loss] = 1;
    replayed = -1;
    versionSeen = generation;
  }
  while (replayed < cursor) {
    const Event &e = rev[++replayed];
    liveG[e.to] = e.after;
  }
}
struct Snapshot {
  vector<D> weights, values, grad, curve;
  int count;
  D rate;
  void store() {
    weights = W;
    values.clear();
    grad.clear();
    curve = history;
    count = steps;
    rate = eta;
    for (auto &a : n) {
      values.push_back(a.v);
      grad.push_back(a.g);
    }
  }
  void restore() {
    W = weights;
    history = curve;
    steps = count;
    eta = rate;
    build();
  }
} baseline;
int pin = 0;
D delta = .05;
string checkMsg;
int checkedAt = -1;
int parameter(int id) {
  auto &q = ts[n[id].t];
  return q.weight < 0 ? -1 : q.weight + id - q.first;
}
int candidate() {
  for (int q : {sel, n[sel].b, n[sel].a})
    if (q >= 0 && parameter(q) >= 0)
      return parameter(q);
  return -1;
}
void changeWeight(D value) {
  playing = false;
  W[pin] = value;
  history.clear();
  steps = 0;
  build();
}
void gradientTest() {
  playing = false;
  D v = W[pin], g = n[pars[pin]].g, eps = 1e-5;
  W[pin] = v + eps;
  build();
  D a = n[loss].v;
  W[pin] = v - eps;
  build();
  D b = n[loss].v;
  W[pin] = v;
  build();
  D approx = (a - b) / (2 * eps);
  checkMsg = "Central difference " + num(approx, 8) + "    |error| " +
             num(abs(g - approx), 4);
  checkedAt = generation;
}
int stopAt = -1, stopPhase = -1;
void resetSession() {
  baseline.store();
  pin = 192 + 7 * 8 + 3;
  stopAt = -1;
  checkedAt = -1;
}
struct Dot {
  int p = -1, i = 0, j = 0, k = 0;
  Dot(int id) {
    int t = n[id].t;
    for (int q = t; q >= max(0, t - 2); --q)
      if (ts[q].name.ends_with(" / products")) {
        p = q;
        break;
      }
    if (p < 0)
      return;
    auto &m = ts[t];
    int offset = id - m.first;
    i = offset / (m.c * m.d);
    j = offset / m.d % m.c;
    k = t == p ? offset % m.d : t == p + 1 ? offset % m.d + 1 : ts[p].d - 1;
  }
  int term(int r) { return cell(p, i, j, r); }
  int sum(int r) { return r == 0 ? term(0) : cell(p + 1, i, j, r - 1); }
  int out() { return cell(p + 2, i, j); }
};
string scalarExpr(int id) {
  auto &a = n[id];
  string op = a.op;
  auto val = [](int k) { return k < 0 ? string("") : num(n[k].v); };
  string x = val(a.a), y = val(a.b), f;
  if (op == "add")
    f = x + " + (" + y + ")";
  else if (op == "subtract")
    f = x + " - (" + y + ")";
  else if (op == "multiply")
    f = x + " * " + y;
  else if (op == "max")
    f = "max(" + x + ", " + y + ")";
  else if (op == "ReLU")
    f = "max(0, " + x + ")";
  else if (op == "exp" || op == "log")
    f = op + "(" + x + ")";
  else if (op == "power -0.5")
    f = "pow(" + x + ", -0.5)";
  else if (op == "1 / x")
    f = "1 / " + x;
  else if (op == "divide by 8")
    f = x + " / 8";
  else if (op == "scale 0.5")
    f = x + " * 0.5";
  else if (op == "add 1e-5")
    f = x + " + 0.00001";
  else if (op == "scale" || op == "negate")
    f = x + " * " + num(a.da);
  else if (op == "tanh")
    f = "tanh(" + x + ")";
  else if (op == "negative mean")
    f = x + " * (-1 / " + I(N - 1) + ")";
  else if (op == "token")
    f = "ID('" + vocab[int(a.v)] + "')";
  else if (op == "gather")
    f = "gather " + label(a.a) + " via ID " + y;
  else if (a.a >= 0)
    f = op + " " + label(a.a);
  else
    f = op == "masked" ? "future token blocked" : ("load " + label(id));
  return f + " = " + num(a.v);
}
string tensorExpr(int id) {
  auto &a = n[id];
  auto &m = ts[a.t];
  Dot d(id);
  if (d.p >= 0) {
    auto &b = n[d.term(0)];
    string name = ts[d.p + 2].name;
    bool tr = name.ends_with("QK^T");
    string left = ts[n[b.a].t].name, right = ts[n[b.b].t].name;
    if (name.ends_with("A @ B^T"))
      right += "^T";
    if (tr) {
      string part = name.starts_with("H1") ? "[:,0:4]" : "[:,4:8]";
      left += part;
      right += part + "^T";
    }
    if (name.ends_with(" AV"))
      right += name.starts_with("H1") ? "[:,0:4]" : "[:,4:8]";
    return name + " = " + left + " @ " + right + "     (" + I(m.r) + " x " +
           I(ts[d.p].d) + ") @ (" + I(ts[d.p].d) + " x " + I(m.c) + ")";
  }
  string x = a.a >= 0 ? ts[n[a.a].t].name : "",
         y = a.b >= 0 ? ts[n[a.b].t].name : "", op = a.op;
  string expr;
  if (!live.empty() && m.name.ends_with("Causal mask"))
    expr = "where(j <= i, score, -inf)";
  else if (op == "scale" || op == "negate")
    expr = x + " * " + num(a.da, 6);
  else if (m.name.ends_with(" / scan"))
    expr = (op == "max" ? "running max" : "running sum") +
           string(" across columns");
  else if (m.name.ends_with("causal mask"))
    expr = "where(j <= i, scaled[i,j], -inf)";
  else if (m.name == "Joined heads")
    expr = "concat(H1 AV, H2 AV) along columns";
  else if (m.name == "Word vectors")
    expr = "Token table[IDs, :]";
  else if (m.name == "Position vectors")
    expr = "Position table[0:" + I(N) + ", :]";
  else if (m.name == "Target probabilities")
    expr = "p[i, ID[i+1]] for i < " + I(N - 1);
  else if (op == "add" || op == "multiply" || op == "subtract")
    expr = x + (op == "add" ? " + " : op == "subtract" ? " - " : " .* ") + y;
  else if (op == "negative mean")
    expr = "-sum(log p_target) / " + I(N - 1);
  else if (a.a < 0)
    expr = op == "weight" ? "parameter load" : "word lookup";
  else if (op == "read")
    expr = "last slice of " + x;
  else
    expr = op + "(" + x + ")";
  return m.name + " = " + expr + "    [" + dims(a.t) + "]";
}
