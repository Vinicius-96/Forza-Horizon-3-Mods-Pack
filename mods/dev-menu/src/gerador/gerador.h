// gerador.h - tudo o que o Dev Menu precisa do jogo, montado a partir da cópia do jogo de quem instalou.
// Nada tirado do jogo vai junto do mod: a DLL e o código fonte só têm o NOSSO código; os arquivos vêm da pasta media.
//
//  1. Dados (em memória, a cada vez que o jogo abre, menos de 1 s): vagas de Byron Bay, perfis e HUD do minimapa, rota e
//     .nav da Golias (Asfalto), PVS e GameObjs.xml do grid da largada.
//  2. Imagens (gravadas em fh3-mods\DevMenu uma vez só, em segundo plano, com prioridade baixa): Minimapa inteiro (5),
//     Mapa nítido (64 + 64 com mipmaps) e Mapa com relevo (68 + 68 com mipmaps). Arquivo já pronto (tamanho e assinatura
//     certos) não é refeito; cada arquivo é gravado com outro nome e trocado no fim, então nunca fica um pela metade.
#pragma once
#include "zip_jogo.h"
#include <bcrypt.h>
#include "bc7.h"
#include "mipmaps.h"
#include "relevo.h"
#include "minimapa_imagens.h"
#include "dados.h"
#include <atomic>
#include <functional>
#include <thread>

namespace gerador {

using Bytes = std::vector<uint8_t>;
using Log = std::function<void(const std::string&)>;

inline std::string utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n > 0 ? n : 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}
inline std::wstring larga(const std::string& s) { return std::wstring(s.begin(), s.end()); }   // só nomes ASCII

// SHA-256 pelo Windows (bcrypt), em hexadecimal minúsculo.
inline std::string sha256(const void* p, size_t n) {
    BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_HASH_HANDLE h = nullptr; UCHAR d[32] = {};
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0;
    ok = ok && BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) >= 0;
    const UCHAR* b = static_cast<const UCHAR*>(p);
    while (ok && n) { const ULONG k = ULONG(std::min<size_t>(n, 1u << 30)); ok = BCryptHashData(h, const_cast<UCHAR*>(b), k, 0) >= 0; b += k; n -= k; }
    ok = ok && BCryptFinishHash(h, d, sizeof d, 0) >= 0;
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok) return {};
    char hex[65] = {};
    for (int i = 0; i < 32; ++i) std::snprintf(hex + 2 * i, 3, "%02x", unsigned(d[i]));
    return hex;
}

// ------------------------------------------------------------------------------------------------ 1. dados
struct Dados {
    bool vagas_ok = false, perfis_ok = false, anna_ok = false, golias_ok = false;
    dados::Vagas vagas;
    Bytes hud_australia, hud_mountain, hud_opus_island;
    dados::HudAnna anna;
    Bytes golias_owt, golias_nav;
};

inline bool ler_zip(const std::wstring& media, const wchar_t* zip, const char* nome, Bytes& out, std::string& erro) {
    Zip z;
    if (!z.abrir(media + L"\\" + zip)) { erro = "não abriu " + utf8(zip); return false; }
    if (!z.ler(nome, out)) { erro = std::string("não leu ") + nome + " em " + utf8(zip); return false; }
    return true;
}
inline bool ler_solto(const std::wstring& media, const wchar_t* rel, Bytes& out, std::string& erro) {
    if (!ler_arquivo(media + L"\\" + rel, out)) { erro = "não leu " + utf8(rel); return false; }
    return true;
}

// Graus da inclinação do minimapa (jogo: 60).
constexpr const char* kGrausInclinado = "55.0";

