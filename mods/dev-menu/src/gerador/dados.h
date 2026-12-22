// dados.h - arquivos de texto e de dados que o Dev Menu entrega ao jogo, montados a partir da cópia do jogo de quem
// instalou (antes eram gerados na compilação por scripts Perl em tools/ e ficavam dentro da DLL). Mesmo resultado byte a
// byte que os scripts: conferido em tests/gerador_teste.cpp.
//   vagas_byron_bay      tools/golias_patch.pl        EntityModel.zip  Entities/Australia/byron_bay_campaign_slots.xml
//   perfil_minimapa      tools/minimapa_patch.pl      UI.zip           MapProfiles/MapProfile*.xml
//   hud_anna             tools/minimapa_inclinacao.pl e minimapa_inteiro.pl   UI.zip  Controls/HUDAnnaControl.xaml
//   golias_asfalto       tools/golias_asfalto.pl      openworld/australia/aitracks/Route2500/4004/4005.owt, Route2500.nav
//   grid_asfalto         tools/grid_asfalto.pl        tracks/australia/ribbon_00/Australia_00.pvs e GameObjs.xml
// Cada função confere o que lê e devolve false (com o motivo em erro) se o arquivo do jogo não for o esperado.
#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace dados {

using Bytes = std::vector<uint8_t>;
inline std::string texto(const Bytes& b) { return std::string(b.begin(), b.end()); }
inline Bytes bytes(const std::string& s) { return Bytes(s.begin(), s.end()); }
inline uint32_t u32(const std::string& d, size_t o) { uint32_t v; std::memcpy(&v, d.data() + o, 4); return v; }
inline uint16_t u16(const std::string& d, size_t o) { uint16_t v; std::memcpy(&v, d.data() + o, 2); return v; }
inline void put32(std::string& d, size_t o, uint32_t v) { std::memcpy(&d[o], &v, 4); }
inline std::string pack32(uint32_t v) { return std::string(reinterpret_cast<const char*>(&v), 4); }
inline std::string pack16(uint16_t v) { return std::string(reinterpret_cast<const char*>(&v), 2); }
inline std::string packf(double v) { const float f = float(v); return std::string(reinterpret_cast<const char*>(&f), 4); }
inline size_t conta(const std::string& s, const std::string& a) { size_t n = 0; for (size_t p = s.find(a); p != std::string::npos; p = s.find(a, p + a.size())) ++n; return n; }
// troca a única ocorrência de a por b (falha se não houver exatamente uma)
inline bool troca(std::string& s, const std::string& a, const std::string& b) {
    if (conta(s, a) != 1) return false;
    s.replace(s.find(a), a.size(), b);
    return true;
}

// =============================================================================================== vagas de Byron Bay
// slot_17 (Golias, coleções 208/209) exigindo o festival no nível 1 em vez do 5; slot_18 nova = Golias (Asfalto),
// coleções 92501 (exibição) / 92502 (campeonato), nível 1. O arquivo (BXML) é reescrito a partir da árvore lida, e a
// reescrita sem mudanças confere byte a byte com o original.
struct Vagas { Bytes golias, golias_asfalto, so_asfalto; };

namespace bxml {
struct No { uint8_t fl = 0; std::string tag; std::vector<std::pair<std::string, std::string>> a; std::vector<No> c; };
struct Leitor {
    const std::string& d; size_t p; const std::vector<std::string>& s; bool ok = true;
    uint8_t byte() { if (p >= d.size()) { ok = false; return 0; } return uint8_t(d[p++]); }
    const std::string& str() { const uint8_t i = byte(); static const std::string vazio; if (i >= s.size()) { ok = false; return vazio; } return s[i]; }
    No no(int prof = 0) {
        No x; if (prof > 64) { ok = false; return x; }
        x.fl = byte(); x.tag = str();
        const int na = (x.fl & 2) ? byte() : 0;
        for (int i = 0; i < na && ok; ++i) { std::string k = str(); std::string v = str(); x.a.emplace_back(k, v); }
        if ((x.fl & 4) && ok) {
            if (p + 2 > d.size()) { ok = false; return x; }
            const unsigned nc = u16(d, p); p += 2;
            for (unsigned i = 0; i < nc && ok; ++i) x.c.push_back(no(prof + 1));
        }
        return x;
    }
};
inline bool build(const std::vector<std::string>& strs, const std::vector<No>& roots, std::string& out) {
    std::map<std::string, size_t> ix;
    for (size_t i = 0; i < strs.size(); ++i) ix.emplace(strs[i], i);
    bool ok = true;
    auto idx = [&](const std::string& t) -> char { auto it = ix.find(t); if (it == ix.end() || it->second > 255) { ok = false; return 0; } return char(it->second); };
    std::string body;
    auto enc = [&](auto&& self, const No& x) -> void {
        body += char(x.fl); body += idx(x.tag);
        if (x.fl & 2) { body += char(x.a.size()); for (auto& kv : x.a) { body += idx(kv.first); body += idx(kv.second); } }
        if (x.fl & 4) { body += pack16(uint16_t(x.c.size())); for (auto& c : x.c) self(self, c); }
    };
    for (auto& r : roots) enc(enc, r);
    std::string st;
    for (auto& s : strs) { st += pack16(uint16_t(s.size())); st += s; }
    out = std::string("BXML") + char(2) + pack32(uint32_t(strs.size())) + pack32(uint32_t(st.size())) + st + char(roots.size()) + body;
    return ok;
}
inline const std::string* attr(const No& x, const char* k) { for (auto& kv : x.a) if (kv.first == k) return &kv.second; return nullptr; }
inline std::vector<No*> find_slot(No& r, const char* id) {
    std::vector<No*> m;
    for (auto& c : r.c) { const std::string* v = attr(c, "id"); if (c.tag == "entity" && v && *v == id) m.push_back(&c); }
    return m;
}
inline No* prop(No& x, const char* comp, const char* id) {
    No* r = nullptr; int n = 0;
    for (auto& c : x.c) { const std::string* a = attr(c, "component"); const std::string* b = attr(c, "id");
        if (c.tag == "property" && a && *a == comp && b && *b == id) { r = &c; ++n; } }
    return n == 1 ? r : nullptr;
}
inline bool setv(No* x, const char* v) { if (!x) return false; for (auto& kv : x->a) if (kv.first == "value") { kv.second = v; return true; } return false; }
inline bool value_is(No* x, const char* v) { const std::string* a = x ? attr(*x, "value") : nullptr; return a && *a == v; }
}  // namespace bxml

