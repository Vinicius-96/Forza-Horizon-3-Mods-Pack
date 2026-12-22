// relevo.h - "Mapa com relevo": luz e sombra do terreno nos tiles do mapa da Austrália.
// Antes ficava em tools/relevo/relevo.cpp (+ pts.pl); agora é compartilhado pelo Dev Menu e pelas ferramentas.
// Alturas: tracks\australia\PVSSamplePoints.bin (pontos a 2,5 m do chão) e os pontos das rotas .owt da Austrália, em
// ordem de nome (ASCII). Malha de 10 m, luz do noroeste; 4 tiles do nível 1 (1024) e 64 do nível 3 (2048, sobre os nítidos).
#pragma once
#include "bc7.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace relevo {
using namespace bc7;

struct P { float x, y, z; uint32_t t; };
static_assert(sizeof(P) == 16);

// pts.pl: pontos das rotas (t = 0; y <= 0 fica de fora) e depois os do PVSSamplePoints.bin (t = 1).
inline bool junta_pontos(const std::vector<std::vector<uint8_t>>& rotas, const std::vector<uint8_t>& pvs, std::vector<P>& out) {
    out.clear();
    for (const auto& x : rotas) {
        if (x.size() <= 0x60) continue;
        uint32_t k; std::memcpy(&k, &x[0x50], 4);
        if (0x60 + size_t(k) * 48 > x.size()) continue;
        for (uint32_t i = 0; i < k; ++i) {
            P p; std::memcpy(&p, &x[0x60 + size_t(i) * 48], 12); p.t = 0;
            if (p.y <= 0) continue;
            out.push_back(p);
        }
    }
    if (pvs.size() < 4) return false;
    uint32_t n; std::memcpy(&n, pvs.data(), 4);
    if (4 + size_t(n) * 16 > pvs.size()) return false;
    for (uint32_t i = 0; i < n; ++i) { P p; std::memcpy(&p, &pvs[4 + size_t(i) * 16], 12); p.t = 1; out.push_back(p); }
    return true;
}

using V = std::vector<float>;
constexpr int N = 2000; constexpr float C = 10;                     // malha de 10 m, linha 0 = norte
constexpr int RN = 4000;
inline float at(const V& h, int w, float u, float v) {              // bilinear
    u = std::clamp(u, 0.f, w - 1.001f); v = std::clamp(v, 0.f, w - 1.001f);
    const int i = int(u), j = int(v); const float a = u - i, b = v - j; const float* p = &h[size_t(j) * w + i];
    return (p[0] * (1 - a) + p[1] * a) * (1 - b) + (p[w] * (1 - a) + p[w + 1] * a) * b;
}
inline void blur(V& h, int w, float s) {
    const int r = int(s * 3) + 1; V k(2 * r + 1), t(h.size()); float S = 0;
    for (int i = -r; i <= r; i++) S += k[i + r] = std::exp(-i * i / (2 * s * s));
    for (float& q : k) q /= S;
    for (int y = 0; y < w; y++) for (int x = 0; x < w; x++) { float a = 0; for (int i = -r; i <= r; i++) a += k[i + r] * h[size_t(y) * w + std::clamp(x + i, 0, w - 1)]; t[size_t(y) * w + x] = a; }
    std::fill(h.begin(), h.end(), 0.f);
    for (int y = 0; y < w; y++) for (int i = -r; i <= r; i++) { const float* s2 = &t[size_t(std::clamp(y + i, 0, w - 1)) * w]; float* d = &h[size_t(y) * w]; const float kk = k[i + r]; for (int x = 0; x < w; x++) d[x] += kk * s2[x]; }
}
// preenche as células sem medida: média em pirâmide, depois relaxação só nos vazios
inline void fill(V& h, std::vector<uint8_t>& q, int w) {
    if (w <= 8) { double s = 0; int k = 0; for (int i = 0; i < w * w; i++) if (q[i]) s += h[i], k++; for (int i = 0; i < w * w; i++) if (!q[i]) h[i] = k ? float(s / k) : 0; return; }
    const int m = (w + 1) / 2; V g(size_t(m) * m); std::vector<uint8_t> gq(g.size());
    for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { float s = 0; int k = 0; for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { const int X = 2 * x + i, Y = 2 * y + j; if (X < w && Y < w && q[size_t(Y) * w + X]) s += h[size_t(Y) * w + X], k++; } if (k) { g[size_t(y) * m + x] = s / k; gq[size_t(y) * m + x] = 1; } }
    fill(g, gq, m);
    for (int y = 0; y < w; y++) for (int x = 0; x < w; x++) if (!q[size_t(y) * w + x]) h[size_t(y) * w + x] = at(g, m, (x - .5f) / 2, (y - .5f) / 2);
    for (int it = 0; it < 40; it++) for (int y = 0; y < w; y++) for (int x = 0; x < w; x++) { const size_t i = size_t(y) * w + x; if (q[i]) continue; const float s = h[x ? i - 1 : i] + h[x < w - 1 ? i + 1 : i] + h[y ? i - w : i] + h[y < w - 1 ? i + w : i]; h[i] += 1.5f * (s / 4 - h[i]); }
}
inline V shade(const V& h, float ex) {                              // luz do noroeste, 45 graus; 1 = terreno plano
    V s(h.size(), 1.f); const float l = .5f, lu = std::sqrt(.5f);
    for (int y = 1; y < N - 1; y++) for (int x = 1; x < N - 1; x++) { const size_t i = size_t(y) * N + x; const float gx = ex * (h[i + 1] - h[i - 1]) / (2 * C), gn = ex * (h[i - N] - h[i + N]) / (2 * C); s[i] = std::max(0.f, (gx * l - gn * l + lu) / std::sqrt(1 + gx * gx + gn * gn)) / lu; }
    return s;
}

