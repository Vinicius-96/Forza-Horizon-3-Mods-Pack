// bc7.h - codec BC7 e tiles .swatchbin do FH3 (Xbox One 1D tiled), nitidez e ampliação 2x.
// Antes ficava em tools/nitidez.cpp; agora é compartilhado pelo Dev Menu (que gera os tiles a partir do jogo de quem
// instalou) e pelas ferramentas em tools/. O resultado é o mesmo byte a byte.
//
// Formato (NitroSystem II, scripts/icontools/swatch.py, conferido com os ícones do FH3): cabeçalho de 87 bytes, blocos
// BC7 de 16 bytes, sem mipmaps, superfície cortada em micro tiles de 8x8 blocos guardados linha a linha; dentro do tile
// o bloco segue a ordem de Morton x0 y0 x1 y1 x2 y2.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace bc7 {

// Cancelamento (o Dev Menu para a geração quando o jogo descarrega o mod): a codificação confere a cada linha de blocos e
// sai cedo; o resultado de um trabalho cancelado é descartado por quem chamou. Sem cancelamento o resultado não muda.
inline std::atomic<bool>* g_cancelar = nullptr;
inline bool cancelado() { return g_cancelar && g_cancelar->load(std::memory_order_relaxed); }

// ------------------------------------------------------------------------------------------------ BC7: tabelas
const uint16_t kPart2[64] = {
    0xCCCC, 0x8888, 0xEEEE, 0xECC8, 0xC880, 0xFEEC, 0xFEC8, 0xEC80, 0xC800, 0xFFEC, 0xFE80, 0xE800, 0xFFE8, 0xFF00, 0xFFF0, 0xF000,
    0xF710, 0x008E, 0x7100, 0x08CE, 0x008C, 0x7310, 0x3100, 0x8CCE, 0x088C, 0x3110, 0x6666, 0x366C, 0x17E8, 0x0FF0, 0x718E, 0x399C,
    0xAAAA, 0xF0F0, 0x5A5A, 0x33CC, 0x3C3C, 0x55AA, 0x9696, 0xA55A, 0x73CE, 0x13C8, 0x324C, 0x3BDC, 0x6996, 0xC33C, 0x9966, 0x0660,
    0x0272, 0x04E4, 0x4E40, 0x2720, 0xC936, 0x936C, 0x39C6, 0x639C, 0x9336, 0x9CC6, 0x817E, 0xE718, 0xCCF0, 0x0FCC, 0x7744, 0xEE22};
