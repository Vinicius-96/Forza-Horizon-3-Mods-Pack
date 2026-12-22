// fx_biblioteca.h - alterações na biblioteca de efeitos do jogo (media\fxparticles\xboxone\ParticlesLibrary.fxb), 1.24.0.
// Sem acesso ao jogo: recebe os bytes do arquivo original, devolve a cópia alterada. Testado em tests/fx_teste.cpp.
//
// Formato (versão 0x5208, conferido na cópia do usuário; ver NOTAS "Biblioteca de efeitos"):
//   +0x0C tamanho do arquivo; +0x30..+0x34 área das curvas; +0x50 índice dos efeitos {nome, efeito} e +0x58 quantos.
//   Efeito: +0x24 quantas peças, +0x28 primeira peça. Peça: +0x10 quantas propriedades, +0x14 lista {definição, valor},
//   +0x18/+0x1C segunda lista; a peça seguinte começa no fim da segunda lista.
//   Definição de propriedade (16 bytes, de 0x67AAC a 0x6823C): nome, tipo, opções, valor padrão.
//   Curva constante: {0, 2, 0, v, 1, v}.
// Regra: curvas não podem ser criadas (o jogo só aceita as da área original) e muitas são usadas por vários efeitos.
// Nada pode mudar de tamanho nem ser acrescentado nas peças (ver game_walk: crash da 1.24.0); só valores trocam no lugar.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace fxlib {

using Bytes = std::vector<uint8_t>;
constexpr size_t kOrigSize = 1273612;
constexpr uint32_t kDefBegin = 0x67AAC, kDefEnd = 0x6823C;

inline uint32_t u32(const Bytes& d, size_t o) { uint32_t v = 0; if (o + 4 <= d.size()) std::memcpy(&v, d.data() + o, 4); return v; }
inline float f32(const Bytes& d, size_t o) { float v = 0; if (o + 4 <= d.size()) std::memcpy(&v, d.data() + o, 4); return v; }
inline void put32(Bytes& d, size_t o, uint32_t v) { std::memcpy(d.data() + o, &v, 4); }
inline std::string cstr(const Bytes& d, size_t o) {
    std::string s;
    while (o < d.size() && d[o] && s.size() < 200) s += char(d[o++]);
    return s;
}

// Confere o cabeçalho e as tabelas usadas. Devolve "" se estiver tudo como esperado.
inline std::string check(const Bytes& d) {
    if (d.size() != kOrigSize) return "tamanho inesperado";
    if (std::memcmp(d.data(), "FxBk\x08\x52\0\0XOne", 12) != 0) return "cabeçalho inesperado";
    if (u32(d, 0x0C) != kOrigSize || u32(d, 0x30) != 0x1A9CC || u32(d, 0x34) != 0x642AC) return "tabelas inesperadas";
    if (u32(d, 0x58) == 0 || u32(d, 0x58) > 2000 || u32(d, 0x50) + 8 * u32(d, 0x58) > d.size()) return "índice inesperado";
    return "";
}

inline uint32_t find_effect(const Bytes& d, const char* name) {
    for (uint32_t i = 0; i < u32(d, 0x58); ++i) {
        const uint32_t p = u32(d, 0x50) + 8 * i;
        if (cstr(d, u32(d, p)) == name) return u32(d, p + 4);
    }
    return 0;
}
inline uint32_t find_def(const Bytes& d, const char* name) {
    for (uint32_t q = kDefBegin; q < kDefEnd; q += 16)
        if (cstr(d, u32(d, q)) == name) return q;
    return 0;
}
// Peças de um efeito, na ordem do arquivo.
inline std::vector<uint32_t> pieces(const Bytes& d, uint32_t eff) {
    std::vector<uint32_t> out;
    uint32_t q = u32(d, eff + 0x28);
    const uint32_t n = u32(d, eff + 0x24);
    for (uint32_t i = 0; i < n && n < 500 && q + 0x20 <= d.size(); ++i) {
        out.push_back(q);
        q = u32(d, q + 0x1C) + 8 * u32(d, q + 0x18);
    }
    return out;
}
// Posição do par {definição, valor} da propriedade na peça, ou 0.
inline uint32_t prop_at(const Bytes& d, uint32_t piece, uint32_t def) {
    for (uint32_t k = 0; k < u32(d, piece + 0x10) && k < 200; ++k) {
        const uint32_t pp = u32(d, piece + 0x14) + 8 * k;
        if (u32(d, pp) == def) return pp;
    }
    return 0;
}

