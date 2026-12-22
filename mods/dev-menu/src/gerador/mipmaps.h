// mipmaps.h - acrescenta mipmaps aos tiles do mapa (.swatchbin BC7) para tirar a cintilação do minimapa (1.25.0).
// Antes ficava em tools/mipmaps.cpp; agora é compartilhado pelo Dev Menu e pelas ferramentas. Mesmo resultado byte a byte.
//
// Os tiles do mapa do jogo e os do mod (nítido e relevo) têm um nível só. No minimapa o tile de 2048 px aparece menor
// que o tamanho real (mais ainda quando a câmera sobe com a velocidade); sem mipmaps a placa de vídeo pula texels e o
// desenho cintila ao andar e girar. Com os níveis menores ela usa o tamanho certo para cada distância.
// Layout (conferido em cars\ALF_4C_14.zip Textures/gauges/RadiosityDigital.swatchbin, 2048 px, 12 níveis, mesmo formato
// 2d01 dos tiles): níveis do maior para o menor, um atrás do outro, cada um cortado em micro tiles de 8x8 blocos (ordem
// de Morton dentro), e os níveis com menos de 8x8 blocos ocupam um micro tile inteiro (1024 bytes). Cabeçalho: tamanhos
// em +0x0C (arquivo), +0x24 e +0x28 (dados) e quantidade de níveis em +0x50 e +0x51; o resto não muda.
#pragma once
#include "bc7.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace mip {
using namespace bc7;

inline int level_side(int w, int k) { return std::max(1, w >> k); }
inline int level_blocks(int w, int k) { return std::max(1, level_side(w, k) / 4); }
inline int padded_blocks(int w, int k) { return std::max(8, (level_blocks(w, k) + 7) & ~7); }
inline size_t level_bytes(int w, int k) { const size_t p = size_t(padded_blocks(w, k)); return p * p * 16; }
inline size_t level_offset(int w, int k) { size_t o = 0; for (int i = 0; i < k; ++i) o += level_bytes(w, i); return o; }
inline int mip_count(int w) { int n = 1; while ((w >> (n - 1)) > 1) ++n; return n; }
inline int index_in(int pbw, int bx, int by) {
    const int lx = bx & 7, ly = by & 7;
    const int m = (lx & 1) | ((ly & 1) << 1) | (((lx >> 1) & 1) << 2) | (((ly >> 1) & 1) << 3) | (((lx >> 2) & 1) << 4) | (((ly >> 2) & 1) << 5);
    return ((by >> 3) * (pbw >> 3) + (bx >> 3)) * 64 + m;
}
inline uint32_t rd32(const std::vector<uint8_t>& d, size_t o) { uint32_t v; std::memcpy(&v, &d[o], 4); return v; }
inline void wr32(std::vector<uint8_t>& d, size_t o, uint32_t v) { std::memcpy(&d[o], &v, 4); }
inline int width_of(const std::vector<uint8_t>& d) { return d.size() > 0x48 ? d[0x44] | (d[0x45] << 8) : 0; }

// Decodifica um nível (lado em px >= 4) para RGBA.
inline std::vector<uint8_t> decode_level(const std::vector<uint8_t>& file, int w, int k) {
    const int bw = level_blocks(w, k), pbw = padded_blocks(w, k);
    std::vector<uint8_t> rgba(size_t(bw * 4) * (bw * 4) * 4, 0);
    const size_t base = kHdr + level_offset(w, k);
    for (int by = 0; by < bw; ++by)
        for (int bx = 0; bx < bw; ++bx) {
            uint8_t px[16][4];
            bc7_decode(&file[base + size_t(index_in(pbw, bx, by)) * 16], px);
            for (int i = 0; i < 16; ++i) std::memcpy(&rgba[(size_t(by * 4 + i / 4) * (bw * 4) + bx * 4 + i % 4) * 4], px[i], 4);
        }
    return rgba;
}