struct Malha { V sh, road; int descartadas = 0; };   // sombra (malha de 10 m) e estrada (5 m por célula)

// Monta a malha de alturas e a sombra (uns 20 s, uns 300 MB de memória no pico).
inline void prepara(const std::vector<P>& pts, Malha& m) {
    const P* p = pts.data(); const size_t n = pts.size();
    V h(size_t(N) * N, 0.f); std::vector<uint8_t> q(h.size());
    {
        std::vector<std::vector<float>> cel(h.size()); m.road.assign(size_t(RN) * RN, 0.f);
        for (size_t i = 0; i < n; i++) {
            const float X = p[i].x + 10000, Y = 10000 - p[i].z; const int a = int(X / C), b = int(Y / C);
            if (a < 0 || b < 0 || a >= N || b >= N) continue;
            cel[size_t(b) * N + a].push_back(p[i].y - (p[i].t ? 2.5f : 0));
            if (p[i].t || i + 1 >= n || p[i + 1].t) continue;       // estrada: segmento até o próximo ponto da mesma rota
            const float dx = p[i + 1].x - p[i].x, dz = p[i + 1].z - p[i].z, L = std::hypot(dx, dz); if (L > 60) continue;
            for (float s = 0; s <= L; s += 2.5f) { const float u = (X + (L ? dx * s / L : 0)) / 5, w = (Y - (L ? dz * s / L : 0)) / 5; const int x = int(u), y = int(w); if (x > 0 && y > 0 && x < RN - 1 && y < RN - 1) for (int j = -1; j < 2; j++) for (int k = -1; k < 2; k++) if (std::hypot(x + k + .5f - u, y + j + .5f - w) < 1.3f) m.road[size_t(y + j) * RN + x + k] = 1; }
        }
        for (size_t i = 0; i < h.size(); i++) if (!cel[i].empty()) { auto& s = cel[i]; std::sort(s.begin(), s.end()); h[i] = s[s.size() / 4]; q[i] = 1; }
    }
    if (cancelado()) return;   // quem chamou descarta a malha
    // medida isolada muito fora da mediana dos vizinhos (telhado, ponte) sai antes de preencher
    { std::vector<uint8_t> q2 = q; int out = 0; for (int y = 3; y < N - 3; y++) for (int x = 3; x < N - 3; x++) { const size_t i = size_t(y) * N + x; if (!q[i]) continue; std::vector<float> w; for (int j = -3; j < 4; j++) for (int k = -3; k < 4; k++) if (q[i + j * N + k]) w.push_back(h[i + j * N + k]); if (w.size() < 6) continue; std::nth_element(w.begin(), w.begin() + w.size() / 2, w.end()); if (std::fabs(h[i] - w[w.size() / 2]) > 22) q2[i] = 0, out++; } q = q2; m.descartadas = out; }
    V conf(h.size()); for (size_t i = 0; i < h.size(); i++) conf[i] = q[i];
    if (cancelado()) return;
    fill(h, q, N);
    if (cancelado()) return;
    blur(conf, N, 9); for (float& k : conf) k = std::clamp((k - .004f) * 30, 0.f, 1.f);   // longe de qualquer medida: sem relevo
    V fine = h, large = h; blur(fine, N, 1.5f); blur(large, N, 14);
    if (cancelado()) return;
    V loc(h.size()); for (size_t i = 0; i < h.size(); i++) loc[i] = fine[i] - large[i];
    const V a = shade(fine, 2.0f), b = shade(loc, 2.2f);             // forma geral + reforço dos morros pequenos
    m.sh.resize(h.size()); for (size_t i = 0; i < h.size(); i++) m.sh[i] = ((a[i] - 1) * .6f + (b[i] - 1) * .6f) * conf[i];
    blur(m.road, RN, .8f);
}

