// gerador_teste.cpp - confere o gerador (src/gerador) contra o que os scripts antigos produziam.
//   gerador_teste dados   <pasta media do jogo>                         compara com os cabeçalhos de build/gen (Perl)
//   gerador_teste imagens <pasta media> <pasta de saída> <DevMenu de referência> [threads]
//                                                                       gera tudo numa pasta nova e compara arquivo a arquivo
// Compilar com -I <pasta gen da 1.25.2> (byron_bay_slots.h, minimapa*.h, golias_asfalto.h, gerados pelo Perl).
#include "../src/gerador/gerador.h"
#include "byron_bay_slots.h"
#include "minimapa.h"
#include "minimapa_inclinado.h"
#include "minimapa_inteiro.h"
#include "golias_asfalto.h"
#include <cstdio>

static int g_falhas = 0;
static void confere(const char* nome, const std::vector<uint8_t>& got, const unsigned char* ref, size_t n) {
    const bool ok = got.size() == n && std::memcmp(got.data(), ref, n) == 0;
    size_t dif = 0; if (!ok) { while (dif < got.size() && dif < n && got[dif] == ref[dif]) ++dif; }
    std::printf("%-28s %s (%zu bytes)", nome, ok ? "IGUAL" : "DIFERENTE", got.size());
    if (!ok) std::printf(" referência %zu bytes, primeiro byte diferente em %zu", n, dif);
    std::printf("\n");
    if (!ok) ++g_falhas;
}
#define CONFERE(v, arr) confere(#arr, v, arr, sizeof arr)

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    if (argc >= 3 && std::wstring(argv[1]) == L"dados") {
        const std::wstring media = argv[2];
        gerador::Dados d;
        const DWORD t0 = GetTickCount();
        gerador::montar_dados(media, d, [](const std::string& s) { std::printf("log: %s\n", s.c_str()); ++g_falhas; });
        std::printf("montar_dados: %lu ms\n", GetTickCount() - t0);
        CONFERE(d.vagas.golias, kByronBaySlots);
        CONFERE(d.vagas.golias_asfalto, kByronBaySlotsAsfalto);
        CONFERE(d.vagas.so_asfalto, kByronBaySlotsSoAsfalto);
        CONFERE(d.hud_australia, kHudAustralia);
        CONFERE(d.hud_mountain, kHudMountain);
        CONFERE(d.hud_opus_island, kHudOpusIsland);
        CONFERE(d.anna.inclinado, kHudAnna);
        CONFERE(d.anna.inteiro60, kHudAnnaInteiro60);
        CONFERE(d.anna.inteiro_incl, kHudAnnaInteiroIncl);
        CONFERE(d.golias_owt, kGoliasAsfaltoOwt);
        CONFERE(d.golias_nav, kGoliasAsfaltoNav);
        std::vector<uint8_t> pvs, xml; std::string erro;
        const DWORD t1 = GetTickCount();
        const bool g = gerador::montar_grid(media, pvs, xml, erro);
        std::printf("grid (SHA-256 conferido por dentro): %s %s (%lu ms)\n", g ? "IGUAL" : "FALHOU", erro.c_str(), GetTickCount() - t1);
        if (!g) ++g_falhas;
        std::printf(g_falhas ? "FALHAS: %d\n" : "OK: tudo igual\n", g_falhas);
        return g_falhas ? 1 : 0;
    }
    if (argc >= 5 && std::wstring(argv[1]) == L"imagens") {
        const std::wstring media = argv[2], out = argv[3], ref = argv[4];
        gerador::Pedido p;
        p.threads = argc >= 6 ? unsigned(_wtoi(argv[5])) : std::max(1u, std::thread::hardware_concurrency());
        p.fundo = false;
        const DWORD t0 = GetTickCount();
        const auto r = gerador::gerar_imagens(media, out, p, [](const std::string& s) { std::printf("log: %s\n", s.c_str()); std::fflush(stdout); });
        std::printf("gerados %d, já prontos %d, falhas %d, %lu s\n", r.gerados, r.prontos, r.falhas, (GetTickCount() - t0) / 1000);
        int iguais = 0, difs = 0, faltam = 0;
        for (const wchar_t* sub : {L"MinimapaInteiro", L"MapaNitido\\Map_Australia", L"MapaNitido\\Map_Australia_mip", L"MapaRelevo\\Map_Australia", L"MapaRelevo\\Map_Australia_mip"}) {
            WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((ref + L"\\" + sub + L"\\*.swatchbin").c_str(), &fd);
            int ig = 0, df = 0, fl = 0;
            if (h != INVALID_HANDLE_VALUE) {
                do {
                    std::vector<uint8_t> a, b;
                    if (!gerador::ler_arquivo(out + L"\\" + sub + L"\\" + fd.cFileName, a)) { ++fl; continue; }
                    gerador::ler_arquivo(ref + L"\\" + sub + L"\\" + fd.cFileName, b);
                    if (a == b) ++ig; else { ++df; std::printf("  diferente: %s\\%s\n", gerador::utf8(sub).c_str(), gerador::utf8(fd.cFileName).c_str()); }
                } while (FindNextFileW(h, &fd));
                FindClose(h);
            }
            std::printf("%-30s iguais %d, diferentes %d, faltando %d\n", gerador::utf8(sub).c_str(), ig, df, fl);
            iguais += ig; difs += df; faltam += fl;
        }
        std::printf("total: iguais %d, diferentes %d, faltando %d\n", iguais, difs, faltam);
        return (difs || faltam || r.falhas) ? 1 : 0;
    }
    std::printf("uso: gerador_teste dados <media> | imagens <media> <saida> <DevMenu de referência> [threads]\n");
    return 2;
}
