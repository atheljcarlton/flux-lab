#pragma once
#include <bit>
#include <memory>
#include <filesystem>
#include <unordered_map>
#include <cstdint>
#include <immintrin.h>
namespace large {
using namespace std;
using F = vector<float>;
struct Mapped {
  HANDLE file = INVALID_HANDLE_VALUE, mapping = nullptr;
  const char *bytes = nullptr;
  size_t length = 0;
  void open(const wstring &path) {
    file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    LARGE_INTEGER size;
    if (file == INVALID_HANDLE_VALUE || !GetFileSizeEx(file, &size) ||
        size.QuadPart < 16)
      throw runtime_error(
          "Cannot read checkpoint. Extract the entire folder first.");
    length = size.QuadPart;
    mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (!mapping ||
        !(bytes = (const char *)MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0)))
      throw runtime_error("Cannot map the checkpoint.");
  }
  ~Mapped() {
    if (bytes)
      UnmapViewOfFile(bytes);
    if (mapping)
      CloseHandle(mapping);
    if (file != INVALID_HANDLE_VALUE)
      CloseHandle(file);
  }
};
struct Mat {
  const uint16_t *ptr;
  int r, c;
  float at(int i, int j = 0) const {
    return bit_cast<float>(uint32_t(ptr[size_t(i) * c + j]) << 16);
  }
};
struct Config {
  int d, h, kv, ff, L, V;
  string title;
};
struct Block {
  F X, Z, Q0, K0, Q, K, V, S, A, M, O, R, T, G, U, H, D, Y;
};
struct Model {
  Mapped file;
  Config cfg{};
  string header;
  size_t base = 0;
  long long count = 0;
  map<string, Mat> params;
  vector<int> seq;
  vector<string> labels;
  unordered_map<string, int> encode;
  vector<Block> layers;
  F normalized, logits, prob;
  vector<int> ranking;
  int T = 0, headSize = 0;
  string prefix(int l) { return "model.layers." + to_string(l) + "."; }
  Mat matrix(const string &key, int r, int c = 1) {
    auto it = params.find(key);
    if (it != params.end())
      return it->second;
    auto start = header.find("\"" + key + "\"");
    if (start == string::npos)
      throw runtime_error("Missing " + key);
    auto end = header.find('}', start);
    if (end == string::npos)
      throw runtime_error("Bad tensor metadata.");
    string info = header.substr(start, end - start);
    if (info.find("\"BF16\"") == string::npos)
      throw runtime_error("Only BF16 safetensors checkpoints are supported.");
    auto parse = [&](string tag) {
      size_t p = info.find(tag), a = info.find('[', p), b = info.find(']', a);
      if (p == string::npos || a == string::npos || b == string::npos)
        throw runtime_error("Bad safetensors header.");
      string s = info.substr(a + 1, b - a - 1);
      replace(s.begin(), s.end(), ',', ' ');
      istringstream input(s);
      vector<size_t> values;
      size_t v;
      while (input >> v)
        values.push_back(v);
      return values;
    };
    auto off = parse("data_offsets"), shape = parse("shape");
    if (off.size() != 2 || off[1] > file.length - base || off[0] > off[1] ||
        off[0] % 2 || off[1] - off[0] != size_t(r) * c * 2 || shape.empty() ||
        shape[0] != size_t(r) ||
        (c > 1 && (shape.size() != 2 || shape[1] != size_t(c))) ||
        (c == 1 && shape.size() != 1))
      throw runtime_error("Unexpected shape: " + key);
    Mat w{(const uint16_t *)(file.bytes + base + off[0]), r, c};
    params.emplace(key, w);
    count += size_t(r) * c;
    return w;
  }
  void load(const wstring &path) {
    file.open(path);
    uint64_t len;
    memcpy(&len, file.bytes, 8);
    if (len > 16000000 || len % 8 || len > file.length - 8)
      throw runtime_error("Invalid safetensors file.");
    header.assign(file.bytes + 8, len);
    base = 8 + len;
    if (header.find("model.layers.27.self_attn.") != string::npos)
      cfg = {1536, 12, 2, 8960, 28, 151936, "Qwen2.5 1.5B"};
    else if (header.find("model.layers.23.self_attn.") != string::npos)
      cfg = {896, 14, 2, 4864, 24, 151936, "Qwen2.5 0.5B"};
    else
      cfg = {192, 6, 2, 512, 6, 27, "Flux Recall"};
    auto [d, h, kv, f, L, v, title] = cfg;
    headSize = d / h;
    int p = headSize * kv;
    matrix("model.embed_tokens.weight", v, d);
    matrix("model.norm.weight", d);
    for (int j = 0; j < L; j++) {
      string b = prefix(j);
      matrix(b + "input_layernorm.weight", d);
      matrix(b + "post_attention_layernorm.weight", d);
      for (string q : {"q", "k", "v"}) {
        int rows = q == "q" ? d : p;
        matrix(b + "self_attn." + q + "_proj.weight", rows, d);
        matrix(b + "self_attn." + q + "_proj.bias", rows);
      }
      matrix(b + "self_attn.o_proj.weight", d, d);
      matrix(b + "mlp.gate_proj.weight", f, d);
      matrix(b + "mlp.up_proj.weight", f, d);
      matrix(b + "mlp.down_proj.weight", d, f);
    }
    labels.resize(v);
    if (v == 27) {
      istringstream in("the is . cat dog bird fox bear frog horse mouse duck "
                       "fish wolf lion red blue green black white yellow pink "
                       "brown gray purple orange gold");
      for (int i = 0; i < v; i++) {
        in >> labels[i];
        encode[labels[i]] = i;
      }
    } else {
      ifstream in(filesystem::path(path).parent_path() / L"vocab.json",
                  ios::binary);
      if (in) {
        string json((istreambuf_iterator<char>(in)), {});
        size_t a = 0;
        while ((a = json.find('"', a)) != string::npos) {
          size_t b = a + 1;
          while (b < json.size() && json[b] != '"') {
            if (json[b] == '\\')
              ++b;
            ++b;
          }
          if (b >= json.size())
            break;
          auto colon = json.find(':', b);
          if (colon == string::npos)
            break;
          int id = atoi(json.c_str() + colon + 1);
          string w = json.substr(a + 1, b - a - 1);
          if (w.starts_with("\xc4\xa0"))
            w = " " + w.substr(2);
          if (w.starts_with("\\u0120"))
            w = " " + w.substr(6);
          if (id >= 0 && id < v && w.size() < 96 &&
              all_of(
                  w.begin(), w.end(),
                  [](unsigned char c) { return c >= 32 && c < 127; })) {
            labels[id] = w;
            encode[w] = id;
          }
          a = colon + 1;
        }
      }
    }
  }
  string word(int id) const {
    return labels[id].empty() ? "#" + to_string(id) : labels[id];
  }
  vector<int> parse(string prompt) {
    istringstream in(prompt);
    string w;
    vector<int> out;
    while (in >> w) {
      string key = cfg.V != 27 && !out.empty() ? " " + w : w;
      if (w.starts_with("#") && w.size() > 1 &&
          w.find_first_not_of("0123456789", 1) == string::npos) {
        int v = stoi(w.substr(1));
        if (v < 0 || v >= cfg.V)
          throw runtime_error("Token ID outside vocabulary.");
        out.push_back(v);
      } else if (encode.count(key))
        out.push_back(encode.at(key));
      else
        throw runtime_error("No single-token match for '" + w +
                            "'. Use a listed word or #ID.");
    }
    if (out.empty() || out.size() > 24)
      throw runtime_error("Enter 1 to 24 tokens.");
    return out;
  }
  Mat get(const string &k) const { return params.at(k); }
  static F norm(const F &x, Mat w, int t) {
    int d = w.r;
    F y(x.size());
    for (int i = 0; i < t; i++) {
      double ss = 0;
      for (int j = 0; j < d; j++) {
        float a = x[i * d + j];
        ss += a * a;
      }
      float gain = float(1 / sqrt(ss / d + 1e-6));
      for (int j = 0; j < d; j++)
        y[i * d + j] = x[i * d + j] * gain * w.at(j);
    }
    return y;
  }
  static F linear(const F &x, Mat w, int t, Mat bias = {nullptr, 0, 0}) {
    F y(size_t(t) * w.r);
    for (int i = 0; i < w.r; i++) {
      auto p = w.ptr + size_t(i) * w.c;
      for (int r = 0; r < t; r++) {
        auto a = x.data() + size_t(r) * w.c;
        __m256 acc = _mm256_setzero_ps();
        for (int j = 0; j < w.c; j += 8) {
          __m128i h = _mm_loadu_si128((const __m128i *)(p + j));
          auto z = _mm256_castsi256_ps(
              _mm256_slli_epi32(_mm256_cvtepu16_epi32(h), 16));
          acc = _mm256_add_ps(acc, _mm256_mul_ps(z, _mm256_loadu_ps(a + j)));
        }
        alignas(32) float tmp[8];
        _mm256_store_ps(tmp, acc);
        float v = bias.ptr ? bias.at(i) : 0;
        for (float k : tmp)
          v += k;
        y[r * w.r + i] = v;
      }
    }
    return y;
  }
  void rotatePairs(F &x, int heads) {
    int m = headSize;
    for (int t = 0; t < T; t++)
      for (int j = 0; j < m / 2; j++) {
        double angle = t * pow(1e6, -2. * j / m);
        float c = float(cos(angle)), s = float(sin(angle));
        for (int h = 0; h < heads; h++) {
          int i = (t * heads + h) * m + j;
          float a = x[i], b = x[i + m / 2];
          x[i] = a * c - b * s;
          x[i + m / 2] = a * s + b * c;
        }
      }
  }
  void run(vector<int> tokens, int offLayer = -1, int offHead = -1) {
    if (tokens.empty() || tokens.size() > 24)
      throw runtime_error("Invalid sequence length");
    for (int q : tokens)
      if (q < 0 || q >= cfg.V)
        throw runtime_error("Invalid token");
    seq = move(tokens);
    T = int(seq.size());
    auto [d, h, kv, ff, L, v, name] = cfg;
    int m = headSize, dk = m * kv;
    auto E = get("model.embed_tokens.weight");
    F x(T * d);
    for (int r = 0; r < T; r++)
      for (int j = 0; j < d; j++)
        x[r * d + j] = E.at(seq[r], j);
    layers.resize(L);
    for (int l = 0; l < L; l++) {
      Block &b = layers[l];
      string tag = prefix(l);
      auto weight = [&](string key) { return get(tag + key + ".weight"); };
      b.X = x;
      b.Z = norm(x, weight("input_layernorm"), T);
      auto project = [&](string key) {
        string q = "self_attn." + key + "_proj";
        return linear(b.Z, weight(q), T, get(tag + q + ".bias"));
      };
      b.Q = b.Q0 = project("q");
      b.K = b.K0 = project("k");
      b.V = project("v");
      rotatePairs(b.Q, h);
      rotatePairs(b.K, kv);
      b.M.assign(T * d, 0);
      b.S.assign(h * T * T, -INFINITY);
      b.A.assign(h * T * T, 0);
      for (int u = 0; u < h; u++)
        for (int i = 0; i < T; i++) {
          int q = i * d + u * m, a = (u * T + i) * T, off = u / (h / kv) * m;
          float top = -INFINITY;
          for (int j = 0; j <= i; j++) {
            float s = 0;
            for (int k = 0; k < m; k++)
              s += b.Q[q + k] * b.K[j * dk + off + k];
            b.S[a + j] = s / sqrt(float(m));
            top = max(top, b.S[a + j]);
          }
          float den = 0;
          for (int j = 0; j <= i; j++)
            den += b.A[a + j] = exp(b.S[a + j] - top);
          for (int j = 0; j <= i; j++) {
            b.A[a + j] /= den;
            for (int k = 0; k < m; k++)
              b.M[q + k] += b.A[a + j] * b.V[j * dk + off + k];
          }
        }
      if (l == offLayer && offHead >= 0 && offHead < h) {
        F mutedMix = b.M;
        for (int t = 0; t < T; t++)
          fill_n(mutedMix.begin() + t * d + offHead * m, m, 0.f);
        b.O = linear(mutedMix, weight("self_attn.o_proj"), T);
      } else
        b.O = linear(b.M, weight("self_attn.o_proj"), T);
      for (int j = 0; j < T * d; j++)
        x[j] += b.O[j];
      b.R = x;
      b.T = norm(x, weight("post_attention_layernorm"), T);
      b.G = linear(b.T, weight("mlp.gate_proj"), T);
      b.U = linear(b.T, weight("mlp.up_proj"), T);
      b.H.resize(T * ff);
      for (int i = 0; i < T * ff; i++)
        b.H[i] = b.U[i] * (b.G[i] / (1 + exp(-b.G[i])));
      b.D = linear(b.H, weight("mlp.down_proj"), T);
      for (int j = 0; j < T * d; j++)
        x[j] += b.D[j];
      b.Y = x;
    }
    normalized = norm(x, get("model.norm.weight"), T);
    logits = linear(F(normalized.end() - d, normalized.end()), E, 1);
    prob.resize(v);
    float peak = *max_element(logits.begin(), logits.end());
    double sum = 0;
    for (int j = 0; j < v; j++)
      sum += prob[j] = exp(logits[j] - peak);
    if (!isfinite(sum) || sum <= 0)
      throw runtime_error("Non-finite prediction.");
    for (float &p : prob)
      p /= float(sum);
    ranking.resize(v);
    iota(ranking.begin(), ranking.end(), 0);
    partial_sort(ranking.begin(), ranking.begin() + 8, ranking.end(),
                 [&](int i, int j) { return logits[i] > logits[j]; });
  }
};
} // namespace large
