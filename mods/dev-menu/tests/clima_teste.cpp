// clima_teste.cpp - testa a seção "Clima e Horário" fora do jogo, com objetos falsos no lugar dos do jogo.
// Uso: clima_teste.exe <cópia do exe do jogo>
#include "fh3mod.h"
#include "texto_menu.h"
#include "clima_calc.h"
#include <windows.h>
#include <mmreg.h>
#include <objbase.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {
const FH3ModApi* g_api = nullptr;
FH3Mod* g_mod = nullptr;
HANDLE g_stop = nullptr;
std::wstring g_ini;
bool g_verbose = false;
int g_faults = 0;
void say(const char* fmt, ...) {
    char b[600]; va_list a; va_start(a, fmt); std::vsnprintf(b, sizeof b, fmt, a); va_end(a);
    if (std::strstr(b, "erro 0x")) { ++g_faults; std::puts(b); }
    else if (g_verbose) std::puts(b);
}
bool g_fx_rain = false;            // 1.24.0: em fx_arquivo.h no mod (biblioteca de efeitos)
void fx_world_running() {}
#include "../src/clima_tempo.h"

int g_bad = 0, g_ok = 0;
void check(bool c, const char* what) { if (c) ++g_ok; else { ++g_bad; std::printf("FALHOU: %s\n", what); } }
bool near_(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e * (1 + std::fabs(b)); }

// ---- jogo falso ----
alignas(16) uint8_t wm[0x400], wm2[0x400], W[0x200], S[0xA00], sky[0x500], sky2[0x500], preset[0x100], defs[0x200], windobj[16], effect[0x200];
void* cur_sky = sky;
std::string sky_name = "DayCycle";
int n_set, n_clear, n_rain, n_sky;
float last_emission;
void f_set(void* m, const void* cfg) { std::memcpy(static_cast<char*>(m) + 0xF0, cfg, 0x40); at<uint8_t>(windobj, 4) = at<uint8_t>(m, 0x118); ++n_set; }
void f_clear(void* m) { uint8_t c[0x40] = {}; c[0x38] = c[0x39] = 1; f_set(m, c); --n_set; ++n_clear; }
void f_rain(void* m, float e, float o, float l, float w, float mist) {
    at<float>(m, 0x234) = e; at<float>(m, 0x238) = o; at<float>(m, 0x23C) = w; at<float>(m, 0x240) = l; at<float>(m, 0x244) = mist;
    last_emission = e; ++n_rain;
}
void* f_ctx(void*, int) { return defs; }
void* f_get(void*) { return cur_sky; }
void* f_assign(void* s, const char* p, size_t n) {
    GameStr* g = static_cast<GameStr*>(s);
    char* d = g->buf;
    if (n > 15) { d = g->ptr = static_cast<char*>(std::malloc(n + 1)); g->cap = n; }
    std::memcpy(d, p, n); d[n] = 0; g->size = n;
    return s;
}
float preset_time(const std::string& n) { return n == "DayCycle" ? -1.0f : n.find("Night") != std::string::npos ? 80000.0f : 49260.0f; }
void f_sky_set(void* k, void* s, uint8_t, int, void*) {
    GameStr* g = static_cast<GameStr*>(s);
    sky_name.assign(g->cap >= 16 ? g->ptr : g->buf, g->size);
    if (g->cap >= 16) std::free(g->ptr);
    ++n_sky;
    if (preset_time(sky_name) >= 0 && !at<uint8_t>(k, 0x5A)) at<float>(k, 0x44) = preset_time(sky_name);
}
void game_sets_sky(const char* n) {       // o jogo chama a função dele, que passa pelo nosso segundo hook
    GameStr s{}; s.cap = 15; f_assign(&s, n, std::strlen(n));
    FH3Context c{}; c.rcx = uint64_t(cur_sky); c.rdx = uint64_t(&s);
    wx_sky_set_hook(&c, nullptr);
    f_sky_set(cur_sky, &s, 0, 0, nullptr);
}
void init_sky(void* k, float clock) {
    std::memset(k, 0, 0x500);
    at<float>(k, 0x44) = clock; at<float>(k, 0x4C) = 256; at<uint8_t>(k, 0x5E) = 1;
}
float nat_precip = 0, nat_wind = 0.2f, nat_clouds = 0.2f;
// Um quadro do jogo: céu (relógio), clima natural ou travado, saídas, e o nosso hook no mesmo ponto do jogo.
void frame(float dt = 1 / 60.0f, void* m = wm) {
    void* k = cur_sky;
    const float ft = preset_time(sky_name);
    if (ft >= 0) {
        if (!at<uint8_t>(k, 0x59)) { if (!at<uint8_t>(k, 0x5A)) at<float>(k, 0x44) = ft; at<uint8_t>(k, 0x59) = 1; }
    } else at<uint8_t>(k, 0x59) = 0;
    if (!at<uint8_t>(k, 0x58) && !at<uint8_t>(k, 0x59)) at<float>(k, 0x44) = clima::wrap_day(at<float>(k, 0x44) + dt * at<float>(k, 0x4C));
    at<void*>(m, 0x158) = preset; at<void*>(m, 0x160) = defs; at<void*>(m, 0x1A0) = windobj; at<void*>(m, 0x1E0) = effect;
    at<void*>(preset, 0x58) = effect; at<float>(defs, 0x140) = 1.0f;
    at<float>(m, 0x5C) = at<uint8_t>(m, 0x110) ? at<float>(m, 0x114) : nat_precip;
    at<float>(m, 0xDC) = at<uint8_t>(m, 0x118) ? at<float>(m, 0x11C) : nat_wind;
    at<float>(m, 0x08) = at<uint8_t>(m, 0x100) ? at<float>(m, 0x104) : nat_clouds;   // cobertura de nuvens (atmos)
    const float p = at<float>(m, 0x5C);
    at<uint8_t>(m, 0x231) = p > 0;
    f_rain(m, p, 0.5f, 1, 1, 0.2f); --n_rain;
    std::memset(W, 0, sizeof W); std::memset(S, 0, sizeof S);
    for (int o : {0x00, 0x04, 0x08, 0x0C, 0x104, 0x10C, 0x110, 0x1C, 0x2C}) at<float>(W, o) = 0.4f;
    at<float>(W, 0xF0) = at<uint8_t>(windobj, 4) ? at<float>(windobj, 8) : at<float>(m, 0xDC);
    at<float>(S, 0x0C) = 3; at<float>(S, 0x10) = 2; at<float>(S, 0x14) = 1; at<float>(S, 0x270) = 100; at<float>(S, 0x274) = 0.02f; at<float>(S, 0x288) = 0.01f; at<float>(S, 0x280) = 90; at<float>(S, 0x9E0) = 0.5f;
    FH3Context c{};
    c.rbx = uint64_t(m); c.rdi = uint64_t(W); c.rsi = uint64_t(S); c.xmm[7].f[0] = dt;
    wx_hook(&c, nullptr);
}
void run(float seconds, float dt = 1 / 60.0f) { for (int i = 0, n = int(seconds / dt + 0.5f); i < n; ++i) frame(dt); }
void on(const char* k, int v) { wx_on_change(nullptr, k, v); }
void slide(const char* k, float v) { wx_on_slide(nullptr, k, v); }
float clock_() { return at<float>(cur_sky, 0x44); }
bool native_now() {     // nada nosso ativo
    for (int o : {0x100, 0x108, 0x110, 0x118}) if (at<uint8_t>(wm, o)) return false;
    return !at<uint8_t>(cur_sky, 0x58) && !at<uint8_t>(cur_sky, 0x5A) && at<float>(cur_sky, 0x4C) == 256 && at<float>(S, 0x0C) == 3 &&
           at<float>(S, 0x274) == 0.02f && at<float>(S, 0x9E0) == 0.5f && at<float>(W, 0x104) == 0.4f && at<float>(S, 0x3F8) == 0 && last_emission == nat_precip;
}