inline void apply(const Malha& m, std::vector<uint8_t>& t, int w, int a, int b, float size, bool& changed) {
    const float mp = size / w;                                      // metros por pixel
    V wet(size_t(w) * w);                                           // água: azul/turquesa domina
    for (size_t i = 0; i < wet.size(); i++) { const int r = t[i * 4], g = t[i * 4 + 1], bl = t[i * 4 + 2]; wet[i] = (bl > r + 14 && bl * 10 > g * 9) ? 1.f : 0.f; }
    blur(wet, w, std::max(1.f, 5 / mp));
    for (int y = 0; y < w; y++) for (int x = 0; x < w; x++) {
        const float mx = b * size + (x + .5f) * mp, my = a * size + (y + .5f) * mp;
        float d = at(m.sh, N, mx / C - .5f, my / C - .5f);
        d *= 1 - std::clamp(wet[size_t(y) * w + x] * 1.6f - .3f, 0.f, 1.f);
        d *= 1 - .55f * std::min(1.f, at(m.road, RN, mx / 5 - .5f, my / 5 - .5f));
        if (std::fabs(d) < .004f) continue;
        changed = true;
        const float g = d < 0 ? std::max(.42f, 1 + d) : 1 + std::min(1.f, 2.1f * d);
        uint8_t* p = &t[(size_t(y) * w + x) * 4];
        for (int k = 0; k < 3; k++) { float o = p[k] * g; if (o > 200) o = 200 + (o - 200) * .5f; p[k] = uint8_t(std::clamp(o, 0.f, 255.f)); }
    }
}

// Um tile: nível 1 (1024, do jogo) ou 3 (2048, o nítido). Sem sombra nenhuma, sai igual à entrada.
inline bool tile(const Malha& m, int level, int a, int b, const std::vector<uint8_t>& file, std::vector<uint8_t>& out) {
    out.clear();
    const size_t want = level == 1 ? 1048663 : 4194391;
    std::vector<uint8_t> src;
    if (file.size() != want || !decode_tile(file, src)) return false;
    const int w = level == 1 ? 1024 : 2048;
    if (kW != w) return false;
    bool ch = false;
    apply(m, src, w, a, b, level == 1 ? 10000 : 2500, ch);
    out = ch ? encode_tile(file, src) : file;
    return out.size() == file.size();
}

}  // namespace relevo
