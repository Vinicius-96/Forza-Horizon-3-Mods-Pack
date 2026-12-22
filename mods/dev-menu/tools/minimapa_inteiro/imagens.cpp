// imagens.cpp (Dev Menu 1.20.0): imagens do minimapa inteiro, a partir das do jogo.
// mascara <Minimap_OpacityMask_MapOnly.swatchbin> <original ou -> <saida>: círculo completo com o MESMO esfumado do jogo,
//   centrado no aro (150,153) e meio do esfumado a 10 px dele (no jogo: 12). Com <original>, repete o corte de cima dele (destino).
// brilho <ANNA_Glow_On.swatchbin> <saida>: aro completo, sem a caixa do botão.
// 1.26.0: a conta foi para src/gerador/minimapa_imagens.h (também usada pelo Dev Menu). Aqui ficou a linha de comando.
#include "../../src/gerador/minimapa_imagens.h"
using namespace minimapa_imagens;
int main(int c, char** v) {
    std::vector<uint8_t> a, b, out;
    if (c == 5 && !std::strcmp(v[1], "mascara")) {
        if (!read_file(v[2], a)) return 1;
        const bool dest = std::strcmp(v[3], "-") != 0;
        if (dest && !read_file(v[3], b)) return 1;
        if (!mascara(a, dest ? &b : nullptr, out)) return 1;
        return write_file(v[4], out.data(), out.size()) ? 0 : 1;
    }
    if (c == 4 && !std::strcmp(v[1], "brilho")) {
        if (!read_file(v[2], a) || !brilho(a, out)) return 1;
        return write_file(v[3], out.data(), out.size()) ? 0 : 1;
    }
    return 2;
}
