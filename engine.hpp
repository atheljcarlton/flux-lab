#pragma once
#include <array>
#include <source_location>
using Site = std::source_location;
// Each tape entry is emitted at the matching operand registration or scalar
// write.
struct BuildEvent {
  int target, input, slot;
};
vector<BuildEvent> events;
vector<int> writeAt;
int caller = 0;
struct CallScope {
  int previous;
  explicit CallScope(Site loc) : previous(caller) {
    if (!caller)
      caller = int(loc.line());
  }
  ~CallScope() { caller = previous; }
};
#include <cassert>
#include <iomanip>
#include <set>
#include <sstream>
using D = double;
struct V {
  D x = 0, y = 0, z = 0;
  V operator+(V a) const { return {x + a.x, y + a.y, z + a.z}; }
  V operator-(V a) const { return {x - a.x, y - a.y, z - a.z}; }
  V operator*(D a) const { return {x * a, y * a, z * a}; }
};
struct Node {
  D v, g = 0;
  int a = -1, b = -1;
  D da = 0, db = 0;
  const char *op = "read";
  int t = -1;
  V pos;
  vector<int> uses;
};
struct Tensor {
  string name, why;
  int r, c, d, first, end;
  V center;
  int weight = -1;
  vector<int> src;
  int definition = 0, invocation = 0;
  int at(int i, int j = 0, int k = 0) const {
    return first + (i * c + j) * d + k;
  }
};
struct Event {
  int from, to;
  D local, before, after;
};
vector<Event> rev;
vector<Node> n;
vector<Tensor> ts;
vector<D> W;
vector<int> pars;
vector<string> vocab = {"the",  "cat", "sat",  "on",   "mat",  "dog",
                        "ran",  "to",  "a",    "bird", "flew", "over",
                        "tree", "red", "blue", "small"};