inline bool vagas_byron_bay(const Bytes& original, Vagas& out, std::string& erro) {
    using namespace bxml;
    const std::string d = texto(original);
    if (d.size() < 14 || d.compare(0, 4, "BXML") != 0 || uint8_t(d[4]) != 2) { erro = "não é BXML"; return false; }
    const uint32_t n = u32(d, 5), slen = u32(d, 9);
    size_t p = 13; std::vector<std::string> s;
    for (uint32_t i = 0; i < n; ++i) {
        if (p + 2 > d.size()) { erro = "tabela de strings cortada"; return false; }
        const uint16_t l = u16(d, p);
        if (p + 2 + l > d.size()) { erro = "tabela de strings cortada"; return false; }
        s.push_back(d.substr(p + 2, l)); p += 2 + l;
    }
    if (p - 13 != slen) { erro = "tamanho da tabela de strings inesperado"; return false; }
    if (n > 250) { erro = "tabela de strings grande demais"; return false; }
    Leitor r{d, p, s};
    std::vector<No> roots; const unsigned nr = r.byte();
    for (unsigned i = 0; i < nr && r.ok; ++i) roots.push_back(r.no());
    if (!r.ok || r.p != d.size()) { erro = "formato inesperado"; return false; }
    std::string re;
    if (!build(s, roots, re) || re != d) { erro = "reescrita sem mudanças difere do original"; return false; }
    if (roots.size() != 1 || roots[0].tag != "entity_group") { erro = "esperava 1 grupo raiz"; return false; }
    {
        auto g = find_slot(roots[0], "slot_17");
        if (g.size() != 1) { erro = "slot_17 não encontrada (ou repetida)"; return false; }
        if (!find_slot(roots[0], "slot_18").empty()) { erro = "slot_18 já existe no jogo"; return false; }
        No* s17 = g[0];
        if (!value_is(prop(*s17, "template_race_exhibition", "CareerRaceCollectionId"), "208") ||
            !value_is(prop(*s17, "template_race_collection", "CareerRaceCollectionId"), "209") ||
            !value_is(prop(*s17, "festival_site_requirements", "Level"), "5") || s17->c.size() != 3) {
            erro = "slot_17 não é a da Golias (coleções 208/209, nível 5)"; return false;
        }
    }
    std::vector<std::string> s2 = s;
    for (const char* t : {"1", "slot_18", "92501", "92502"}) if (std::find(s.begin(), s.end(), t) == s.end()) s2.push_back(t);
    auto with_asphalt = [&](const No& base, No& x) -> bool {
        x = base;
        No n18 = *find_slot(x, "slot_17")[0];
        for (auto& kv : n18.a) if (kv.first == "id") kv.second = "slot_18";
        if (!setv(prop(n18, "festival_site_requirements", "Level"), "1") ||
            !setv(prop(n18, "template_race_exhibition", "CareerRaceCollectionId"), "92501") ||
            !setv(prop(n18, "template_race_collection", "CareerRaceCollectionId"), "92502")) return false;
        x.c.push_back(n18);
        return true;
    };
    No lvl1 = roots[0];
    if (!setv(prop(*find_slot(lvl1, "slot_17")[0], "festival_site_requirements", "Level"), "1")) { erro = "slot_17 sem nível"; return false; }
    No a1, a2; std::string o1, o2, o3;
    if (!with_asphalt(lvl1, a1) || !with_asphalt(roots[0], a2) ||
        !build(s, {lvl1}, o1) || !build(s2, {a1}, o2) || !build(s2, {a2}, o3)) { erro = "string sem índice"; return false; }
    out.golias = bytes(o1); out.golias_asfalto = bytes(o2); out.so_asfalto = bytes(o3);
    return true;
}

// =============================================================================================== perfis do minimapa
// Copia o PRIMEIRO <Group name="background" > ... </Group> do perfil do mapa grande (sem os <VisibleRange .../>) para o fim
// do perfil do minimapa (fica embaixo das estradas e dos ícones).
inline bool espaco(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }
inline bool perfil_minimapa(const Bytes& mapa, const Bytes& hud, Bytes& out, std::string& erro) {
    const std::string m = texto(mapa); std::string h = texto(hud);
    const size_t a = m.find("<Group name=\"background\" >");
    const size_t b = a == std::string::npos ? a : m.find("</Group>", a);
    if (b == std::string::npos) { erro = "camada background não encontrada"; return false; }
    std::string bg = m.substr(a, b + 8 - a);
    if (bg.find("type=\"tiles\"") == std::string::npos || bg.find("Data_Bound\\Map_") == std::string::npos) { erro = "background sem tiles"; return false; }
    // s{\s*<VisibleRange [^>]*/>}{}g
    for (size_t p = 0; (p = bg.find("<VisibleRange ", p)) != std::string::npos;) {
        size_t e = p + 14; while (e < bg.size() && bg[e] != '>') ++e;
        if (e >= bg.size() || bg[e - 1] != '/') { p = e; continue; }
        size_t s0 = p; while (s0 > 0 && espaco(bg[s0 - 1])) --s0;
        bg.erase(s0, e + 1 - s0); p = s0;
    }
    if (h.find("name=\"background\"") != std::string::npos) { erro = "o minimapa já tem background"; return false; }
    if (conta(h, "</Profile>") != 1) { erro = "esperava 1 perfil"; return false; }
    size_t q = h.find("</Profile>"); while (q > 0 && espaco(h[q - 1])) --q;
    h.insert(q, "\r\n\r\n    <!-- Desbloqueio de Menus: fundo do mapa grande no minimapa -->\r\n    " + bg);
    out = bytes(h);
    return true;
}

// =============================================================================================== HUD do minimapa
// Inclinado: MinElevation/MaxElevation 60 -> <graus>. Inteiro: aro completo e botão ANNA no canto inferior direito.
struct HudAnna { Bytes inclinado, inteiro60, inteiro_incl; };
inline bool troca_elevacao(std::string& x, const std::string& k, const std::string& graus) {
    const std::string a = k + "=\"60.0\"";
    size_t n = 0, at = std::string::npos;
    for (size_t p = x.find(a); p != std::string::npos; p = x.find(a, p + 1)) {
        const char c = p ? x[p - 1] : ' ';
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_') continue;   // \b
        ++n; if (at == std::string::npos) at = p;
    }
    if (n != 1) return false;
    x.replace(at, a.size(), k + "=\"" + graus + "\"");
    return true;
}
inline bool hud_anna(const Bytes& original, const std::string& graus, HudAnna& out, std::string& erro) {
    const std::string x0 = texto(original);
    std::string x = x0;
    if (conta(x, "<local:MapViewControllerTrackingMiniMap ") != 1) { erro = "esperava 1 MapViewControllerTrackingMiniMap"; return false; }
    if (!troca_elevacao(x, "MinElevation", graus) || !troca_elevacao(x, "MaxElevation", graus)) { erro = "elevação do minimapa não é 60"; return false; }
    out.inclinado = bytes(x);
    x = x0;
    bool ok = troca(x, "<Setter Property=\"StartAngle\" Value=\"213\"/>", "<Setter Property=\"StartAngle\" Value=\"180\"/>") &&
              troca(x, "<Setter Property=\"EndAngle\" Value=\"148\"/>", "<Setter Property=\"EndAngle\" Value=\"180\"/>");
    // O Extra Options (winmm.dll) troca, ao carregar, o bloco <Decorator x:Name="HUDAnnaControl_ANNAStatus" ...</Decorator> por
    // uma cópia própria com a posição do jogo. Por isso o deslocamento fica num Grid em volta, que ele não toca. No Grid,
    // A_Brush_Outline vira a imagem Blank do jogo: o brilho de aro que o Extra Options põe ao lado do botão sairia deslocado.
    ok = ok && troca(x, "<Decorator x:Name=\"HUDAnnaControl_ANNAStatus\"",
                     "<Grid x:Name=\"DevMenuAnna\" Margin=\"184,0,0,-4\"><Grid.Resources><ImageBrush x:Key=\"A_Brush_Outline\" "
                     "ImageSource=\"/ForzaUI;component/Textures/Anthem/Blank.png\"/></Grid.Resources><Decorator x:Name=\"HUDAnnaControl_ANNAStatus\"");
    if (ok) {
        const size_t i = x.find("<Decorator x:Name=\"HUDAnnaControl_ANNAStatus\""), j = i == std::string::npos ? i : x.find("</Decorator>", i);
        if (j == std::string::npos || x.substr(i + 1, j - i).find("<Decorator") != std::string::npos) ok = false;
        else x.insert(j + 12, "</Grid>");
    }
    ok = ok && troca(x, "Margin=\"57,0,0,-10\"", "Margin=\"241,0,0,-14\"") &&
         troca(x, "x:Name=\"HUDAnnaControl_EdgeGlowANNAOnly\" Style=\"{StaticResource A_Style_FrameworkElement_ShowIfANNAOnly}\"",
               "x:Name=\"HUDAnnaControl_EdgeGlowANNAOnly\" Style=\"{StaticResource A_Style_FrameworkElement_HideIfMapOnly}\"") &&
         // 1.20.3: azul da ANNA (brilho do aro e do botão, opção destacada e escolhida) no ciano do câmbio e do nitro.
         troca(x, "<Color x:Key=\"A_Color_Minimap_EdgeActive\">#FF00d2ff</Color>", "<Color x:Key=\"A_Color_Minimap_EdgeActive\">#FF00FEEB</Color>") &&
         troca(x, "<Color x:Key=\"A_Color_ItemSelected\">#FF00c6ff</Color>", "<Color x:Key=\"A_Color_ItemSelected\">#FF00FEEB</Color>") &&
         troca(x, "<Color x:Key=\"A_Color_ItemHighlighted\">#FF00c6ff</Color>", "<Color x:Key=\"A_Color_ItemHighlighted\">#FF00FEEB</Color>");
    if (!ok) { erro = "layout do minimapa diferente do esperado"; return false; }
    out.inteiro60 = bytes(x);
    if (!troca(x, "MinElevation=\"60.0\"", "MinElevation=\"" + graus + "\"") || !troca(x, "MaxElevation=\"60.0\"", "MaxElevation=\"" + graus + "\"")) {
        erro = "elevação do minimapa não é 60"; return false;
    }
    out.inteiro_incl = bytes(x);
    return true;
}

