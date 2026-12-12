// A negative substep denotes the scalar write. Otherwise it indexes a
// registered input.
bool buildView = true;
int substep = -1, wireSpeed = 2, codePage = 0, lineShift = 0, codeTensor = -1;
D pulse = 1;
bool wiring() { return phase == 0 && stride == 3; }
bool waiting() { return wiring() && substep >= 0; }
bool growing() { return !phase && buildView; }
int built() { return cursor - int(waiting()); }
int eventIndex() { return waiting() ? substep : writeAt[cursor]; }
int countTicks() { return wiring() ? int(events.size()) : total(); }
int tickPos() { return wiring() ? eventIndex() : cursor; }
D rate() {
  return wiring()      ? array<D, 7>{.2, .5, 1, 2, 6, 30, 300}[wireSpeed]
         : stride == 1 ? min(speed / 5., 4.)
                       : speed;
}
bool attached(int slot) { return !waiting() || events[substep].slot >= slot; }
string stageName() {
  return waiting()    ? events[substep].slot ? "WIRE B" : "WIRE A"
         : phase == 0 ? "WRITE"
         : phase == 1 ? "ACCUMULATE"
                      : "PREVIEW";
}
int stopWire = -1;
bool atStop() {
  return phase == stopPhase && cursor == stopAt &&
         (!wiring() ||
          eventIndex() == (stopWire >= 0 ? stopWire : writeAt[cursor]));
}
vector<string> sourceLines;
void loadSource() {
  auto res =
      FindResourceW(nullptr, MAKEINTRESOURCEW(101), MAKEINTRESOURCEW(10));
  if (!res)
    throw runtime_error("Embedded engine source missing");
  auto ptr =
      static_cast<const char *>(LockResource(LoadResource(nullptr, res)));
  istringstream in(string(ptr, SizeofResource(nullptr, res)));
  string line;
  sourceLines = {""};
  while (getline(in, line)) {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    sourceLines.push_back(line);
  }
}
int sourceMatch(string find) {
  for (int i = 1; i < int(sourceLines.size()); i++)
    if (sourceLines[i].find(find) != string::npos)
      return i;
  return 1;
}
int sourcePos(int t) {
  if (codePage == 0)
    return ts[t].definition;
  if (codePage == 1)
    return ts[t].invocation;
  if (codePage == 2)
    return sourceMatch(waiting() ? "n[p].uses.push_back"
                                 : "n.push_back(move(a))");
  return sourceMatch(phase == 2   ? "W[i] -="
                     : phase == 1 ? "n[p].g +="
                                  : "auto a = f(i, j, k)");
}
void cppLine(int x, int y, string line, int maxCols) {
  if (line.size() > size_t(maxCols))
    line = line.substr(0, maxCols - 3) + "...";
  for (int i = 0; i < int(line.size());) {
    int j = i + 1;
    C color = ink;
    if (line[i] == '"') {
      while (j < int(line.size()) && line[j] != '"')
        j++;
      j = min(j + 1, int(line.size()));
      color = gold;
    } else if (line.substr(i, 2) == "//") {
      j = int(line.size());
      color = muted;
    } else if (isalnum((unsigned char)line[i]) || line[i] == '_') {
      while (j < int(line.size()) &&
             (isalnum((unsigned char)line[j]) || line[j] == '_'))
        j++;
      string tok = line.substr(i, j - i);
      if (tok == "int" || tok == "void" || tok == "return" || tok == "auto" ||
          tok == "if" || tok == "for" || tok == "D" || tok == "bool" ||
          tok == "string")
        color = violet;
      else if (isdigit((unsigned char)line[i]))
        color = blue;
      else if (j < int(line.size()) && line[j] == '(')
        color = mint;
    } else
      color = muted;
    if (line[i] != ' ')
      text(x + i * 8, y, line.substr(i, j - i), color, 3);
    i = j;
  }
}
void sourceView(int top) {
  int t = n[sel].t;
  if (t != codeTensor) {
    lineShift = 0;
    codeTensor = t;
  }
  int row = sourcePos(t), h = dockHeight(), rows = (h - 104) / 18;
  int start = clamp(row -
                        (codePage == 0   ? 1
                         : codePage == 1 ? 5
                                         : 6) +
                        lineShift,
                    1, max(1, int(sourceLines.size()) - rows));
  if (view > 850)
    text(view - 300, top + 40, stageName() + "  " + label(sel), gold, 3);
  text(16, top + 40,
       "engine.hpp  /  line " + I(row) + "    " + ts[t].name + "     [" +
           dims(t) + "]",
       mint, 3);
  int x = 14;
  for (int j = 0; j < 4; j++) {
    int w = array<int, 4>{103, 92, 118, 104}[j];
    button(
        x, top + 63, w,
        array<string, 4>{"Definition", "Caller", "Wiring loop", "Pass code"}[j],
        [j] {
          lineShift = 0;
          codePage = j;
        },
        codePage == j, 25);
    x += w + 6;
  }
  button(x + 4, top + 63, 64, "Up", [] { lineShift -= 4; }, false, 25);
  button(x + 74, top + 63, 68, "Down", [] { lineShift += 4; }, false, 25);
  button(x + 148, top + 63, 98, "Recenter", [] { lineShift = 0; }, false, 25);
  rect(14, top + 94, view - 28, h - 98, 0x091321);
  for (int i = 0; i < rows; i++) {
    int ln = start + i, y = top + 97 + i * 18;
    if (ln == row) {
      rect(14, y, view - 28, 18, 0x193e40);
      rect(14, y, 3, 18, mint);
    }
    text(23, y, I(ln), ln == row ? mint : muted, 3);
    cppLine(68, y, sourceLines[ln], (view - 84) / 8);
  }
}
void wirePanel(int top) {
  auto &e = events[substep];
  auto &a = n[e.target];
  auto &m = ts[a.t];
  text(18, top, tensorExpr(cursor), blue, 3);
  text(18, top + 24, "Connecting " + label(e.input) + "  -->  " + label(cursor),
       gold, 3);
  int w = (view - 62) / 3;
  for (int j = 0; j < 3; j++) {
    int v = j == 0 ? a.a : j == 1 ? a.b : cursor, x = 16 + j * (w + 14);
    bool active = j == e.slot, ready = j < 2 && attached(j) && v >= 0;
    rect(x, top + 53, w, 83, active ? 0x3a3020 : 0x162336);
    rect(x, top + 53, w, 2, active ? gold : ready ? mint : border);
    text(x + 10, top + 61,
         array<string, 3>{"A    /    FIRST INPUT", "B    /    SECOND INPUT",
                          "OUTPUT    /    PENDING"}[j],
         active ? gold : muted, 1);
    if (v < 0) {
      text(x + 10, top + 87, "Unary operation", muted);
      continue;
    }
    string s = label(v);
    if (s.size() > (w - 20) / 8)
      s = s.substr(0, (w - 44) / 8) + "...";
    text(x + 10, top + 84, s, ink, 3);
    text(x + 10, top + 110,
         ready    ? num(n[v].v)
         : j == 2 ? "Waiting for write"
                  : "Waiting for wire",
         ready ? mint : muted, 3);
  }
  text(18, top + 145,
       e.slot == 0 && a.b >= 0
           ? "Next   /   connect B"
           : "Next   /   compute and write " + label(cursor),
       mint, 3);
}
