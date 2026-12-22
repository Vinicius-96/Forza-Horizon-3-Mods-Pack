// mipmaps.cpp - acrescenta mipmaps aos tiles do mapa (.swatchbin BC7) para tirar a cintilação do minimapa (1.25.0).
//
//   mipmaps confere <textura com mipmaps.swatchbin>      confere o layout dos níveis numa textura do próprio jogo
//   mipmaps gera <entrada.swatchbin> <saida.swatchbin>  copia o nível 0 sem mudar um byte e acrescenta os níveis menores
//   mipmaps pasta <pasta de entrada> <pasta de saida>    todos os .swatchbin da pasta (vários núcleos)
//
// 1.26.0: a geração foi para src/gerador/mipmaps.h (também usada pelo Dev Menu). Layout e explicação lá.
#include "../src/gerador/mipmaps.h"
#include <atomic>
#include <filesystem>
#include <thread>

using namespace mip;

static double psnr8(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    double e = 0; size_t n = 0;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) if (i % 4 != 3) { const double d = double(a[i]) - b[i]; e += d * d; ++n; }
    return e == 0 ? 99 : 10 * std::log10(255.0 * 255.0 / (e / n));
}

static int confere(const char* path) {
    std::vector<uint8_t> f;
    if (!read_file(path, f)) return 2;
    const int w = width_of(f), n = f[0x50];
    std::printf("%d px, %d níveis, %zu bytes (esperado pelo layout: %zu)\n", w, n, f.size(), kHdr + level_offset(w, n));
    if (f.size() != kHdr + level_offset(w, n)) return 1;
    int bad = 0;
    for (int k = 1; k < n && level_side(w, k) >= 4; ++k) {
        const auto up = decode_level(f, w, k - 1), lv = decode_level(f, w, k);
        const int s = level_side(w, k - 1);
        const auto h = half(to_linear(up), s);
        std::vector<uint8_t> h8(h.size());
        for (size_t i = 0; i < h.size(); ++i) h8[i] = to8(h[i], i % 4 == 3);
        const double p = psnr8(h8, lv);
        std::printf("  nível %d (%d px): PSNR contra o nível de cima reduzido %.1f dB\n", k, level_side(w, k), p);
        if (p < 25) ++bad;
    }
    return bad ? 1 : 0;
}

static bool gera_arquivo(const std::string& in, const std::string& out, std::string* msg) {
    std::vector<uint8_t> f, o;
    if (!read_file(in.c_str(), f)) { *msg = "não abriu"; return false; }
    if (!mip::gera(f, o, msg)) return false;
    if (!write_file(out.c_str(), o.data(), o.size())) { *msg = "não gravou"; return false; }
    return true;
}

int main(int argc, char** argv) {
    const std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd == "confere" && argc == 3) return confere(argv[2]);
    if (cmd == "gera" && argc == 4) { std::string m; const bool ok = gera_arquivo(argv[2], argv[3], &m); std::printf("%s: %s\n", argv[2], m.c_str()); return ok ? 0 : 1; }
    if (cmd == "pasta" && argc == 4) {
        namespace fs = std::filesystem;
        fs::create_directories(argv[3]);
        std::vector<fs::path> files;
        for (const auto& e : fs::directory_iterator(argv[2])) if (e.path().extension() == ".swatchbin") files.push_back(e.path());
        std::atomic<size_t> next{0}; std::atomic<int> bad{0};
        auto work = [&] { for (size_t i; (i = next++) < files.size();) {
            std::string m;
            if (!gera_arquivo(files[i].string(), (fs::path(argv[3]) / files[i].filename()).string(), &m)) { ++bad; std::printf("%s: %s\n", files[i].filename().string().c_str(), m.c_str()); }
        } };
        std::vector<std::thread> th; for (int i = 0; i < 10; ++i) th.emplace_back(work);
        for (auto& t : th) t.join();
        std::printf("%zu tiles, %d com erro\n", files.size(), bad.load());
        return bad ? 1 : 0;
    }
    std::puts("uso: mipmaps confere <arq> | gera <entrada> <saida> | pasta <entrada> <saida>");
    return 2;
}