// =============================================================================================== Golias (Asfalto)
// A Golias (Route2500) com o trecho na areia da praia trocado pelo asfalto paralelo (Route4004, invertida) e a curva do T
// pela Route4005; linha de traçado refeita numa curva só; .nav com largada/chegada no asfalto, grid de 16, checkpoints
// novos e os nós da rede do minimapa levados para o asfalto. Toda a conta é em double, como no Perl; só o que vai para o
// arquivo vira float. Detalhes de cada passo nos comentários de tools/golias_asfalto.pl (história 1.11-1.16.2).
namespace golias {
struct Pt { double f[8]; uint32_t u[4]; };
using Rota = std::vector<Pt>;
inline bool load(const std::string& d, Rota& p) {
    if (d.size() < 0x60 + 16 || d.compare(0, 4, "FTWO") != 0 || u32(d, 4) != 3) return false;
    const uint32_t n = u32(d, 0x50);
    if (d.size() != 0x60 + size_t(n) * 48 + 16 || u32(d, 0x24) != n) return false;
    if (d.compare(d.size() - 16, 16, d, 0, 16) != 0) return false;
    p.resize(n);
    for (uint32_t i = 0; i < n; ++i) {
        const char* q = d.data() + 0x60 + size_t(i) * 48;
        for (int k = 0; k < 8; ++k) { float f; std::memcpy(&f, q + 4 * k, 4); p[i].f[k] = f; }
        std::memcpy(p[i].u, q + 32, 16);
    }
    return true;
}
inline std::string pack_pt(const Pt& p) { std::string s; for (int k = 0; k < 8; ++k) s += packf(p.f[k]); for (int k = 0; k < 4; ++k) s += pack32(p.u[k]); return s; }
inline double sq(double x) { return x * x; }
inline double dist(const double* a, const double* b) { return std::sqrt(sq(a[0] - b[0]) + sq(a[2] - b[2])); }
inline double dist(const Pt& a, const Pt& b) { return dist(a.f, b.f); }
inline long sv(const Pt& p) { long x = long(p.u[1] & 0xFFFF); if (x > 32767) x -= 65536; return x; }
inline bool setv(Pt& p, double v) {
    long x = long(v + (v < 0 ? -0.5 : 0.5));
    if (x > 28000) x = 28000;
    if (x < -28000) x = -28000;
    if ((p.u[1] & 0xFFFF0000u) != 0) return false;
    p.u[1] = uint32_t(x) & 0xFFFF;
    return true;
}
inline double hw(const Pt& p) { return std::sqrt(sq(p.f[4]) + sq(p.f[6])); }
struct Near { int i; double d; };
inline Near nearest(const Rota& p, double x, double z, int lo, int hi) {
    int bi = -1; double bd = 1e30;
    for (int i = lo; i <= hi; ++i) { const double q = sq(p[size_t(i)].f[0] - x) + sq(p[size_t(i)].f[2] - z); if (q < bd) { bi = i; bd = q; } }
    return {bi, std::sqrt(bd)};
}
struct Arcs { std::vector<double> L; double T = 0; };
inline Arcs arcs(const Rota& p) {
    Arcs a; a.L.push_back(0);
    for (size_t i = 1; i < p.size(); ++i) a.L.push_back(a.L.back() + dist(p[i - 1], p[i]));
    a.T = a.L.back() + dist(p.back(), p[0]);
    return a;
}
struct At { double c[3], t[2], v[2]; int i; };
inline At at(const Rota& p, const Arcs& A, double s) {
    const double T = A.T; const auto& L = A.L;
    s -= T * std::trunc(s / T); if (s < 0) s += T;
    size_t lo = 0, hi = p.size() - 1;
    while (hi - lo > 1) { const size_t m = (lo + hi) >> 1; if (L[m] <= s) lo = m; else hi = m; }
    const size_t i = L[hi] <= s ? hi : lo, j = (i + 1) % p.size();
    const double seg = (j ? L[j] : T) - L[i], u = seg > 0 ? (s - L[i]) / seg : 0;
    const Pt& a = p[i]; const Pt& b = p[j];
    At r; r.i = int(i);
    for (int k = 0; k < 3; ++k) r.c[k] = a.f[k] + (b.f[k] - a.f[k]) * u;
    r.t[0] = b.f[0] - a.f[0]; r.t[1] = b.f[2] - a.f[2];
    double tl = std::sqrt(sq(r.t[0]) + sq(r.t[1])); if (tl == 0) tl = 1;
    r.t[0] /= tl; r.t[1] /= tl;
    r.v[0] = a.f[4]; r.v[1] = a.f[6];
    double vl = std::sqrt(sq(r.v[0]) + sq(r.v[1])); if (vl == 0) vl = 1;
    r.v[0] /= vl; r.v[1] /= vl;
    return r;
}
inline std::string vec4(double x, double y, double z) { return packf(x) + packf(y) + packf(z) + packf(0); }
}  // namespace golias