inline void montar_dados(const std::wstring& media, Dados& d, const Log& log) {
    std::string erro;
    Bytes a, b, c, e;
    if (ler_zip(media, L"EntityModel.zip", "Entities/Australia/byron_bay_campaign_slots.xml", a, erro) && dados::vagas_byron_bay(a, d.vagas, erro))
        d.vagas_ok = true;
    else log("vagas de Byron Bay (Golias): " + erro);
    {
        Zip ui;
        if (!ui.abrir(media + L"\\UI.zip")) log("perfis e HUD do minimapa: não abriu UI.zip");
        else {
            struct { const char* mapa; const char* hud; Bytes* out; } p[] = {
                {"MapProfiles/MapProfileAustralia.xml", "MapProfiles/MapProfileHud.xml", &d.hud_australia},
                {"MapProfiles/MapProfileMountain.xml", "MapProfiles/MapProfileHudMountain.xml", &d.hud_mountain},
                {"MapProfiles/MapProfileOpusIsland.xml", "MapProfiles/MapProfileHudOpusIsland.xml", &d.hud_opus_island}};
            bool ok = true;
            for (auto& q : p) {
                if (!ui.ler(q.mapa, a) || !ui.ler(q.hud, b)) { log(std::string("perfis do minimapa: não leu ") + q.hud); ok = false; break; }
                if (!dados::perfil_minimapa(a, b, *q.out, erro)) { log(std::string("perfis do minimapa (") + q.hud + "): " + erro); ok = false; break; }
            }
            d.perfis_ok = ok;
            if (!ui.ler("Controls/HUDAnnaControl.xaml", a)) log("HUD do minimapa: não leu Controls/HUDAnnaControl.xaml");
            else if (dados::hud_anna(a, kGrausInclinado, d.anna, erro)) d.anna_ok = true;
            else log("HUD do minimapa: " + erro);
        }
    }
    if (ler_solto(media, L"openworld\\australia\\aitracks\\Route2500.owt", a, erro) &&
        ler_solto(media, L"openworld\\australia\\aitracks\\Route4004.owt", b, erro) &&
        ler_solto(media, L"openworld\\australia\\aitracks\\Route4005.owt", c, erro) &&
        ler_solto(media, L"openworld\\australia\\aitracks\\Route2500.nav", e, erro) &&
        dados::golias_asfalto(a, b, c, e, d.golias_owt, d.golias_nav, erro))
        d.golias_ok = true;
    else log("Golias (Asfalto): " + erro);
}

// Grid da largada: ~32 MB, montado só quando vai ser entregue.
inline bool montar_grid(const std::wstring& media, Bytes& pvs, Bytes& xml, std::string& erro) {
    Bytes p, x, o2500, o4005;
    return ler_solto(media, L"tracks\\australia\\ribbon_00\\Australia_00.pvs", p, erro) &&
           ler_solto(media, L"tracks\\australia\\ribbon_00\\GameObjs.xml", x, erro) &&
           ler_solto(media, L"openworld\\australia\\aitracks\\Route2500.owt", o2500, erro) &&
           ler_solto(media, L"openworld\\australia\\aitracks\\Route4005.owt", o4005, erro) &&
           dados::grid_asfalto(p, x, o2500, o4005, [](const void* q, size_t n) { return sha256(q, n); }, pvs, xml, erro);
}

// ------------------------------------------------------------------------------------------------ 2. imagens
constexpr size_t kTile1024 = 1048663, kTile2048 = 4194391, kTile1024Mip = 1402967, kTile2048Mip = 5597271;

inline bool arquivo_pronto(const std::wstring& path, size_t tamanho) {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a)) return false;
    if ((uint64_t(a.nFileSizeHigh) << 32 | a.nFileSizeLow) != tamanho) return false;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    char m[4] = {}; DWORD got = 0;
    const bool ok = ReadFile(f, m, 4, &got, nullptr) && got == 4 && std::memcmp(m, "burG", 4) == 0;
    CloseHandle(f);
    return ok;
}

struct Pedido {
    bool minimapa_inteiro = true, nitido = true, relevo = true;
    unsigned threads = 1;
    bool fundo = true;                       // prioridade baixa (dentro do jogo)
    const std::atomic<bool>* parar = nullptr;
};
struct Resultado { int gerados = 0, prontos = 0, falhas = 0; bool parado = false; };

inline std::string nome_tile(int level, int a, int b) { return std::to_string(level) + "-" + std::to_string(a) + "-" + std::to_string(b) + ".swatchbin"; }

// Roda f(i) para i em [0, n) em várias threads; para cedo se pedirem.
inline void em_paralelo(size_t n, const Pedido& p, const std::function<void(size_t)>& f) {
    std::atomic<size_t> next{0};
    auto work = [&] {
        if (p.fundo) SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
        for (size_t i; (i = next++) < n;) { if (p.parar && *p.parar) break; f(i); }
        if (p.fundo) SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END);
    };
    const unsigned k = std::max(1u, std::min<unsigned>(p.threads, unsigned(n ? n : 1)));
    std::vector<std::thread> th;
    for (unsigned i = 1; i < k; ++i) th.emplace_back(work);
    work();
    for (auto& t : th) t.join();
}