vector<int> ids = {0, 1, 2, 3, 0, 4};
int N, loss, probs, firstQ, att, firstAct;
D eta = .05;
int steps = 0;
vector<D> history;
void init() {
  long long seed = 193;
  W.clear();
  history.clear();
  steps = 0;
  auto fill = [&](int size, D scale) {
    while (size--) {
      seed = seed * 16807 % 2147483647;
      W.push_back((seed / 2147483647. - .5) * scale);
    }
  };
  fill(128, 1.5);
  fill(64, .6);
  fill(256, 1.25);
  fill(128, 1);
  fill(128, .7);
  fill(128, 1);
}
Node op(D v, const char *name, int a = -1, D da = 0, int b = -1, D db = 0) {
  return {v, 0, a, b, da, db, name};
}
Node mul(int a, int b) {
  return op(n[a].v * n[b].v, "multiply", a, n[b].v, b, n[a].v);
}
Node add(int a, int b) { return op(n[a].v + n[b].v, "add", a, 1, b, 1); }
Node sub(int a, int b) { return op(n[a].v - n[b].v, "subtract", a, 1, b, -1); }
int cell(int t, int i, int j = 0, int k = 0) { return ts[t].at(i, j, k); }
template <class F>
int makeT(string name, string why, int r, int c, int d, D x, D y, F f, D z = 0,
          Site site = Site::current()) {
  int t = int(ts.size()), start = int(n.size());
  set<int> src;
  ts.push_back({name, why, r, c, d, start, start + r * c * d, {x, y, z}});
  ts[t].definition = int(site.line());
  ts[t].invocation = caller ? caller : ts[t].definition;
  for (int i = 0; i < r; i++)
    for (int j = 0; j < c; j++)
      for (int k = 0; k < d; k++) {
        auto a = f(i, j, k);
        a.t = t;
        a.pos = {x + j - (c - 1) * .5, y + i - (r - 1) * .5,
                 z + (k - (d - 1) * .5) * 1.13};
        for (auto [p, slot] : {pair{a.a, 0}, pair{a.b, 1}})
          if (p >= 0) {
            assert(p < int(n.size()));
            events.push_back({int(n.size()), p, slot});
            n[p].uses.push_back(int(n.size()));
            if (n[p].t != t)
              src.insert(n[p].t);
          }
        writeAt.push_back(int(events.size()));
        events.push_back({int(n.size()), -1, 2});
        n.push_back(move(a));
      }
  ts[t].src.assign(src.begin(), src.end());
  return t;
}
int weight(string name, int r, int c, int off, D x, D y,
           Site call = Site::current()) {
  CallScope scope(call);
  int t = makeT(
      name, "Learned parameter. Backward sums contributions from every use.", r,
      c, 1, x, y,
      [&](int i, int j, int) {
        int p = off + i * c + j;
        pars[p] = int(n.size());
        return op(W[p], "weight");
      },
      -5);
  ts[t].weight = off;
  return t;
}
int reduceT(int a, string name, D x, D y, bool maximum = false,
            Site call = Site::current()) {
  CallScope scope(call);
  int r = ts[a].r, c = ts[a].c;
  int t = makeT(
      name + " / scan",
      maximum ? "Running row maximum. The maximum shift keeps exponentials in "
                "range."
              : "Each depth slice adds one more term to the running total.",
      r, 1, c - 1, x, y, [&](int i, int, int k) {
        int p = k ? int(n.size()) - 1 : cell(a, i), q = cell(a, i, k + 1);
        if (!maximum)
          return add(p, q);
        bool left = n[p].v >= n[q].v;
        return op(max(n[p].v, n[q].v), "max", p, left, q, !left);
      });
  return makeT(name, "Last slice of the row reduction.", r, 1, 1, x + 4, y,
               [&](int i, int, int) {
                 int p = cell(t, i, 0, c - 2);
                 return op(n[p].v, "read", p, 1);
               });
}
int mm(int a, int b, string name, D x, D y, int K = 0, int off = 0,
       bool tr = false, int cols = 0, Site call = Site::current()) {
  CallScope scope(call);
  int r = ts[a].r, c = cols ? cols : (tr ? ts[b].r : ts[b].c);
  if (!K)
    K = ts[a].c;
  int p = makeT(name + " / products",
                "Depth k is one product in the dot product for output [i,j].",
                r, c, K, x, y, [&](int i, int j, int k) {
                  return mul(cell(a, i, k + (tr ? off : 0)),
                             tr ? cell(b, j, k + off) : cell(b, k, j + off));
                });
  int s = makeT(name + " / sums",
                "Depth k contains the first k+2 terms of this dot product.", r,
                c, K - 1, x, y + 12, [&](int i, int j, int k) {
                  return add(k ? int(n.size()) - 1 : cell(p, i, j),
                             cell(p, i, j, k + 1));
                });
  return makeT(name, "Read the completed dot product at every row and column.",
               r, c, 1, x, y + 24, [&](int i, int j, int) {
                 int m = cell(s, i, j, K - 2);
                 return op(n[m].v, "read", m, 1);
               });
}
int residual(int a, int b, string name, D y, Site call = Site::current()) {
  CallScope scope(call);
  return makeT(name,
               "Add corresponding features. Both incoming paths receive the "
               "output gradient.",
               N, 8, 1, 0, y, [&](int i, int j, int) {
                 return add(cell(a, i, j), cell(b, i, j));
               });
}
int norm(int a, string tag, D y, Site call = Site::current()) {
  CallScope scope(call);
  int sum = reduceT(a, tag + " sum", -14, y);
  int mean = makeT(tag + " mean", "One mean per token across eight features.",
                   N, 1, 1, -5, y, [&](int i, int, int) {
                     int p = cell(sum, i);
                     return op(n[p].v / 8, "divide by 8", p, .125);
                   });
  int centered = makeT(
      tag + " centered", "Subtract the row mean before measuring variance.", N,
      8, 1, 4, y,
      [&](int i, int j, int) { return sub(cell(a, i, j), cell(mean, i)); });
  int sq = makeT(tag + " squared", "Square the centered features.", N, 8, 1, 14,
                 y, [&](int i, int j, int) {
                   int p = cell(centered, i, j);
                   return mul(p, p);
                 });
  int ss = reduceT(sq, tag + " squares", 12, y + 13);
  int var = makeT(tag + " variance", "Population variance of each row.", N, 1,
                  1, 7, y + 13, [&](int i, int, int) {
                    int p = cell(ss, i);
                    return op(n[p].v / 8, "divide by 8", p, .125);
                  });
  int eps =
      makeT(tag + " shifted", "Add epsilon so a constant row stays finite.", N,
            1, 1, 3, y + 13, [&](int i, int, int) {
              int p = cell(var, i);
              return op(n[p].v + 1e-5, "add 1e-5", p, 1);
            });
  int inv = makeT(tag + " inverse std", "Reciprocal standard deviation.", N, 1,
                  1, -1, y + 13, [&](int i, int, int) {
                    int p = cell(eps, i);
                    D v = pow(n[p].v, -.5);
                    return op(v, "power -0.5", p, -.5 * v * v * v);
                  });
  return makeT(
      tag + " output",
      "Rescale the centered features. No learned gain or bias in this model.",
      N, 8, 1, -9, y + 13, [&](int i, int j, int) {
        return mul(cell(centered, i, j), cell(inv, i));
      });
}
int soft(int a, string tag, D x, D y, Site call = Site::current()) {
  CallScope scope(call);
  int c = ts[a].c;
  int m = reduceT(a, tag + " max", x - 5, y, true);
  int z = makeT(tag + " shifted",
                "Subtract the row maximum. Softmax is invariant to this shift.",
                N, c, 1, x, y + 12, [&](int i, int j, int) {
                  return sub(cell(a, i, j), cell(m, i));
                });
  int e = makeT(tag + " exp",
                "Exponentiate each shifted score. Masked entries become zero.",
                N, c, 1, x, y + 24, [&](int i, int j, int) {
                  int p = cell(z, i, j);
                  D v = exp(n[p].v);
                  return op(v, "exp", p, v);
                });
  int den = reduceT(e, tag + " sum", x - 5, y + 36);
  int inv = makeT(tag + " reciprocal", "Invert the sum for normalization.", N,
                  1, 1, x + 5, y + 36, [&](int i, int, int) {
                    int p = cell(den, i);
                    D v = 1 / n[p].v;
                    return op(v, "1 / x", p, -v * v);
                  });
  return makeT(
      tag + " probabilities",
      "Each row sums to one. Select a cell to follow its numerator and scale.",
      N, c, 1, x, y + 48,
      [&](int i, int j, int) { return mul(cell(e, i, j), cell(inv, i)); });
}
// Editable graph. Positive kinds of shape are feature widths.
// -1, -2 and -3 represent score, masked score and attention matrices.
enum Kind {
  EMBED_IN,
  NORM,
  QUERY,
  KEYMAP,
  VALUE,
  OUTMAP,
  EXPAND,
  CONTRACT,
  LEFT4,
  RIGHT4,
  SCORES,
  SCALE,
  MASK,
  SOFT,
  MIXVAL,
  JOIN,
  PLUS,
  TIMES,
  RELU,
  TANHOP,
  NEGATE,
  PREDICT,
  KIND_COUNT
};
const string names[] = {
    "Embeddings",  "Layer norm",  "Query / WQ",    "Key / WK",   "Value / WV",
    "Output / WO", "Expand / W1", "Contract / W2", "First four", "Last four",
    "A @ B^T",     "Scale",       "Causal mask",   "Softmax",    "A @ B",
    "Concatenate", "Add",         "Multiply",      "ReLU",       "Tanh",
    "Negate",      "Predict"};