inline bool golias_asfalto(const Bytes& owt2500, const Bytes& owt4004, const Bytes& owt4005, const Bytes& nav2500,
                           Bytes& owt_out, Bytes& nav_out, std::string& erro) {
    using namespace golias;
    const std::string gd = texto(owt2500);
    Rota g, r, r5;
    if (!load(gd, g) || !load(texto(owt4004), r) || !load(texto(owt4005), r5)) { erro = "rota .owt fora do formato FTWO v3"; return false; }
    if (g.size() != 23018 || r.size() != 5658 || r5.size() != 4087) { erro = "rotas 2500/4004/4005 com tamanho inesperado"; return false; }
    const int S = 273, R = 1370;
    if (!(dist(g[S], r[R]) < 1.0)) { erro = "emenda sul: as rotas não coincidem"; return false; }
    const int K = 971;
    const int J1 = nearest(r5, r[K].f[0], r[K].f[2], 2900, 3100).i;
    if (dist(r5[size_t(J1)], r[K]) > 0.5) { erro = "T: 4005 longe da 4004"; return false; }
    const int J2 = 4080;
    const Near n2 = nearest(g, r5[J2].f[0], r5[J2].f[2], 1950, 2150);
    if (dist(r5[J2], g[size_t(n2.i)]) > 1.0) { erro = "T: 4005 não encontra a Golias"; return false; }
    const int N = n2.i + 1;
    if (!(dist(r[0], g[1920]) < 50)) { erro = "emenda norte inesperada"; return false; }

    Rota o(g.begin(), g.begin() + S);
    for (int i = R; i >= K; --i) { Pt q = r[size_t(i)]; q.f[4] = -q.f[4]; q.f[5] = -q.f[5]; q.f[6] = -q.f[6]; o.push_back(q); }
    const int E = int(o.size()) - 1;
    for (int i = J1 + 1; i <= J2; ++i) o.push_back(r5[size_t(i)]);
    const int T5 = int(o.size()) - 1;
    int side;
    { const Pt& a = g[size_t(N)]; const Pt& b = g[size_t(N) + 1]; side = ((b.f[0] - a.f[0]) * a.f[6] - (b.f[2] - a.f[2]) * a.f[4]) > 0 ? 1 : -1; }
    o.insert(o.end(), g.begin() + N, g.end());

    std::vector<double> val(o.size());
    for (size_t i = 0; i < o.size(); ++i) val[i] = double(sv(o[i]));
    {   // Route4005 no trecho da 4004
        std::vector<double> src(o.size()); std::vector<char> def(o.size(), 0); int cov = 0;
        for (int i = S; i <= E; ++i) {
            const Pt& a = o[size_t(i)]; int bj = -1; double bd = 1e30;
            for (size_t j = 0; j < r5.size(); ++j) { const double q = sq(r5[j].f[0] - a.f[0]) + sq(r5[j].f[2] - a.f[2]); if (q < bd) { bj = int(j); bd = q; } }
            const Pt& q = r5[size_t(bj)];
            const bool same = q.f[4] * a.f[4] + q.f[6] * a.f[6] > 0;
            if (std::sqrt(bd) < 2.0 && same && hw(q) > 1) { src[size_t(i)] = double(sv(q)) * hw(q) / hw(a); def[size_t(i)] = 1; ++cov; }
        }
        if (cov < 40) { erro = "Route4005 quase não cobre o asfalto"; return false; }
        std::vector<double> dd(o.size(), 1e9); double run = 1e9;
        for (int i = S; i <= E; ++i) { run = def[size_t(i)] ? run + 1 : 0; dd[size_t(i)] = run; }
        run = 1e9;
        for (int i = E; i >= S; --i) { run = def[size_t(i)] ? run + 1 : 0; dd[size_t(i)] = dd[size_t(i)] < run ? dd[size_t(i)] : run; }
        for (int i = S; i <= E; ++i) {
            const double neg = double(-sv(r[size_t(R - (i - S))]));
            const double w = def[size_t(i)] ? (dd[size_t(i)] >= 50 ? 1 : dd[size_t(i)] / 50) : 0;
            val[size_t(i)] = w * (def[size_t(i)] ? src[size_t(i)] : 0) + (1 - w) * neg;
        }
    }
    {   // emenda sul
        const int hi = R + 400 < int(r.size()) - 1 ? R + 400 : int(r.size()) - 1;
        for (int i = S - 100; i <= S - 1; ++i) {
            const Pt& a = o[size_t(i)]; int bj = -1; double bd = 1e30;
            for (int j = R; j <= hi; ++j) { const double q = sq(r[size_t(j)].f[0] - a.f[0]) + sq(r[size_t(j)].f[2] - a.f[2]); if (q < bd) { bj = j; bd = q; } }
            if (std::sqrt(bd) > 2.5) { erro = "emenda sul: 4004 longe da Golias"; return false; }
            double u = double(i - (S - 100)) / 100; u = u * u * (3 - 2 * u);
            val[size_t(i)] = (1 - u) * val[size_t(i)] + u * double(-sv(r[size_t(bj)]));
        }
    }
    {   // fim da 4005
        int f = -1;
        for (int i = E + 1; i <= T5; ++i) { if (nearest(g, o[size_t(i)].f[0], o[size_t(i)].f[2], 1900, 2150).d < 1.5) { f = i; break; } }
        if (f < 0 || T5 - f < 20) { erro = "T: a 4005 não anda junto da Golias antes de acabar"; return false; }
        for (int i = f; i <= T5; ++i) {
            const int gi = nearest(g, o[size_t(i)].f[0], o[size_t(i)].f[2], 1900, 2150).i;
            double u = double(i - f + 1) / double(T5 - f + 2); u = u * u * (3 - 2 * u);
            val[size_t(i)] = (1 - u) * val[size_t(i)] + u * double(sv(g[size_t(gi)])) * hw(g[size_t(gi)]) / hw(o[size_t(i)]);
        }
    }
    auto ease_seam = [&](int b, int dir, const Rota& ref, int lo, int hi) -> bool {
        double off = 0, w = 0;
        for (int k = 1; k <= 3; ++k) {
            const Pt& p = o[size_t(b - k * dir)]; const int i = nearest(ref, p.f[0], p.f[2], lo, hi).i; const Pt& q = ref[size_t(i)]; const double h = hw(q);
            if (!(q.f[4] * p.f[4] + q.f[6] * p.f[6] > 0)) return false;
            off += ((p.f[0] - q.f[0]) * q.f[4] + (p.f[2] - q.f[2]) * q.f[6]) / h / 3; w += hw(p) / h / 3;
        }
        if (std::fabs(off) > 2) return false;
        for (int k = 0; k <= 44; ++k) {
            const int i = b + k * dir; double s = 1 - double(k) / 45; s = s * s * (3 - 2 * s);
            Pt p = o[size_t(i)]; const double hh = hw(p); const double v0 = p.f[4] / hh, v1 = p.f[6] / hh;
            p.f[0] += v0 * off * s; p.f[2] += v1 * off * s; const double fm = 1 + (w - 1) * s;
            for (int c = 4; c <= 6; ++c) p.f[c] *= fm;
            o[size_t(i)] = p;
        }
        return true;
    };
    if (!ease_seam(S - 1, -1, g, S - 30, S + 30) || !ease_seam(E + 1, 1, r5, J1 - 30, J1 + 30) || !ease_seam(T5 + 1, 1, g, N - 30, N + 30)) {
        erro = "emenda: degrau grande demais ou sentidos diferentes"; return false;
    }
    {   // smooth_line(S - 130, T5 + 200): curva de menor curvatura dentro da pista (ADMM, matriz de 5 diagonais)
        const int a = S - 130, b = T5 + 200, m = b - a + 1; const size_t M = size_t(m);
        std::vector<double> c0(M), c1(M), u0(M), u1(M), lim(M), d(M);
        for (int k = 0; k < m; ++k) {
            const Pt& p = o[size_t(a + k)]; const double h = hw(p);
            c0[size_t(k)] = p.f[0]; c1[size_t(k)] = p.f[2]; u0[size_t(k)] = p.f[4] / h; u1[size_t(k)] = p.f[6] / h;
            lim[size_t(k)] = (h > 6.5 ? 0.865 : 0.8) * h; d[size_t(k)] = val[size_t(a + k)] / 32767 * h;
        }
        const std::vector<double> fix = d;
        std::vector<char> fr(M); for (int k = 0; k < m; ++k) fr[size_t(k)] = k >= 3 && k < m - 3;
        const double rho = 1e-3;
        std::vector<double> z(M), w(size_t(m), 0.0);
        for (int k = 0; k < m; ++k) { double x = d[size_t(k)]; if (x > lim[size_t(k)]) x = lim[size_t(k)]; if (x < -lim[size_t(k)]) x = -lim[size_t(k)]; z[size_t(k)] = x; }
        const double* cc[2] = {c0.data(), c1.data()}; const double* uu[2] = {u0.data(), u1.data()};
        for (int round = 1; round <= 4; ++round) {
            std::vector<double> L0(M), L1(M), h(size_t(m) - 1);
            for (int k = 0; k < m; ++k) { L0[size_t(k)] = c0[size_t(k)] + d[size_t(k)] * u0[size_t(k)]; L1[size_t(k)] = c1[size_t(k)] + d[size_t(k)] * u1[size_t(k)]; }
            for (int k = 0; k + 1 < m; ++k) h[size_t(k)] = std::sqrt(sq(L0[size_t(k) + 1] - L0[size_t(k)]) + sq(L1[size_t(k) + 1] - L1[size_t(k)]));
            std::vector<std::array<double, 3>> A(size_t(m), {0, 0, 0}); std::vector<double> rhs(size_t(m), 0.0);
            for (int i = 1; i <= m - 2; ++i) {
                const double p = 1 / h[size_t(i) - 1], q = 1 / h[size_t(i)], W = 2 / (h[size_t(i) - 1] + h[size_t(i)]);
                const double f[3] = {p, -p - q, q};
                for (int x = 0; x < 2; ++x) {
                    double k0 = 0; for (int t = 0; t < 3; ++t) k0 += f[t] * cc[x][i - 1 + t];
                    double j[3]; for (int t = 0; t < 3; ++t) j[t] = f[t] * uu[x][i - 1 + t];
                    for (int s = 0; s < 3; ++s) { rhs[size_t(i - 1 + s)] -= W * j[s] * k0; for (int t = s; t < 3; ++t) A[size_t(i - 1 + s)][size_t(t - s)] += W * j[s] * j[t]; }
                }
            }
            for (int i = 0; i < m; ++i) for (int k = 1; k <= 2; ++k) {
                const int j = i + k; if (j >= m) continue;
                if (fr[size_t(i)] && !fr[size_t(j)]) { rhs[size_t(i)] -= A[size_t(i)][size_t(k)] * fix[size_t(j)]; A[size_t(i)][size_t(k)] = 0; }
                else if (!fr[size_t(i)] && fr[size_t(j)]) { rhs[size_t(j)] -= A[size_t(i)][size_t(k)] * fix[size_t(i)]; A[size_t(i)][size_t(k)] = 0; }
                else if (!fr[size_t(i)]) A[size_t(i)][size_t(k)] = 0;
            }
            for (int i = 0; i < m; ++i) { if (fr[size_t(i)]) A[size_t(i)][0] += rho; else { A[size_t(i)] = {1, 0, 0}; rhs[size_t(i)] = fix[size_t(i)]; } }
            std::vector<double> D(M), l1(M), l2(M);
            for (int i = 0; i < m; ++i) {
                const double e2 = i > 1 ? A[size_t(i) - 2][2] / D[size_t(i) - 2] : 0;
                const double e1 = i > 0 ? (A[size_t(i) - 1][1] - (i > 1 ? e2 * D[size_t(i) - 2] * l1[size_t(i) - 1] : 0)) / D[size_t(i) - 1] : 0;
                D[size_t(i)] = A[size_t(i)][0] - (i > 0 ? e1 * e1 * D[size_t(i) - 1] : 0) - (i > 1 ? e2 * e2 * D[size_t(i) - 2] : 0);
                l1[size_t(i)] = e1; l2[size_t(i)] = e2;
            }
            double res = 0; std::vector<double> y(M);
            for (int it = 1; it <= 500; ++it) {
                for (int i = 0; i < m; ++i) {
                    double v = rhs[size_t(i)] + (fr[size_t(i)] ? rho * (z[size_t(i)] - w[size_t(i)]) : 0);
                    if (i > 0) v -= l1[size_t(i)] * y[size_t(i) - 1];
                    if (i > 1) v -= l2[size_t(i)] * y[size_t(i) - 2];
                    y[size_t(i)] = v;
                }
                for (int i = m - 1; i >= 0; --i) {
                    double v = y[size_t(i)] / D[size_t(i)];
                    if (i + 1 < m) v -= l1[size_t(i) + 1] * d[size_t(i) + 1];
                    if (i + 2 < m) v -= l2[size_t(i) + 2] * d[size_t(i) + 2];
                    d[size_t(i)] = v;
                }
                res = 0;
                for (int i = 3; i <= m - 4; ++i) {
                    const double v = 1.7 * d[size_t(i)] - 0.7 * z[size_t(i)] + w[size_t(i)];
                    const double q = v > lim[size_t(i)] ? lim[size_t(i)] : v < -lim[size_t(i)] ? -lim[size_t(i)] : v;
                    w[size_t(i)] = v - q; z[size_t(i)] = q; const double e = std::fabs(d[size_t(i)] - q); if (e > res) res = e;
                }
            }
            if (round == 4 && res > 0.05) { erro = "linha: cálculo não convergiu"; return false; }
        }
        for (int k = 3; k <= m - 4; ++k) val[size_t(a + k)] = d[size_t(k)] * 32767 / hw(o[size_t(a + k)]);
    }
    for (size_t i = 0; i < o.size(); ++i) {
        if (val[i] == double(sv(o[i]))) continue;
        if (!setv(o[i], val[i])) { erro = "valor da linha: bits altos inesperados"; return false; }
    }
    for (size_t i = 1; i < o.size(); ++i) {
        const double dd = dist(o[i - 1], o[i]);
        if (dd > 4.0 || dd < 0.3) { erro = "salto entre pontos da rota nova"; return false; }
        const Pt& a = o[i - 1]; const Pt& b = o[i];
        const int s = ((b.f[0] - a.f[0]) * a.f[6] - (b.f[2] - a.f[2]) * a.f[4]) > 0 ? 1 : -1;
        if (s != side) { erro = "vetor lateral troca de lado"; return false; }
    }
    const size_t n = o.size();
    std::string hdr = gd.substr(0, 0x60);
    put32(hdr, 0x0C, uint32_t(0x60 + n * 48 + 16 - 32));
    put32(hdr, 0x24, uint32_t(n));
    put32(hdr, 0x50, uint32_t(n));
    put32(hdr, 0x08, u32(gd, 8) ^ 0x00A5F417u);   // id próprio (o jogo só compara ids iguais)

    // .nav: rede da IA (WVAN) igual; bloco RVAN no fim refeito.
    std::string nav = texto(nav2500);
    if (nav.size() < 0x80 || nav.compare(0, 4, "WVAN") != 0) { erro = "Route2500.nav: não é WVAN"; return false; }
    const size_t ri = nav.find("RVAN");
    if (ri == std::string::npos || ri == 0 || u32(nav, 12) != ri - 0x20) { erro = "Route2500.nav: sem bloco RVAN no lugar esperado"; return false; }
    const std::string rb = nav.substr(ri);
    if (rb.size() < 0x60 + 16 || u32(rb, 4) != 0x102 || u32(rb, 12) != rb.size() - 0x20 || rb.compare(rb.size() - 16, 16, rb, 0, 16) != 0) {
        erro = "RVAN: versão/tamanho inesperados"; return false;
    }
    const uint32_t ngate = u32(rb, 0x48), nmark = u32(rb, 0x4C);
    if (ngate != 96 || nmark != 18) { erro = "RVAN: esperava 96 checkpoints e 18 marcas"; return false; }
    const size_t mk0 = 0x60 + size_t(ngate) * 0x60, st0 = mk0 + size_t(nmark) * 48;
    if (st0 > rb.size() - 16) { erro = "RVAN: cortado"; return false; }
    struct Mk { double pos[3], dir[3]; uint32_t so; };
    std::vector<Mk> mk(nmark);
    for (uint32_t k = 0; k < nmark; ++k) {
        const char* q = rb.data() + mk0 + size_t(k) * 48;
        for (int c = 0; c < 3; ++c) { float f; std::memcpy(&f, q + 4 * c, 4); mk[k].pos[c] = f; std::memcpy(&f, q + 16 + 4 * c, 4); mk[k].dir[c] = f; }
        std::memcpy(&mk[k].so, q + 32, 4);
    }
    auto mname = [&](uint32_t so) { const size_t p0 = st0 + so; if (p0 >= rb.size()) return std::string(); size_t e = rb.find('\0', p0); if (e == std::string::npos) e = rb.size(); return rb.substr(p0, e - p0); };
    if (mname(mk[0].so) != "finish_line" || mname(mk[17].so) != "start_line" || mname(mk[1].so) != "start_location_000") {
        erro = "RVAN: marcas fora da ordem esperada"; return false;
    }
    const Arcs Ag = arcs(g), Ao = arcs(o);
    if (!(dist(g.back(), g[0]) < 4)) { erro = "a rota não fecha"; return false; }
    struct On { double s, lat, dy; int i; };
    auto on_golias = [&](const double* P) -> On {
        const int i = nearest(g, P[0], P[2], 0, int(g.size()) - 1).i; const size_t j = (size_t(i) + 1) % g.size();
        double t0 = g[j].f[0] - g[size_t(i)].f[0], t1 = g[j].f[2] - g[size_t(i)].f[2]; const double tl = std::sqrt(sq(t0) + sq(t1)); t0 /= tl; t1 /= tl;
        const double dx = P[0] - g[size_t(i)].f[0], dz = P[2] - g[size_t(i)].f[2]; const double al = dx * t0 + dz * t1;
        double v0 = g[size_t(i)].f[4], v1 = g[size_t(i)].f[6]; const double vl = std::sqrt(sq(v0) + sq(v1)); v0 /= vl; v1 /= vl;
        return {Ag.L[size_t(i)] + al, dx * v0 + dz * v1, P[1] - g[size_t(i)].f[1], i};
    };
    const int Nn = int(o.size()) - (int(g.size()) - N);
    const On st = on_golias(mk[17].pos);
    if (!(st.i > S && st.i < N)) { erro = "largada da Golias fora do trecho trocado"; return false; }
    const Near so = nearest(o, 4282.852, -4696.679, S, Nn - 1);
    if (so.d > 3) { erro = "pórtico 4005 longe da rota nova"; return false; }
    const int So = so.i;
    const double sd = dist(o[size_t(So)].f, mk[17].pos);
    if (sd < 300) { erro = "largada nova perto demais da original"; return false; }
    const double s0 = Ao.L[size_t(So)];
    if (!(s0 - Ao.L[size_t(S)] > 250 && Ao.L[size_t(Nn)] - s0 > 100)) { erro = "largada nova perto demais das emendas"; return false; }
    auto mark = [&](double s, double lat, double dy, double diry, uint32_t sof) {
        const At a = at(o, Ao, s); const double h = std::sqrt(1 - sq(diry));
        return vec4(a.c[0] + lat * a.v[0], a.c[1] + dy, a.c[2] + lat * a.v[1]) + vec4(a.t[0] * h, diry, a.t[1] * h) + pack32(sof) + pack32(0) + "????????";
    };
    std::vector<std::string> newmk;
    for (uint32_t k = 0; k < nmark; ++k) {
        const Mk& m = mk[k];
        if (k == 0 || k == 17) { newmk.push_back(mark(s0, 0, st.dy, m.dir[1], m.so)); continue; }
        const On q = on_golias(m.pos);
        const double behind = st.s - q.s;
        if (!(behind > 0 && behind < 400)) { erro = "grid fora do esperado"; return false; }
        newmk.push_back(mark(s0 - behind, q.lat, q.dy, m.dir[1], m.so));
    }
    struct Gate { double d; std::string raw; };
    std::vector<Gate> gates;
    auto gate_at = [&](double s) { const At a = at(o, Ao, s); std::string r0; for (double w : {0.0, 10.0, -10.0, 7.8, -7.8, 0.0}) r0 += vec4(a.c[0] + w * a.v[0], a.c[1], a.c[2] + w * a.v[1]); return r0; };
    for (uint32_t k = 0; k < ngate; ++k) {
        const std::string raw = rb.substr(0x60 + size_t(k) * 0x60, 0x60);
        double P[3]; for (int c = 0; c < 3; ++c) { float f; std::memcpy(&f, raw.data() + 4 * c, 4); P[c] = f; }
        const On q = on_golias(P);
        if (q.i >= S && q.i < N) continue;
        const int ni = q.i < S ? q.i : q.i - N + Nn;
        double dd = Ao.L[size_t(ni)] - s0; if (dd <= 0) dd += Ao.T;
        gates.push_back({dd, raw});
    }
    const double len_asf = Ao.L[size_t(Nn)] - Ao.L[size_t(S)]; const long k_asf = long(len_asf / 480 + 0.5);
    for (long j = 1; j <= k_asf - 1; ++j) {
        const double s = Ao.L[size_t(S)] + double(j) * len_asf / double(k_asf); double dd = s - s0; if (dd <= 0) dd += Ao.T;
        if (dd < 150 || Ao.T - dd < 150) continue;
        gates.push_back({dd, gate_at(s)});
    }
    gates.push_back({Ao.T, gate_at(s0)});
    {   // 1º checkpoint depois da largada, logo depois da junção do T
        const Near q = nearest(o, 4050, -5024, E + 1, T5);
        if (q.d > 3) { erro = "1º checkpoint: ponto longe da pista"; return false; }
        const double s = Ao.L[size_t(q.i)]; const At a = at(o, Ao, s);
        double dd = s - s0; if (dd <= 0) dd += Ao.T;
        std::string r0; for (double k : {0.0, 10.0, -10.0, 7.8, -7.8, 0.0}) r0 += vec4(a.c[0] + k * a.v[0], a.c[1], a.c[2] + k * a.v[1]);
        gates.push_back({dd, r0});
    }
    std::stable_sort(gates.begin(), gates.end(), [](const Gate& x, const Gate& y) { return x.d < y.d; });
    for (size_t i = 1; i < gates.size(); ++i) if (gates[i].d - gates[i - 1].d < 60) { erro = "checkpoints a menos de 60 m"; return false; }
    const size_t ng = gates.size();
    const std::string strs = rb.substr(st0, rb.size() - 16 - st0);
    std::string rh = rb.substr(0, 0x60);
    const size_t rlen = 0x60 + ng * 0x60 + size_t(nmark) * 48 + strs.size() + 16;
    put32(rh, 0x0C, uint32_t(rlen - 0x20));
    rh.replace(0x10, 16, gates.back().raw.substr(0, 16));
    rh.replace(0x20, 16, gates.back().raw.substr(0, 16));
    put32(rh, 0x48, uint32_t(ng));
    std::string rnew = rh;
    for (auto& q : gates) rnew += q.raw;
    for (auto& q : newmk) rnew += q;
    rnew += strs;
    rnew += rnew.substr(0, 16);
    if (rnew.size() != rlen) { erro = "RVAN: tamanho errado"; return false; }
    nav = nav.substr(0, ri) + rnew;
    // WVAN: só os nós do trecho trocado (na areia) mudam de lugar: vão para o asfalto, na mesma proporção do trecho.
    const uint32_t nn = u32(nav, 0x58);
    if (nn != 2259 || 0x80 + size_t(nn) * 40 + 8 > nav.size() || nav.compare(0x80 + size_t(nn) * 40, 8, "????????") != 0) { erro = "WVAN: nº de nós inesperado"; return false; }
    int moved = 0; const double Lsg = Ag.L[size_t(S)], Leg = Ag.L[size_t(N)];
    for (uint32_t k = 0; k < nn; ++k) {
        const size_t of = 0x80 + size_t(k) * 40;
        const uint32_t r2 = u32(nav, of + 8), r3 = u32(nav, of + 12), r8 = u32(nav, of + 32);
        if (r2 != 0xFFFFFFFFu || r3 != 0xFFFFFFFFu || r8 < 1 || r8 > 4) { erro = "WVAN: nó fora do formato"; return false; }
        double P[3]; for (int c = 0; c < 3; ++c) { float f; std::memcpy(&f, nav.data() + of + 20 + 4 * c, 4); P[c] = f; }
        const On q = on_golias(P);
        if (!(q.i >= S && q.i < N && std::fabs(q.lat) < 30)) continue;
        const double sn = Ao.L[size_t(S)] + (q.s - Lsg) * (Ao.L[size_t(Nn)] - Ao.L[size_t(S)]) / (Leg - Lsg);
        const At a = at(o, Ao, sn);
        nav.replace(of + 20, 12, packf(a.c[0] + q.lat * a.v[0]) + packf(a.c[1] + q.dy) + packf(a.c[2] + q.lat * a.v[1]));
        ++moved;
    }
    if (moved < 100) { erro = "WVAN: poucos nós no trecho trocado"; return false; }
    // a linha (.owt) começa na largada
    Rota rot(o.begin() + So, o.end()); rot.insert(rot.end(), o.begin(), o.begin() + So);
    for (size_t i = 1; i < rot.size(); ++i) { const double dd = dist(rot[i - 1], rot[i]); if (dd > 4.0 || dd < 0.3) { erro = "rotação: salto entre pontos"; return false; } }
    std::string file = hdr;
    for (auto& p : rot) file += pack_pt(p);
    file += hdr.substr(0, 16);
    owt_out = bytes(file); nav_out = bytes(nav);
    return true;
}

