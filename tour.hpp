struct Lesson {
  string name;
  int t;
  string tip;
};
vector<Lesson> path;
void lessons() {
  path.clear();
  auto add = [&](string title, string key, string tip) {
    for (int j = 0; j < int(ts.size()); j++)
      if (ts[j].name == key) {
        path.push_back({title, j, tip});
        return;
      }
  };
  add("Tokens", "Token IDs",
      "Start at row 0. The integer selects one row of the word table.");
  add("Embedding", "X / embeddings",
      "Each cell adds a word feature to a learned position feature.");
  if (!live.empty()) {
    for (int i = 0; i < int(live.size()) && path.size() < 12; i++)
      if (live[i].kind != EMBED_IN && live[i].kind != PREDICT)
        path.push_back({"#" + I(i + 1) + " " + names[live[i].kind], mapping[i],
                        tips[live[i].kind]});
    add("Prediction", "Vocabulary probabilities",
        "Inspect next-word probabilities.");
    add("Loss", "Cross-entropy", "Measure the prediction error.");
    sort(path.begin(), path.end(), [](auto &a, auto &b) { return a.t < b.t; });
    return;
  }
  add("Normalize", "LN1 output",
      "Follow the input wires to the centered row and inverse standard "
      "deviation.");
  add("Q / K / V", "Q / products",
      "Depth k multiplies Z[i,k] by WQ[k,j]. K and V read the same Z.");
  add("Dot products", "Q / sums",
      "Depth k accumulates products 0 through k+1 into a partial sum.");
  add("Scores", "H1 QK^T",
      "Each query uses four features to compare itself with every key.");
  add("Causal mask", "H1 causal mask",
      "Cells above the diagonal are fixed at minus infinity. Click one.");
  add("Softmax", "H1 probabilities",
      "Trace the row sum and exponential. The weights in each row sum to 1.");
  add("Mix values", "H1 AV / products",
      "Depth k is the contribution from source token k to one output feature.");
  add("Join heads", "Joined heads",
      "The left and right halves come from different attention heads.");
  add("Skip path", "Residual I",
      "One input wire runs all the way back to the original embeddings.");
  add("MLP", "ReLU",
      "The hidden layer expands 8 features to 16. Negative values become "
      "zero.");
  add("Output", "Logits",
      "The readout gives each row sixteen scores, one per word.");
  add("Prediction", "Vocabulary probabilities",
      "Inspect a row to see its next-word prediction. The final row has no "
      "target.");
  add("Loss", "Cross-entropy",
      "Start Backward to send a gradient of 1 back through the graph.");
}
void lesson(int i) {
  playing = false;
  phase = 0;
  follow = true;
  isolate = false;
  guide = true;
  gotoT(path[i].t);
  if (live.empty() && i == 3) {
    goal.x = 0;
    goal.y = 81;
    goalScale = min((view - 145) / 52., (floorY() - 65) / 40.);
    sel = cell(firstQ - 2, min(2, N - 1), 3, 7);
    syncTo(sel);
  }
}
int currentLesson() {
  int j = 0;
  for (int i = 0; i < int(path.size()); i++)
    if (ts[n[sel].t].center.y >= ts[path[i].t].center.y)
      j = i;
  return j;
}
void rail() {
  if (!guide)
    return;
  int active = currentLesson(),
      dy = min(32, (floorY() - 143) / int(path.size())), y = 124;
  rect(10, y - 12, 142, dy * int(path.size()) + 24, panel, .88);
  for (int i = 0; i < int(path.size()); i++, y += dy) {
    bool on = i == active;
    if (on)
      rect(12, y, 138, dy, 0x174038);
    rect(19, y + dy / 2 - 3, 6, 6, tint(path[i].t));
    text(33, y + (dy - 14) / 2, path[i].name, on ? mint : muted, 1);
    hits.push_back({12, y, 138, dy, [i] { lesson(i); }});
  }
  if (dock != 3)
    return;
  int x = 164;
  rect(x, height - 190, view - x - 12, 46, panel, .96);
  int yy = height - 186;
  wrap(x + 10, yy, path[active].tip, (view - x - 42) / 8, ink);
}
