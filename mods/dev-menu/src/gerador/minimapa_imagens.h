// minimapa_imagens.h - imagens do "Minimapa inteiro" (Dev Menu 1.20.0), a partir das do jogo (ui\textures\Anthem.zip, HUD/).
// Antes ficava em tools/minimapa_inteiro/imagens.cpp; agora é compartilhado pelo Dev Menu e pelas ferramentas.
//   mascara(MapOnly, nullptr)     círculo completo com o MESMO esfumado do jogo, centrado no aro (150,153) e meio do
//                                 esfumado a 10 px dele (no jogo: 12)  -> Minimap_OpacityMask e ..._MapOnly
//   mascara(MapOnly, WithDest.)   o mesmo, repetindo o corte de cima da original (destino) -> ..._WithDestination e
//                                 ..._MapOnly_WithDestination
//   brilho(ANNA_Glow_On)          aro completo, sem a caixa do botão -> ANNA_Glow_On
#pragma once
#include "bc7.h"
#include <algorithm>
#include <cmath>

namespace minimapa_imagens {
using namespace bc7;
constexpr size_t kTamanho = 102487;   // BC7 320x320 do jogo

inline bool rd(const std::vector<uint8_t>& f, std::vector<uint8_t>& o) {
    if (f.size() != kTamanho || std::memcmp(f.data(), "burG", 4) != 0) return false;
    kBW = 80; o.assign(320 * 320 * 4, 0);
    for (int by = 0; by < 80; by++) for (int bx = 0; bx < 80; bx++) { uint8_t q[16][4]; bc7_decode(&f[kHdr + size_t(block_index(bx, by)) * 16], q); for (int i = 0; i < 16; i++) std::memcpy(&o[size_t((by * 4 + i / 4) * 320 + bx * 4 + i % 4) * 4], q[i], 4); }
    return true;
}
inline void wr(std::vector<uint8_t>& f, const std::vector<float>& a) {
    kBW = 80;
    for (int by = 0; by < 80; by++) for (int bx = 0; bx < 80; bx++) { uint8_t px[16][4]; for (int i = 0; i < 16; i++) for (int k = 0; k < 4; k++) px[i][k] = uint8_t(std::lround(std::clamp(a[size_t(by * 4 + i / 4) * 320 + bx * 4 + i % 4], 0.f, 255.f)));
        uint8_t* o = &f[kHdr + size_t(block_index(bx, by)) * 16]; encode_mode6(px, o); }
}
// O arquivo de saída começa como cópia da entrada (cabeçalho do jogo) e só os blocos mudam.
inline bool mascara(const std::vector<uint8_t>& map_only, const std::vector<uint8_t>* destino, std::vector<uint8_t>& out) {
    std::vector<uint8_t> o; std::vector<float> a(320 * 320, 0.f);
    out.clear();
    if (!rd(map_only, o)) return false;
    std::vector<float> pr(200, 0.f), n(200, 0.f);               // perfil do esfumado em função da distância ao centro
    for (int y = 0; y < 300; y++) for (int x = 0; x < 300; x++) { const float r = std::hypot(x + .5f - 149.5f, y + .5f - 149.5f); if (r < 199) pr[int(r)] += o[(y * 320 + x) * 4 + 3], n[int(r)]++; }
    float r50 = 0; for (int i = 0; i < 199; i++) { if (n[i]) pr[i] /= n[i]; if (i && !r50 && pr[i] < 128 && pr[i - 1] >= 128) r50 = i - .5f + (pr[i - 1] - 128) / (pr[i - 1] - pr[i]); }
    const float inner = 140.5f, d = (inner - 10) - r50;
    std::vector<uint8_t> cut;
    if (destino && !rd(*destino, cut)) return false;
    for (int y = 0; y < 300; y++) for (int x = 0; x < 300; x++) { const float r = std::max(0.f, std::hypot(x + .5f - 150, y + .5f - 153) - d - .5f); const int i = std::min(197, int(r)); float k = pr[i] + (pr[i + 1] - pr[i]) * (r - i);
        if (destino && y < 120) k *= cut[(y * 320 + 150) * 4 + 3] / 255.f; a[y * 320 + x] = k; }
    out = map_only;
    wr(out, a);
    return true;
}
inline bool brilho(const std::vector<uint8_t>& glow, std::vector<uint8_t>& out) {
    std::vector<uint8_t> o; std::vector<float> a(320 * 320, 0.f);
    out.clear();
    if (!rd(glow, o)) return false;                                 // perfil: linha 155 da borda esquerda (aro em x = 10,4)
    for (int y = 0; y < 310; y++) for (int x = 0; x < 310; x++) { const float s = 144 - std::hypot(x + .5f - 155, y + .5f - 158) + 10.9f - .5f; if (s < 0 || s > 23) continue; const int i = int(s); const float q = s - i; a[y * 320 + x] = o[(155 * 320 + i) * 4 + 3] * (1 - q) + o[(155 * 320 + i + 1) * 4 + 3] * q; }
    out = glow;
    wr(out, a);
    return true;
}

}  // namespace minimapa_imagens
