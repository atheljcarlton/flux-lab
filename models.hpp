namespace big {
unique_ptr<large::Model> model;
bool open = false, editing = false;
int layer = 0, stage = 8, head = 0, r = 0, c = 0, page = 0, k = 0;
string prompt, draft, error;
int mutedLayer = -1, mutedHead = -1, baseToken = -1;
float original = 0;
void intervene() {
  auto &m = *model;
  SetCursor(LoadCursor(nullptr, IDC_WAIT));
  if (mutedLayer < 0) {
    mutedLayer = layer;
    mutedHead = head;
  } else {
    mutedLayer = mutedHead = -1;
  }
  m.run(m.seq, mutedLayer, mutedHead);
  SetCursor(LoadCursor(nullptr, IDC_ARROW));
}
wstring bundled() {
  wchar_t path[32768];
  GetModuleFileNameW(nullptr, path, 32768);
  return (filesystem::path(path).parent_path() / L"Recall.safetensors")
      .wstring();
}
void run(string s, wstring file = L"") {
  editing = false;
  error.clear();
  SetCursor(LoadCursor(nullptr, IDC_WAIT));
  try {
    unique_ptr<large::Model> tmp;
    if (!file.empty()) {
      tmp = make_unique<large::Model>();
      tmp->load(file);
      s = tmp->cfg.V == 27 ? "cat red dog blue bird green cat"
                           : "#785 #8415 #315 #9822 #374";
    }
    auto &m = tmp ? *tmp : *model;
    auto ids = m.parse(s);
    m.run(ids);
    mutedLayer = mutedHead = -1;
    baseToken = m.ranking[0];
    original = m.prob[baseToken];
    prompt = s;
    if (tmp)
      model = move(tmp);
    if (file.empty() && stage == 8) {
      r = m.T - 1;
      c = min(c, m.T - 1);
      return;
    }
    r = m.T - 1;
    c = 0;
    k = 0;
    page = 0;
    stage = 8;
    head = 0;
    layer = min(2, m.cfg.L - 1);
  } catch (exception &e) {
    error = e.what();
  }
  SetCursor(LoadCursor(nullptr, IDC_ARROW));
}
void choose() {
  wchar_t path[32768] = {};
  OPENFILENAMEW o{sizeof(o)};
  o.hwndOwner = win;
  o.lpstrFile = path;
  o.nMaxFile = 32768;
  o.lpstrFilter = L"BF16 model\0*.safetensors\0\0";
  o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
  if (GetOpenFileNameW(&o))
    run("", path);
}
string titles[] = {"Block input",    "RMS norm",          "Query projection",
                   "Key projection", "Value projection",  "Rotate Q",
                   "Rotate K",       "Masked scores",     "Attention weights",
                   "Mix values",     "Output projection", "Add skip",
                   "RMS norm II",    "Gate projection",   "Up projection",
                   "SiLU x up",      "Down projection",   "Block output",
                   "Final norm"};
string hints[] = {"Each token starts with a learned row from the embedding "
                  "table. Later blocks take the previous block's output.",
                  "Divide by the root mean square of the row, then multiply "
                  "each feature by its own learned scale.",
                  "Queries ask what to look for. Each output feature reads the "
                  "entire normalized row and one row of Wq.",
                  "Keys describe what can match a query. Several query heads "
                  "share one key head.",
                  "Values carry the content that a token can send. Keys and "
                  "values have fewer heads than queries.",
                  "Position rotates pairs of query features by an angle that "
                  "depends on the token index.",
                  "Apply the same rotation rule to keys. The query-key dot "
                  "product now depends on relative position.",
                  "Compare the query at row i to the key at column j. Future "
                  "columns are blocked before softmax.",
                  "Read across one row. Its weights sum to one. Bright cells "
                  "send more of their value vector to that row.",
                  "Each feature sums over source tokens. The same attention "
                  "row is reused across all features of a head.",
                  "Mix all heads back into one vector at each token. Each "
                  "output uses every input feature.",
                  "Add the block input directly to the attention output. This "
                  "preserves an uninterrupted path for information.",
                  "Normalize the updated row before the feed-forward network. "
                  "Scale factors are learned separately here.",
                  "Expand the normalized token into gate features. These "
                  "control how much of the up branch passes through.",
                  "Expand the same normalized row through a separate matrix. "
                  "The two branches have matching shapes.",
                  "Apply SiLU to each gate, then multiply by the corresponding "
                  "up feature. No sum or cross-token mixing.",
                  "Combine the expanded features to restore the model width. "
                  "Each row is still a single token.",
                  "Add the feed-forward result to the first residual. This "
                  "exact array becomes the next block's input.",
                  "After the last block, normalize once more. The last row is "
                  "compared to every vocabulary embedding."};
void select(int j) {
  stage = clamp(j, 0, 18);
  page = k = c = 0;
  if (stage == 18)
    layer = model->cfg.L - 1;
}
void draw() {
  rect(0, 0, width, 64, panel);
  button(16, 16, 98, "Lessons", [] {
    open = false;
    editing = false;
    learn::enter(learn::chapter);
  });
  button(122, 16, 105, "3D model", [] { editing = open = false; });
  button(236, 16, 124, "Flux Recall", [] { run("", bundled()); });
  button(369, 16, 168, "Open checkpoint", choose);
  if (model)
    text(556, 21,
         model->cfg.title + "    /    " + to_string(model->count) +
             " parameters    /    BF16",
         mint, 3);
  if (!model) {
    text(30, 100, error, gold);
    return;
  }
  auto &m = *model;
  auto &z = m.cfg;
  auto &b = m.layers[layer];
  int T = m.T, d = z.d, h = m.headSize, dk = h * z.kv;
  int x = 212, right = width - 246, w = right - x - 17, base = height - 184;
  rect(0, 64, 192, height - 64, 0x101927);
  rect(right, 64, 246, height - 64, panel);
  button(13, 78, 32, "-", [] {
    if (stage != 18)
      layer = max(0, layer - 1);
  });
  text(55, 84, "Layer " + I(layer + 1) + "/" + I(z.L), mint);
  button(149, 78, 32, "+", [] { layer = min(model->cfg.L - 1, layer + 1); });
  int dy = min(38, (height - 133) / 19);
  for (int j = 0; j < 19; j++)
    button(
        12, 121 + j * dy, 169, I(j + 1) + "   " + titles[j], [j] { select(j); },
        j == stage, dy - 2);
  string line = editing ? draft + "|" : prompt;
  int limit = max(12, (w - 153) / 9);
  button(
      x, 78, w - 98,
      line.size() > limit ? "..." + line.substr(line.size() - limit) : line,
      [] {
        if (!editing)
          draft = prompt;
        editing = true;
      },
      editing);
  button(
      right - 105, 78, 87, editing ? "Run" : "Edit",
      [] {
        if (editing)
          run(draft);
        else {
          draft = prompt;
          editing = true;
        }
      },
      editing);
  text(x, 117,
       (!error.empty() ? error
        : editing ? "Enter to run    /    Ctrl+A clears    /    Esc cancels    "
                    "/    up to 24 tokens"
                  : "Click the prompt to edit. Select any cell below to "
                    "inspect its computation.")
           .substr(0, w / 8),
       error.empty() ? muted : gold, 1);
  const large::F *arrays[] = {
      &b.X, &b.Z, &b.Q0, &b.K0, &b.V, &b.Q, &b.K, &b.S, &b.A,         &b.M,
      &b.O, &b.R, &b.T,  &b.G,  &b.U, &b.H, &b.D, &b.Y, &m.normalized};
  auto &a = *arrays[stage];
  bool att = stage == 7 || stage == 8;
  int cols = att ? T : int(a.size()) / T, offset = att ? head * T * T : 0;
  int span = att ? T : min(cols, max(8, (w - 104) / 43)),
      cw = min(81, (w - 100) / span), rh = min(51, (base - 257) / T);
  page = clamp(page, 0, cols - span);
  c = clamp(c, page, page + span - 1);
  text(x, 151, titles[stage] + "   [" + I(T) + ", " + I(cols) + "]", ink, 2);
  button(x + w - 186, 150, 32, "-", [=] {
    if (att)
      head = (head + z.h - 1) % z.h;
    else
      page -= span;
  });
  text(x + w - 147, 156,
       att ? "Head " + I(head + 1) + "/" + I(z.h)
           : I(page) + " - " + I(page + span - 1),
       mint, 3);
  button(x + w - 36, 150, 32, "+", [=] {
    if (att)
      head = (head + 1) % z.h;
    else
      page += span;
  });
  int y = 190;
  wrap(x, y, hints[stage], w / 8, muted);
  float peak = 0;
  for (int i = 0; i < T; i++)
    for (int j = page; j < page + span; j++) {
      float v = a[offset + i * cols + j];
      if (isfinite(v))
        peak = max(peak, abs(v));
    }
  for (int i = 0; i < T; i++) {
    int yy = 253 + i * rh;
    if (rh >= 14 || i == r)
      text(x, yy + rh / 2 - 7, I(i) + " " + m.word(m.seq[i]).substr(0, 8),
           i == r ? mint : muted, 1);
    for (int j = page; j < page + span; j++) {
      int xx = x + 100 + (j - page) * cw;
      if (!i)
        text(xx + 2, 231, att && cw > 50 ? m.word(m.seq[j]).substr(0, 7) : I(j),
             j == c ? gold : muted, 1);
      float v = a[offset + i * cols + j];
      bool sel = i == r && j == c;
      if (sel)
        rect(xx - 2, yy - 2, cw + 2, rh + 2, gold);
      rect(xx, yy, cw - 2, rh - 2, 0x142437);
      if (isfinite(v))
        rect(xx, yy, cw - 2, rh - 2, v < 0 ? 0xa689ff : 0x44deca,
             .06 + .84 * abs(v) / max(peak, 1e-12f));
      if (cw >= 42 && rh >= 18)
        text(xx + 3, yy + rh / 2 - 9,
             isfinite(v) ? learn::nice(v).substr(0, 5) : "mask",
             isfinite(v) && abs(v) > .65 * peak ? bg : ink, 1);
      hits.push_back({xx, yy, cw, rh, [i, j] {
                        r = i;
                        c = j;
                        k = 0;
                      }});
    }
  }
  int ix = r * cols + c, idx = offset + ix, g = head / (z.h / z.kv);
  rect(x, base, w, 168, panel);
  text(x + 12, base + 12, "[" + I(r) + ", " + I(c) + "]    " + num(a[idx], 10),
       mint, 3);
  string info, detail;
  int K = 0;
  string tag = m.prefix(layer);
  auto product = [&](float u, float v) {
    return "k=" + I(k) + "     " + num(u, 7) + "  x  " + num(v, 7) + "  =  " +
           num(u * v, 8);
  };
  auto linear = [&](const large::F &src, string key, bool bias = false) {
    auto W = m.get(tag + key + ".weight");
    K = W.c;
    k %= K;
    info =
        "Sum " + I(K) + " products from row " + I(r) + " and weight row " +
        I(c) +
        (bias ? ". Add bias " + num(m.get(tag + key + ".bias").at(c), 7) : ".");
    detail = product(src[r * K + k], W.at(c, k));
    if (stage == 10 && layer == mutedLayer) {
      info += "  Head " + I(mutedHead + 1) + " muted.";
      if (k / h == mutedHead)
        detail = product(0, W.at(c, k));
    }
  };
  if (stage == 0)
    info = layer ? "Copied from layer " + I(layer) +
                       " output at the same coordinates."
                 : "Read embedding table row " + I(m.seq[r]) + ", column " +
                       I(c) + ".";
  if (stage == 1 || stage == 12 || stage == 18) {
    auto &src = stage == 1 ? b.X : stage == 12 ? b.R : b.Y;
    double ss = 0;
    for (int i = 0; i < d; i++)
      ss += src[r * d + i] * src[r * d + i];
    auto W = m.get(
        stage == 18 ? "model.norm.weight"
                    : tag + (stage == 1 ? "input_layernorm.weight"
                                        : "post_attention_layernorm.weight"));
    info =
        "Reuse one denominator for " + I(d) + " features in row " + I(r) + ".";
    detail = num(src[ix], 7) + " / sqrt(" + num(ss / d, 7) + " + 1e-6) x " +
             num(W.at(c), 7);
  }
  if (stage >= 2 && stage <= 4)
    linear(b.Z, string("self_attn.") + "qkv"[stage - 2] + "_proj", true);
  if (stage == 5 || stage == 6) {
    auto &src = stage == 5 ? b.Q0 : b.K0;
    int j = c % h % (h / 2);
    double theta = r * pow(1e6, -2. * j / h);
    bool second = c % h >= h / 2;
    info = "Rotate within a head. Angle = " + num(theta, 8) + " radians.";
    detail = num(src[ix], 7) + " x cos(angle) " + (second ? "+ " : "- ") +
             num(src[ix + (second ? -h / 2 : h / 2)], 7) + " x sin(angle)";
  }
  if (att) {
    info = "Query " + I(r) + " reads source " + I(c) + " using KV head " +
           I(g + 1) + ". ";
    if (c > r)
      detail = "Future source blocked. Score = -inf. Weight = 0.";
    else if (stage == 7) {
      K = h;
      k %= K;
      info += "Sum " + I(h) + " terms / sqrt(" + I(h) + ").";
      detail = product(b.Q[r * d + head * h + k], b.K[c * dk + g * h + k]);
    } else {
      int start = idx - c;
      float high =
          *max_element(b.S.begin() + start, b.S.begin() + start + r + 1);
      float den = 0;
      for (int j = 0; j <= r; j++)
        den += exp(b.S[start + j] - high);
      detail = "exp(" + num(b.S[idx], 6) + " - (" + num(high, 6) + ")) / " +
               num(den, 7) + " = " + num(a[idx], 8);
    }
  }
  if (stage == 9) {
    K = r + 1;
    k %= K;
    int u = c / h;
    info = "Head " + I(u + 1) + " sums weight x value over " + I(K) +
           " visible tokens.";
    detail = product(b.A[(u * T + r) * T + k],
                     b.V[k * dk + u / (z.h / z.kv) * h + c % h]);
  }
  if (stage == 10)
    linear(b.M, "self_attn.o_proj");
  if (stage == 11 || stage == 17)
    info = num(stage == 11 ? b.X[ix] : b.R[ix], 8) + " + " +
           num(stage == 11 ? b.O[ix] : b.D[ix], 8) + " = " + num(a[ix], 8);
  if (stage == 13 || stage == 14)
    linear(b.T, stage == 13 ? "mlp.gate_proj" : "mlp.up_proj");
  if (stage == 15)
    info = "SiLU(" + num(b.G[ix], 7) + ") x " + num(b.U[ix], 7) + " = " +
           num(a[ix], 7);
  if (stage == 16)
    linear(b.H, "mlp.down_proj");
  text(x + 12, base + 45, info, ink);
  text(x + 12, base + 78, detail, gold, 3);
  if (K) {
    button(x + 12, base + 120, 90, "Prev k", [K] { k = (k + K - 1) % K; });
    button(x + 111, base + 120, 90, "Next k", [K] { k = (k + 1) % K; });
    hits.push_back({x + 220, base + 115, w - 240, 37, [=] {
                      k = clamp<int>((mouse.x - x - 220) * K / (w - 240), 0,
                                     K - 1);
                    }});
    rect(x + 220, base + 133, w - 240, 4, muted);
    rect(x + 220 + (w - 240) * k / K, base + 127, 6, 16, mint);
  }
  int p = right + 16;
  text(p, 85, "NEXT TOKEN", mint, 1);
  for (int j = 0; j < 8; j++) {
    int id = m.ranking[j], yy = 117 + j * 34;
    rect(p, yy + 21, int(205 * m.prob[id]), 3, mint);
    text(p, yy, m.word(id).substr(0, 13), ink);
    text(p + 123, yy, num(100 * m.prob[id], 4) + "%", gold, 1);
  }
  text(p, 407, "MODEL WIDTH    " + I(d), muted, 1);
  text(p, 430, I(z.h) + " Q HEADS    /    " + I(z.kv) + " KV HEADS", muted, 1);
  int py = 458;
  if (z.V == 27) {
    button(p, py, 202, "Ask about cat",
           [] { run("cat red dog blue bird green cat"); });
    button(p, py + 38, 202, "Ask about bird",
           [] { run("cat red dog blue bird green bird"); });
    py += 85;
    wrap(p, py,
         "Compare the final row. "
         "Mute a head. Does the answer change? Check another "
         "layer.",
         26);
  } else
    wrap(p, py,
         "Enter single-token words or #IDs. This viewer skips BPE merging. Use "
         "explicit IDs for exact token sequences.",
         26);
  if (att || mutedLayer >= 0) {
    button(p, height - 110, 204,
           mutedLayer >= 0
               ? "Restore all heads"
               : "Mute layer " + I(layer + 1) + " / head " + I(head + 1),
           intervene, mutedLayer >= 0);
    if (mutedLayer >= 0) {
      text(p, height - 72,
           "OFF   L" + I(mutedLayer + 1) + " H" + I(mutedHead + 1) +
               " before projection",
           gold, 1);
      text(p, height - 46,
           m.word(baseToken).substr(0, 7) + "  " + num(original * 100, 4) +
               "% -> " + num(m.prob[baseToken] * 100, 4) + "%",
           mint, 1);
      return;
    }
  }
  text(p, height - 64, "Mint   +     Violet   -", mint, 1);
  text(p, height - 40, "Color scales to view", muted, 1);
}
} // namespace big
void openModels() {
  playing = false;
  big::open = true;
  if (!big::model)
    big::run("", big::bundled());
}