// dir = ...\fh3-mods\DevMenu
inline Resultado gerar_imagens(const std::wstring& media, const std::wstring& dir, const Pedido& p, const Log& log) {
    Resultado r;
    std::atomic<int> gerados{0}, falhas{0};
    auto parar = [&] { return p.parar && p.parar->load(); };
    bc7::g_cancelar = const_cast<std::atomic<bool>*>(p.parar);
    const std::wstring mi = dir + L"\\MinimapaInteiro", n0 = dir + L"\\MapaNitido\\Map_Australia", n1 = dir + L"\\MapaNitido\\Map_Australia_mip",
                       r0 = dir + L"\\MapaRelevo\\Map_Australia", r1 = dir + L"\\MapaRelevo\\Map_Australia_mip";
    // Depois de um pedido para parar, nada é gravado: o trabalho em andamento pode ter sido cortado no meio.
    auto grava = [&](const std::wstring& path, const Bytes& b) {
        if (parar()) return false;
        if (gravar_arquivo(path, b.data(), b.size())) { ++gerados; return true; }
        ++falhas; log("não gravei " + utf8(path)); return false;
    };

    // --- Minimapa inteiro (segundos)
    if (p.minimapa_inteiro && !parar()) {
        static const char* const kNomes[] = {"Minimap_OpacityMask", "Minimap_OpacityMask_MapOnly", "Minimap_OpacityMask_WithDestination",
                                             "Minimap_OpacityMask_MapOnly_WithDestination", "ANNA_Glow_On"};
        bool falta = false;
        for (const char* m : kNomes) if (!arquivo_pronto(mi + L"\\" + larga(m) + L".swatchbin", minimapa_imagens::kTamanho)) falta = true;
        if (!falta) r.prontos += 5;
        else {
            Zip z; Bytes map_only, dest, glow, out;
            if (!criar_pastas(mi) || !z.abrir(media + L"\\ui\\textures\\Anthem.zip") || !z.ler("HUD/Minimap_OpacityMask_MapOnly.swatchbin", map_only) ||
                !z.ler("HUD/Minimap_OpacityMask_WithDestination.swatchbin", dest) || !z.ler("HUD/ANNA_Glow_On.swatchbin", glow)) {
                log("minimapa inteiro: não li as imagens do jogo (ui\\textures\\Anthem.zip)"); ++falhas;
            } else {
                if (minimapa_imagens::mascara(map_only, nullptr, out)) { grava(mi + L"\\Minimap_OpacityMask.swatchbin", out); grava(mi + L"\\Minimap_OpacityMask_MapOnly.swatchbin", out); } else ++falhas;
                if (minimapa_imagens::mascara(map_only, &dest, out)) { grava(mi + L"\\Minimap_OpacityMask_WithDestination.swatchbin", out); grava(mi + L"\\Minimap_OpacityMask_MapOnly_WithDestination.swatchbin", out); } else ++falhas;
                if (minimapa_imagens::brilho(glow, out)) grava(mi + L"\\ANNA_Glow_On.swatchbin", out); else ++falhas;
            }
        }
    }

    // --- Mapa nítido: 64 tiles do nível 3 ampliados para 2048 e aguçados (~75 s de CPU cada) e as cópias com mipmaps
    const bool quer_nitido = p.nitido || p.relevo;   // o relevo é feito sobre os nítidos
    Zip mapa; Bytes modelo;
    bool mapa_ok = false;
    auto abrir_mapa = [&] {
        if (mapa_ok) return true;
        Zip mtn;
        mapa_ok = mapa.abrir(media + L"\\ui\\textures\\data_bound\\Map_Australia.zip") &&
                  mtn.abrir(media + L"\\ui\\textures\\data_bound\\Map_Mountain.zip") && mtn.ler("3-1-1.swatchbin", modelo);
        if (!mapa_ok) { log("mapa: não li Map_Australia.zip / Map_Mountain.zip do jogo"); ++falhas; }
        return mapa_ok;
    };
    if (quer_nitido && !parar()) {
        std::vector<std::pair<int, int>> falta, falta_mip;
        for (int a = 0; a < 8; ++a) for (int b = 0; b < 8; ++b) {
            const std::wstring nm = larga(nome_tile(3, a, b));
            if (!arquivo_pronto(n0 + L"\\" + nm, kTile2048)) falta.push_back({a, b}); else ++r.prontos;
            if (p.nitido && !arquivo_pronto(n1 + L"\\" + nm, kTile2048Mip)) falta_mip.push_back({a, b}); else if (p.nitido) ++r.prontos;
        }
        if ((!falta.empty() || !falta_mip.empty()) && abrir_mapa() && criar_pastas(n0) && (!p.nitido || criar_pastas(n1))) {
            if (!falta.empty()) log("mapa nítido: gerando " + std::to_string(falta.size()) + " tiles a partir do jogo (leva alguns minutos, em segundo plano)");
            em_paralelo(falta.size(), p, [&](size_t i) {
                const auto [a, b] = falta[i]; Bytes t, out;
                if (!mapa.ler(nome_tile(3, a, b).c_str(), t) || !bc7::upscale_tile(t, modelo, out)) { ++falhas; return; }
                grava(n0 + L"\\" + larga(nome_tile(3, a, b)), out);
            });
            if (p.nitido && !parar()) em_paralelo(falta_mip.size(), p, [&](size_t i) {
                const auto [a, b] = falta_mip[i]; Bytes t, out; std::string m;
                if (!ler_arquivo(n0 + L"\\" + larga(nome_tile(3, a, b)), t) || !mip::gera(t, out, &m)) { ++falhas; return; }
                grava(n1 + L"\\" + larga(nome_tile(3, a, b)), out);
            });
        }
    }

    // --- Mapa com relevo: 4 tiles do nível 1 (do jogo) e 64 do nível 3 (sobre os nítidos), e as cópias com mipmaps
    if (p.relevo && !parar()) {
        struct T { int l, a, b; };
        std::vector<T> todos, falta, falta_mip;
        for (int x = 0; x < 2; ++x) for (int y = 0; y < 2; ++y) todos.push_back({1, x, y});
        for (int x = 0; x < 8; ++x) for (int y = 0; y < 8; ++y) todos.push_back({3, x, y});
        for (const T& t : todos) {
            const std::wstring nm = larga(nome_tile(t.l, t.a, t.b));
            if (!arquivo_pronto(r0 + L"\\" + nm, t.l == 1 ? kTile1024 : kTile2048)) falta.push_back(t); else ++r.prontos;
            if (!arquivo_pronto(r1 + L"\\" + nm, t.l == 1 ? kTile1024Mip : kTile2048Mip)) falta_mip.push_back(t); else ++r.prontos;
        }
        if (!falta.empty() && abrir_mapa() && criar_pastas(r0)) {
            log("mapa com relevo: gerando " + std::to_string(falta.size()) + " tiles a partir do jogo (em segundo plano)");
            // alturas: rotas .owt da Austrália em ordem de nome (ASCII) e PVSSamplePoints.bin
            std::vector<std::string> nomes;
            {
                WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((media + L"\\openworld\\australia\\aitracks\\*.owt").c_str(), &fd);
                if (h != INVALID_HANDLE_VALUE) { do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) nomes.push_back(utf8(fd.cFileName)); } while (FindNextFileW(h, &fd)); FindClose(h); }
                std::sort(nomes.begin(), nomes.end());
            }
            std::vector<Bytes> rotas(nomes.size()); Bytes pvs;
            bool ok = !nomes.empty() && ler_arquivo(media + L"\\tracks\\australia\\PVSSamplePoints.bin", pvs);
            for (size_t i = 0; ok && i < nomes.size(); ++i) ok = ler_arquivo(media + L"\\openworld\\australia\\aitracks\\" + larga(nomes[i]), rotas[i]);
            std::vector<relevo::P> pts;
            ok = ok && relevo::junta_pontos(rotas, pvs, pts);
            rotas.clear(); pvs.clear();
            if (!ok) { log("mapa com relevo: não li as alturas do jogo (rotas .owt / PVSSamplePoints.bin)"); ++falhas; }
            else if (!parar()) {
                relevo::Malha malha;
                if (p.fundo) SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
                relevo::prepara(pts, malha);
                if (p.fundo) SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END);
                pts.clear(); pts.shrink_to_fit();
                em_paralelo(falta.size(), p, [&](size_t i) {
                    const T t = falta[i]; Bytes in, out;
                    const bool lido = t.l == 1 ? mapa.ler(nome_tile(1, t.a, t.b).c_str(), in) : ler_arquivo(n0 + L"\\" + larga(nome_tile(3, t.a, t.b)), in);
                    if (!lido || !relevo::tile(malha, t.l, t.a, t.b, in, out)) { ++falhas; return; }
                    grava(r0 + L"\\" + larga(nome_tile(t.l, t.a, t.b)), out);
                });
            }
        }
        if (!falta_mip.empty() && !parar() && criar_pastas(r1)) {
            em_paralelo(falta_mip.size(), p, [&](size_t i) {
                const T t = falta_mip[i]; Bytes in, out; std::string m;
                const std::wstring nm = larga(nome_tile(t.l, t.a, t.b));
                if (!ler_arquivo(r0 + L"\\" + nm, in)) { ++falhas; return; }
                // tile sem sombra = igual ao nítido: a cópia com mipmaps também é igual
                if (t.l == 3 && arquivo_pronto(n1 + L"\\" + nm, kTile2048Mip)) {
                    Bytes nit; if (ler_arquivo(n0 + L"\\" + nm, nit) && nit == in && ler_arquivo(n1 + L"\\" + nm, out) && out.size() == kTile2048Mip) { grava(r1 + L"\\" + nm, out); return; }
                }
                if (!mip::gera(in, out, &m)) { ++falhas; return; }
                grava(r1 + L"\\" + nm, out);
            });
        }
    }
    r.gerados = gerados; r.falhas = falhas; r.parado = parar();
    return r;
}

}  // namespace gerador