// Reduz à metade em luz linear (gama 2,2), média de 2x2.
inline const float* lin() {
    static float t[256];
    static bool pronto = [] { for (int i = 0; i < 256; ++i) t[i] = std::pow(i / 255.0f, 2.2f); return true; }();
    (void)pronto;
    return t;
}
inline std::vector<float> to_linear(const std::vector<uint8_t>& rgba) {
    const float* l = lin();
    std::vector<float> f(rgba.size());
    for (size_t i = 0; i < rgba.size(); ++i) f[i] = (i % 4 == 3) ? rgba[i] / 255.0f : l[rgba[i]];
    return f;
}
inline std::vector<float> half(const std::vector<float>& f, int s) {
    const int h = std::max(1, s / 2);
    std::vector<float> o(size_t(h) * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < h; ++x)
            for (int c = 0; c < 4; ++c) {
                float a = 0;
                for (int dy = 0; dy < 2; ++dy)
                    for (int dx = 0; dx < 2; ++dx) a += f[(size_t(std::min(s - 1, 2 * y + dy)) * s + std::min(s - 1, 2 * x + dx)) * 4 + c];
                o[(size_t(y) * h + x) * 4 + c] = a / 4;
            }
    return o;
}
inline uint8_t to8(float v, bool alpha) {
    const float g = alpha ? v : std::pow(std::clamp(v, 0.0f, 1.0f), 1 / 2.2f);
    return uint8_t(std::lround(std::clamp(g, 0.0f, 1.0f) * 255));
}
// Codifica um nível (lado s px) no layout do jogo. Lados menores que 4 px viram um bloco com a cor repetida.
inline void encode_level(const std::vector<float>& f, int s, std::vector<uint8_t>& out, size_t base, int w, int k) {
    const int bw = level_blocks(w, k), pbw = padded_blocks(w, k);
    for (int by = 0; by < bw; ++by)
        for (int bx = 0; bx < bw && !cancelado(); ++bx) {
            uint8_t px[16][4];
            for (int i = 0; i < 16; ++i) {
                const int x = std::min(s - 1, bx * 4 + i % 4), y = std::min(s - 1, by * 4 + i / 4);
                for (int c = 0; c < 4; ++c) px[i][c] = to8(f[(size_t(y) * s + x) * 4 + c], c == 3);
            }
            bc7_encode(px, &out[base + size_t(index_in(pbw, bx, by)) * 16]);
        }
}

// Tile de um nível -> mesmo tile com todos os níveis. O nível 0 e o cabeçalho ficam iguais (menos tamanhos e níveis).
inline bool gera(const std::vector<uint8_t>& f, std::vector<uint8_t>& o, std::string* msg) {
    o.clear();
    if (f.size() < size_t(kHdr) || std::memcmp(f.data(), "burG", 4) != 0) { *msg = "não é swatchbin"; return false; }
    const int w = width_of(f);
    if (!(w == 1024 || w == 2048) || f[0x50] != 1 || f[0x51] != 1 || f.size() != kHdr + level_bytes(w, 0)) { *msg = "não é um tile de um nível"; return false; }
    const int n = mip_count(w);
    o.assign(kHdr + level_offset(w, n), 0);
    std::memcpy(o.data(), f.data(), f.size());   // cabeçalho e nível 0, byte a byte
    std::vector<uint8_t> top(size_t(w) * w * 4);
    {
        const int bw = w / 4;
        for (int by = 0; by < bw; ++by)
            for (int bx = 0; bx < bw; ++bx) {
                uint8_t px[16][4];
                bc7_decode(&f[kHdr + size_t(index_in(bw, bx, by)) * 16], px);
                for (int i = 0; i < 16; ++i) std::memcpy(&top[(size_t(by * 4 + i / 4) * w + bx * 4 + i % 4) * 4], px[i], 4);
            }
    }
    std::vector<float> cur = to_linear(top);
    for (int k = 1, s = w; k < n; ++k) {
        cur = half(cur, s);
        s = std::max(1, s / 2);
        encode_level(cur, s, o, kHdr + level_offset(w, k), w, k);
    }
    const uint32_t data = uint32_t(level_offset(w, n));
    wr32(o, 0x0C, uint32_t(o.size()));
    wr32(o, 0x24, data);
    wr32(o, 0x28, data);
    o[0x50] = o[0x51] = uint8_t(n);
    for (int i = 0; i < kHdr; ++i)
        if (o[i] != f[i] && !(i >= 0x0C && i < 0x10) && !(i >= 0x24 && i < 0x2C) && i != 0x50 && i != 0x51) { *msg = "cabeçalho"; return false; }
    if (std::memcmp(o.data() + kHdr, f.data() + kHdr, f.size() - kHdr) != 0) { *msg = "nível 0 mudou"; return false; }
    *msg = std::to_string(w) + " px, " + std::to_string(n) + " níveis, " + std::to_string(o.size()) + " bytes";
    return true;
}

}  // namespace mip