const uint8_t kPart3[64][16] = {
    {0,0,1,1,0,0,1,1,0,2,2,1,2,2,2,2}, {0,0,0,1,0,0,1,1,2,2,1,1,2,2,2,1}, {0,0,0,0,2,0,0,1,2,2,1,1,2,2,1,1}, {0,2,2,2,0,0,2,2,0,0,1,1,0,1,1,1},
    {0,0,0,0,0,0,0,0,1,1,2,2,1,1,2,2}, {0,0,1,1,0,0,1,1,0,0,2,2,0,0,2,2}, {0,0,2,2,0,0,2,2,1,1,1,1,1,1,1,1}, {0,0,1,1,0,0,1,1,2,2,1,1,2,2,1,1},
    {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2}, {0,0,0,0,1,1,1,1,1,1,1,1,2,2,2,2}, {0,0,0,0,1,1,1,1,2,2,2,2,2,2,2,2}, {0,0,1,2,0,0,1,2,0,0,1,2,0,0,1,2},
    {0,1,1,2,0,1,1,2,0,1,1,2,0,1,1,2}, {0,1,2,2,0,1,2,2,0,1,2,2,0,1,2,2}, {0,0,1,1,0,1,1,2,1,1,2,2,1,2,2,2}, {0,0,1,1,2,0,0,1,2,2,0,0,2,2,2,0},
    {0,0,0,1,0,0,1,1,0,1,1,2,1,1,2,2}, {0,1,1,1,0,0,1,1,2,0,0,1,2,2,0,0}, {0,0,0,0,1,1,2,2,1,1,2,2,1,1,2,2}, {0,0,2,2,0,0,2,2,0,0,2,2,1,1,1,1},
    {0,1,1,1,0,1,1,1,0,2,2,2,0,2,2,2}, {0,0,0,1,0,0,0,1,2,2,2,1,2,2,2,1}, {0,0,0,0,0,0,1,1,0,1,2,2,0,1,2,2}, {0,0,0,0,1,1,0,0,2,2,1,0,2,2,1,0},
    {0,1,2,2,0,1,2,2,0,0,1,1,0,0,0,0}, {0,0,1,2,0,0,1,2,1,1,2,2,2,2,2,2}, {0,1,1,0,1,2,2,1,1,2,2,1,0,1,1,0}, {0,0,0,0,0,1,1,0,1,2,2,1,1,2,2,1},
    {0,0,2,2,1,1,0,2,1,1,0,2,0,0,2,2}, {0,1,1,0,0,1,1,0,2,0,0,2,2,2,2,2}, {0,0,1,1,0,1,2,2,0,1,2,2,0,0,1,1}, {0,0,0,0,2,0,0,0,2,2,1,1,2,2,2,1},
    {0,0,0,0,0,0,0,2,1,1,2,2,1,2,2,2}, {0,2,2,2,0,0,2,2,0,0,1,2,0,0,1,1}, {0,0,1,1,0,0,1,2,0,0,2,2,0,2,2,2}, {0,1,2,0,0,1,2,0,0,1,2,0,0,1,2,0},
    {0,0,0,0,1,1,1,1,2,2,2,2,0,0,0,0}, {0,1,2,0,1,2,0,1,2,0,1,2,0,1,2,0}, {0,1,2,0,2,0,1,2,1,2,0,1,0,1,2,0}, {0,0,1,1,2,2,0,0,1,1,2,2,0,0,1,1},
    {0,0,1,1,1,1,2,2,2,2,0,0,0,0,1,1}, {0,1,0,1,0,1,0,1,2,2,2,2,2,2,2,2}, {0,0,0,0,0,0,0,0,2,1,2,1,2,1,2,1}, {0,0,2,2,1,1,2,2,0,0,2,2,1,1,2,2},
    {0,0,2,2,0,0,1,1,0,0,2,2,0,0,1,1}, {0,2,2,0,1,2,2,1,0,2,2,0,1,2,2,1}, {0,1,0,1,2,2,2,2,2,2,2,2,0,1,0,1}, {0,0,0,0,2,1,2,1,2,1,2,1,2,1,2,1},
    {0,1,0,1,0,1,0,1,0,1,0,1,2,2,2,2}, {0,2,2,2,0,1,1,1,0,2,2,2,0,1,1,1}, {0,0,0,2,1,1,1,2,0,0,0,2,1,1,1,2}, {0,0,0,0,2,1,1,2,2,1,1,2,2,1,1,2},
    {0,2,2,2,0,1,1,1,0,1,1,1,0,2,2,2}, {0,0,0,2,1,1,1,2,1,1,1,2,0,0,0,2}, {0,1,1,0,0,1,1,0,0,1,1,0,2,2,2,2}, {0,0,0,0,0,0,0,0,2,1,1,2,2,1,1,2},
    {0,1,1,0,0,1,1,0,2,2,2,2,2,2,2,2}, {0,0,2,2,0,0,1,1,0,0,1,1,0,0,2,2}, {0,0,2,2,1,1,2,2,1,1,2,2,0,0,2,2}, {0,0,0,0,0,0,0,0,0,0,0,0,2,1,1,2},
    {0,0,0,2,0,0,0,1,0,0,0,2,0,0,0,1}, {0,2,2,2,1,2,2,2,0,2,2,2,1,2,2,2}, {0,1,0,1,2,2,2,2,2,2,2,2,2,2,2,2}, {0,1,1,1,2,0,1,1,2,2,0,1,2,2,2,0}};
const uint8_t kAnchor2[64] = {15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15, 2, 8, 2, 2, 8, 8,15, 2, 8, 2, 2, 8, 8, 2, 2,
                              15,15, 6, 8, 2, 8,15,15, 2, 8, 2, 2, 2,15,15, 6, 6, 2, 6, 8,15,15, 2, 2,15,15,15,15,15, 2, 2,15};
const uint8_t kAnchor3a[64] = { 3, 3,15,15, 8, 3,15,15, 8, 8, 6, 6, 6, 5, 3, 3, 3, 3, 8,15, 3, 3, 6,10, 5, 8, 8, 6, 8, 5,15,15,
                                8,15, 3, 5, 6,10, 8,15,15, 3,15, 5,15,15,15,15, 3,15, 5, 5, 5, 8, 5,10, 5,10, 8,13,15,12, 3, 3};
const uint8_t kAnchor3b[64] = {15, 8, 8, 3,15,15, 3, 8,15,15,15,15,15,15,15, 8,15, 8,15, 3,15, 8,15, 8, 3,15, 6,10,15,15,10, 8,
                               15, 3,15,10,10, 8, 9,10, 6,15, 8,15, 3, 6, 6, 8,15, 3,15,15,15,15,15,15,15,15,15,15, 3,15,15, 8};
