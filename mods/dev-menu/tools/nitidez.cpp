// nitidez.cpp - aguça os tiles do mapa do FH3 (.swatchbin BC7 1024x1024, Xbox One 1D tiled) sem mudar o tamanho.
//
//   nitidez dump    <tile.swatchbin> <saida.png>                  decodifica para PNG (para conferir)
//   nitidez sharpen <tile.swatchbin> <saida.swatchbin> <força> <raio> [<saida.png>]
//   nitidez test    <tile.swatchbin>                              PSNR de decodificar + recodificar sem filtro
//
// Formato (NitroSystem II, scripts/icontools/swatch.py, conferido com os ícones do FH3): cabeçalho de 87 bytes, blocos
// BC7 de 16 bytes, sem mipmaps, superfície cortada em micro tiles de 8x8 blocos guardados linha a linha; dentro do tile
// o bloco segue a ordem de Morton x0 y0 x1 y1 x2 y2.
//
// 1.26.0: o codec e as funções de tile foram para src/gerador/bc7.h (também usado pelo Dev Menu, que gera os tiles a
// partir do jogo de quem instalou). Aqui ficou só a linha de comando.
#include "../src/gerador/bc7.h"
using namespace bc7;
int main(int argc, char** argv) {
    if (argc >= 4 && std::strcmp(argv[1], "dump") == 0) {
        std::vector<uint8_t> file, rgba;
        int modes[9] = {};
        if (!load_tile(argv[2], file, rgba, modes)) return 1;
        std::printf("modos:"); for (int i = 0; i < 9; ++i) std::printf(" %d=%d", i, modes[i]); std::printf("\n");
        size_t non_opaque = 0; for (size_t i = 3; i < rgba.size(); i += 4) if (rgba[i] != 255) ++non_opaque;
        std::printf("pixels com alfa < 255: %zu\n", non_opaque);
        return write_png(argv[3], rgba, kW, kW) ? 0 : 1;
    }
    if (argc >= 3 && std::strcmp(argv[1], "test") == 0) {
        std::vector<uint8_t> file, rgba, file2, rgba2;
        if (!load_tile(argv[2], file, rgba)) return 1;
        const std::vector<uint8_t> enc = encode_tile(file, rgba);
        write_file("nitidez_test.swatchbin", enc.data(), enc.size());
        if (!load_tile("nitidez_test.swatchbin", file2, rgba2)) return 1;
        std::printf("PSNR recodificado x original: %.2f dB\n", psnr(rgba, rgba2));
        return 0;
    }
    if (argc >= 6 && std::strcmp(argv[1], "sharpen") == 0) {
        std::vector<uint8_t> file, rgba;
        if (!load_tile(argv[2], file, rgba)) return 1;
        unsharp(rgba, float(std::atof(argv[4])), float(std::atof(argv[5])));
        const std::vector<uint8_t> enc = encode_tile(file, rgba);
        if (!write_file(argv[3], enc.data(), enc.size())) return 1;
        if (argc >= 7) {
            std::vector<uint8_t> f2, r2;
            if (!load_tile(argv[3], f2, r2)) return 1;
            write_png(argv[6], r2, kW, kW);
        }
        return 0;
    }
    // upscale <tile1024> <modelo2048> <saida> <força> <raio> [<png>]: amplia para 2048 (Lanczos-3), aguça e grava com o
    // cabeçalho de um tile 2048 do próprio jogo (o cabeçalho só muda tamanho e dimensões).
    if (argc >= 7 && std::strcmp(argv[1], "upscale") == 0) {
        std::vector<uint8_t> file, rgba, model, mrgba;
        if (!load_tile(argv[3], model, mrgba) || kW != 2048) { std::fprintf(stderr, "modelo não é 2048\n"); return 1; }
        if (!load_tile(argv[2], file, rgba) || kW != 1024) { std::fprintf(stderr, "entrada não é 1024\n"); return 1; }
        std::vector<uint8_t> big = upscale2x(rgba, 1024);
        set_size(2048);
        unsharp(big, float(std::atof(argv[5])), float(std::atof(argv[6])));
        const std::vector<uint8_t> enc = encode_tile(model, big);
        if (!write_file(argv[4], enc.data(), enc.size())) return 1;
        if (argc >= 8) {
            std::vector<uint8_t> f2, r2;
            if (!load_tile(argv[4], f2, r2)) return 1;
            write_png(argv[7], r2, kW, kW);
        }
        return 0;
    }
    std::fprintf(stderr, "uso: nitidez dump <tile> <png> | test <tile> | sharpen <tile> <saida> <força> <raio> [<png>] | upscale <tile1024> <modelo2048> <saida> <força> <raio> [<png>]\n");
    return 2;
}