// 1.24.3: NÃO acrescentar propriedades. O jogo (game+0x24A3040, ao carregar) anda pelas peças em sequência:
// próxima = peça + 0x28 + 8 * (n+0x10 + n+0x18) + 12 * n+0x20, com as listas dentro da própria peça. A 1.24.0 acrescentava
// "Maximum Particle Count" mudando n+0x10, e o jogo fechava ao carregar (crash 22/12 13:40 em game+0x24A33E4).
// Só se pode trocar valores no lugar.
inline std::vector<std::vector<uint32_t>> game_walk(const Bytes& d) {
    std::vector<std::vector<uint32_t>> all;
    for (uint32_t i = 0; i < u32(d, 0x58) && i < 5000; ++i) {
        const uint32_t eff = u32(d, u32(d, 0x50) + 8 * i + 4);
        std::vector<uint32_t> v;
        uint64_t q = u32(d, eff + 0x28);
        for (uint32_t k = 0; k < u32(d, eff + 0x24) && k < 500; ++k) {
            if (q + 0x28 > d.size()) { v.push_back(0xFFFFFFFF); break; }
            v.push_back(uint32_t(q));
            const uint32_t p = uint32_t(q);
            q = q + 0x28 + 8ull * (u32(d, p + 0x10) + u32(d, p + 0x18)) + 12ull * u32(d, p + 0x20);
        }
        all.push_back(std::move(v));
    }
    return all;
}
// O arquivo modificado tem exatamente a estrutura que o jogo percorre: as mesmas peças e os mesmos tamanhos de listas.
inline bool same_layout(const Bytes& a, const Bytes& b) {
    const auto wa = game_walk(a), wb = game_walk(b);
    if (a.size() != b.size() || wa != wb) return false;
    for (const auto& e : wb)
        for (uint32_t q : e) {
            if (q == 0xFFFFFFFF) return false;
            for (uint32_t o : {0x10u, 0x14u, 0x18u, 0x1Cu, 0x20u, 0x24u}) if (u32(a, q + o) != u32(b, q + o)) return false;
        }
    return true;
}

struct Report { int caps = 0; std::string error; };   // 1.25.1: a fumaça dos pneus saiu a pedido do usuário

// Chuva: limite de gotas vivas por emissor (jogo: 10.000) e de névoa (jogo: 500), para a chuva forte e a tempestade.
inline Report rain_caps(Bytes& d, uint32_t drops, uint32_t mist) {
    Report r;
    const uint32_t cap = find_def(d, "Emitter.Behavior.Maximum Particle Count");
    if (!cap) { r.error = "propriedade não encontrada"; return r; }
    for (const auto& [name, n] : {std::pair<const char*, uint32_t>{"WATER_Rain_Impact_Single", drops}, {"WATER_Rain_Mist", mist}}) {
        const uint32_t eff = find_effect(d, name);
        if (!eff) { r.error = std::string("efeito ") + name + " não encontrado"; return r; }
        for (uint32_t q : pieces(d, eff))
            if (const uint32_t pc = prop_at(d, q, cap)) { put32(d, pc + 4, n); ++r.caps; }
    }
    return r;
}

// Fecha o arquivo: tamanho no cabeçalho e folga no fim (como a 1.23.0).
inline void finish(Bytes& d) {
    if (d.size() == kOrigSize) return;
    while (d.size() % 4) d.push_back(0);
    d.resize(d.size() + 64, 0);
    put32(d, 0x0C, uint32_t(d.size()));
}

}  // namespace fxlib