// =============================================================================================== grid da largada
// GameObjs.xml ganha FINISH_LINE_2501 na posição e orientação de FINISH_LINE_4005 (índice 3); Australia_00.pvs ganha 6
// registros (cópias de 32901, 33592, 35893, 36257, 11896, 11271 só para a rota 2501) no fim do primeiro bloco.
// sha256 é passado de fora (BCrypt na DLL e no teste). Confere os originais e o resultado pelo SHA-256.
using Sha256Fn = std::string (*)(const void* p, size_t n);
inline double numero(const std::string& s) { return std::strtod(s.c_str(), nullptr); }
inline std::vector<std::string> separa(const std::string& s) { std::vector<std::string> r; size_t a = 0; for (;;) { const size_t b = s.find(',', a); r.push_back(s.substr(a, b - a)); if (b == std::string::npos) break; a = b + 1; } return r; }
inline bool atributo(const std::string& obj, const char* tag, std::string& v) {
    const std::string a = std::string("<") + tag + " value=\"";
    const size_t p = obj.find(a); if (p == std::string::npos) return false;
    const size_t e = obj.find('"', p + a.size()); if (e == std::string::npos || e == p + a.size()) return false;
    v = obj.substr(p + a.size(), e - p - a.size()); return true;
}
inline bool grid_asfalto(const Bytes& pvs_in, const Bytes& xml_in, const Bytes& owt2500, const Bytes& owt4005, Sha256Fn sha256,
                         Bytes& pvs_out, Bytes& xml_out, std::string& erro) {
    if (sha256(pvs_in.data(), pvs_in.size()) != "4317a8dc537c939d18c05ff4b22c4d684b2f931ce7221592bf390d33b7392887" ||
        sha256(xml_in.data(), xml_in.size()) != "9890c8624b16c5c59f1d212e1eb6b4f3274713ba957a73fffc6ff4c8bfc05091") {
        erro = "Australia_00.pvs ou GameObjs.xml de outra versão do jogo"; return false;
    }
    std::string pvs = texto(pvs_in), xml = texto(xml_in);
    auto objeto = [&](const char* id, std::string& o) {
        const std::string a = std::string("    <Obj GameplayID=\"") + id + "\">";
        const size_t p = xml.find(a); if (p == std::string::npos) return false;
        const size_t e = xml.find("</Obj>", p); if (e == std::string::npos) return false;
        o = xml.substr(p, e + 6 - p); return true;
    };
    std::string src, dst;
    if (!objeto("FINISH_LINE_2500", src) || !objeto("FINISH_LINE_4005", dst) ||
        src.find("LocatorTableIndex value=\"3\"") == std::string::npos || dst.find("LocatorTableIndex value=\"4\"") == std::string::npos) {
        erro = "localizadores"; return false;
    }
    std::string ps, pd, zs, zd;
    if (!atributo(src, "Pos", ps) || !atributo(dst, "Pos", pd) || !atributo(src, "ZAxis", zs) || !atributo(dst, "ZAxis", zd)) { erro = "localizadores"; return false; }
    double from[3], to[3];
    { auto a = separa(ps), b = separa(pd); if (a.size() != 3 || b.size() != 3) { erro = "posições"; return false; } for (int i = 0; i < 3; ++i) { from[i] = numero(a[size_t(i)]); to[i] = numero(b[size_t(i)]); } }
    bool eixo_ok = true;
    auto angle = [&](const std::string& s) { auto v = separa(s); if (v.size() != 3) { eixo_ok = false; return 0.0; } const double x = numero(v[0]), y = numero(v[1]), z = numero(v[2]);
        if (y != 0 || std::fabs(x * x + z * z - 1) > 0.00001) eixo_ok = false; return std::atan2(x, z); };
    const double yaw = angle(zd) - angle(zs);
    const double c = std::cos(yaw), s = std::sin(yaw);
    std::string nw = dst;
    if (!eixo_ok || !troca(nw, "FINISH_LINE_4005", "FINISH_LINE_2501") || !troca(nw, "LocatorTableIndex value=\"4\"", "LocatorTableIndex value=\"3\"")) { erro = "eixo"; return false; }
    const std::string nl = xml.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    { const size_t p = xml.find("  </Objs>"); if (p == std::string::npos) { erro = "Objs"; return false; } xml.insert(p, nw + nl); }
    auto slope = [&](const Bytes& owt, const double* pt, double& out) {
        const std::string d = texto(owt);
        if (d.size() < 0x60 || d.compare(0, 4, "FTWO") != 0) return false;
        const uint32_t count = u32(d, 80);
        if (96 + size_t(count) * 48 > d.size()) return false;
        std::vector<std::array<double, 3>> h(count); double best = 0; bool have = false; long idx = 0;
        for (uint32_t i = 0; i < count; ++i) {
            float f[3]; std::memcpy(f, d.data() + 96 + 48 * size_t(i), 12);
            const double dd = golias::sq(f[0] - pt[0]) + golias::sq(f[2] - pt[2]);
            if (!have || dd < best) { best = dd; idx = long(i); have = true; }
            h[i] = {f[0], f[1], f[2]};
        }
        if (best > 9 || idx < 15 || idx + 15 >= long(count)) return false;
        double dv[3]; for (int k = 0; k < 3; ++k) dv[k] = h[size_t(idx - 15)][size_t(k)] - h[size_t(idx + 15)][size_t(k)];
        if (dv[2] < 0) return false;
        out = std::atan2(dv[1], std::sqrt(golias::sq(dv[0]) + golias::sq(dv[2])));
        return true;
    };
    double s4005, s2500;
    if (!slope(owt4005, to, s4005) || !slope(owt2500, from, s2500)) { erro = "rota distante"; return false; }
    const double pitch = s4005 - s2500;
    if (std::fabs(pitch) > 0.1) { erro = "inclinação"; return false; }
    const double target = angle(zd);
    auto rotate = [&](double x, double y, double z, double p, double* o) {
        const double u = c * x + s * z, v = -s * x + c * z;
        const double sx = std::sin(target), sz = std::cos(target);
        const double lg = sx * u + sz * v;
        const double diff = lg * (std::cos(p) - 1) - y * std::sin(p);
        o[0] = u + diff * sx; o[1] = y * std::cos(p) + lg * std::sin(p); o[2] = v + diff * sz;
    };
    std::vector<uint32_t> wanted = {32901, 33592, 35893, 36257, 11896, 11271};
    size_t pos = 40; std::string extra;
    const uint32_t count = u32(pvs, 36);
    if (count != 53783) { erro = "contagem"; return false; }
    for (uint32_t r = 0; r < count; ++r) {
        const size_t start = pos;
        if (pos + 105 > pvs.size()) { erro = "PVS cortado"; return false; }
        float v[24]; std::memcpy(v, pvs.data() + pos, 96);
        const uint32_t id = u32(pvs, pos + 96); const uint8_t tem = uint8_t(pvs[pos + 104]);
        pos += 105;
        if (!tem) continue;
        const unsigned n = uint8_t(pvs[pos++]);
        std::vector<uint16_t> ids(n); for (unsigned i = 0; i < n; ++i) ids[i] = u16(pvs, pos + 2 * i);
        pos += 2 * n + 4;
        const size_t end = pvs.find('\0', pos);
        if (end == std::string::npos) { erro = "nome"; return false; }
        const std::string name = pvs.substr(pos, end - pos);
        pos = end + 1;
        if (std::find(ids.begin(), ids.end(), uint16_t(2501)) != ids.end()) { erro = "2501 já existe"; return false; }
        auto it = std::find(wanted.begin(), wanted.end(), id);
        if (it == wanted.end()) continue;
        wanted.erase(it);
        const bool gate = id == 11271;
        const std::vector<uint16_t> esperado = gate ? std::vector<uint16_t>{2500} : std::vector<uint16_t>{1371, 2383, 2500};
        if (ids != esperado || name != (gate ? "FINISH_LINE_2500" : "")) { erro = "grupo"; return false; }
        for (int k = 0; k < 16; ++k) if (v[k] != ((k % 5 == 0) ? 1.f : 0.f)) { erro = "matriz"; return false; }
        const double p = gate ? 0 : pitch;
        double mat[16];
        for (int i = 0; i < 3; ++i) { rotate(i == 0 ? 1 : 0, i == 1 ? 1 : 0, i == 2 ? 1 : 0, p, mat + 4 * i); mat[4 * i + 3] = 0; }
        double rr[3]; rotate(from[0], from[1], from[2], p, rr);
        for (int k = 0; k < 3; ++k) mat[12 + k] = to[k] - rr[k];
        mat[15] = 1;
        for (double& q : mat) q = double(float(q));
        auto apply = [&](double x, double y, double z, double* o) { for (int k = 0; k < 3; ++k) o[k] = x * mat[k] + y * mat[k + 4] + z * mat[k + 8] + mat[k + 12]; };
        double chk[3]; apply(from[0], from[1], from[2], chk);
        for (int k = 0; k < 3; ++k) if (std::fabs(chk[k] - to[k]) > 0.001) { erro = "erro na origem"; return false; }
        double corners[8][3];
        for (int i = 0; i < 8; ++i) apply(v[16 + 0 + 4 * ((i >> 0) & 1)], v[16 + 1 + 4 * ((i >> 1) & 1)], v[16 + 2 + 4 * ((i >> 2) & 1)], corners[i]);
        double box[8]; for (int k = 0; k < 8; ++k) box[k] = v[16 + k];
        for (int j = 0; j < 3; ++j) {
            double lo = corners[0][j], hi = corners[0][j];
            for (int i = 1; i < 8; ++i) { lo = std::min(lo, corners[i][j]); hi = std::max(hi, corners[i][j]); }
            box[j] = lo; box[j + 4] = hi;
        }
        for (double q : mat) extra += packf(q);
        for (double q : box) extra += packf(q);
        extra += pvs.substr(start + 96, 9);
        extra += char(1); extra += pack16(2501);
        extra += pvs.substr(end - name.size() - 4, 4);
        if (gate) extra += "FINISH_LINE_2501";
        extra += '\0';
    }
    if (!wanted.empty() || pos != 0x578485 || extra.size() != 694) { erro = "bloco"; return false; }
    pvs.insert(pos, extra);
    put32(pvs, 36, count + 6);
    if (sha256(pvs.data(), pvs.size()) != "94418befd6b3accdecf61f63bf8df99a33a2dd80d92353a7a1317d9c37938f41" ||
        sha256(xml.data(), xml.size()) != "d380cf3c7b66e2c33966db51f7805fc28dc2d80de962228dd388066b128d3d80") {
        erro = "resultado diferente do conferido (SHA-256)"; return false;
    }
    pvs_out = bytes(pvs); xml_out = bytes(xml);
    return true;
}

}  // namespace dados