std::map<std::string, float> menu;
int s_set_calls;
int fake_add(FH3Mod*, const FH3Setting* s) {
    if (menu.count(s->key)) check(false, "chave repetida no menu");
    menu[s->key] = s->kind == FH3_SETTING_SLIDER ? s->slider_value : float(s->value);
    if (s->kind == FH3_SETTING_SLIDER) check(s->max > s->min && s->slider_value >= s->min && s->slider_value <= s->max, s->key);
    check(s->needs_restart == 0, "opção pede reinício");
    return 1;
}
void fake_setting(FH3Mod*, const char* k, int v) { check(menu.count(k) == 1, k); menu[k] = float(v); ++s_set_calls; }
void fake_slider(FH3Mod*, const char* k, float v) { check(menu.count(k) == 1, k); menu[k] = v; ++s_set_calls; }

// ---- abrir e fechar a seção: páginas reais, geradas pelo platform com o 1.21.0 (sem o cabeçalho novo) ----
std::string slurp(const std::wstring& p) {
    std::string s; FILE* f = _wfopen(p.c_str(), L"rb"); if (!f) return s;
    char b[65536]; size_t n; while ((n = std::fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
    std::fclose(f); return s;
}
void spit(const std::wstring& p, const std::string& s) { FILE* f = _wfopen(p.c_str(), L"wb"); if (f) { std::fwrite(s.data(), 1, s.size(), f); std::fclose(f); } }
int count(const std::string& s, const std::string& w) { int n = 0; for (size_t p = 0; (p = s.find(w, p)) != std::string::npos; p += w.size()) ++n; return n; }
uint8_t* g_fake_rec;
uint8_t* fake_record(uint8_t*) { return g_fake_rec; }
void* g_fake_focus; void* g_fake_head; int g_changes, g_passed;
bool fake_next(void*, int, bool) { ++g_passed; return true; }

void section_page_test(const std::wstring& dir, const wchar_t* file, const wchar_t* scene) {
    using clima_secao::Result;
    const auto secs = menu_sections();
    const auto tag = [](const std::string& label) { return "<local:SpinnerControl Label=\"" + label + "\""; };
    std::string p = slurp(dir + L"\\" + file);
    check(p.size() > 100000, "ler a página real");
    // como o platform vai escrever: o cabeçalho de cada seção antes da primeira linha dela
    const char* first[] = {"Liberar a aba Carros", "Liberar a Golias", "Mapa no minimapa", "CLIMA E HORÁRIO"};
    check(secs.size() == 4, "quatro seções");
    int total = 0;
    const bool first_named = std::wcscmp(file, L"A_ModOptions.xaml") == 0;   // lá a primeira linha se chama FirstItem
    for (size_t i = 0; i < secs.size(); ++i) {
        const std::string old = texto_menu::latin1(first[i]);
        const size_t h = p.find(tag(old));
        if (h == std::string::npos) { check(false, "a página tem a seção"); return; }
        std::string row = p.substr(h, p.find("/>", h) + 2 - h);
        if (i == 0) if (const size_t x = p.find(" x:Name=\"FirstItem\"", h); x < p.find("/>", h)) p.erase(x, 19);   // o nome passa para o cabeçalho
        if (i == 3) p.replace(h + tag("").size() - 1, old.size(), texto_menu::latin1("Clima e horário: ligar"));
        row.replace(row.find(old), old.size(), secs[i].header);
        p.insert(h, row + "\r\n                                        ");
        total += secs[i].rows;
    }
    // ordem do 1.22.1: as duas linhas soltas vão para depois da seção do clima
    for (const char* l : {"Sem tráfego", "Registro de diagnóstico"}) {
        const size_t h = p.find(tag(texto_menu::latin1(l))), n = p.find("/>", h) + 2 - h;
        std::string row = p.substr(h, n);
        p.erase(h, n);
        if (l[0] == 'S') { const std::string old = texto_menu::latin1(l); row.replace(row.find(old), old.size(), texto_menu::latin1("Tráfego")); }
        const size_t after = l[0] == 'S' ? p.find("/>", p.find(tag(secs[3].last))) + 2 : p.find("/>", p.find(tag(texto_menu::latin1("Tráfego")))) + 2;
        p.insert(after, "\r\n                                        " + row);
    }
    check(secs[0].rows == 2 && secs[1].rows == 3 && secs[2].rows == 5 && secs[3].rows == 31, "linhas de cada seção");
    std::string q = p;
    check(clima_secao::patch(q, secs) == Result::patched, "página alterada");
    check(count(q, "\" Visibility=\"{Binding Visibility, ElementName=DevMenuSecao") == total, "linhas presas aos cabeçalhos");
    for (int i = 0; i < 4; ++i) {
        const std::string n = std::to_string(i);
        check(count(q, "ElementName=DevMenuSecao" + n + "}\" />") == secs[i].rows, "linhas da seção");
        check(count(q, "x:Name=\"DevMenuCab" + n + "\"") == (i == 0 && first_named ? 0 : 1) && count(q, "SelectedIndex, ElementName=" + (i == 0 && first_named ? std::string("FirstItem") : "DevMenuCab" + n) + "}") == 1 && count(q, "x:Name=\"DevMenuSecao" + n + "\"") == 1 && count(q, "x:Key=\"DevMenu_Secao" + n + "\"") == 1, "nomes únicos");
        // cada linha está na seção certa: do cabeçalho até a última linha, e nenhuma antes ou depois
        const size_t a = q.find(tag(secs[i].header)), b = q.find(tag(secs[i].last));
        check(a < b && count(q.substr(a, q.find("/>", b) + 2 - a), "ElementName=DevMenuSecao" + n + "}") == secs[i].rows, "linhas entre o cabeçalho e a última");
    }
    for (const char* free_row : {"Tráfego", "Registro de diagnóstico"}) {
        const size_t a = q.find(tag(texto_menu::latin1(free_row)));
        check(a != std::string::npos && q.substr(a, q.find("/>", a) - a).find("Visibility") == std::string::npos, "linha solta continua sempre à mostra");
    }
    check(count(q, "<local:SpinnerControl ") == count(p, "<local:SpinnerControl ") && count(q, "<Slider ") == count(p, "<Slider "), "nenhuma linha a mais ou a menos");
    // desfazendo as trocas, volta a ser a página original: nada além delas mudou
    std::string u = q;
    clima_secao::replace_once(u, clima_secao::kResources, "");
    for (int i = 0; i < 4; ++i) {
        const std::string n = std::to_string(i), v = "Visibility=\"{Binding Visibility, ElementName=DevMenuSecao" + n + "}\" ";
        clima_secao::replace_once(u, clima_secao::section_style(i, i == 0 && first_named ? "FirstItem" : "DevMenuCab" + n), "");
        clima_secao::replace_once(u, clima_secao::section_grid(i), "");
        clima_secao::replace_once(u, " x:Name=\"DevMenuCab" + n + "\"", "");
        for (size_t k; (k = u.find(v)) != std::string::npos;) u.erase(k, v.size());
    }
    for (const std::string a = "Style=\"{StaticResource DevMenu_SecaoCabecalho}\""; u.find(a) != std::string::npos;) u.replace(u.find(a), a.size(), "Style=\"{StaticResource A_Style_SpinnerControl_Default}\"");
    check(u == p, "só o esperado mudou");
    std::string again = q; check(clima_secao::patch(again, secs) == Result::already && again == q, "não altera duas vezes");
    // qualquer coisa fora do esperado, em qualquer seção: não mexe em nenhuma
    const auto refuses = [&](std::string s, const std::vector<clima_secao::Section>& v, const char* what) { const std::string b = s; const auto r = clima_secao::patch(s, v); check(r != Result::patched && s == b, what); };
    for (int i = 0; i < 4; ++i) {
        auto v = secs; --v[i].rows; refuses(p, v, "linhas a menos"); v[i].rows += 2; refuses(p, v, "linhas a mais");
        const size_t h = p.find(tag(secs[i].header)), e = p.find("/>", h) + 2;
        for (const char* bad : {"<Button />", "</local:CommonListBox>"}) { std::string s = p; s.insert(e, bad); refuses(s, secs, "elemento estranho no meio"); }
        std::string s = p; s.insert(e, p.substr(h, e - h)); refuses(s, secs, "cabeçalho repetido");
    }
    { std::string s = p; s.erase(s.find("</Page.Resources>"), 17); refuses(s, secs, "sem recursos"); }
    const size_t end = p.find(tag(secs[3].last));
    for (size_t cut = 0; cut < end; cut += 9973) refuses(p.substr(0, cut), secs, "arquivo cortado");
    // título: só a letra acentuada muda
    const std::string plain = q, bad = texto_menu::latin1("APRIMORAMENTO AVANçADO"), good = texto_menu::latin1("APRIMORAMENTO AVANÇADO");
    const int expected = count(q, " Content=\"" + bad + "\"");
    check(expected == (first_named ? 0 : 1), "título na página real");
    check(clima_secao::upper_titles(q) == expected && count(q, "\"" + good + "\"") == expected && count(q, bad) == 0, "título com Ç");
    int differ = 0; for (size_t i = 0; i < q.size(); ++i) differ += q[i] != plain[i];
    check(q.size() == plain.size() && differ == expected && clima_secao::upper_titles(q) == 0, "nada além do título mudou");
    // pelo caminho de verdade: registro da cena -> arquivo no disco
    const std::wstring anthem = g_mount + L"\\mediaoverride\\UI\\Scenes\\Anthem\\";
    spit(anthem + file, p);
    alignas(8) static uint8_t rec[0x80]; const wchar_t* sp = scene;
    std::memcpy(rec + 0x28, &sp, 8); at<uint64_t>(rec, 0x38) = 19; at<uint64_t>(rec, 0x40) = 23;
    g_fake_rec = rec; g_sec_record = fake_record;
    check(section_record_detour(rec) == rec && slurp(anthem + file) == q, "arquivo trocado no disco");
    check(section_record_detour(rec) == rec && slurp(anthem + file) == q, "segunda abertura igual");
    spit(anthem + file, p); sp = L"Anthem\\A_HudOptions"; std::memcpy(rec + 0x28, &sp, 8);
    section_record_detour(rec); check(slurp(anthem + file) == p, "tela HUD do jogo não dispara nada");
    spit(dir + L"\\saida_" + file, q);
}

// jogo falso para o botão A
void fake_str(void* out, const char* s, int) { check(std::strncmp(s, "DevMenuCab", 10) == 0, "nome do cabeçalho"); *static_cast<int*>(out) = std::atoi(s + 10); }
void fake_str_free(void*) {}
int g_heads[4];
void* fake_find(void*, void* name, void*) { return g_fake_head ? &g_heads[*static_cast<int*>(name)] : nullptr; }
uint8_t g_fake_input[0x100], g_fake_kb[0x80];
uint8_t* fake_input() { return g_fake_input; }
void fake_change(void* el, int d, bool) { ++g_changes; for (int i = 0; i < 4; ++i) if (el == &g_heads[i]) { check((d > 0) == !g_sections[i].open, "sentido certo"); section_on_change(nullptr, g_sections[i].key, d > 0); return; } check(false, "seletor certo"); }
void put_jump(char* at_, void* to) { const uint8_t j[] = {0x48, 0xB8}; std::memcpy(at_, j, 2); std::memcpy(at_ + 2, &to, 8); at_[10] = char(0xFF); at_[11] = char(0xE0); }
void section_button_test(char* game) {
    DWORD old; VirtualProtect(game + 0x1EF1000, 0x300000, PAGE_EXECUTE_READWRITE, &old);
    put_jump(game + kSecStrRva, (void*)fake_str); put_jump(game + kSecStrFreeRva, (void*)fake_str_free); put_jump(game + kSecFindRva, (void*)fake_find);
    put_jump(game + kSecInputRva, (void*)fake_input); put_jump(game + kSecChangeRva, (void*)fake_change);
    static int other, page; g_sec_game = game; g_sec_button = fake_next;
    at<void*>(g_fake_input, 0x98) = g_fake_kb;
    const auto press = [&] { section_button_detour(&page, kSecAccept, true); section_button_detour(&page, kSecAccept, false); };
    g_fake_head = g_heads; g_wx_dirty = false;
    for (int i = 0; i < 4; ++i) g_sections[i].name = "DevMenuCab" + std::to_string(i);
    for (int i = 0; i < 4; ++i) {
        const auto others_closed = [&] { for (int k = 0; k < 4; ++k) if (k != i && g_sections[k].open) return false; return true; };
        g_changes = g_passed = 0; at<void*>(g_fake_kb, 0x40) = &g_heads[i]; g_sections[i].changed_at = GetTickCount() - 1000;
        press(); check(g_changes == 1 && g_sections[i].open && g_passed == 1 && others_closed(), "A abre só a seção com o foco");
        press(); check(g_changes == 1 && g_sections[i].open, "A repetido em menos de 250 ms não fecha");
        Sleep(300); press(); check(g_changes == 2 && !g_sections[i].open, "A fecha");
    }
    at<void*>(g_fake_kb, 0x40) = &other; g_passed = 0; press(); check(g_changes == 2 && g_passed == 2, "A em outra linha segue para o platform");
    g_fake_head = nullptr; g_passed = 0; press(); check(g_changes == 2 && g_passed == 2, "A em outra página segue para o platform");
    section_button_detour(&page, 999999, true); check(g_passed == 3, "B segue para o platform");
    check(!g_wx_dirty, "abrir e fechar não grava o ini");
}

// ---- rolagem: imitação da lista do jogo (posição contada em itens, recolhidos incluídos; rola uma por tecla) ----
struct FakeList {
    std::vector<bool> shown; int focus = 0; int pending = 0; int lines = 0;
    alignas(8) uint8_t viewer[0x200] = {}, args[0x80] = {};
    float& off() { return at<float>(viewer, kScrOffset); }
    float y(int i) { float v = 0; const int o = int(off()); if (i >= o) { for (int k = o; k < i; ++k) v += shown[k] ? 53.f : 0; } else for (int k = i; k < o; ++k) v -= shown[k] ? 53.f : 0; return v; }
    int max_off() { float h = 0; int i = int(shown.size()); while (i > 0) { const float n = h + (shown[i - 1] ? 53.f : 0); if (n > 689) break; h = n; --i; } return i; }
    bool on_screen() { const float t = y(focus); return t >= 0 && t + 50 <= 688; }
} g_list;
void list_focus() { at<void*>(g_fake_kb, 0x40) = &g_list.args[0] + 0; }
void f_line(void* v, int cmd, float, void*) { check(v == g_list.viewer, "lista certa"); g_list.pending += cmd == 2 ? 1 : -1; ++g_list.lines; }
void f_layout(void*) { g_list.off() = std::min(std::max(g_list.off() + float(g_list.pending), 0.f), float(g_list.max_off())); g_list.pending = 0; }
struct FRect { float x, y, w, h; };
FRect* f_rect(void*, FRect* r, void* el) { *r = el == g_list.viewer ? FRect{0, 0, 824, 688} : FRect{0, g_list.y(g_list.focus), 824, 50}; return r; }
bool f_inside(void*, void*) { return true; }
float f_margin(void*) { return 50; }
void f_key(void* v, void*, void* args) {   // o que game+0x11D23C0 faz para cima/baixo
    const int key = at<int>(args, 0x64), d = key == 0x1A ? 1 : -1; int n = g_list.focus + d;
    while (n >= 0 && n < int(g_list.shown.size()) && !g_list.shown[n]) n += d;
    if (n < 0 || n >= int(g_list.shown.size())) return;
    const float t = g_list.y(n);
    if (d > 0 ? t + 50 + 50 > 688 : t - 50 < 0) f_line(v, d > 0 ? 2 : 1, 0, nullptr);
    g_list.focus = n; at<uint8_t>(args, 0x32) = 1;
}
void scroll_test(char* game) {
    DWORD old; VirtualProtect(game + 0x11CD000, 0x20000, PAGE_EXECUTE_READWRITE, &old); VirtualProtect(game + 0x1FD7000, 0x1000, PAGE_EXECUTE_READWRITE, &old);
    VirtualProtect(game + 0x2001000, 0x1000, PAGE_EXECUTE_READWRITE, &old); VirtualProtect(game + 0x209F000, 0x1000, PAGE_EXECUTE_READWRITE, &old);
    put_jump(game + kScrLineRva, (void*)f_line); put_jump(game + kScrLayoutRva, (void*)f_layout); put_jump(game + kScrRectRva, (void*)f_rect);
    put_jump(game + kScrInsideRva, (void*)f_inside); put_jump(game + kScrBottomRva, (void*)f_margin); put_jump(game + kScrTopRva, (void*)f_margin);
    g_sec_game = game; g_scr_key = f_key; list_focus();
    const auto press = [&](int key) { at<int>(g_list.args, 0x64) = key; at<uint8_t>(g_list.args, 0x32) = 0; scroll_key_detour(g_list.viewer, nullptr, g_list.args); f_layout(nullptr); };
    const int size[] = {2, 3, 5, 31};
    int broken_without = 0;
    for (int open = 0; open < 16; ++open) {
        const auto build = [&] { g_list.shown.assign(1, true); for (int s = 0; s < 4; ++s) { g_list.shown.push_back(true); for (int k = 0; k < size[s]; ++k) g_list.shown.push_back(open >> s & 1); } g_list.shown.push_back(true); g_list.shown.push_back(true); g_list.focus = 0; g_list.off() = 0; g_list.pending = 0; };
        for (const bool fixed : {false, true}) {
            build(); g_sec_here = fixed; bool ok = true;
            for (const int key : {0x1A, 0x18}) for (int i = 0; i < 60; ++i) { press(key); ok = ok && g_list.on_screen(); }
            if (fixed) check(ok && g_list.focus == 0 && g_list.off() == 0, "linha com o foco sempre dentro da lista"); else broken_without += !ok;
        }
    }
    std::printf("rolagem: sem a correção, o foco sai da lista em %d das 16 combinações de menus abertos\n", broken_without);
    check(broken_without > 0, "o teste reproduz o defeito");
    // com todas as linhas à mostra, igual ao jogo: nenhuma rolagem a mais
    int n[2] = {};
    for (const bool fixed : {false, true}) { g_list.shown.assign(48, true); g_list.focus = 0; g_list.off() = 0; g_list.lines = 0; g_sec_here = fixed; for (int i = 0; i < 40; ++i) press(0x1A); n[fixed] = int(g_list.off()) * 1000 + g_list.lines; }
    check(n[0] == n[1], "sem linhas recolhidas, a rolagem é a do jogo");
    g_sec_here = false;
}
}  // namespace

int main

(int argc, char** argv) {
    g_verbose = std::getenv("VERB") != nullptr;
    static FH3ModApi api{};
    api.api_version = 17; api.add_setting = fake_add; api.set_setting = fake_setting; api.set_slider = fake_slider;
    g_api = &api;
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    g_ini = std::wstring(tmp) + L"clima_teste.ini";
    DeleteFileW(g_ini.c_str());
    static char* fake_game = static_cast<char*>(VirtualAlloc(nullptr, 0x5000000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    at<void*>(fake_game, kSkyGlobalRva) = defs;
    g_wxf = {fake_game, f_set, f_clear, f_rain, f_ctx, f_get, f_assign, f_sky_set};
    g_wx_ok = true;

    // 1. bytes conferidos na cópia do jogo (seção .text: arquivo = RVA - 0xA00)
    if (argc > 1) {
        FILE* f = std::fopen(argv[1], "rb");
        check(f != nullptr, "abrir a cópia do jogo");
        if (f) {
            std::vector<CodeGuard> all(std::begin(kWxGuards), std::end(kWxGuards));
            all.insert(all.end(), std::begin(kSecGuards), std::end(kSecGuards));
            all.insert(all.end(), std::begin(kScrGuards), std::end(kScrGuards));
            for (const CodeGuard& g : all) {
                uint8_t b[16] = {};
                std::fseek(f, long(g.rva - 0x1000 + 0x600), SEEK_SET);
                check(std::fread(b, 1, g.n, f) == g.n && std::memcmp(b, g.b, g.n) == 0, "bytes do jogo diferentes");
            }
            std::fclose(f);
        }
    }

    // 2. contas
    using namespace clima;
    check(near_(emission(10) / emission(1), 10) && near_(emission(100) / emission(10), 10), "chuva 1:10:100");
    check(near_(kTargets[kHeavy].v[kWind] / kTargets[kLight].v[kWind], 10) && near_(kTargets[kExtreme].v[kWind] / kTargets[kHeavy].v[kWind], 5), "vento 1:10:50");
    check(emission(100) * 750 * 0.7f < 10000, "gotas vivas abaixo do limite do jogo");
    for (float r = 0; r <= 100; r += 0.5f) check(precip(r) >= 0 && precip(r) <= 1 && road_wet(r) <= 1 && near_(rain_from_precip(precip(r)), r, 0.02f), "curva da chuva");
    { const FogDist a = fog_distances(490, 900, 1), b = fog_distances(490, 900, 16), c = fog_distances(0, 300, 9), d = fog_distances(490, 900, 0.5f);
      check(a.start == 490 && a.full == 900 && d.start == 490 && d.full == 900, "neblina até 1x não mexe nas distâncias");
      check(near_(b.start, 30.625f) && near_(b.full, 30.625f + 410 / 4.0f) && c.start == 0 && near_(c.full, 100), "neblina 16x perto do carro");
      for (float m = 1.5f; m <= 40; m += 0.5f) { const FogDist e = fog_distances(490, 300, m); check(e.full >= e.start && e.start <= 490, "neblina: longe nunca antes do começo"); }
      check(kTargets[kFoggy].v[kRain] == 0 && kTargets[kFoggy].v[kFog] >= 16 && kTargets[kExtreme].v[kFog] > kTargets[kHeavy].v[kFog], "condição Neblina"); }
    double avg = 0; for (int i = 0; i < 6283; ++i) avg += wind(50, i * 0.001f); check(near_(float(avg / 6283), 2.0f, 0.01f), "vento médio");

    // 3. menu e ini
    wx_load();
    check(!g_wx.master && g_wx.weather == 0, "padrão desligado");
    // as três primeiras seções, como em desbloqueio_menus.cpp
    menu_section("SecaoMenus", "Carros e Concessionária", "");
    for (const char* l : {"Liberar a aba Carros", "Liberar a Concessionária"}) menu_section_row(l);
    menu_section("SecaoGolias", "Golias", "");
    for (const char* l : {"Liberar a Golias", "Golias sem Drivatars", "Golias (Asfalto)"}) menu_section_row(l);
    menu_section("SecaoMapa", "Mapa e Minimapa", "");
    for (const char* l : {"Mapa no minimapa", "Mapa nítido", "Mapa com relevo", "Minimapa mais inclinado", "Minimapa inteiro"}) menu_section_row(l);
    menu_section_end();
    menu_section_row("solta");   // fora de seção: não conta
    wx_add_rows();
    std::printf("%d linhas no menu\n", int(menu.size()));

    // 4. desligado: o mod não encosta em nada
    init_sky(sky, 36000);
    at<uint8_t>(wm, 0x128) = at<uint8_t>(wm, 0x129) = 1;
    run(2);
    check(native_now() && n_set + n_clear + n_rain + n_sky == 0, "desligado não mexe");
    check(near_(clock_(), 36000 + 2 * 256), "relógio natural");

    // 5. cada clima: ligar, conferir, voltar ao do jogo, desligar
    slide("CtTransicao", 0);
    for (int k = kClear; k < kWeathers; ++k) {
        const float before = clock_();
        on("CtLigado", 1); on("CtClima", k); run(1);
        const Values& t = kTargets[k];
        check(at<float>(wm, 0x114) == precip(t.v[kRain]), "chuva travada");
        if (t.v[kRain] > 0) check(near_(last_emission, emission(t.v[kRain], false)), "gotas na proporção");
        check(at<uint8_t>(wm, 0x100) && near_(at<float>(wm, 0x104), kWeatherClouds[k]) && near_(at<float>(wm, 0x08), kWeatherClouds[k]), "nuvens do clima");
        check(std::fabs(at<float>(W, 0xF0) / (t.v[kWind] * 0.04f) - 1) <= 0.26f, "vento na proporção");
        if (k != kExtreme) check(near_(at<float>(S, 0x0C), 3 * t.v[kSun]), "sol");
        check(near_(at<float>(S, 0x274), 0.02f * t.v[kFog]), "neblina");
        if (t.v[kFog] > 1) check(near_(at<float>(S, 0x270), 100 / t.v[kFog]) && at<float>(S, 0x280) >= at<float>(S, 0x270), "neblina começa perto");
        check(sky_name.rfind(kSkyPrefix[kWeatherSky[k]], 0) == 0, "céu do clima");
        check(near_(clock_(), before + 256, 0.002f), "relógio segue andando com o céu do mod");
        on("CtClima", 0); run(0.1f);
        check(!at<uint8_t>(wm, 0x110) && sky_name == "DayCycle", "de volta ao clima do jogo");
        check(!at<uint8_t>(wm, 0x100) && near_(at<float>(wm, 0x08), nat_clouds), "nuvens de volta ao jogo");
        on("CtLigado", 0); run(3);
        check(native_now() && sky_name == "DayCycle", "desligado devolve tudo");
        check(near_(clock_(), before + 256 * 4.1f, 0.003f), "hora natural depois de desligar");
    }

    // 6. transição gradual: sem saltos
    slide("CtTransicao", 10); on("CtLigado", 1); on("CtClima", kExtreme);
    float prev = 0, jump = 0;
    for (int i = 0; i < 660; ++i) { frame(); if (at<uint8_t>(wm, 0x231)) { jump = std::fmax(jump, std::fabs(last_emission - prev)); prev = last_emission; } }
    check(near_(last_emission, kEmissionMaxGame) && jump < 0.2f, "transição gradual");
    on("CtClima", kClear); run(5); check(last_emission > 0.05f && last_emission < 17, "no meio da transição");
    run(6); check(last_emission == 0, "chuva terminou");

    // 6b. 1.24.0: chuva mais densa com a biblioteca do mod, aparência das gotas e nuvens
    {
        slide("CtTransicao", 0);
        g_fx_rain = true;
        on("CtClima", kExtreme); run(1);
        check(near_(last_emission, kEmissionMaxMod), "tempestade 200x com o limite de 40.000 gotas");
        check(kEmissionMaxMod * 1500 * 0.7f < 40000 && kEmissionMaxGame * 750 * 0.7f < 10000, "gotas vivas abaixo dos limites");
        const RainLook storm = rain_look(200), light = rain_look(1), heavy = rain_look(10);
        check(near_(at<float>(wm, 0x238), 0.5f * storm.opacity) && near_(at<float>(wm, 0x240), storm.length) &&
              near_(at<float>(wm, 0x23C), storm.width) && near_(at<float>(wm, 0x244), 0.2f * storm.mist), "aparência da tempestade");
        check(light.opacity < heavy.opacity && heavy.opacity < storm.opacity && light.mist < heavy.mist && heavy.mist < storm.mist &&
              light.length < heavy.length && heavy.length < storm.length && light.width < 1 && near_(heavy.width, 1), "fraca < forte < tempestade");
        check(near_(at<float>(wm, 0x08), 1.0f), "tempestade com nuvens de tempestade (1,0)");
        on("CtClima", kLight); run(1);
        check(near_(last_emission, 0.18f) && near_(at<float>(wm, 0x244), 0.2f * light.mist), "chuva fraca fina e quase sem névoa");
        check(at<float>(wm, 0x08) > 1 / 3.0f && at<float>(wm, 0x08) < 2 / 3.0f, "chuva fraca: nublado");
        on("CtClima", kHeavy); run(1);
        check(at<float>(wm, 0x08) > 2 / 3.0f && at<float>(wm, 0x08) < 1, "chuva forte: ameaçador");
        g_fx_rain = false;
        on("CtClima", kExtreme); run(1);
        check(near_(last_emission, kEmissionMaxGame), "sem a biblioteca: para no limite do jogo");
        // só as nuvens (clima do jogo): trava as nuvens, não a chuva
        on("CtClima", kNative); on("CtNuvensAj", 1); on("CtNuvens", 2); run(1);
        check(at<uint8_t>(wm, 0x100) && near_(at<float>(wm, 0x08), 1.0f) && !at<uint8_t>(wm, 0x110), "nuvens fechadas sem mexer na chuva");
        on("CtNuvens", 0); run(1);
        check(near_(at<float>(wm, 0x08), kSkyClouds[0]), "poucas nuvens");
        on("CtNuvensAj", 0); run(1);
        check(!at<uint8_t>(wm, 0x100) && near_(at<float>(wm, 0x08), nat_clouds), "nuvens do jogo de volta");
        // transição das nuvens: anda junto com a do clima
        slide("CtTransicao", 10); on("CtClima", kExtreme);
        float maxstep = 0, prevc = at<float>(wm, 0x08);
        for (int i = 0; i < 660; ++i) { frame(); maxstep = std::fmax(maxstep, std::fabs(at<float>(wm, 0x08) - prevc)); prevc = at<float>(wm, 0x08); }
        check(near_(at<float>(wm, 0x08), 1.0f) && maxstep < 0.01f, "nuvens sem salto");
        on("CtClima", kNative); slide("CtTransicao", 0); run(1);
        check(!at<uint8_t>(wm, 0x100), "clima do jogo: nuvens soltas");
    }

    // 7. raios e trovões
    on("CtClima", kExtreme); slide("CtRaios", 30); on("CtRaiosAj", 1);   // 1.23.5: sem linhas de raios: não pode acender
    int flashes = 0; bool lit = false;
    for (int i = 0; i < 60 * 120; ++i) { frame(); const bool l = at<float>(S, 0x3F8) > 1.4f; flashes += l && !lit; lit = l; }
    check(flashes == 0 && !g_wx.on[kBolt], "sem raios na tempestade (1.23.5)");
    on("CtRaiosAj", 0);

    // 8. ajustes individuais com o clima do jogo
    slide("CtTransicao", 0); on("CtClima", 0); run(0.5f);
    struct P { const char *k, *v; float x; }; const P ps[] = {{"CtSolAj", "CtSol", 2}, {"CtNeblinaAj", "CtNeblina", 9}, {"CtAguaAj", "CtAgua", 0}, {"CtGotasAj", "CtGotas", 0}, {"CtChuvaAj", "CtChuva", 40}, {"CtVentoAj", "CtVento", 25}, {"CtRajadaAj", "CtRajada", 3}};
    run(2); check(native_now(), "ligado, mas tudo do jogo");
    for (const P& p : ps) {
        slide(p.v, p.x); frame(); check(native_now(), "valor sem o ajuste ligado não faz nada");
        on(p.k, 1); run(0.5f); check(!native_now() || p.k == ps[6].k, p.k);
        if (p.v == ps[0].v) check(near_(at<float>(S, 0x0C), 6), "sol 200%");
        if (p.v == ps[1].v) check(near_(at<float>(S, 0x274), 0.18f) && near_(at<float>(S, 0x270), 100.0f / 9), "neblina 9x");
        if (p.v == ps[2].v) check(at<float>(W, 4) == 0 && at<float>(W, 0x104) == 0, "pista seca");
        if (p.v == ps[3].v) check(at<float>(S, 0x9E0) == 0, "sem gotas na câmera");
        if (p.v == ps[4].v) check(near_(last_emission, 7.2f) && !at<uint8_t>(wm, 0x118), "só a chuva");
        if (p.v == ps[5].v) check(at<uint8_t>(wm, 0x118) && !at<uint8_t>(wm, 0x110), "só o vento");
        on(p.k, 0); run(0.5f); check(native_now(), "ajuste desligado devolve");
    }
    on("CtNuvens", 2); on("CtNuvensAj", 1); run(0.2f); check(sky_name.rfind("Rain_", 0) == 0, "nuvens fechadas");
    on("CtNuvensAj", 0); run(3); check(sky_name == "DayCycle" && native_now(), "nuvens do jogo");

    // 9. horário
    float base = clock_();
    on("CtHorario", 1);
    for (int p = 1; p < 8; ++p) { on("CtPeriodo", p); frame(); check(near_(clock_(), kPeriodMinutes[p] * 60.0f, 0.002f), "período do dia"); check(near_(menu["CtHora"] * 60 + menu["CtMinuto"], float(kPeriodMinutes[p])), "menu mostra a hora"); }
    slide("CtHora", 9); slide("CtMinuto", 17); frame(); check(near_(clock_(), 33420, 0.001f) && menu["CtPeriodo"] == 0, "9:17");
    run(2); check(near_(clock_(), 33420 + 512, 0.001f), "ciclo anda");
    slide("CtCicloVel", 5); base = clock_(); run(2); check(near_(clock_() - base, 2560, 0.01f), "ciclo 5x");
    on("CtCiclo", 0); frame(); base = clock_(); run(2); check(clock_() == base, "ciclo desligado");
    on("CtCiclo", 1); run(1); check(clock_() > base, "ciclo religado");
    on("CtCongelar", 1); run(2); check(clock_() == 33420, "congelado");
    on("CtClima", kHeavy); run(1); check(clock_() == 33420 && sky_name == "Rain_Morning01", "congelado com chuva forte");
    slide("CtHora", 22); run(0.5f); check(clock_() == 22 * 3600 + 17 * 60 && sky_name == "Rain_EarlyNight01", "céu acompanha a hora");
    on("CtCongelar", 0); slide("CtCicloVel", 1); base = clock_(); run(4); check(near_(clock_(), base + 1024, 0.002f), "descongelado anda com céu de hora fixa");
    on("CtClima", 0); run(0.2f); check(sky_name == "DayCycle", "só horário: céu contínuo");
    on("CtHorario", 0); run(0.2f);
    on("CtLigado", 0); run(3); check(native_now(), "horário devolvido");

    // 10. o relógio volta para a hora em que o jogo estaria
    base = clock_(); on("CtLigado", 1); on("CtHorario", 1); on("CtCongelar", 1); on("CtPeriodo", 7); run(10);
    on("CtLigado", 0); run(1); check(near_(clock_(), wrap_day(base + 11 * 256), 0.003f), "hora do jogo sem o mod");

    // 11. corrida: o jogo troca o céu; com a trava o nosso volta, e desligando fica o da corrida
    on("CtCongelar", 0); on("CtHorario", 0); on("CtClima", kHeavy); on("CtLigado", 1); run(1);
    game_sets_sky("Clear_EarlyAfternoon01"); run(0.1f);
    check(sky_name.rfind("Rain_", 0) == 0, "trava: nosso céu de volta");
    on("CtLigado", 0); run(3); check(sky_name == "Clear_EarlyAfternoon01" && !at<uint8_t>(sky, 0x5A), "desligar devolve o céu da corrida");
    game_sets_sky("DayCycle"); run(1);
    // sem trava: o pedido do jogo vence
    on("CtTravar", 0); on("CtLigado", 1); run(1); game_sets_sky("Clear_EarlyAfternoon01"); run(0.1f);
    check(g_wx.weather == 0 && g_wx_released, "sem trava, o jogo assume");
    check(sky_name == "Clear_EarlyAfternoon01", "sem trava, céu do jogo"); g_wx_released = false;
    game_sets_sky("DayCycle"); run(3);
    on("CtClima", kLight); for (int i = 0; i < 301 * 10; ++i) frame(0.1f); check(g_wx.weather == 0, "sem trava: volta em 5 minutos"); g_wx_released = false;
    on("CtTravar", 1); on("CtLigado", 0); run(3); check(native_now(), "tudo devolvido");

    // 12. troca de mapa com tudo ligado
    on("CtClima", kExtreme); on("CtHorario", 1); on("CtLigado", 1); run(1);
    init_sky(sky2, 50000); cur_sky = sky2; sky_name = "DayCycle"; std::memset(wm2, 0, sizeof wm2);
    for (int i = 0; i < 60; ++i) frame(1 / 60.0f, wm2);
    check(at<uint8_t>(wm2, 0x110) && sky_name.rfind("Rain_", 0) == 0, "mapa novo recebe o clima");
    on("CtLigado", 0); for (int i = 0; i < 200; ++i) frame(1 / 60.0f, wm2);
    check(!at<uint8_t>(wm2, 0x110) && at<float>(sky2, 0x4C) == 256 && !at<uint8_t>(sky2, 0x5A) && !at<uint8_t>(sky2, 0x58), "mapa novo devolvido");
    std::memset(wm, 0, sizeof wm); std::memset(windobj, 0, sizeof windobj); init_sky(sky, 36000); cur_sky = sky; sky_name = "DayCycle"; on("CtHorario", 0); run(3);

    // 13. restaurar padrão
    for (const P& p : ps) on(p.k, 1);
    on("CtClima", kExtreme); on("CtLigado", 1); run(1); on("CtRestaurar", 1); run(12);
    check(g_wx.master && g_wx.weather == 0 && g_wx.fade == 10 && menu["CtClima"] == 0 && menu["CtChuvaAj"] == 0 && menu["CtRestaurar"] == 0, "padrão no menu");
    run(3); check(native_now(), "padrão = jogo normal");

    // 14. liga e desliga 3000 vezes trocando de tudo
    std::srand(7);
    for (int i = 0; i < 3000; ++i) {
        on("CtLigado", std::rand() & 1); on("CtClima", std::rand() % kWeathers); on("CtHorario", std::rand() & 1); on("CtPeriodo", std::rand() % 8);
        on("CtCongelar", std::rand() & 1); on("CtCiclo", std::rand() & 1); on("CtTravar", std::rand() & 1); on("CtNuvensAj", std::rand() & 1);
        const WxParamRow& r = kWxRows[std::rand() % kParams]; on(r.key_on, std::rand() & 1); slide(r.key_val, r.min + (r.max - r.min) * (std::rand() % 100) / 99.0f);
        slide("CtTransicao", float(std::rand() % 3)); if (std::rand() % 9 == 0) game_sets_sky(std::rand() & 1 ? "DayCycle" : "Clear_EarlyAfternoon01");
        for (int j = std::rand() % 6; j >= 0; --j) frame();
        for (int o : {0x0C, 0x274, 0x3F8}) if (!std::isfinite(at<float>(S, o))) check(false, "valor inválido");
        if (!(clock_() >= 0 && clock_() <= 86400)) check(false, "relógio fora do dia");
    }
    game_sets_sky("DayCycle"); on("CtLigado", 0); run(3);
    check(native_now(), "depois de 3000 trocas, tudo devolvido");
    check(g_faults == 0, "nenhum erro");

    // 15. ini
    on("CtClima", kHeavy); on("CtLigado", 1); slide("CtSol", 1.35f); wx_save(); wx_defaults(); g_wx.master = false; wx_load();
    check(g_wx.master && near_(g_wx.val[kSun], 1.35f), "ini guarda e lê");
    // 1.22.4: tempestade e ajustes ligados não voltam na abertura seguinte; horário e volume voltam
    on("CtClima", kExtreme); on("CtChuvaAj", 1); on("CtNuvensAj", 1); on("CtHorario", 1); slide("CtHora", 21); wx_save();
    check(wx_ini("CtClima", 0) == kExtreme && wx_ini("CtChuvaAj", 0) == 1, "ini com a tempestade gravada");
    wx_load();
    bool any = g_wx.sky_on || g_wx.weather != 0; for (int i = 0; i < kParams; ++i) any = any || g_wx.on[i];
    check(g_wx.master && !any, "abre com o clima do jogo");
    check(g_wx.time_on && g_wx.hour == 21, "horário guardado");
    on("CtHorario", 0);
    run(120); check(at<float>(S, 0x3F8) == 0 && last_emission == nat_precip, "nenhum clarão ou chuva do mod depois de abrir");
    wx_defaults();
    DeleteFileW(g_ini.c_str());

    // 16. (1.23.4) o mod não toca trovão
    // 17. abrir e fechar a seção
    section_button_test(fake_game);
    scroll_test(fake_game);
    if (argc > 3) {
        wchar_t dir[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, argv[3], -1, dir, MAX_PATH);
        g_mount = std::wstring(dir) + L"\\mount";
        std::wstring d = g_mount;
        for (const wchar_t* s : {L"", L"\\mediaoverride", L"\\UI", L"\\Scenes", L"\\Anthem"}) { d += s; CreateDirectoryW(d.c_str(), nullptr); }
        section_page_test(dir, L"A_ModPage_01.xaml", L"Anthem\\A_ModPage_01");
        section_page_test(dir, L"A_ModOptions.xaml", L"Anthem\\A_ModOptions");
    }
    std::printf("%d conferências certas, %d erradas\n", g_ok, g_bad);
    return g_bad != 0;
}