const int kW2[4]  = {0, 21, 43, 64};
const int kW3[8]  = {0, 9, 18, 27, 37, 46, 55, 64};
const int kW4[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
const int* weights(int bits) { return bits == 2 ? kW2 : bits == 3 ? kW3 : kW4; }

struct ModeInfo { int ns, pb, rb, isb, cb, ab, epb, spb, ib, ib2; };
const ModeInfo kModes[8] = {{3, 4, 0, 0, 4, 0, 1, 0, 3, 0}, {2, 6, 0, 0, 6, 0, 0, 1, 3, 0}, {3, 6, 0, 0, 5, 0, 0, 0, 2, 0},
                            {2, 6, 0, 0, 7, 0, 1, 0, 2, 0}, {1, 0, 2, 1, 5, 6, 0, 0, 2, 3}, {1, 0, 2, 0, 7, 8, 0, 0, 2, 2},
                            {1, 0, 0, 0, 7, 7, 1, 0, 4, 0}, {2, 6, 0, 0, 5, 5, 1, 0, 2, 0}};

struct BitReader {
    const uint8_t* b; int pos = 0;
    int get(int n) { int v = 0; for (int i = 0; i < n; ++i, ++pos) v |= ((b[pos >> 3] >> (pos & 7)) & 1) << i; return v; }
};
struct BitWriter {
    uint8_t* b; int pos = 0;
    void put(int v, int n) { for (int i = 0; i < n; ++i, ++pos) if ((v >> i) & 1) b[pos >> 3] |= uint8_t(1 << (pos & 7)); }
};

int subset_of(int ns, int part, int px) {
    if (ns == 1) return 0;
    if (ns == 2) return (kPart2[part] >> px) & 1;
    return kPart3[part][px];
}
bool is_anchor(int ns, int part, int subset_px, int px) {
    (void)subset_px;
    if (px == 0) return true;
    if (ns == 2) return px == kAnchor2[part];
    if (ns == 3) return px == kAnchor3a[part] || px == kAnchor3b[part];
    return false;
}
int unq(int v, int bits) { v <<= (8 - bits); return v | (v >> bits); }

// Decodifica um bloco BC7 em 16 pixels RGBA. Devolve o modo (8 = bloco inválido).
int bc7_decode(const uint8_t* blk, uint8_t out[16][4]) {
    BitReader r{blk};
    int mode = 0;
    while (mode < 8 && !r.get(1)) ++mode;
    if (mode == 8) { std::memset(out, 0, 64); return 8; }
    const ModeInfo& m = kModes[mode];
    const int part = r.get(m.pb), rot = r.get(m.rb), isb = r.get(m.isb);
    int ep[3][2][4] = {};   // [subset][endpoint][canal]
    for (int c = 0; c < 3; ++c)
        for (int s = 0; s < m.ns; ++s)
            for (int e = 0; e < 2; ++e) ep[s][e][c] = r.get(m.cb);
    if (m.ab)
        for (int s = 0; s < m.ns; ++s)
            for (int e = 0; e < 2; ++e) ep[s][e][3] = r.get(m.ab);
    int cbits = m.cb, abits = m.ab;
    if (m.epb) {
        for (int s = 0; s < m.ns; ++s)
            for (int e = 0; e < 2; ++e) {
                const int p = r.get(1);
                for (int c = 0; c < 4; ++c) ep[s][e][c] = (ep[s][e][c] << 1) | p;
            }
        ++cbits; if (abits) ++abits;
    } else if (m.spb) {
        for (int s = 0; s < m.ns; ++s) {
            const int p = r.get(1);
            for (int e = 0; e < 2; ++e)
                for (int c = 0; c < 4; ++c) ep[s][e][c] = (ep[s][e][c] << 1) | p;
        }
        ++cbits; if (abits) ++abits;
    }
    for (int s = 0; s < m.ns; ++s)
        for (int e = 0; e < 2; ++e) {
            for (int c = 0; c < 3; ++c) ep[s][e][c] = unq(ep[s][e][c], cbits);
            ep[s][e][3] = abits ? unq(ep[s][e][3], abits) : 255;
        }
    int idx[16], idx2[16];
    for (int px = 0; px < 16; ++px) {
        const int s = subset_of(m.ns, part, px);
        idx[px] = r.get(m.ib - (is_anchor(m.ns, part, s, px) ? 1 : 0));
    }
    if (m.ib2)
        for (int px = 0; px < 16; ++px) idx2[px] = r.get(m.ib2 - (px == 0 ? 1 : 0));
    for (int px = 0; px < 16; ++px) {
        const int s = subset_of(m.ns, part, px);
        int ci, ai, cb2, ab2;
        if (!m.ib2) { ci = ai = idx[px]; cb2 = ab2 = m.ib; }
        else if (isb) { ci = idx2[px]; cb2 = m.ib2; ai = idx[px]; ab2 = m.ib; }
        else { ci = idx[px]; cb2 = m.ib; ai = idx2[px]; ab2 = m.ib2; }
        const int* wc = weights(cb2);
        const int* wa = weights(ab2);
        int v[4];
        for (int c = 0; c < 3; ++c) v[c] = ((64 - wc[ci]) * ep[s][0][c] + wc[ci] * ep[s][1][c] + 32) >> 6;
        v[3] = ((64 - wa[ai]) * ep[s][0][3] + wa[ai] * ep[s][1][3] + 32) >> 6;
        if (rot) std::swap(v[3], v[rot - 1]);
        for (int c = 0; c < 4; ++c) out[px][c] = uint8_t(v[c]);
    }
    return mode;
}

// ------------------------------------------------------------------------------------------------ BC7: codificador
// Modo 6 (RGBA numa reta, extremos de 7 bits + p-bit, índices de 4 bits): eixo principal, depois mínimos quadrados e
// busca dos p-bits. Também tenta o modo 1 (2 subconjuntos, 6 bits + p-bit compartilhado, 3 bits) nas partições mais
// promissoras e fica com o de menor erro.
struct Vec4 { float v[4]; };

float block_error(const uint8_t a[16][4], const uint8_t b[16][4]) {
    float e = 0;
    for (int i = 0; i < 16; ++i)
        for (int c = 0; c < 4; ++c) { const float d = float(a[i][c]) - float(b[i][c]); e += d * d; }
    return e;
}

void principal_axis(const float px[][4], int n, int nc, float mean[4], float axis[4], float& tmin, float& tmax) {
    for (int c = 0; c < 4; ++c) { mean[c] = 0; axis[c] = 0; }
    for (int i = 0; i < n; ++i) for (int c = 0; c < nc; ++c) mean[c] += px[i][c];
    for (int c = 0; c < nc; ++c) mean[c] /= float(n);
    float cov[4][4] = {};
    for (int i = 0; i < n; ++i)
        for (int a = 0; a < nc; ++a)
            for (int b = 0; b < nc; ++b) cov[a][b] += (px[i][a] - mean[a]) * (px[i][b] - mean[b]);
    float v[4] = {1, 1, 1, 1};
    for (int it = 0; it < 8; ++it) {
        float w[4] = {};
        for (int a = 0; a < nc; ++a) for (int b = 0; b < nc; ++b) w[a] += cov[a][b] * v[b];
        float l = 0; for (int a = 0; a < nc; ++a) l += w[a] * w[a];
        l = std::sqrt(l);
        if (l < 1e-6f) { for (int a = 0; a < nc; ++a) v[a] = 1.0f / std::sqrt(float(nc)); break; }
        for (int a = 0; a < nc; ++a) v[a] = w[a] / l;
    }
    tmin = 1e30f; tmax = -1e30f;
    for (int i = 0; i < n; ++i) {
        float t = 0; for (int c = 0; c < nc; ++c) t += (px[i][c] - mean[c]) * v[c];
        tmin = std::fmin(tmin, t); tmax = std::fmax(tmax, t);
    }
    for (int c = 0; c < nc; ++c) axis[c] = v[c];
}

// Quantiza um extremo (0..255) para `bits` bits + p-bit fixo e devolve o valor reconstruído em 8 bits.
int quant_with_p(float x, int bits, int p, int* q) {
    const int maxq = (1 << bits) - 1;
    // valor de 8 bits = unq((q<<1)|p, bits+1)
    int best = 0; float bd = 1e30f;
    int guess = int(std::lround((x / 255.0f) * maxq));
    for (int g = guess - 2; g <= guess + 2; ++g) {
        if (g < 0 || g > maxq) continue;
        const float d = std::fabs(float(unq((g << 1) | p, bits + 1)) - x);
        if (d < bd) { bd = d; best = g; }
    }
    *q = best;
    return unq((best << 1) | p, bits + 1);
}

// Ajusta os extremos de uma reta (nc canais) a n pixels com índices de `ib` bits. Devolve erro; preenche e0q/e1q
// (quantizados, sem p-bit), p0/p1 e idx. shared_p: um p-bit para os dois extremos.
float fit_line(const float px[][4], int n, int nc, int cbits, int ib, bool shared_p, int e0q[4], int e1q[4], int& p0, int& p1,
               int idx[16]) {
    float mean[4], axis[4], tmin, tmax;
    principal_axis(px, n, nc, mean, axis, tmin, tmax);
    float lo[4], hi[4];
    for (int c = 0; c < 4; ++c) { lo[c] = mean[c] + axis[c] * tmin; hi[c] = mean[c] + axis[c] * tmax; }
    const int* W = weights(ib);
    const int L = 1 << ib;
    float best_err = 1e30f;
    int bq0[4] = {}, bq1[4] = {}, bp0 = 0, bp1 = 0, bidx[16] = {};
    for (int iter = 0; iter < 3; ++iter) {
        for (int pp = 0; pp < (shared_p ? 2 : 4); ++pp) {
            const int pa = shared_p ? pp : (pp & 1), pb = shared_p ? pp : (pp >> 1);
            int q0[4] = {}, q1[4] = {}; float r0[4] = {}, r1[4] = {};
            for (int c = 0; c < nc; ++c) {
                r0[c] = float(quant_with_p(std::fmin(255.f, std::fmax(0.f, lo[c])), cbits, pa, &q0[c]));
                r1[c] = float(quant_with_p(std::fmin(255.f, std::fmax(0.f, hi[c])), cbits, pb, &q1[c]));
            }
            float pal[16][4];
            for (int k = 0; k < L; ++k)
                for (int c = 0; c < nc; ++c) pal[k][c] = float(((64 - W[k]) * int(r0[c]) + W[k] * int(r1[c]) + 32) >> 6);
            float err = 0; int id[16];
            for (int i = 0; i < n; ++i) {
                float bd = 1e30f; int bk = 0;
                for (int k = 0; k < L; ++k) {
                    float d = 0; for (int c = 0; c < nc; ++c) { const float t = px[i][c] - pal[k][c]; d += t * t; }
                    if (d < bd) { bd = d; bk = k; }
                }
                id[i] = bk; err += bd;
            }
            if (err < best_err) {
                best_err = err; bp0 = pa; bp1 = pb;
                for (int c = 0; c < 4; ++c) { bq0[c] = q0[c]; bq1[c] = q1[c]; }
                for (int i = 0; i < n; ++i) bidx[i] = id[i];
            }
        }
        // mínimos quadrados com os índices atuais
        float a = 0, b = 0, d = 0, x0[4] = {}, x1[4] = {};
        for (int i = 0; i < n; ++i) {
            const float w = W[bidx[i]] / 64.0f, u = 1 - w;
            a += u * u; b += u * w; d += w * w;
            for (int c = 0; c < nc; ++c) { x0[c] += u * px[i][c]; x1[c] += w * px[i][c]; }
        }
        const float det = a * d - b * b;
        if (std::fabs(det) < 1e-6f) break;
        for (int c = 0; c < nc; ++c) {
            lo[c] = (d * x0[c] - b * x1[c]) / det;
            hi[c] = (a * x1[c] - b * x0[c]) / det;
        }
    }
    for (int c = 0; c < 4; ++c) { e0q[c] = bq0[c]; e1q[c] = bq1[c]; }
    p0 = bp0; p1 = bp1;
    for (int i = 0; i < n; ++i) idx[i] = bidx[i];
    return best_err;
}

// Troca extremos para que o índice do pixel âncora tenha o bit de cima 0.
void fix_anchor(int ib, int nc, int e0[4], int e1[4], int& p0, int& p1, int* idx, const int* members, int nm, int anchor_px) {
    const int L = 1 << ib;
    int ai = -1;
    for (int k = 0; k < nm; ++k) if (members[k] == anchor_px) ai = idx[k];
    if (ai < L / 2) return;
    for (int c = 0; c < nc; ++c) std::swap(e0[c], e1[c]);
    std::swap(p0, p1);
    for (int k = 0; k < nm; ++k) idx[k] = L - 1 - idx[k];
}

float encode_mode6(const uint8_t in[16][4], uint8_t out[16]) {
    float px[16][4];
    for (int i = 0; i < 16; ++i) for (int c = 0; c < 4; ++c) px[i][c] = in[i][c];
    int e0[4], e1[4], p0, p1, idx[16];
    fit_line(px, 16, 4, 7, 4, false, e0, e1, p0, p1, idx);
    int members[16]; for (int i = 0; i < 16; ++i) members[i] = i;
    fix_anchor(4, 4, e0, e1, p0, p1, idx, members, 16, 0);
    std::memset(out, 0, 16);
    BitWriter w{out};
    w.put(1 << 6, 7);
    for (int c = 0; c < 4; ++c) { w.put(e0[c], 7); w.put(e1[c], 7); }
    w.put(p0, 1); w.put(p1, 1);
    for (int i = 0; i < 16; ++i) w.put(idx[i], i == 0 ? 3 : 4);
    uint8_t dec[16][4]; bc7_decode(out, dec);
    return block_error(in, dec);
}

float encode_mode1(const uint8_t in[16][4], int part, uint8_t out[16]) {
    int mem[2][16], nm[2] = {0, 0};
    for (int i = 0; i < 16; ++i) { const int s = (kPart2[part] >> i) & 1; mem[s][nm[s]++] = i; }
    if (!nm[0] || !nm[1]) return 1e30f;
    int e[2][2][4] = {}, p[2] = {}, id[2][16] = {};
    for (int s = 0; s < 2; ++s) {
        float px[16][4];
        for (int k = 0; k < nm[s]; ++k) for (int c = 0; c < 4; ++c) px[k][c] = in[mem[s][k]][c];
        int pa, pb;
        fit_line(px, nm[s], 3, 6, 3, true, e[s][0], e[s][1], pa, pb, id[s]);
        p[s] = pa;
        int dummy = pa;
        fix_anchor(3, 3, e[s][0], e[s][1], p[s], dummy, id[s], mem[s], nm[s], s == 0 ? 0 : kAnchor2[part]);
    }
    std::memset(out, 0, 16);
    BitWriter w{out};
    w.put(1 << 1, 2);
    w.put(part, 6);
    for (int c = 0; c < 3; ++c) for (int s = 0; s < 2; ++s) { w.put(e[s][0][c], 6); w.put(e[s][1][c], 6); }
    w.put(p[0], 1); w.put(p[1], 1);
    int full[16];
    for (int s = 0; s < 2; ++s) for (int k = 0; k < nm[s]; ++k) full[mem[s][k]] = id[s][k];
    for (int i = 0; i < 16; ++i) w.put(full[i], 3 - ((i == 0 || i == kAnchor2[part]) ? 1 : 0));
    uint8_t dec[16][4]; bc7_decode(out, dec);
    for (int i = 0; i < 16; ++i) if (in[i][3] != 255) return 1e30f;   // modo 1 não tem alfa
    return block_error(in, dec);
}

void bc7_encode(const uint8_t in[16][4], uint8_t out[16]) {
    uint8_t best[16];
    float be = encode_mode6(in, best);
    if (be > 8.0f) {
        // as 64 partições de 2 subconjuntos: escolhe pelas que melhor separam as cores (erro de cada metade numa reta)
        for (int part = 0; part < 64; ++part) {
            uint8_t cand[16];
            const float e = encode_mode1(in, part, cand);
            if (e < be) { be = e; std::memcpy(best, cand, 16); }
        }
    }
    std::memcpy(out, best, 16);
}

// ------------------------------------------------------------------------------------------------ swatchbin
constexpr int kHdr = 87;
// tamanho do tile atual (1024 ou 2048), definido por load_tile/set_size; por thread: várias threads trabalham com tamanhos diferentes
thread_local int kW = 1024, kBW = 256;
void set_size(int w) { kW = w; kBW = w / 4; }

int block_index(int bx, int by) {
    const int lx = bx & 7, ly = by & 7;
    const int m = (lx & 1) | ((ly & 1) << 1) | (((lx >> 1) & 1) << 2) | (((ly >> 1) & 1) << 3) | (((lx >> 2) & 1) << 4) | (((ly >> 2) & 1) << 5);
    return ((by >> 3) * (kBW >> 3) + (bx >> 3)) * 64 + m;
}

bool read_file(const char* p, std::vector<uint8_t>& d) {
    FILE* f = std::fopen(p, "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END); const long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    d.resize(size_t(n));
    const bool ok = std::fread(d.data(), 1, d.size(), f) == d.size();
    std::fclose(f);
    return ok;
}
bool write_file(const char* p, const void* d, size_t n) {
    FILE* f = std::fopen(p, "wb");
    if (!f) return false;
    const bool ok = std::fwrite(d, 1, n, f) == n;
    std::fclose(f);
    return ok;
}

// Decodifica um tile já na memória (1024 ou 2048, um nível); define o tamanho da thread.
bool decode_tile(const std::vector<uint8_t>& file, std::vector<uint8_t>& rgba, int* modes = nullptr) {
    if (file.size() == size_t(kHdr + 256 * 256 * 16)) set_size(1024);
    else if (file.size() == size_t(kHdr + 512 * 512 * 16)) set_size(2048);
    else set_size(0);
    if (!kW || std::memcmp(file.data(), "burG", 4) != 0) return false;
    rgba.assign(size_t(kW) * kW * 4, 0);
    for (int by = 0; by < kBW; ++by)
        for (int bx = 0; bx < kBW; ++bx) {
            uint8_t px[16][4];
            const int mode = bc7_decode(&file[kHdr + size_t(block_index(bx, by)) * 16], px);
            if (modes) ++modes[mode];
            for (int i = 0; i < 16; ++i) std::memcpy(&rgba[(size_t(by * 4 + i / 4) * kW + bx * 4 + i % 4) * 4], px[i], 4);
        }
    return true;
}
bool load_tile(const char* p, std::vector<uint8_t>& file, std::vector<uint8_t>& rgba, int* modes = nullptr) {
    if (!read_file(p, file)) { std::fprintf(stderr, "%s: não abriu\n", p); return false; }
    if (!decode_tile(file, rgba, modes)) {
        std::fprintf(stderr, "%s: não é um tile 1024 ou 2048 BC7 (%zu bytes)\n", p, file.size());
        return false;
    }
    return true;
}

std::vector<uint8_t> encode_tile(const std::vector<uint8_t>& header, const std::vector<uint8_t>& rgba) {
    std::vector<uint8_t> out(header.begin(), header.begin() + kHdr);
    out.resize(kHdr + size_t(kBW) * kBW * 16);
    for (int by = 0; by < kBW; ++by) {
        if (cancelado()) return out;
        for (int bx = 0; bx < kBW; ++bx) {
            uint8_t px[16][4];
            for (int i = 0; i < 16; ++i) std::memcpy(px[i], &rgba[(size_t(by * 4 + i / 4) * kW + bx * 4 + i % 4) * 4], 4);
            bc7_encode(px, &out[kHdr + size_t(block_index(bx, by)) * 16]);
        }
    }
    return out;
}

// ------------------------------------------------------------------------------------------------ PNG (sem compressão)
uint32_t crc_table[256];
void crc_init() {
    for (uint32_t n = 0; n < 256; ++n) { uint32_t c = n; for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; crc_table[n] = c; }
}
uint32_t crc(const uint8_t* b, size_t n, uint32_t c = 0xFFFFFFFFu) { for (size_t i = 0; i < n; ++i) c = crc_table[(c ^ b[i]) & 0xFF] ^ (c >> 8); return c; }
void be32(std::vector<uint8_t>& v, uint32_t x) { v.push_back(uint8_t(x >> 24)); v.push_back(uint8_t(x >> 16)); v.push_back(uint8_t(x >> 8)); v.push_back(uint8_t(x)); }
void chunk(std::vector<uint8_t>& png, const char* type, const std::vector<uint8_t>& data) {
    be32(png, uint32_t(data.size()));
    std::vector<uint8_t> td(type, type + 4); td.insert(td.end(), data.begin(), data.end());
    png.insert(png.end(), td.begin(), td.end());
    be32(png, crc(td.data(), td.size()) ^ 0xFFFFFFFFu);
}
bool write_png_raw(const char* p, const std::vector<uint8_t>& rgba, int w, int h);
// NITIDEZ_CROP="x,y,w,h" grava só um pedaço (para conferir de perto).
bool write_png(const char* p, const std::vector<uint8_t>& rgba, int w, int h) {
    int cx = 0, cy = 0, cw = 0, ch = 0;
    const char* e = std::getenv("NITIDEZ_CROP");
    if (!e || std::sscanf(e, "%d,%d,%d,%d", &cx, &cy, &cw, &ch) != 4 || cw <= 0 || ch <= 0) return write_png_raw(p, rgba, w, h);
    std::vector<uint8_t> c(size_t(cw) * ch * 4);
    for (int y = 0; y < ch; ++y) std::memcpy(&c[size_t(y) * cw * 4], &rgba[(size_t(cy + y) * w + cx) * 4], size_t(cw) * 4);
    return write_png_raw(p, c, cw, ch);
}
bool write_png_raw(const char* p, const std::vector<uint8_t>& rgba, int w, int h) {
    crc_init();
    std::vector<uint8_t> raw;
    for (int y = 0; y < h; ++y) { raw.push_back(0); for (int x = 0; x < w; ++x) for (int c = 0; c < 3; ++c) raw.push_back(rgba[(size_t(y) * w + x) * 4 + c]); }
    std::vector<uint8_t> z = {0x78, 0x01};
    size_t pos = 0;
    uint32_t a = 1, b = 0;
    for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    while (pos < raw.size()) {
        const size_t n = std::min<size_t>(65535, raw.size() - pos);
        z.push_back(pos + n == raw.size() ? 1 : 0);
        z.push_back(uint8_t(n)); z.push_back(uint8_t(n >> 8)); z.push_back(uint8_t(~n)); z.push_back(uint8_t(~n >> 8));
        z.insert(z.end(), raw.begin() + long(pos), raw.begin() + long(pos + n));
        pos += n;
    }
    be32(z, (b << 16) | a);
    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    std::vector<uint8_t> ihdr; be32(ihdr, uint32_t(w)); be32(ihdr, uint32_t(h));
    ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
    chunk(png, "IHDR", ihdr); chunk(png, "IDAT", z); chunk(png, "IEND", {});
    return write_file(p, png.data(), png.size());
}

// ------------------------------------------------------------------------------------------------ nitidez
// Unsharp mask nos canais de cor (alfa fica igual): saída = entrada + força * (entrada - desfoque gaussiano(raio)).
void unsharp(std::vector<uint8_t>& rgba, float amount, float sigma) {
    const int rad = int(std::ceil(sigma * 3));
    std::vector<float> k(size_t(2 * rad + 1));
    float sum = 0;
    for (int i = -rad; i <= rad; ++i) { k[size_t(i + rad)] = std::exp(-0.5f * i * i / (sigma * sigma)); sum += k[size_t(i + rad)]; }
    for (float& v : k) v /= sum;
    std::vector<float> tmp(size_t(kW) * kW * 3), blur(size_t(kW) * kW * 3);
    for (int y = 0; y < kW; ++y)
        for (int x = 0; x < kW; ++x)
            for (int c = 0; c < 3; ++c) {
                float s = 0;
                for (int i = -rad; i <= rad; ++i) { const int xx = std::min(kW - 1, std::max(0, x + i)); s += k[size_t(i + rad)] * rgba[(size_t(y) * kW + xx) * 4 + c]; }
                tmp[(size_t(y) * kW + x) * 3 + c] = s;
            }
    for (int y = 0; y < kW; ++y)
        for (int x = 0; x < kW; ++x)
            for (int c = 0; c < 3; ++c) {
                float s = 0;
                for (int i = -rad; i <= rad; ++i) { const int yy = std::min(kW - 1, std::max(0, y + i)); s += k[size_t(i + rad)] * tmp[(size_t(yy) * kW + x) * 3 + c]; }
                blur[(size_t(y) * kW + x) * 3 + c] = s;
            }
    for (size_t p = 0; p < size_t(kW) * kW; ++p)
        for (int c = 0; c < 3; ++c) {
            const float v = rgba[p * 4 + c];
            const float o = v + amount * (v - blur[p * 3 + c]);
            rgba[p * 4 + c] = uint8_t(std::lround(std::fmin(255.f, std::fmax(0.f, o))));
        }
}

// Amplia 2x com Lanczos-3 separável (canais RGBA). Entrada w x w, saída 2w x 2w.
std::vector<uint8_t> upscale2x(const std::vector<uint8_t>& in, int w) {
    const int W2 = w * 2;
    auto lanczos = [](float x) {
        x = std::fabs(x);
        if (x < 1e-6f) return 1.0f;
        if (x >= 3.0f) return 0.0f;
        const float pi = 3.14159265f;
        return 3.0f * std::sin(pi * x) * std::sin(pi * x / 3.0f) / (pi * pi * x * x);
    };
    // pesos para as duas fases (pixel de saída 2i e 2i+1 ficam em i-0.25 e i+0.25 na entrada)
    float wt[2][6]; int off[2];
    for (int ph = 0; ph < 2; ++ph) {
        const float center = ph == 0 ? -0.25f : 0.25f;
        off[ph] = ph == 0 ? -3 : -2;
        float s = 0;
        for (int k = 0; k < 6; ++k) { wt[ph][k] = lanczos(float(off[ph] + k) - center); s += wt[ph][k]; }
        for (int k = 0; k < 6; ++k) wt[ph][k] /= s;
    }
    std::vector<float> tmp(size_t(W2) * w * 4);
    for (int y = 0; y < w; ++y)
        for (int X = 0; X < W2; ++X) {
            const int i = X >> 1, ph = X & 1;
            for (int c = 0; c < 4; ++c) {
                float s = 0;
                for (int k = 0; k < 6; ++k) { const int xx = std::min(w - 1, std::max(0, i + off[ph] + k)); s += wt[ph][k] * in[(size_t(y) * w + xx) * 4 + c]; }
                tmp[(size_t(y) * W2 + X) * 4 + c] = s;
            }
        }
    std::vector<uint8_t> out(size_t(W2) * W2 * 4);
    for (int Y = 0; Y < W2; ++Y) {
        const int i = Y >> 1, ph = Y & 1;
        for (int X = 0; X < W2; ++X)
            for (int c = 0; c < 4; ++c) {
                float s = 0;
                for (int k = 0; k < 6; ++k) { const int yy = std::min(w - 1, std::max(0, i + off[ph] + k)); s += wt[ph][k] * tmp[(size_t(yy) * W2 + X) * 4 + c]; }
                out[(size_t(Y) * W2 + X) * 4 + c] = uint8_t(std::lround(std::fmin(255.f, std::fmax(0.f, s))));
            }
    }
    return out;
}

double psnr(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    double e = 0;
    for (size_t i = 0; i < a.size(); ++i) if (i % 4 != 3) { const double d = double(a[i]) - double(b[i]); e += d * d; }
    e /= double(a.size()) * 0.75;
    return e <= 0 ? 99.0 : 10.0 * std::log10(255.0 * 255.0 / e);
}

// Ampliação do "Mapa nítido": tile 1024 do jogo -> 2048 (Lanczos-3), aguçado (0,8 / 1,6) e gravado com o cabeçalho de um
// tile 2048 do próprio jogo (o cabeçalho só muda tamanho e dimensões). Igual a "nitidez upscale ... 0.8 1.6".
bool upscale_tile(const std::vector<uint8_t>& tile1024, const std::vector<uint8_t>& model2048, std::vector<uint8_t>& out,
                  float amount = 0.8f, float sigma = 1.6f) {
    std::vector<uint8_t> rgba, mrgba;
    out.clear();
    if (!decode_tile(model2048, mrgba) || kW != 2048) return false;
    if (!decode_tile(tile1024, rgba) || kW != 1024) return false;
    std::vector<uint8_t> big = upscale2x(rgba, 1024);
    set_size(2048);
    unsharp(big, amount, sigma);
    out = encode_tile(model2048, big);
    return true;
}
}  // namespace bc7