const string tips[] = {
    "Token and position embeddings. One row with eight features per word.",
    "Standardize each row of eight features independently.",
    "Project each row through the shared 8 x 8 query matrix.",
    "Project each row through the shared 8 x 8 key matrix.",
    "Project each row through the shared 8 x 8 value matrix.",
    "Apply the shared 8 x 8 output projection.",
    "Map eight features to sixteen with W1.",
    "Map sixteen features to eight with W2.",
    "Select columns 0 to 3 of an eight-feature row.",
    "Select columns 4 to 7 of an eight-feature row.",
    "Compare rows. Input widths must match. The result is a square matrix of "
    "scores.",
    "Multiply by the selected factor. For attention, try 1 / sqrt(head width).",
    "Replace future scores with negative infinity. This prevents looking "
    "ahead.",
    "Turn each row of scores into probabilities. Unmasked attention can leak "
    "future words.",
    "Use probabilities A to mix token features B. Output width equals the "
    "width of B.",
    "Place feature columns side by side. Assemble up to 16 features.",
    "Add equal shapes element by element. Connect an earlier layer to create a "
    "residual path.",
    "Multiply equal shapes element by element. Try gating features with a "
    "second branch.",
    "Replace negative entries with zero. Their local derivative becomes zero.",
    "Compress features to the interval (-1,1). The derivative is 1 - "
    "tanh(x)^2.",
    "Reverse the sign of each feature or raw score.",
    "Read out 16 logits from eight features, normalize and compute next-word "
    "cross-entropy."};
