// relevo.cpp: gera os tiles do mapa da Austrália com relevo sombreado (luz e sombra), a partir da cópia do jogo do usuário.
// Alturas: PVSSamplePoints.bin (pontos a 2,5 m do chão) e pontos das rotas .owt, juntados por pts.pl.
// uso: relevo <pts.bin> <pasta dos 3-a-b nítidos> <pasta dos 1-a-b originais> <saida> <previas> [so_previa]
// 1.26.0: a conta foi para src/gerador/relevo.h (também usada pelo Dev Menu, que gera os tiles sozinho). Aqui ficaram a
// linha de comando e as prévias. Os tiles aprovados em 21/12 foram feitos com -march=native (FMA); sem FMA ~0,3% dos
// pixels saem 1-3 tons diferentes.
#include "../../src/gerador/relevo.h"
#include <atomic>
#include <thread>
using namespace relevo;

// recorte de cima e simulação do minimapa (400 m, FOV 55): antes a 60 graus, depois a 55
static void mini(const std::string& out, const std::vector<uint8_t>& s, const std::vector<uint8_t>& d, int w, float cx, float cy, float e2, float yaw) {
    const int S = 700, G = 20; std::vector<uint8_t> o(size_t(2 * S + G) * S * 4, 255); const float R = 3.14159265f / 180, T = std::tan(27.5f * R), D = 400, mp = w / 2500.f;
    for (int l = 0; l < 2; l++) for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
        const float sx = (x + .5f) / S * 2 - 1, sy = 1 - (y + .5f) / S * 2; if (sx * sx + sy * sy > .98f) continue;
        const float E = (l ? e2 : 60) * R, dn = std::cos(E) + sy * T * std::sin(E), du = -std::sin(E) + sy * T * std::cos(E), k = D * std::sin(E) / -du, X = k * sx * T, Y = -D * std::cos(E) + k * dn;
        const float u = std::clamp(cx + (X * std::cos(yaw) + Y * std::sin(yaw)) * mp, 0.f, w - 2.f), v = std::clamp(cy - (Y * std::cos(yaw) - X * std::sin(yaw)) * mp, 0.f, w - 2.f);
        const int i = int(u), j = int(v); const auto& t = l ? d : s;
        for (int c = 0; c < 3; c++) { auto q = [&](int a, int b) { return float(t[(size_t(b) * w + a) * 4 + c]); }; const float a = u - i, b = v - j; o[(size_t(y) * (2 * S + G) + l * (S + G) + x) * 4 + c] = uint8_t((q(i, j) * (1 - a) + q(i + 1, j) * a) * (1 - b) + (q(i, j + 1) * (1 - a) + q(i + 1, j + 1) * a) * b); }
    }
    write_png_raw(out.c_str(), o, 2 * S + G, S);
}
int main(int c, char** v) {
    if (c < 6) return 2;
    crc_init();
    std::vector<uint8_t> f; if (!read_file(v[1], f)) return 1;
    std::vector<P> pts(f.size() / 16); std::memcpy(pts.data(), f.data(), pts.size() * 16);
    const bool only = c > 6; const std::string S3 = v[2], S1 = v[3], O = v[4], PV = v[5];
    Malha m; prepara(pts, m);
    std::printf("medidas isoladas descartadas: %d\nmalha pronta\n", m.descartadas); std::fflush(stdout);
    struct J { int l, a, b; }; std::vector<J> js; for (int x = 0; x < 2; x++) for (int y = 0; y < 2; y++) js.push_back({1, x, y});
    for (int x = 0; x < 8; x++) for (int y = 0; y < 8; y++) js.push_back({3, x, y});
    if (only) js = {{1, 0, 1}, {1, 1, 0}, {1, 1, 1}, {3, 5, 4}, {3, 4, 4}, {3, 4, 5}};
    std::atomic<size_t> nx{0}; std::atomic<int> err{0}, eq{0};
    auto work = [&] { for (size_t i; (i = nx++) < js.size();) {
        const J j = js[i];
        const std::string nm = std::to_string(j.l) + "-" + std::to_string(j.a) + "-" + std::to_string(j.b); const std::string in = (j.l == 1 ? S1 : S3) + "/" + nm + ".swatchbin";
        std::vector<uint8_t> file, out;
        if (!read_file(in.c_str(), file)) { err++; continue; }
        if (only) {
            std::vector<uint8_t> src, dst; if (!decode_tile(file, src)) { err++; continue; }
            const int w = kW; dst = src; bool ch = false; apply(m, dst, w, j.a, j.b, j.l == 1 ? 10000 : 2500, ch);
            std::vector<uint8_t> o; const int W = 900, G = 20; o.assign(size_t(2 * W + G) * W * 4, 255);
            for (int l = 0; l < 2; l++) for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) for (int k = 0; k < 3; k++) { int s = 0, n = 0; for (int Y = y * w / W; Y < std::max(y * w / W + 1, (y + 1) * w / W); Y++) for (int X = x * w / W; X < std::max(x * w / W + 1, (x + 1) * w / W); X++) s += (l ? dst : src)[(size_t(Y) * w + X) * 4 + k], n++; o[(size_t(y) * (2 * W + G) + l * (W + G) + x) * 4 + k] = uint8_t(s / n); }
            write_png_raw((PV + "/" + nm + ".png").c_str(), o, 2 * W + G, W);
            if (j.l == 3) { mini(PV + "/mini_" + nm + "_a.png", src, dst, w, w * .27f, w * .40f, 55, .5f); mini(PV + "/mini_" + nm + "_b.png", src, dst, w, w * .6f, w * .22f, 55, -.6f); }
            continue;
        }
        if (!tile(m, j.l, j.a, j.b, file, out)) { err++; continue; }
        if (out == file) eq++;
        if (!write_file((O + "/" + nm + ".swatchbin").c_str(), out.data(), out.size())) err++;
    } };
    std::vector<std::thread> th; for (unsigned i = 0; i < 11; i++) th.emplace_back(work);
    for (auto& t : th) t.join();
    std::printf("erros %d, iguais ao original %d\n", err.load(), eq.load());
    return err ? 1 : 0;
}
