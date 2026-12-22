// fx_teste.cpp - confere fx_biblioteca.h na cópia do usuário: fx_teste <ParticlesLibrary.fxb>
// 1.25.1: a fumaça dos pneus saiu; ficam a chuva do clima e as regras de estrutura (crash da 1.24.0).
#include "../src/fx_biblioteca.h"
#include <cstdio>
#include <fstream>
#include <iterator>

static int ok = 0, bad = 0;
#define CHECK(c) do { if (c) ++ok; else { ++bad; std::printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)

using namespace fxlib;

int main(int argc, char** argv) {
    if (argc < 2) { std::puts("uso: fx_teste <ParticlesLibrary.fxb>"); return 2; }
    std::ifstream f(argv[1], std::ios::binary);
    const Bytes orig((std::istreambuf_iterator<char>(f)), {});
    CHECK(check(orig).empty());
    const uint32_t cap = find_def(orig, "Emitter.Behavior.Maximum Particle Count");
    CHECK(cap == 0x67B0C);
    // o caminho do jogo (listas dentro da peça) dá as mesmas peças que o do mod (deslocamentos)
    {
        const auto w = game_walk(orig);
        CHECK(w.size() == u32(orig, 0x58));
        for (uint32_t i = 0; i < w.size(); ++i) CHECK(w[i] == pieces(orig, u32(orig, u32(orig, 0x50) + 8 * i + 4)));
        Bytes broken = orig;
        const uint32_t q = pieces(broken, find_effect(broken, "WATER_Rain_Mist"))[0];
        put32(broken, q + 0x10, u32(broken, q + 0x10) + 1);   // o que a 1.24.0 fazia (propriedade acrescentada)
        CHECK(!same_layout(orig, broken));
    }
    // chuva: só os 4 limites mudam, no lugar
    {
        Bytes d = orig;
        const Report r = rain_caps(d, 40000, 2000);
        finish(d);
        CHECK(r.error.empty() && r.caps == 4);
        CHECK(d.size() == kOrigSize);
        CHECK(same_layout(orig, d));
        int diff = 0;
        for (size_t i = 0; i < kOrigSize; i += 4) diff += std::memcmp(&d[i], &orig[i], 4) != 0;
        CHECK(diff == 4);
        for (uint32_t q : pieces(d, find_effect(d, "WATER_Rain_Impact_Single")))
            if (const uint32_t pc = prop_at(d, q, cap)) CHECK(u32(d, pc + 4) == 40000);
        for (uint32_t q : pieces(d, find_effect(d, "WATER_Rain_Mist")))
            if (const uint32_t pc = prop_at(d, q, cap)) CHECK(u32(d, pc + 4) == 2000);
    }
    // arquivo errado
    {
        Bytes d = orig;
        d[4] = 0;
        CHECK(!check(d).empty());
        d = orig;
        d.pop_back();
        CHECK(!check(d).empty());
    }
    std::printf("%d certas, %d erradas\n", ok, bad);
    return bad ? 1 : 0;
}