int ports(int k) {
  return k == EMBED_IN ? 0
         : (k == SCORES || k == MIXVAL || k == JOIN || k == PLUS || k == TIMES)
             ? 2
             : 1;
}
struct Block {
  int kind;
  D x, y;
  int a = -1, b = -1;
  D factor = .5;
};
using Graph = vector<Block>;
Graph live;
vector<int> mapping;
struct Plan {
  vector<int> order, shape;
  int end = -1;
  bool future = false;
  string error;
};
Plan validate(const Graph &g) {
  Plan p;
  int count = int(g.size());
  p.shape.resize(count);
  vector<int> mark(count);
  int inputs = 0;
  for (int i = 0; i < count; i++) {
    int k = g[i].kind;
    if (k < 0 || k >= KIND_COUNT) {
      p.error = "Unknown operation";
      return p;
    }
    if (k == EMBED_IN)
      inputs++;
    if (k == PREDICT) {
      if (p.end != -1) {
        p.error = "Keep exactly one Predict node.";
        return p;
      }
      p.end = i;
    }
  }
  if (inputs != 1 || p.end < 0) {
    p.error = "One Embeddings and one Predict are required.";
    return p;
  }
  auto visit = [&](auto &&self, int i) -> int {
    if (mark[i] == 2)
      return p.shape[i];
    if (mark[i] == 1)
      throw string("Cycle through #") + to_string(i + 1) +
          ". Remove the feedback wire.";
    mark[i] = 1;
    auto &q = g[i];
    int k = q.kind;
    string prefix = "#" + to_string(i + 1) + " " + names[k] + "  ";
    auto get = [&](int j, string port) {
      if (j < 0 || j >= count)
        throw prefix + "Connect " + port + ".";
      if (g[j].kind == PREDICT)
        throw prefix + "Predict has no output.";
      return self(self, j);
    };
    int a = ports(k) ? get(q.a, "A") : 0, b = ports(k) > 1 ? get(q.b, "B") : 0,
        w = a;
    auto need = [&](bool valid, string msg) {
      if (!valid)
        throw prefix + msg;
    };
    switch (k) {
    case EMBED_IN:
      w = 8;
      break;
    case NORM:
    case QUERY:
    case KEYMAP:
    case VALUE:
    case OUTMAP:
    case EXPAND:
    case LEFT4:
    case RIGHT4:
    case PREDICT:
      need(a == 8, "Expected eight features.");
      w = k == EXPAND                   ? 16
          : (k == LEFT4 || k == RIGHT4) ? 4
          : k == PREDICT                ? 16
                                        : 8;
      break;
    case CONTRACT:
      need(a == 16, "Expected sixteen features.");
      w = 8;
      break;
    case SCORES:
      need(a == b && a > 0, "Use equal feature widths.");
      w = -1;
      break;
    case SCALE:
    case NEGATE:
      need(a > 0 || a == -1, "Use features or raw scores.");
      break;
    case MASK:
      need(a == -1, "Use raw scores.");
      w = -2;
      break;
    case SOFT:
      need(a == -1 || a == -2, "Use raw or masked scores.");
      if (a == -1)
        p.future = true;
      w = -3;
      break;
    case MIXVAL:
      need(a == -3 && b > 0,
           "A needs softmax probabilities, B needs features.");
      w = b;
      break;
    case JOIN:
      need(a > 0 && b > 0 && a + b <= 16, "Use at most 16 features combined.");
      w = a + b;
      break;
    case TIMES:
    case PLUS:
      need(a == b && (a > 0 || a == -1), "Match feature widths or raw scores.");
      break;
    default:
      need(a > 0, "Use token features.");
      break;
    }
    p.order.push_back(i);
    mark[i] = 2;
    return p.shape[i] = w;
  };
  try {
    visit(visit, p.end);
    for (int i = 0; i < count; i++)
      if (!mark[i])
        throw string("Unused #") + to_string(i + 1) +
            ". Connect it to Predict or remove it.";
  } catch (string err) {
    p.error = err;
  }
  return p;
}
int compileGraph(int X, D &endY) {
  auto plan = validate(live);
  if (!plan.error.empty())
    throw runtime_error(plan.error);
  mapping.assign(live.size(), -1);
  int banks[6];
  int offsets[] = {192, 256, 320, 384, 448, 576};
  for (int i = 0; i < 6; i++)
    banks[i] = weight(names[QUERY + i], i == 5 ? 16 : 8, i == 4 ? 16 : 8,
                      offsets[i], (i - 2.5) * 17, 45);
  D y = 63;
  firstQ = -1;
  att = -1;
  for (int idx : plan.order) {
    auto &q = live[idx];
    int k = q.kind;
    int a = ports(k) ? mapping[q.a] : X, b = ports(k) > 1 ? mapping[q.b] : X;
    int c = ts[a].c;
    string tag = "#" + to_string(idx + 1) + " " + names[k];
    int t = -1;
    if (k == EMBED_IN)
      t = X;
    else if (k == PREDICT) {
      t = a;
      endY = y;
      mapping[idx] = a;
      return t;
    } else if (k == NORM) {
      t = norm(a, tag, y);
      y += 14;
    } else if (k >= QUERY && k <= CONTRACT) {
      t = mm(a, banks[k - QUERY], tag, 0, y);
      y += 26;
      if (k == QUERY && firstQ < 0)
        firstQ = t;
    } else if (k == SCORES) {
      t = mm(a, b, tag, 0, y, c, 0, true);
      y += 26;
    } else if (k == MIXVAL) {
      t = mm(a, b, tag, 0, y);
      y += 26;
    } else if (k == SOFT) {
      t = soft(a, tag, 0, y);
      y += 50;
      if (att < 0)
        att = t;
    } else {
      int width = plan.shape[idx];
      if (width < 0)
        width = N;
      t = makeT(tag, tips[k], N, width, 1, 0, y, [&](int i, int j, int) {
        if (k == JOIN) {
          int p = j < c ? cell(a, i, j) : cell(b, i, j - c);
          return op(n[p].v, "join", p, 1);
        }
        int p = cell(a, i, k == RIGHT4 ? j + 4 : j);
        D v = n[p].v;
        switch (k) {
        case PLUS:
          return add(p, cell(b, i, j));
        case TIMES:
          return mul(p, cell(b, i, j));
        case SCALE:
          return op(v * q.factor, "scale", p, q.factor);
        case NEGATE:
          return op(-v, "negate", p, -1);
        case MASK:
          if (j > i)
            return op(-INFINITY, "masked");
          return op(v, "keep", p, 1);
        case RELU:
          return op(max(0., v), "ReLU", p, v > 0);
        case TANHOP: {
          D z = tanh(v);
          return op(z, "tanh", p, 1 - z * z);
        }
        default:
          return op(v, "slice", p, 1);
        }
      });
    }
    mapping[idx] = t;
    if (k != EMBED_IN)
      y += 15;
  }
  throw runtime_error("Missing prediction");
}

int generation = 0;
void build() {
  ++generation;
  N = int(ids.size());
  ts.clear();
  n.clear();
  rev.clear();
  events.clear();
  writeAt.clear();
  pars.resize(W.size());
  n.reserve(24000);
  int id =
      makeT("Token IDs",
            "Each row is a word. Its integer ID selects an embedding row.", N,
            1, 1, 0, 0, [&](int i, int, int) { return op(ids[i], "token"); });
  int E = weight("Token table", 16, 8, 0, -13, 1),
      P = weight("Position table", 8, 8, 128, 13, 1);
  int e = makeT("Word vectors",
                "Token ID selects a learned row. No gradient flows into the "
                "integer index.",
                N, 8, 1, -6, 14, [&](int i, int j, int) {
                  int p = cell(E, ids[i], j);
                  return op(n[p].v, "gather", p, 1, cell(id, i), 0);
                });
  int pos = makeT(
      "Position vectors",
      "The same word at another position gets a different position vector.", N,
      8, 1, 6, 14, [&](int i, int j, int) {
        int p = cell(P, i, j);
        return op(n[p].v, "read", p, 1);
      });
  int X = residual(e, pos, "X / embeddings", 26);
  D endY = 501;
  int Y;
  if (!live.empty())
    Y = compileGraph(X, endY);
  else {
    int Z = norm(X, "LN1", 39);
    int proj[3];
    for (int j = 0; j < 3; j++) {
      string tag = array<string, 3>{"Q", "K", "V"}[j];
      D x = (j - 1) * 16;
      int w = weight("W" + tag, 8, 8, 192 + 64 * j, x, 65);
      proj[j] = mm(Z, w, tag, x, 77);
    }
    firstQ = proj[0];
    int out[2];
    for (int j = 0; j < 2; j++) {
      D x = j ? 12 : -12;
      string tag = j ? "H2" : "H1";
      int dot = mm(proj[0], proj[1], tag + " QK^T", x, 114, 4, j * 4, true);
      int scaled = makeT(tag + " scaled",
                         "Four features per head. Divide the query-key dot "
                         "product by sqrt(4).",
                         N, N, 1, x, 150, [&](int i, int k, int) {
                           int p = cell(dot, i, k);
                           return op(n[p].v * .5, "scale 0.5", p, .5);
                         });
      int mask =
          makeT(tag + " causal mask",
                "Future positions are fixed at negative infinity with no "
                "gradient path.",
                N, N, 1, x, 162, [&](int i, int k, int) {
                  if (k > i)
                    return op(-INFINITY, "masked");
                  int p = cell(scaled, i, k);
                  return op(n[p].v, "keep", p, 1);
                });
      int A = soft(mask, tag, x, 174);
      if (!j)
        att = A;
      out[j] = mm(A, proj[2], tag + " AV", x, 234, N, j * 4, false, 4);
    }
    int H = makeT("Joined heads",
                  "Columns 0-3 come from head 1, columns 4-7 from head 2.", N,
                  8, 1, 0, 270, [&](int i, int j, int) {
                    int p = cell(out[j / 4], i, j % 4);
                    return op(n[p].v, "join", p, 1);
                  });
    int wo = weight("WO", 8, 8, 384, 14, 270);
    int o = mm(H, wo, "Output projection", 0, 282);
    int R = residual(X, o, "Residual I", 318);
    int U = norm(R, "LN2", 331);
    int w1 = weight("W1", 8, 16, 448, 13, 358);
    int hidden = mm(U, w1, "Expansion", 0, 370);
    int relu = makeT(
        "ReLU", "Clamp negative values to zero. Their gradients stop here.", N,
        16, 1, 0, 406, [&](int i, int j, int) {
          int p = cell(hidden, i, j);
          return op(max(0., n[p].v), "ReLU", p, n[p].v > 0);
        });
    int w2 = weight("W2", 16, 8, 576, 16, 416);
    int f = mm(relu, w2, "Contraction", 0, 424);
    Y = norm(residual(R, f, "Residual II", 460), "LN3", 473);
  }
  int read = weight("Readout", 8, 16, 704, 12, endY);
  int logits = mm(Y, read, "Logits", 0, endY + 13);
  probs = soft(logits, "Vocabulary", 0, endY + 49);
  int target =
      makeT("Target probabilities",
            "Row i predicts word i+1. The final row has no known target.",
            N - 1, 1, 1, 0, endY + 109, [&](int i, int, int) {
              int p = cell(probs, i, ids[i + 1]);
              return op(n[p].v, "gather", p, 1, cell(id, i + 1), 0);
            });
  int logs =
      makeT("Log likelihood",
            "Natural log of the probability assigned to the correct word.", 1,
            N - 1, 1, 0, endY + 120, [&](int, int j, int) {
              int p = cell(target, j);
              return op(log(n[p].v), "log", p, 1 / n[p].v);
            });
  int total = N > 2 ? reduceT(logs, "Log sum", -4, endY + 131) : logs;
  makeT("Cross-entropy",
        "Mean negative log likelihood. Seed its gradient with 1 to begin "
        "backpropagation.",
        1, 1, 1, 0, endY + 141, [&](int, int, int) {
          int p = cell(total, 0);
          D v = -1. / (N - 1);
          return op(n[p].v * v, "negative mean", p, v);
        });
  loss = int(n.size()) - 1;
  n[loss].g = 1;
  for (int i = loss; i >= 0; --i) {
    auto &a = n[i];
    for (auto [p, d] : {pair{a.a, a.da}, pair{a.b, a.db}})
      if (p >= 0) {
        D old = n[p].g;
        n[p].g += a.g * d;
        rev.push_back({i, p, d, old, n[p].g});
      }
  }
}
void train() {
  history.push_back(n[loss].v);
  for (int i = 0; i < int(W.size()); i++)
    W[i] -= eta * n[pars[i]].g;
  steps++;
  build();
}
