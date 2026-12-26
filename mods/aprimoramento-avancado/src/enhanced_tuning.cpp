// Enhanced Tuning para Forza Horizon 3 (FH3 Mod Platform). Baseado no FH2-EnhancedTuning (Pantsedit).
//
// 0.4.0, só no carro do jogador (detalhes em et_calc.h):
//   - escala de torque: 1x, 1,5x ou 2x (no spec do carro, a cada construção);
//   - grip "estilo FH6": aderência lateral extra aplicada no centro de massa a cada tick da física (vale na hora,
//     sem reconstruir o carro), mais tração/frenagem até 2x no spec. Atrito lateral dos pneus, downforce e CG ficam
//     de fábrica: a direção responde como de fábrica e a força extra não gera torque de capotamento.
//
// 0.9.0: o grip não é mais uma opção do menu: é uma peça da oficina ("Aderência dos pneus", seção Pneus e rodas), por
// carro, no sistema de peças do platform (register_upgrade), que guarda a peça de cada carro e cuida da compra.
//
// 0.10.0: o torque também virou peça da oficina ("Torque do motor", seção Motor), e a tela de tunagem mostra os números do
// carro com as peças (velocidade final, 0-100, frenagem): o teste simulado dessa tela recebe o mesmo torque e tração.
//
// 0.11.0: a cola na pista virou a peça "Aerodinâmica Ativa" (seção Aerodinâmica). A tunagem não tem mais linhas do mod.
//
// Spec (docs/port-map.md): o carregador central do carro (game+0x19E6A80) preenche o "spec" a cada construção. O mod
// intercepta DUAS chamadas dele — a da construção em jogo (game+0x189BB4F) e a do teste da tela de tunagem
// (game+0x3E68D9) — e logo depois multiplica os valores de fábrica, só no carro do jogador. As outras chamadas (PI,
// classe, oficina, garagem) ficam de fábrica.
//
// Física: o NitroSystem II já intercepta o fim do tick de cada carro (360 Hz), sabe qual é o do jogador, qual eixo do
// mundo é o vertical e se o carro está no chão. Ele exporta FnFNitro_SetPlayerTickCallback; o Enhanced Tuning se
// registra ali, em vez de interceptar o mesmo ponto uma segunda vez. Sem o NitroSystem II, só o torque e a tração valem.
// 0.12.0: não depende mais do NitroSystem II: o mod tem a física própria (install_own_tick); o Nitro é só reserva.
// Campos do CCarDynamics (confirmados pelo NitroSystem II no FH3): velocidade +0x10, rotação +0x70/+0x80/+0x90 (nariz).
//
// Segurança: antes de interceptar, confere os bytes de cada instrução que prova um offset; se algo não bater, não
// instala nada. Antes de escrever, confere se os valores de fábrica estão nas faixas do banco; senão não escreve.
#include "fh3mod.h"
#include "texto_menu.h"   // acentos na aba MODS
#include "et_calc.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

#ifndef ET_VERSION
#define ET_VERSION "0.12.2"
#endif

namespace {

const FH3ModApi* g_api = nullptr;
FH3Mod* g_mod          = nullptr;
HANDLE g_stop          = nullptr;
HANDLE g_thread        = nullptr;
std::wstring g_ini;    // fh3-mods\EnhancedTuning.ini

constexpr int kTorqueCount = sizeof et::kTorqueChoices / sizeof et::kTorqueChoices[0];
constexpr int kGripCount   = sizeof et::kGripChoices / sizeof et::kGripChoices[0];

std::atomic<bool> g_enabled{true}, g_debug{false};
// 0.8.2: desligado na lista "Mods instalados" da página MODS (o platform só descarrega a DLL ao reiniciar; o mod lê a
// lista, fh3-mods\platform-disabled.txt, que o platform grava na hora do clique, e se desliga/religa sozinho na hora)
std::atomic<bool> g_list_off{false};
bool active() { return g_enabled && !g_list_off; }
std::atomic<int> g_torque_idx{0};   // 0.10.0: estágio da peça de torque no carro do jogador = índice em kTorqueChoices
std::atomic<int> g_grip_idx{0};     // 0.9.0: estágio da peça no carro do jogador (0 = de fábrica) = índice em kGripChoices
int g_tire_part = -1;               // peça "Aderência dos pneus" no platform (-1 = não registrada)
int g_torque_part = -1;             // peça "Torque do motor" no platform (idem)
int g_aero_part = -1;               // peça "Aerodinâmica Ativa" no platform (idem)
std::atomic<int> g_glue{0};   // cola na pista, 0 a 3; 0.11.0: estágio da peça no carro do jogador
std::atomic<int> g_log_budget{150};
std::atomic<int> g_event_budget{60};   // 0.12.1: linhas raras que saem mesmo com o registro de diagnóstico desligado
uint32_t g_hotkey_vk = VK_F7, g_hotkey_mods = 0, g_hotkey_pad = 0;

void say(const char* fmt, ...) {
    char line[512];
    va_list a;
    va_start(a, fmt);
    std::vsnprintf(line, sizeof line, fmt, a);
    va_end(a);
    if (g_api && g_mod) g_api->log(g_mod, line);
}

// 0.11.5: memória do jogo lida e escrita pelo sistema. __try/__except compila, mas NÃO pega nada neste compilador
// (llvm-mingw, testado em 22/12): um endereço que o jogo já liberou fecharia o jogo. ReadProcessMemory/WriteProcessMemory
// no próprio processo só devolvem false.
bool mem_read(const void* at, void* out, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), at, out, n, &got) && got == n;
}
bool mem_write(void* at, const void* in, size_t n) {
    SIZE_T put = 0;
    return WriteProcessMemory(GetCurrentProcess(), at, in, n, &put) && put == n;
}

// ---- ini ----
int ini_int(const wchar_t* sec, const wchar_t* key, int def) { return (int)GetPrivateProfileIntW(sec, key, def, g_ini.c_str()); }
// 0.12.1: só grava o que mudou (até a 0.12.0 cada clique regravava o arquivo 9 vezes).
void ini_put_int(const wchar_t* sec, const wchar_t* key, int v) {
    if (ini_int(sec, key, INT_MIN) == v) return;
    wchar_t buf[24];
    std::swprintf(buf, 24, L"%d", v);
    WritePrivateProfileStringW(sec, key, buf, g_ini.c_str());
}

void load_settings() {
    g_enabled    = ini_int(L"EnhancedTuning", L"Ativado", 1) != 0;
    g_debug      = ini_int(L"EnhancedTuning", L"DebugLog", 0) != 0;
    g_hotkey_vk   = (uint32_t)ini_int(L"Atalho", L"Tecla", VK_F7);
    g_hotkey_mods = (uint32_t)ini_int(L"Atalho", L"Modificadores", 0);
    g_hotkey_pad  = (uint32_t)ini_int(L"Atalho", L"Controle", 0);
}

void save_settings() {
    ini_put_int(L"EnhancedTuning", L"Ativado", g_enabled ? 1 : 0);
    ini_put_int(L"EnhancedTuning", L"DebugLog", g_debug ? 1 : 0);
    ini_put_int(L"Atalho", L"Tecla", (int)g_hotkey_vk);
    ini_put_int(L"Atalho", L"Modificadores", (int)g_hotkey_mods);
    ini_put_int(L"Atalho", L"Controle", (int)g_hotkey_pad);
}

// Chaves de versões antigas (torque, grip e cola viraram peças da oficina; a proteção não existe mais): uma vez, ao carregar.
void drop_old_settings() {
    for (const wchar_t* key : {L"Torque", L"Grip", L"Cola", L"ProtecaoCapotamento"}) {
        wchar_t v[8] = L"";
        if (GetPrivateProfileStringW(L"EnhancedTuning", key, L"", v, 8, g_ini.c_str()) > 0)
            WritePrivateProfileStringW(L"EnhancedTuning", key, nullptr, g_ini.c_str());
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Spec: torque e tração
// ---------------------------------------------------------------------------------------------------------------
constexpr uint32_t kCallRva   = 0x189BB4F;   // CALL game+0x19E6A80 dentro de game+0x189BA70 (construção em jogo)
constexpr uint32_t kBenchCallRva = 0x3E68D9;   // CALL game+0x19E6A80 dentro de game+0x3E6730 (teste da tela de tunagem)
constexpr uint32_t kLoaderRva = 0x19E6A80;

// Cada instrução que prova um offset escrito, com os bytes do exe de 05/06/2018 (docs/port-map.md §2.1).
struct Guard { uint32_t rva; unsigned char bytes[9]; uint8_t n; const char* what; };
const Guard kGuards[] = {
    {kCallRva,  {0xE8, 0x2C, 0xAF, 0x14, 0x00}, 5, "CALL do carregador na construção em jogo"},
    {kLoaderRva, {0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x40, 0x18, 0x48, 0x89}, 9, "início do carregador central"},
    {0x19E6ACC, {0x4C, 0x8B, 0xF1}, 3, "carregador: r14 = spec"},
    {0x19E7B75, {0xC4, 0xC1, 0x7A, 0x11, 0xB6, 0x5C, 0x01, 0x00, 0x00}, 9, "spec+0x15C GameTorqueScale"},
    {0x19E8375, {0xC4, 0xC1, 0x7A, 0x11, 0x86, 0xC0, 0x05, 0x00, 0x00}, 9, "spec+0x5C0 FrontLongFrictionScale"},
    {0x19E8445, {0xC4, 0xC1, 0x7A, 0x11, 0x86, 0xC8, 0x05, 0x00, 0x00}, 9, "spec+0x5C8 RearLongFrictionScale"},
};

// O carregador recebe 8 argumentos (rcx spec, rdx, r8 &id, r9, e na pilha um ponteiro e três bytes, 8 bytes cada).
using LoaderFn = uint64_t (*)(void*, void*, void*, void*, void*, uint64_t, uint64_t, uint64_t);
LoaderFn g_loader = nullptr, g_bench_loader = nullptr;

// 0.11.5: pelo sistema (mem_read/mem_write): um endereço que o jogo já liberou só devolve false
bool read_spec(const char* p, et::Spec& s) {
    return mem_read(p + et::OFF_TORQUE, &s.torque, 4) && mem_read(p + et::OFF_FRONT_LONG, &s.front_long, 4) &&
           mem_read(p + et::OFF_REAR_LONG, &s.rear_long, 4);
}

bool write_spec(char* p, const et::Spec& s) {
    return mem_write(p + et::OFF_TORQUE, &s.torque, 4) && mem_write(p + et::OFF_FRONT_LONG, &s.front_long, 4) &&
           mem_write(p + et::OFF_REAR_LONG, &s.rear_long, 4);
}

// ---- ligar, desligar e trocar de peça na hora ----
// Da 0.8.1 à 0.12.1 o mod procurava na memória do jogo inteira as cópias do spec. Era lento (22 s) e na prática não servia: na
// sessão de 25/12 21:16 o spec guardado já tinha sido descartado pelo jogo e o torque de 1,5x continuou depois do F7.
// 0.12.2: nada de busca. O velocímetro diz qual é o carro do jogador; o mod o reconhece pelos valores que escreveu na montagem
// (g_built) e, no fim do tick, troca o torque e a tração na dinâmica do carro (et::kDynTorque, et::kDynLong).
SRWLOCK g_live_lock = SRWLOCK_INIT;      // guarda g_built, g_player e g_target
et::BuiltCars g_built;                   // carros do jogador montados nesta sessão
std::atomic<uint32_t> g_build_gen{0};    // sobe a cada montagem de um carro do jogador
std::atomic<bool> g_live_ok{false};      // os bytes que provam os campos da dinâmica conferem

struct PlayerCar { uintptr_t iface = 0; et::BuiltCar car; };   // iface = interface da dinâmica (dinâmica + 0x4B0)
PlayerCar g_player;                      // iface 0 = nenhum carro seu reconhecido
struct LiveTarget { uintptr_t iface = 0; et::Spec want{}, built{}; };   // built = o que o mod escreveu na montagem
LiveTarget g_target;
std::atomic<uint32_t> g_target_seq{0};   // sobe quando g_target muda ou o carro é reconhecido de novo

// Multiplicadores das peças instaladas no carro (estágio desconhecido ou peça não registrada = de fábrica).
struct CarParts { float torque, grip; };
float torque_of(int stage) { return et::kTorqueChoices[et::torque_stage(stage)]; }
float grip_of(int stage) { return et::kGripChoices[et::grip_stage(stage)]; }
// 0.12.1: as peças DESTE carro da garagem. Até a 0.12.0 a troca na hora usava as do último aviso do platform, que logo
// depois de trocar de carro ainda podiam ser as do carro anterior.
CarParts parts_of_garage(int32_t garage) {
    return {torque_of(g_torque_part >= 0 ? g_api->upgrade_stage(g_mod, g_torque_part, garage) : 0),
            grip_of(g_tire_part >= 0 ? g_api->upgrade_stage(g_mod, g_tire_part, garage) : 0)};
}

bool debug_line() { return g_debug && g_log_budget.fetch_sub(1) > 0; }
bool event_line() { return g_debug || g_event_budget.fetch_sub(1) > 0; }

// Valores que o carro deve ter agora (de fábrica com o mod desligado). nullptr = ok; senão o motivo de não mexer.
const char* target_spec(const et::Spec& stock, const CarParts& parts, et::Spec& out) {
    out = stock;
    if (active())
        if (const char* bad = et::apply(out, parts.torque, parts.grip)) return bad;   // não acontece: passou na construção
    et::mark(out);
    return nullptr;
}

SRWLOCK g_retune_lock = SRWLOCK_INIT;   // uma troca por vez: a última a ler as peças é a última a escrever

// Calcula o torque e a tração que o carro do jogador deve ter agora e deixa para o próximo tick da física aplicar.
void retune_live(const char* why) {
    AcquireSRWLockExclusive(&g_retune_lock);
    AcquireSRWLockShared(&g_live_lock);
    const PlayerCar p = g_player;
    ReleaseSRWLockShared(&g_live_lock);
    char result[220] = "";
    bool quiet = false;
    et::Spec want{};
    if (!g_live_ok) {
        std::snprintf(result, sizeof result, "torque e tração valem na próxima montagem do carro (outra versão do jogo?)");
    } else if (!p.iface) {
        std::snprintf(result, sizeof result, "nenhum carro seu na pista agora; torque e tração valem assim que ele aparecer");
    } else if (const char* bad = target_spec(p.car.stock, parts_of_garage(p.car.garage), want)) {   // fora da trava: o platform tem as dele
        std::snprintf(result, sizeof result, "%s de fábrica fora da faixa esperada; nada alterado", bad);
    } else {
        AcquireSRWLockExclusive(&g_live_lock);
        const bool current = g_player.iface == p.iface;   // trocou de carro neste instante: o velocímetro chama de novo
        quiet = g_target.iface == p.iface && et::same(g_target.want, want);
        if (current) { g_target = {p.iface, want, p.car.written}; ++g_target_seq; }
        ReleaseSRWLockExclusive(&g_live_lock);
        std::snprintf(result, sizeof result, "carro %d (garagem %d): torque %.3f, tração %.3f/%.3f no próximo tick (fábrica %.3f, %.3f/%.3f)",
                      p.car.model, (int)p.car.garage, want.torque, want.front_long, want.rear_long, p.car.stock.torque,
                      p.car.stock.front_long, p.car.stock.rear_long);
    }
    ReleaseSRWLockExclusive(&g_retune_lock);
    if (!quiet || debug_line()) say("%s: %s", why, result);
}

int read_car_id(const void* p) {
    int id = 0;
    if (!mem_read(p, &id, sizeof id)) return 0;
    return (id >= 100 && id < 100000000) ? id : 0;   // ids do Data_Car começam em 249
}

void tune_built_car(char* spec, const void* id_ptr) {
    const int id = read_car_id(id_ptr);
    if (!id) return;
    // O platform diz se é o carro do jogador (IA do mesmo modelo, carros emprestados e de exibição = 0).
    const int32_t garage = g_api->upgrade_garage_for_car(id, FH3MOD_CAR_MAKE_DRIVEN);
    if (garage <= 0) {
        if (debug_line()) say("carro %d construído: não é do jogador (IA/emprestado); de fábrica", id);
        return;
    }
    const float torque = torque_of(g_torque_part >= 0 ? g_api->upgrade_stage_for_car(g_mod, g_torque_part, id) : 0);
    const float grip   = grip_of(g_tire_part >= 0 ? g_api->upgrade_stage_for_car(g_mod, g_tire_part, id) : 0);
    et::Spec s{};
    if (!read_spec(spec, s)) { say("carro %d: não consegui ler o spec; nada alterado", id); return; }
    const et::Spec stock = s;
    const bool on = active();
    const char* const bad = on ? et::apply(s, torque, grip) : nullptr;   // desligado: de fábrica, só com a marca
    et::mark(s);
    if (bad) { say("carro %d (garagem %d): %s de fábrica fora da faixa esperada; NADA alterado neste carro", id, (int)garage, bad); return; }
    if (!write_spec(spec, s)) { say("carro %d: não consegui escrever o spec; nada alterado", id); return; }
    AcquireSRWLockExclusive(&g_live_lock);
    g_built.add({et::car_model(id), garage, stock, s});
    ReleaseSRWLockExclusive(&g_live_lock);
    ++g_build_gen;   // o velocímetro reconhece o carro de novo (e aí vale o ligado/desligado daquele momento)
    if (!on) return;
    if (debug_line())
        say("carro %d (garagem %d): peças: torque %.1fx (%.3f->%.3f), aderência %.1fx, tração/frenagem %.1fx; pneus (lateral), downforce e CG de fábrica",
            id, (int)garage, torque, stock.torque, s.torque, grip, et::long_scale(grip));
}

uint64_t loader_detour(void* spec, void* a2, void* id_ptr, void* a4, void* a5, uint64_t a6, uint64_t a7, uint64_t a8) {
    const uint64_t ret = g_loader(spec, a2, id_ptr, a4, a5, a6, a7, a8);
    if (spec && id_ptr) tune_built_car(static_cast<char*>(spec), id_ptr);
    return ret;
}

// 0.12.1: na lista de peças da oficina o jogo faz o mesmo teste sozinho, 1 s depois de o cursor parar numa peça. O platform só
// diz a peça em destaque (upgrade_stage) nos primeiros 300 ms, então o teste saía com a peça antiga: parado no Torque 1,5x ou
// 2x a velocidade final era a de antes. O mod marca quando o teste é o da oficina (a chamada em game+0x16FA7F4) e aí usa a peça
// em destaque enquanto o cursor fica nela. Na tela de tunagem (outra chamada, game+0x16FA668) vale só a peça instalada.
// 0.12.2: na 0.12.1 as duas chamadas estavam trocadas (registro de 25/12 21:06: parado no 2x, o teste saiu com 1,5x).
constexpr uint32_t kShopBenchRva = 0x16FA7F4;   // CALL game+0x12570E0 dentro de game+0x16FA680
const unsigned char kShopBenchBytes[5] = {0xE8, 0xE7, 0xC8, 0xB5, 0xFF};
using ShopBenchFn = uint64_t (*)(void*, void*, void*, void*);
ShopBenchFn g_shop_bench = nullptr;
std::atomic<DWORD> g_shop_thread{0};   // a thread que está no teste da oficina (o jogo monta o carro do teste nela mesma)

uint64_t shop_bench_detour(void* a, void* b, void* c, void* d) {
    g_shop_thread = GetCurrentThreadId();
    const uint64_t ret = g_shop_bench(a, b, c, d);
    g_shop_thread = 0;
    return ret;
}

int bench_stage(int part, int32_t garage, bool shop) {
    if (part < 0) return 0;
    if (shop && uint32_t(garage) == g_api->upgrade_active_garage())
        if (const int shown = g_api->upgrade_preview_stage(g_mod, part); shown >= 0) return shown;
    return g_api->upgrade_stage(g_mod, part, garage);
}

// 0.10.0: teste da tela de tunagem (0-100, velocidade final, frenagem, força lateral). O jogo monta um spec à parte
// (game+0x3E6730, só chamado por esse teste), simula até 90 s de aceleração e mostra a maior velocidade. O resultado só
// vai para a tela: PI, classe e save vêm de outras chamadas do carregador, que continuam de fábrica.
void tune_bench_spec(char* spec, const void* id_ptr) {
    if (!active()) return;
    const int id = read_car_id(id_ptr);
    if (!id) return;
    const bool shop = g_shop_thread.load() == GetCurrentThreadId();
    const char* const where = shop ? "oficina" : "tela de tunagem";
    const int32_t garage = g_api->upgrade_garage_for_car(id, FH3MOD_CAR_IS_PLAYERS);   // a tela é a do carro do jogador
    if (garage <= 0) {
        if (debug_line()) say("%s: carro %d não é do jogador; números de fábrica", where, id);
        return;
    }
    const float torque = torque_of(bench_stage(g_torque_part, garage, shop));
    const float grip   = grip_of(bench_stage(g_tire_part, garage, shop));
    if (torque > 1.0f || grip > 1.0f) {
        et::Spec s{};
        if (!read_spec(spec, s)) return;
        const char* bad = et::apply(s, torque, grip);
        if (bad || !write_spec(spec, s)) {
            say("%s: carro %d: %s; números de fábrica", where, id, bad ? bad : "não consegui escrever");
            return;
        }
    }
    if (event_line()) say("%s: velocidade final e aceleração do carro %d (garagem %d) calculadas com torque %.1fx e tração/frenagem %.1fx", where, id, (int)garage, torque, et::long_scale(grip));
}

uint64_t bench_loader_detour(void* spec, void* a2, void* id_ptr, void* a4, void* a5, uint64_t a6, uint64_t a7, uint64_t a8) {
    const uint64_t ret = g_bench_loader(spec, a2, id_ptr, a4, a5, a6, a7, a8);
    if (spec && id_ptr) tune_bench_spec(static_cast<char*>(spec), id_ptr);
    return ret;
}

// ---------------------------------------------------------------------------------------------------------------
// Física: grip no fim de cada tick do carro do jogador (0.12.0: pelo hook próprio release_hook; reserva: o NitroSystem II)
// ---------------------------------------------------------------------------------------------------------------
constexpr int kCarVel = 0x10, kCarRow0 = 0x70, kCarRow1 = 0x80, kCarFwd = 0x90;
using PlayerTickFn = void (*)(void* car, float dt, int up_axis, int grounded);
using SetTickFn    = void (*)(PlayerTickFn);
SetTickFn g_set_tick = nullptr;

std::atomic<uint32_t> g_ticks{0}, g_applied{0}, g_air{0}, g_noaxis{0}, g_tilted{0}, g_badrows{0}, g_slow{0};
std::atomic<float> g_max_lat{0.0f}, g_sum_removed{0.0f};

// Qual linha da rotação é o lado (et::side_row_vote): aprendido com 1 s seguido de votos iguais, carro reto.
std::atomic<int> g_layout{0}, g_layout_report{0};
int g_vote_last = 0, g_vote_count = 0;   // só na thread da física

void learn_layout(const char* c, int up) {
    const int v = et::side_row_vote(reinterpret_cast<const float*>(c + kCarRow0), reinterpret_cast<const float*>(c + kCarRow1), up);
    if (!v) return;
    if (v != g_vote_last) { g_vote_last = v; g_vote_count = 0; }
    if (++g_vote_count >= 360) { g_layout.store(v); g_layout_report.store(1); }
}

et::AirDetector g_air_det;     // só na thread da física
std::atomic<int> g_player_air{0};   // 1 = o carro do jogador está no ar (exportado para o NitroSystem II)
void* g_air_car = nullptr;
std::atomic<int> g_d_landings{0}, g_d_air{0}, g_d_ramp{0}, g_d_light{0}, g_d_load_n{0};
std::atomic<float> g_d_load_sum{0.0f};
std::atomic<float> g_d_min_d{0.0f}, g_d_max_jump{0.0f};

double now_seconds() {
    static LARGE_INTEGER freq{};
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) / static_cast<double>(freq.QuadPart);
}

// ---- 0.6.0: rodas no chão, contadas na rotina de atrito do pneu (et::ContactTracker) ----
// game+0x1D23DD3 (vmulss xmm0, xmm11, xmm5): roda uma vez por roda em contato; RSI = CCarDynamics do carro. O mod só lê
// RSI (nada é escrito). Bytes do exe de 05/06/2018 conferidos antes de instalar.
constexpr uint32_t kTireRva = 0x1D23DD3;
const unsigned char kTireBytes[13] = {0xC5, 0xA2, 0x59, 0xC5, 0xC5, 0x7A, 0x10, 0x9C, 0x24, 0x88, 0x01, 0x00, 0x00};
std::atomic<uintptr_t> g_contact_car{0};
std::atomic<uint32_t> g_contacts{0};
std::atomic<bool> g_contact_hooked{false};
et::ContactTracker g_contact;   // só na thread da física
std::atomic<int> g_c_gap{0};
std::atomic<int> g_c_valid{0}, g_c_air_ticks{0}, g_c_half{0}, g_c_landings{0}, g_c_air{0};
std::atomic<uint32_t> g_c_events{0};
std::atomic<float> g_c_rate{0.0f}, g_c_zero{0.0f};
std::atomic<int> g_c_valid_report{0};   // 0.12.1: contatos por segundo de um sinal recém-conferido (a thread do log escreve e zera)
// 0.6.2: lado horizontal do carro no último tick com roda no chão (fixo durante um pulinho) e ângulo nariz x trajetória
// no pouso (diagnóstico: a direção no ar gira o carro?)
float g_side_ref[3] = {0, 0, 0};   // só na thread da física
bool g_side_ref_ok = false;
std::atomic<int> g_c_hops{0};
std::atomic<float> g_c_land_angle{0.0f};
// 0.6.3 (só diagnóstico): rodas no chão por rajada e nariz acima da trajetória (frente levantando?)
std::atomic<int> g_w_bins[4] = {};   // 1, 2, 3, 4 rodas
std::atomic<int> g_pitch_ticks{0};   // ticks no chão com o nariz mais de 3° acima da trajetória
std::atomic<float> g_pitch_max{0.0f};
std::atomic<float> g_glue_up{0.0f}, g_glue_down{0.0f};   // 0.7.0: m/s tirados para cima / postos para baixo
std::atomic<int> g_glue_air_ticks{0};

void tire_contact(FH3Context* ctx, void*) {
    const uintptr_t car = g_contact_car.load(std::memory_order_relaxed);
    if (car && ctx->rsi == car) g_contacts.fetch_add(1, std::memory_order_relaxed);
}

// ---- 0.12.1: contas que só servem ao registro de diagnóstico (só rodam com ele ligado) ----
void contact_stats(const char* c, uint32_t wheels, int up, int layout) {
    g_c_events.fetch_add(wheels, std::memory_order_relaxed);
    g_c_valid.store(g_contact.valid ? 1 : 0, std::memory_order_relaxed);
    g_c_rate.store(g_contact.last_rate, std::memory_order_relaxed);
    g_c_zero.store(g_contact.valid ? g_contact.period : g_contact.last_period, std::memory_order_relaxed);
    g_c_gap.store(g_contact.last_max_gap, std::memory_order_relaxed);
    if (g_contact.air) g_c_air_ticks.fetch_add(1, std::memory_order_relaxed);
    else if (g_contact.hop) g_c_half.fetch_add(1, std::memory_order_relaxed);
    g_c_hops.fetch_add(g_contact.diag_hops, std::memory_order_relaxed);
    g_c_landings.fetch_add(g_contact.diag_landings, std::memory_order_relaxed);
    g_c_air.fetch_add(g_contact.diag_air, std::memory_order_relaxed);
    if (wheels && !g_contact.diag_landings && g_contact.valid) {
        const float w = g_contact.wheels;
        g_w_bins[w >= 3.5f ? 3 : w >= 2.5f ? 2 : w >= 1.5f ? 1 : 0].fetch_add(1, std::memory_order_relaxed);
    }
    if (up < 0 || up > 2) return;
    const float* v = reinterpret_cast<const float*>(c + kCarVel);
    const float* f = reinterpret_cast<const float*>(c + kCarFwd);
    if (g_contact.valid && !g_contact.air && !g_contact.hop && layout != 0) {
        const float s = layout > 0 ? 1.0f : -1.0f;
        const float lv = std::sqrt(et::dot3(v, v)), lf = std::sqrt(et::dot3(f, f));
        if (lv > 15.0f && lf > 0.5f) {
            const float pv = std::asin(std::fmax(-1.0f, std::fmin(1.0f, v[up] * s / lv)));
            const float pf = std::asin(std::fmax(-1.0f, std::fmin(1.0f, f[up] * s / lf)));
            const float rel = (pf - pv) * 57.29578f;
            if (rel > 3.0f) g_pitch_ticks.fetch_add(1, std::memory_order_relaxed);
            if (rel > g_pitch_max.load(std::memory_order_relaxed)) g_pitch_max.store(rel, std::memory_order_relaxed);
        }
    }
    if (g_contact.diag_landings) {   // ângulo entre o nariz e a trajetória no pouso (horizontal)
        float vh[3] = {v[0], v[1], v[2]}, fh[3] = {f[0], f[1], f[2]};
        vh[up] = fh[up] = 0.0f;
        const float lv = std::sqrt(et::dot3(vh, vh)), lf = std::sqrt(et::dot3(fh, fh));
        if (lv > 5.0f && lf > 0.5f) {
            const float cs = std::fmax(-1.0f, std::fmin(1.0f, et::dot3(vh, fh) / (lv * lf)));
            const float ang = std::acos(cs) * 57.29578f;
            if (ang > g_c_land_angle.load(std::memory_order_relaxed)) g_c_land_angle.store(ang, std::memory_order_relaxed);
        }
    }
}

void air_stats() {
    const float load = g_air_det.load;
    if (load < 0.5f) g_d_light.fetch_add(1, std::memory_order_relaxed);
    g_d_load_sum.store(g_d_load_sum.load(std::memory_order_relaxed) + load, std::memory_order_relaxed);
    g_d_load_n.fetch_add(1, std::memory_order_relaxed);
    if (g_air_det.diag_min_a < g_d_min_d.load(std::memory_order_relaxed)) g_d_min_d.store(g_air_det.diag_min_a, std::memory_order_relaxed);
    if (g_air_det.diag_max_jump > g_d_max_jump.load(std::memory_order_relaxed)) g_d_max_jump.store(g_air_det.diag_max_jump, std::memory_order_relaxed);
    g_d_landings.fetch_add(g_air_det.diag_landings, std::memory_order_relaxed);
    g_d_air.fetch_add(g_air_det.diag_air, std::memory_order_relaxed);
}

void player_tick(void* car, float dt, int up, int grounded) {
    const bool diag = g_debug.load(std::memory_order_relaxed);
    if (diag) g_ticks.fetch_add(1, std::memory_order_relaxed);
    char* c = static_cast<char*>(car);
    // Salto e pouso: vale sempre (mesmo com o grip em 1x), para o estado estar certo quando o grip for ligado.
    float factor = 1.0f;
    const int layout = g_layout.load(std::memory_order_relaxed);
    if (car != g_air_car) {
        g_air_det.reset(); g_contact.reset(); g_air_car = car; g_side_ref_ok = false;
        g_contact_car.store(reinterpret_cast<uintptr_t>(car), std::memory_order_relaxed);
        g_contacts.store(0, std::memory_order_relaxed);
    }
    // 0.6.0: rodas no chão
    const bool hooked = g_contact_hooked.load(std::memory_order_relaxed);
    const bool was_valid = g_contact.valid;
    const uint32_t wheels = g_contacts.exchange(0, std::memory_order_relaxed);
    const float contact_factor = hooked ? g_contact.update(wheels, dt) : 1.0f;
    const bool use_contact = g_contact.valid;
    if (use_contact && !was_valid) g_c_valid_report.store(int(g_contact.last_rate), std::memory_order_relaxed);
    if (diag && hooked) contact_stats(c, wheels, up, layout);
    g_contact.diag_hops = g_contact.diag_landings = g_contact.diag_air = 0;
    // detecção antiga, pela aceleração vertical: só enquanto o sinal das rodas não foi conferido (depois, só para o registro)
    if (up >= 0 && up <= 2 && layout != 0 && (!use_contact || diag)) {
        const float vy = reinterpret_cast<const float*>(c + kCarVel)[up] * (layout > 0 ? 1.0f : -1.0f);
        factor = g_air_det.update(vy, now_seconds());
        factor *= g_air_det.load;   // 0.5.6: carro leve (solavanco, lombada, pulinho curto) = menos grip extra
        if (!use_contact) g_player_air.store(g_air_det.air ? 1 : 0, std::memory_order_relaxed);
        if (diag) air_stats();
        g_air_det.diag_min_a = g_air_det.diag_max_jump = 0.0f;
        g_air_det.diag_landings = g_air_det.diag_air = 0;
    }
    if (use_contact) {   // 0.6.0: as rodas no chão mandam
        factor = contact_factor;
        g_player_air.store(g_contact.air ? 1 : 0, std::memory_order_relaxed);
    } else if (!grounded) {   // 0.12.1: só sem o sinal das rodas (com ele, cortava o grip por ~15 ms com as rodas no chão)
        factor = 0.0f;
    }
    if (!active()) return;
    // 0.9.0: antes da cola, que também precisa dos eixos mesmo com o pneu de fábrica (grip 1x)
    if (!g_layout.load(std::memory_order_relaxed)) learn_layout(c, up);
    // 0.7.0: cola na pista (só a velocidade vertical, sempre para baixo)
    if (const int glue = g_glue.load(std::memory_order_relaxed); glue > 0 && up >= 0 && up <= 2 && layout != 0) {
        float* v = reinterpret_cast<float*>(c + kCarVel);
        const float s = layout > 0 ? 1.0f : -1.0f;
        const bool off = use_contact ? (g_contact.air || g_contact.hop) : g_air_det.air;
        const float v_up = v[up] * s;
        const float dv = et::glue_dv(glue, std::sqrt(et::dot3(v, v)), off, v_up, dt);
        if (dv > 0.0f) v[up] -= dv * s;
        if (diag && dv > 0.0f) {
            auto& sum = (off && v_up > 0.0f) ? g_glue_up : g_glue_down;
            sum.store(sum.load(std::memory_order_relaxed) + dv, std::memory_order_relaxed);
        }
        if (diag && off) g_glue_air_ticks.fetch_add(1, std::memory_order_relaxed);
    }
    const float grip = et::kGripChoices[g_grip_idx.load(std::memory_order_relaxed)];
    if (!(grip > 1.0f)) return;
    if (!(factor > 0.0f)) { if (diag) g_air.fetch_add(1, std::memory_order_relaxed); return; }
    if (diag && factor < 0.99f) g_d_ramp.fetch_add(1, std::memory_order_relaxed);   // 0.5.8: só redução de verdade
    float* vel = reinterpret_cast<float*>(c + kCarVel);
    const float grip_now = 1.0f + (grip - 1.0f) * factor;   // depois do pouso o grip volta em rampa
    const et::AssistOut o = et::grip_assist(vel, reinterpret_cast<const float*>(c + kCarRow0), reinterpret_cast<const float*>(c + kCarRow1),
                                            reinterpret_cast<const float*>(c + kCarFwd), up,
                                            g_layout.load(std::memory_order_relaxed), dt, grip_now,
                                            (use_contact && g_contact.hop && g_side_ref_ok) ? g_side_ref : nullptr);
    if (!(use_contact && g_contact.hop)) {   // com roda no chão: guarda o lado para um possível pulinho
        g_side_ref_ok = o.skip == et::Skip::None;
        if (g_side_ref_ok) { g_side_ref[0] = o.side_h[0]; g_side_ref[1] = o.side_h[1]; g_side_ref[2] = o.side_h[2]; }
    }
    if (!diag) return;
    switch (o.skip) {
        case et::Skip::None:
            g_applied.fetch_add(1, std::memory_order_relaxed);
            if (std::fabs(o.lateral) > g_max_lat.load(std::memory_order_relaxed)) g_max_lat.store(std::fabs(o.lateral), std::memory_order_relaxed);
            g_sum_removed.store(g_sum_removed.load(std::memory_order_relaxed) + std::fabs(o.removed), std::memory_order_relaxed);
            break;
        case et::Skip::NoAxis:  g_noaxis.fetch_add(1, std::memory_order_relaxed); break;
        case et::Skip::Tilted:  g_tilted.fetch_add(1, std::memory_order_relaxed); break;
        case et::Skip::BadRows: g_badrows.fetch_add(1, std::memory_order_relaxed); break;
        case et::Skip::Slow:    g_slow.fetch_add(1, std::memory_order_relaxed); break;
        default: break;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// 0.12.0: física própria, sem depender do Sistema Nitro (pedido do usuário). Até a 0.11.x a aderência e a Aerodinâmica
// Ativa só funcionavam com o NitroSystem II, que entregava o carro do jogador a cada tick. Agora o mod tem dois hooks de
// instrução próprios (o platform deixa vários mods no mesmo ponto e protege cada um), nos mesmos pontos que o Nitro usa:
//   - game+0x1D36ADA: dentro da Release da dinâmica do carro (game+0x1D36AD0, a mesma do fim do tick que o Nitro usa pela
//     vtable), antes de o contador baixar; rcx = interface da dinâmica (dinâmica + 0x4B0). Roda para todos os carros.
//   - game+0xB26744: atualização do velocímetro do HUD (game+0xB26690); rax = game+0x188C350(carro do HUD) = carro+0x71E8 =
//     interface da dinâmica do carro do jogador (o mesmo que o Nitro usa para saber qual é o carro do jogador).
// O eixo vertical e o "no chão" são calculados aqui como o Nitro calcula (et::UpAxisLearner, et::FallGrounded).
// Com o Nitro instalado, ele ainda diz qual é o carro do jogador quando o HUD não diz (HUD desligado); se os hooks próprios
// não instalarem, o mod volta a usar a física do Nitro como antes.
// ---------------------------------------------------------------------------------------------------------------
constexpr uint32_t kReleaseHookRva = 0x1D36ADA, kHudHookRva = 0xB26744, kHudGetCarRva = 0x188C350;
const unsigned char kReleaseHookBytes[] = {0x48, 0x8B, 0xF9, 0x83, 0xCB, 0xFF, 0xF0, 0x0F, 0xC1, 0x99, 0x70, 0xCD, 0x00, 0x00};
const unsigned char kHudHookBytes[]     = {0x48, 0x8B, 0x10, 0x48, 0x8B, 0xC8, 0x48, 0x8B, 0x9F, 0x18, 0x01, 0x00, 0x00};
const unsigned char kHudCallBytes[]     = {0x48, 0x8B, 0x8F, 0x20, 0x01, 0x00, 0x00, 0xE8, 0x18, 0x5C, 0xD6, 0x00};   // game+0xB2672C
const unsigned char kHudGetCarBytes[]   = {0x48, 0x8B, 0x81, 0xE8, 0x71, 0x00, 0x00, 0xC3};                     // mov rax,[rcx+71E8h]; ret
constexpr uintptr_t kIfaceOff = 0x4B0, kCarPos = 0x30;

std::atomic<bool> g_own_tick{false};          // os hooks próprios estão ligados
std::atomic<uintptr_t> g_hud_iface{0};        // interface do carro do jogador, pelo HUD
std::atomic<uint64_t> g_hud_ms{0};
std::atomic<uintptr_t> g_nitro_iface{0};      // a mesma, pelo Nitro (se instalado)
std::atomic<uint64_t> g_nitro_ms{0};
// 0.12.1: sem velocímetro na tela (HUD escondido, modo foto) e sem o Nitro, o último carro visto continua valendo enquanto a
// física dele não parar. Até a 0.12.0 a aderência e a aerodinâmica paravam 2 s depois de o velocímetro sumir.
std::atomic<uintptr_t> g_kept_iface{0};
std::atomic<uint64_t> g_kept_ms{0};
std::atomic<uint32_t> g_kept_gen{0};          // montagem do carro do jogador em que ele foi visto
std::atomic<int> g_kept_report{0};            // 1 = velocímetro sumiu, segue no último carro; 2 = largou o último carro
constexpr int64_t kSeenMs = 2000, kKeptGapMs = 500;
// ms desde a marca; com sinal: outra thread pode ter marcado um instante depois de `now` ser lido
int64_t since(uint64_t now, const std::atomic<uint64_t>& mark) { return int64_t(now - mark.load(std::memory_order_relaxed)); }
bool g_kept_on = false;                       // só na thread da física
std::atomic<int> g_up_axis{-1}, g_up_report{0};
std::atomic<int> g_hud_report{0};
et::UpAxisLearner g_up;                       // só na thread da física
et::RowUpLearner g_up_row;                    // idem
et::FallGrounded g_fall;                      // idem

// Bytes que provam os campos da dinâmica usados por apply_live (exe de 05/06/2018).
const Guard kLiveGuards[] = {
    {0x1D27B0C, {0xC5, 0x72, 0x59, 0x8B, 0x98, 0x11, 0x00, 0x00}, 8, "saída do motor x dinâmica+0x1198"},
    {0x1D4B327, {0x48, 0x8D, 0x96, 0xD8, 0x10, 0x00, 0x00}, 7, "bloco da transmissão = dinâmica+0x10D8"},
    {0x1D66311, {0x41, 0x8B, 0x80, 0x5C, 0x01, 0x00, 0x00}, 7, "lê spec+0x15C"},
    {0x1D66318, {0x89, 0x82, 0xC0, 0x00, 0x00, 0x00}, 6, "grava em bloco+0xC0"},
    {0x1D6A253, {0x49, 0x8D, 0x9E, 0x10, 0x20, 0x00, 0x00}, 7, "rodas a partir de dinâmica+0x2010"},
    {0x1D6A5EF, {0x41, 0x8B, 0x40, 0x54, 0x89, 0x83, 0xC4, 0x00, 0x00}, 9, "tração gravada em roda+0xC4"},
    {0x1D6A76F, {0x48, 0x81, 0xC3, 0x90, 0x14, 0x00, 0x00}, 7, "0x1490 bytes por roda"},
    {0x1D7BAF3, {0xC5, 0xFA, 0x59, 0x8F, 0xD4, 0x04, 0x00, 0x00}, 8, "tração lida a cada tick"},
};

std::atomic<int> g_live_report{0};       // 1 = trocado, 2 = valores estranhos: nada trocado (a thread do log escreve)
std::atomic<float> g_live_t0{0}, g_live_t1{0}, g_live_f0{0}, g_live_f1{0};

// Reconhece o carro do velocímetro: um dos seus, montado com os valores do mod (spec = Car+0x110).
void identify_player(const char* spec, uintptr_t iface) {
    et::Spec live{}, dyn{};
    int id = 0;
    const char* const d = reinterpret_cast<const char*>(iface - kIfaceOff);
    const bool have_spec = spec && mem_read(spec + 0x30, &id, sizeof id) && read_spec(spec, live);
    const bool have_dyn = mem_read(d + et::kDynTorque, &dyn.torque, 4) && mem_read(d + et::kDynLong[0], &dyn.front_long, 4) &&
                          mem_read(d + et::kDynLong[2], &dyn.rear_long, 4);
    AcquireSRWLockExclusive(&g_live_lock);
    const et::BuiltCar* b = have_spec ? g_built.find(et::car_model(id), live, true) : nullptr;
    if (!b && have_spec && have_dyn) b = g_built.find(et::car_model(id), dyn, false);
    g_player.iface = b ? iface : 0;
    if (b) g_player.car = *b;
    else { g_target = {}; ++g_target_seq; }   // outro carro (emprestado) pode ter caído no mesmo endereço
    ReleaseSRWLockExclusive(&g_live_lock);
    if (b) retune_live("carro na pista");
    else if (debug_line())
        say("carro na pista: %d não foi montado como seu (emprestado?): torque e tração do jogo (spec %.7f %.7f/%.7f, dinâmica %.7f %.7f/%.7f)", id,
            live.torque, live.front_long, live.rear_long, dyn.torque, dyn.front_long, dyn.rear_long);
}

void hud_hook(FH3Context* c, void*) {
    if (!c->rax) return;
    const uint64_t now = GetTickCount64();
    const bool changed = g_hud_iface.exchange(c->rax, std::memory_order_relaxed) != c->rax;
    if (changed) g_hud_report.store(1, std::memory_order_relaxed);
    g_hud_ms.store(now, std::memory_order_relaxed);
    // 0.12.2: carro novo no velocímetro ou montado de novo; sem reconhecer, tenta mais 5 vezes, uma por segundo
    static uint32_t gen = 0;   // só na thread do HUD
    static uint64_t next = 0;
    static int tries = 0;
    static const char *last_car = nullptr, *last_spec = nullptr;
    const char *car = nullptr, *spec = nullptr;
    if (!mem_read(reinterpret_cast<const char*>(c->rdi) + 0x120, &car, sizeof car)) car = nullptr;   // o mesmo ponteiro que o jogo acabou de usar
    if (!car || !mem_read(car + 0x110, &spec, sizeof spec)) spec = nullptr;
    const uint32_t g = g_build_gen.load();
    if (changed || g != gen || car != last_car || spec != last_spec) { gen = g; last_car = car; last_spec = spec; tries = 6; next = 0; }
    if (tries <= 0 || now < next || !g_live_ok) return;
    --tries;
    next = now + 1000;
    identify_player(spec, c->rax);
    AcquireSRWLockShared(&g_live_lock);
    if (g_player.iface == c->rax) tries = 0;
    ReleaseSRWLockShared(&g_live_lock);
}

// No fim do tick do carro do jogador: põe o torque e a tração do momento, só quando algo mudou ou quando o jogo copiou de novo
// os valores da montagem.
void apply_live(char* car, uintptr_t iface) {
    static uint32_t done = 0;            // só na thread da física
    static LiveTarget t;
    float* const torque = reinterpret_cast<float*>(car + et::kDynTorque);
    const uint32_t seq = g_target_seq.load(std::memory_order_acquire);
    if (seq != done) {
        if (!TryAcquireSRWLockShared(&g_live_lock)) return;   // tenta no próximo tick
        t = g_target;
        ReleaseSRWLockShared(&g_live_lock);
        done = seq;
        if (t.iface != iface) return;    // este carro não é o reconhecido: fica como o jogo montou
    } else {
        if (t.iface != iface) return;
        const et::Spec live{*torque, *reinterpret_cast<float*>(car + et::kDynLong[0]), *reinterpret_cast<float*>(car + et::kDynLong[2])};
        if (!et::built_again(live, t.built, t.want)) return;
    }
    float* wheel[4];
    bool sane = et::finite_in(*torque, 0.05f, 30.0f);
    for (int i = 0; i < 4; ++i) {
        wheel[i] = reinterpret_cast<float*>(car + et::kDynLong[i]);
        sane = sane && et::finite_in(*wheel[i], 0.05f, 30.0f);
    }
    if (!sane) { g_live_report.store(2, std::memory_order_relaxed); return; }
    const float t0 = *torque, f0 = *wheel[0];
    et::set_live(*torque, t.want.torque);
    for (int i = 0; i < 4; ++i) et::set_live(*wheel[i], i < 2 ? t.want.front_long : t.want.rear_long);
    if (t0 != t.want.torque || f0 != t.want.front_long) {
        g_live_t0 = t0; g_live_t1 = t.want.torque; g_live_f0 = f0; g_live_f1 = t.want.front_long;
        g_live_report.store(1, std::memory_order_relaxed);
    }
}

void release_hook(FH3Context* c, void*) {
    const uintptr_t iface = c->rcx;
    if (!iface) return;
    const uint64_t now = GetTickCount64();
    const bool hud = since(now, g_hud_ms) < kSeenMs;
    const bool nitro = !hud && since(now, g_nitro_ms) < kSeenMs;
    const uintptr_t player = hud ? g_hud_iface.load(std::memory_order_relaxed)
                           : nitro ? g_nitro_iface.load(std::memory_order_relaxed)
                                   : g_kept_iface.load(std::memory_order_relaxed);
    if (iface != player) return;
    if (hud || nitro) {
        g_kept_iface.store(iface, std::memory_order_relaxed);
        g_kept_gen.store(g_build_gen.load(std::memory_order_relaxed), std::memory_order_relaxed);
        g_kept_on = false;
    } else {
        // a física dele parou por um tempo (menu, carregamento) ou o jogo montou outro carro: o endereço pode ser de outro
        if (since(now, g_kept_ms) > kKeptGapMs ||
            g_kept_gen.load(std::memory_order_relaxed) != g_build_gen.load(std::memory_order_relaxed)) {
            g_kept_iface.store(0, std::memory_order_relaxed);
            g_kept_on = false;
            g_kept_report.store(2, std::memory_order_relaxed);
            return;
        }
        if (!g_kept_on) { g_kept_on = true; g_kept_report.store(1, std::memory_order_relaxed); }
    }
    g_kept_ms.store(now, std::memory_order_relaxed);
    char* const car = reinterpret_cast<char*>(iface - kIfaceOff);
    apply_live(car, iface);   // 0.12.2: antes do tick; depois do nitro, que roda antes desta rotina do jogo
    // passo de tempo medido entre dois fins de tick do carro do jogador (como o Nitro)
    static LARGE_INTEGER freq{}, last{};
    static char* last_car = nullptr;
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    float dt = 1.0f / 360.0f;
    if (car == last_car && last.QuadPart) dt = float(q.QuadPart - last.QuadPart) / float(freq.QuadPart);
    last = q;
    last_car = car;
    if (!(dt > 0.0f) || dt > 0.05f) dt = 1.0f / 360.0f;
    if (g_up_axis.load(std::memory_order_relaxed) < 0) {
        if (g_up.update(reinterpret_cast<const float*>(car + kCarPos), now)) {
            g_up_axis.store(g_up.axis);
            g_up_report.store(1);
        } else if (g_up_row.update(reinterpret_cast<const float*>(car + kCarRow1))) {
            g_up_axis.store(g_up_row.axis);
            g_up_report.store(3);
        }
    }
    const int up = g_up_axis.load(std::memory_order_relaxed);
    const bool grounded = g_fall.update(car, reinterpret_cast<const float*>(car + kCarVel), up, dt, now);
    player_tick(car, dt, up, grounded ? 1 : 0);
}

// Chamado pelo NitroSystem II no fim de cada tick do carro do jogador. Com os hooks próprios, só anota qual é o carro e o
// eixo vertical que o Nitro aprendeu; sem eles, faz o tick como até a 0.11.x.
void nitro_tick(void* car, float dt, int up, int grounded) {
    if (!g_own_tick.load(std::memory_order_relaxed)) { player_tick(car, dt, up, grounded); return; }
    g_nitro_iface.store(reinterpret_cast<uintptr_t>(car) + kIfaceOff, std::memory_order_relaxed);
    g_nitro_ms.store(GetTickCount64(), std::memory_order_relaxed);
    if (up >= 0 && up <= 2) {
        int none = -1;
        if (g_up_axis.compare_exchange_strong(none, up)) g_up_report.store(2);
    }
}

bool install_own_tick(char* game) {
    if (g_api->api_version < 7 || !g_api->hook_instruction) { say("física própria: platform sem hook_instruction"); return false; }
    if (std::memcmp(game + kReleaseHookRva, kReleaseHookBytes, sizeof kReleaseHookBytes) != 0 ||
        std::memcmp(game + kHudHookRva, kHudHookBytes, sizeof kHudHookBytes) != 0 ||
        std::memcmp(game + 0xB2672C, kHudCallBytes, sizeof kHudCallBytes) != 0 ||
        std::memcmp(game + kHudGetCarRva, kHudGetCarBytes, sizeof kHudGetCarBytes) != 0) {
        say("física própria: o código do jogo não é o esperado (outra versão?); aderência e aerodinâmica só com o Sistema Nitro");
        return false;
    }
    FH3Hook* h = g_api->hook_instruction(g_mod, "carro do jogador (HUD)", game + kHudHookRva, &hud_hook, nullptr);
    if (!h || !g_api->enable_hooks(g_mod, h)) {
        say("física própria: não consegui instalar em game+0x%X (veja o platform acima); aderência e aerodinâmica só com o Sistema Nitro", kHudHookRva);
        return false;
    }
    FH3Hook* r = g_api->hook_instruction(g_mod, "fim do tick do carro", game + kReleaseHookRva, &release_hook, nullptr);
    if (!r || !g_api->enable_hooks(g_mod, r)) {
        g_api->disable_hooks(g_mod, h);
        say("física própria: não consegui instalar em game+0x%X (veja o platform acima); aderência e aerodinâmica só com o Sistema Nitro", kReleaseHookRva);
        return false;
    }
    g_own_tick = true;
    return true;
}

// Procura o NitroSystem II (pode carregar depois deste mod) e se registra nele.
bool connect_physics() {
    HMODULE m = GetModuleHandleW(L"NitroSystemII.dll");
    if (!m) return false;
    g_set_tick = reinterpret_cast<SetTickFn>(reinterpret_cast<void*>(GetProcAddress(m, "FnFNitro_SetPlayerTickCallback")));
    if (!g_set_tick) return false;
    g_set_tick(&nitro_tick);
    return true;
}

// Ao ligar o registro: o que sobrou de antes não entra nos primeiros 10 s.
void reset_stats() {
    for (auto* u : {&g_ticks, &g_applied, &g_air, &g_noaxis, &g_tilted, &g_badrows, &g_slow, &g_c_events}) u->store(0);
    for (auto* i : {&g_d_landings, &g_d_air, &g_d_ramp, &g_d_light, &g_d_load_n, &g_c_air_ticks, &g_c_half, &g_c_landings, &g_c_air,
                    &g_c_hops, &g_pitch_ticks, &g_glue_air_ticks, &g_w_bins[0], &g_w_bins[1], &g_w_bins[2], &g_w_bins[3]}) i->store(0);
    for (auto* f : {&g_max_lat, &g_sum_removed, &g_d_load_sum, &g_d_min_d, &g_d_max_jump, &g_c_land_angle, &g_pitch_max, &g_glue_up,
                    &g_glue_down}) f->store(0.0f);
}

void log_physics_stats() {
    const uint32_t t = g_ticks.exchange(0), a = g_applied.exchange(0), air = g_air.exchange(0), na = g_noaxis.exchange(0),
                   ti = g_tilted.exchange(0), br = g_badrows.exchange(0), sl = g_slow.exchange(0);
    const float mx = g_max_lat.exchange(0.0f), rem = g_sum_removed.exchange(0.0f);
    if (!t) return;
    say("física (10 s): %u ticks do seu carro, grip aplicado em %u (deriva máx %.1f m/s, %.1f m/s corrigidos); "
        "pulados: no ar %u, eixo vertical ainda não aprendido %u, carro inclinado %u, rotação inválida %u, devagar %u",
        t, a, mx, rem, air, na, ti, br, sl);
    say("saltos (10 s): pousos %d, no ar %d, grip reduzido (pouso ou carro leve) em %d ticks, carro leve (carga < 50%%) em %d, carga média %.0f%%; maior aceleração para baixo "
        "(média de 30 ms) %.1f m/s², maior subida brusca %.1f m/s",
        g_d_landings.exchange(0), g_d_air.exchange(0), g_d_ramp.exchange(0), g_d_light.exchange(0),
        [] { const int n = g_d_load_n.exchange(0); const float s = g_d_load_sum.exchange(0.0f); return n ? 100.0f * s / n : 100.0f; }(),
        -g_d_min_d.exchange(0.0f), g_d_max_jump.exchange(0.0f));
    if (g_contact_hooked.load())
        say("rodas (10 s): sinal %s (%.0f contatos/s na conferência, rajada a cada %.1f ticks, maior buraco %d ticks), %u contatos; no ar %d ticks, "
            "pulinhos %d (grip mantido em %d ticks), saltos %d, pousos %d (maior ângulo nariz x trajetória no pouso %.0f°)",
            g_c_valid.load() ? "VÁLIDO (manda no grip)" : "ainda não conferido (vale a detecção antiga)",
            g_c_rate.load(), g_c_zero.load(), g_c_gap.load(), g_c_events.exchange(0), g_c_air_ticks.exchange(0), g_c_hops.exchange(0),
            g_c_half.exchange(0), g_c_air.exchange(0), g_c_landings.exchange(0), g_c_land_angle.exchange(0.0f));
    if (g_contact_hooked.load())
        say("carro (10 s): rajadas com 4 rodas %d, 3 rodas %d, 2 rodas %d, 1 roda %d; nariz acima da trajetória: máx %.1f°, "
            "mais de 3° em %d ticks",
            g_w_bins[3].exchange(0), g_w_bins[2].exchange(0), g_w_bins[1].exchange(0), g_w_bins[0].exchange(0),
            g_pitch_max.exchange(0.0f), g_pitch_ticks.exchange(0));
    say("cola (10 s): nível %d; subida cortada %.1f m/s (em %d ticks sem roda), força para baixo %.1f m/s", g_glue.load(),
        g_glue_up.exchange(0.0f), g_glue_air_ticks.exchange(0), g_glue_down.exchange(0.0f));
}

DWORD WINAPI install(LPVOID) {
    char* game = nullptr;
    while (!(game = static_cast<char*>(g_api->wait_for_code(1000))))
        if (WaitForSingleObject(g_stop, 0) == WAIT_OBJECT_0) return 0;
    bool ok = true;
    for (const Guard& g : kGuards) {
        if (std::memcmp(game + g.rva, g.bytes, g.n) != 0) {
            say("game+0x%X não é o código esperado (%s): outra versão do jogo? Torque/tração NÃO instalados", g.rva, g.what);
            ok = false;
            break;
        }
    }
    if (ok) {
        FH3Hook* h = g_api->hook_call(g_mod, "carregador do carro (construção em jogo)", game + kCallRva,
                                      reinterpret_cast<void*>(&loader_detour), reinterpret_cast<void**>(&g_loader));
        if (!h || !g_api->enable_hooks(g_mod, h)) {
            say("não consegui interceptar game+0x%X (veja as linhas do platform acima); torque/tração de fábrica, na pista e nas telas", kCallRva);
            ok = false;   // 0.12.1: a tela de tunagem não pode mostrar um torque que o carro não tem na pista
        } else
            say("torque/tração: %u conferências de código ok; vale a cada construção do carro do jogador",
                (unsigned)(sizeof kGuards / sizeof kGuards[0]));
    }

    // 0.10.0: números da tela de tunagem. Se falhar, só a tela fica com os números de fábrica.
    if (ok) {
        // 0.12.1: antes, a marca do teste da oficina. Se falhar, a lista de peças mostra os números da peça instalada.
        FH3Hook* shop = nullptr;
        if (std::memcmp(game + kShopBenchRva, kShopBenchBytes, sizeof kShopBenchBytes) == 0)
            shop = g_api->hook_call(g_mod, "teste do carro na oficina", game + kShopBenchRva, reinterpret_cast<void*>(&shop_bench_detour),
                                    reinterpret_cast<void**>(&g_shop_bench));
        if (shop && g_api->enable_hooks(g_mod, shop))
            say("oficina: velocidade final e aceleração calculadas com a peça em destaque");
        else
            say("oficina: não consegui interceptar game+0x%X; a lista mostra os números da peça instalada", kShopBenchRva);
        const unsigned char call[5] = {0xE8, 0xA2, 0x01, 0x60, 0x01};
        FH3Hook* h = nullptr;
        if (std::memcmp(game + kBenchCallRva, call, sizeof call) == 0)
            h = g_api->hook_call(g_mod, "carregador do carro (teste da tela de tunagem)", game + kBenchCallRva,
                                 reinterpret_cast<void*>(&bench_loader_detour), reinterpret_cast<void**>(&g_bench_loader));
        if (h && g_api->enable_hooks(g_mod, h))
            say("tela de tunagem: velocidade final e aceleração calculadas com as peças do Aprimoramento Avançado");
        else
            say("tela de tunagem: não consegui interceptar game+0x%X; ela mostra os números de fábrica", kBenchCallRva);
    }

    // 0.12.2: torque e tração na hora: só com o torque instalado e todos os bytes conferidos
    bool live = ok;
    for (const Guard& g : kLiveGuards) {
        if (!live) break;
        if (std::memcmp(game + g.rva, g.bytes, g.n) != 0) {
            say("game+0x%X não é o código esperado (%s): torque e tração só mudam na próxima montagem do carro", g.rva, g.what);
            live = false;
        }
    }
    g_live_ok = live;

    // 0.12.0: grip e cola na física pelos hooks próprios (sem depender do Sistema Nitro)
    if (install_own_tick(game))
        say("torque, aderência e aerodinâmica: física própria ligada (fim do tick do carro, 360 Hz; carro do jogador pelo HUD); "
            "não depende mais do Sistema Nitro");

    // 0.6.0: rodas no chão (só leitura de RSI). Sem isso, fica a detecção antiga por aceleração vertical.
    if (g_api->api_version < 7 || !g_api->hook_instruction) {
        say("contato dos pneus: platform sem hook_instruction; salto/pouso pela aceleração vertical (como na 0.5.9)");
    } else if (std::memcmp(game + kTireRva, kTireBytes, sizeof kTireBytes) != 0) {
        say("contato dos pneus: game+0x%X não é o código esperado; salto/pouso pela aceleração vertical", kTireRva);
    } else {
        FH3Hook* h = g_api->hook_instruction(g_mod, "contato dos pneus (jogador)", game + kTireRva, &tire_contact, nullptr);
        if (h && g_api->enable_hooks(g_mod, h)) {
            g_contact_hooked.store(true);
            say("contato dos pneus: ligado; salto/pouso pelas rodas no chão depois de 1 s de sinal conferido");
        } else {
            say("contato dos pneus: não consegui instalar em game+0x%X (veja o platform acima); salto/pouso pela aceleração vertical", kTireRva);
        }
    }

    // O Sistema Nitro (se instalado; pode carregar depois): com a física própria só ajuda a achar o carro do jogador com o
    // HUD desligado; sem ela, é por onde a aderência e a aerodinâmica funcionam, como até a 0.11.x.
    bool connected = false;
    int tries = 0;
    unsigned seconds = 0;
    while (WaitForSingleObject(g_stop, 1000) == WAIT_TIMEOUT) {
        if (!connected && tries < 120) {
            ++tries;
            connected = connect_physics();
            if (connected)
                say(g_own_tick ? "Sistema Nitro encontrado: ajuda a achar o carro do jogador quando o HUD está desligado"
                               : "aderência e aerodinâmica: ligadas à física pelo Sistema Nitro (360 Hz, vale na hora)");
            else if (tries == 120 && !g_own_tick)
                say("aderência e aerodinâmica: sem física própria e sem o Sistema Nitro; só torque e tração valem");
        }
        if (const int rate = g_c_valid_report.exchange(0); rate && event_line())
            say("contato dos pneus: sinal conferido (%d contatos por segundo); agora as rodas no chão mandam no salto e no pouso", rate);
        if (const int l = g_live_report.exchange(0); l && event_line()) {
            if (l == 1) say("física: trocado na hora: torque do motor %.3f -> %.3f, tração %.3f -> %.3f", g_live_t0.load(), g_live_t1.load(), g_live_f0.load(), g_live_f1.load());
            else say("física: torque ou tração com valor estranho neste carro; nada trocado na hora");
        }
        if (const int k = g_kept_report.exchange(0); k && event_line())
            say(k == 1 ? "física própria: velocímetro fora da tela; a aderência e a aerodinâmica seguem no último carro"
                       : "física própria: velocímetro fora da tela e o carro parou ou mudou; volta quando o velocímetro aparecer");
        if (g_hud_report.exchange(0) && debug_line()) say("física própria: carro do jogador visto pelo HUD");
        if (const int u = g_up_report.exchange(0))
            say("física: eixo vertical do mundo %c (%s)", "XYZ"[g_up_axis.load()], u == 1 ? "aprendido pelo mod, pela posição" : u == 3 ? "aprendido pelo mod, pela rotação do carro" : "do Sistema Nitro");
        if (g_layout_report.exchange(0)) {
            const int l = g_layout.load();
            say("grip: eixos do carro aprendidos (lado = linha +0x%X, para cima %s); grip ativo", (l == 1 || l == -1) ? kCarRow0 : kCarRow1,
                l > 0 ? "+" : "-");
        }
        if (++seconds % 10 == 0 && g_debug) log_physics_stats();
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Página MODS e atalho
// ---------------------------------------------------------------------------------------------------------------
void on_change(void*, const char* key, int value) {
    if (!std::strcmp(key, "Enabled")) {
        g_enabled = value != 0;
        save_settings();
        retune_live(g_enabled ? "Aprimoramento Avançado LIGADO" : "Aprimoramento Avançado DESLIGADO");
        return;
    }
    if (!std::strcmp(key, "DebugLog")) {
        if (value && !g_debug) reset_stats();
        g_debug = value != 0;
        g_log_budget = 150;
    }
    save_settings();
    say("%s = %d", key, value);
}

// ---- 0.8.2: lista "Mods instalados" ----
HANDLE g_list_thread = nullptr;
std::wstring g_dll_name;   // "enhancedtuning.dll" (minúsculas)

bool g_list_seen = false;            // só na thread da lista
FILETIME g_list_time{};              // data e tamanho do arquivo na última leitura
DWORD g_list_size = 0;

// 1 = na lista (desligado), 0 = fora dela, -1 = nada mudou ou não deu para ler: fica como está.
// 0.12.1: só abre o arquivo quando a data ou o tamanho mudam, e um erro de leitura não religa mais o mod sozinho.
int listed_off() {
    std::wstring path = g_api->azimuth_dir;
    path += L"\\fh3-mods\\platform-disabled.txt";
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &info)) {
        const DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return -1;
        g_list_seen = false;
        return 0;   // sem o arquivo, nenhum mod está desligado
    }
    if (g_list_seen && !CompareFileTime(&info.ftLastWriteTime, &g_list_time) && info.nFileSizeLow == g_list_size) return -1;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return -1;
    char buf[8192];
    DWORD n = 0;
    const BOOL ok = ReadFile(f, buf, sizeof buf - 1, &n, nullptr);
    CloseHandle(f);
    if (!ok) return -1;
    g_list_seen = true;
    g_list_time = info.ftLastWriteTime;
    g_list_size = info.nFileSizeLow;
    buf[n] = 0;
    for (char* line = buf; line && *line;) {
        char* nl = std::strpbrk(line, "\r\n");
        if (nl) *nl = 0;
        char* s = line;
        if (static_cast<unsigned char>(s[0]) == 0xEF && static_cast<unsigned char>(s[1]) == 0xBB && static_cast<unsigned char>(s[2]) == 0xBF) s += 3;
        while (*s == ' ' || *s == '\t') ++s;
        std::wstring w;
        for (; *s && *s != '#'; ++s) w += wchar_t(*s >= 'A' && *s <= 'Z' ? *s + 32 : static_cast<unsigned char>(*s));
        while (!w.empty() && (w.back() == L' ' || w.back() == L'\t')) w.pop_back();
        if (!w.empty() && w == g_dll_name) return 1;
        line = nl ? nl + 1 : nullptr;
        while (line && (*line == '\r' || *line == '\n')) ++line;
    }
    return 0;
}

DWORD WINAPI list_watcher(LPVOID) {
    do {
        const int listed = listed_off();
        const bool off = listed > 0;
        if (listed >= 0 && off != g_list_off.load()) {
            g_list_off = off;
            retune_live(off ? "Mods instalados: Aprimoramento Avançado DESLIGADO na hora"
                            : "Mods instalados: Aprimoramento Avançado LIGADO de novo na hora");
        }
    } while (WaitForSingleObject(g_stop, 500) == WAIT_TIMEOUT);
    return 0;
}

// O carro na pista é este da garagem?
bool is_player_garage(uint32_t garage) {
    AcquireSRWLockShared(&g_live_lock);
    const bool yes = g_player.iface && garage && g_player.car.garage == int32_t(garage);
    ReleaseSRWLockShared(&g_live_lock);
    return yes;
}

// ---- 0.9.0: peça da oficina "Aderência dos pneus" (platform, API 11) ----
// O platform avisa a peça do carro que o jogador dirige (troca de carro, compra na oficina, carro emprestado = 0).
void on_tire_stage(void*, uint32_t garage, int stage) {
    const int s = et::grip_stage(stage);
    if (g_grip_idx.exchange(s) != s) say("peça de aderência: garagem %u, %.1fx", garage, et::kGripChoices[s]);
    if (is_player_garage(garage)) retune_live("oficina: aderência dos pneus");   // carro já montado: atualiza a tração dele
}

// ---- 0.10.0: peça da oficina "Torque do motor" ----
void on_torque_stage(void*, uint32_t garage, int stage) {
    const int s = et::torque_stage(stage);
    if (g_torque_idx.exchange(s) != s) say("peça de torque: garagem %u, %.1fx", garage, et::kTorqueChoices[s]);
    if (is_player_garage(garage)) retune_live("oficina: torque do motor");
}

void register_torque_part() {
#define ENGINE_ICONS(n) "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Engine_Power\\displacement_" n ".swatchbin", \
                        "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Engine_Power\\displacement_LG_" n ".swatchbin"
    static const FH3UpgradeStage stages[] = {
        {L"Torque de fábrica", L"O torque do motor instalado, sem multiplicador.", 0, ENGINE_ICONS("1")},
        {L"Torque nível 1", L"Multiplica o torque do motor por 1,5, com qualquer motor e qualquer peça.", 10000, ENGINE_ICONS("2")},
        {L"Torque nível 2", L"Multiplica o torque do motor por 2, com qualquer motor e qualquer peça.", 10000, ENGINE_ICONS("3")},
    };
    static_assert(sizeof stages / sizeof *stages == kTorqueCount);
    FH3UpgradeDef d{};
    d.size = sizeof d;
    d.id = "enhancedtuning.torque";   // não mudar: é a chave das peças já compradas
    d.name = L"Torque do motor";
    d.description = L"Multiplica o torque do motor. Vale só para este carro. A tela de tunagem mostra a velocidade final já com a peça instalada.";
    d.area = 1;           // Motor
    d.icon = "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Engine_Power\\engine_power_Icon.swatchbin";
    d.icon_large = "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Engine_Power\\engine_power_LG_Icon.swatchbin";
    d.stage_count = kTorqueCount;
    d.stages = stages;
    d.on_stage = on_torque_stage;
    d.preferred_slot = -1;
    g_torque_part = g_api->register_upgrade(g_mod, &d);
#undef ENGINE_ICONS
    if (g_torque_part < 0) say("não consegui registrar a peça \"Torque do motor\" (veja a linha do platform acima); torque de fábrica");
}

void register_tire_part() {
#define TIRE_ICONS(n) "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Tire_Rims\\tire_compound" n ".swatchbin", \
                      "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Tire_Rims\\tire_compound_LG" n ".swatchbin"
    static const FH3UpgradeStage stages[] = {
        {L"Aderência de fábrica", L"O composto instalado, sem aderência extra.", 0, TIRE_ICONS("_1")},
        {L"Pneu Horizon nível 1", L"Aderência extra de 1,5x nas curvas, na tração e na frenagem, com qualquer composto.", 10000, TIRE_ICONS("_3")},
        {L"Pneu Horizon nível 2", L"Aderência extra de 2x nas curvas, na tração e na frenagem, com qualquer composto.", 10000, TIRE_ICONS("_3")},
        {L"Pneu Horizon nível 3", L"Aderência extra de 2,5x nas curvas e 2x na tração e na frenagem, com qualquer composto.", 10000, TIRE_ICONS("_3")},
        {L"Pneu Horizon nível 4", L"Aderência máxima: 3x nas curvas e 2x na tração e na frenagem, com qualquer composto.", 10000, TIRE_ICONS("_3")},
    };
    static_assert(sizeof stages / sizeof *stages == kGripCount);
    FH3UpgradeDef d{};
    d.size = sizeof d;
    d.id = "enhancedtuning.tiregrip";   // não mudar: é a chave das peças já compradas
    d.name = L"Aderência dos pneus";
    d.description = L"Pneus com aderência extra. Vale só para este carro e funciona com qualquer composto.";
    d.area = 4;           // Pneus e rodas
    d.icon = "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Tire_Rims\\tire_compound_Icon.swatchbin";
    d.icon_large = "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Tire_Rims\\tire_compound_LG_Icon.swatchbin";
    d.stage_count = kGripCount;
    d.stages = stages;
    d.on_stage = on_tire_stage;
    d.preferred_slot = -1;
    d.camera_part = 8;    // câmera do composto dos pneus
    g_tire_part = g_api->register_upgrade(g_mod, &d);
#undef TIRE_ICONS
    if (g_tire_part < 0) say("não consegui registrar a peça \"Aderência dos pneus\" (veja a linha do platform acima); pneus de fábrica");
}

// ---- 0.11.0: peça da oficina "Aerodinâmica Ativa" (a cola na pista). A física lê o nível a cada tick: vale na hora. ----
void on_aero_stage(void*, uint32_t garage, int stage) {
    const int s = stage > 0 && stage < et::kGlueLevels ? stage : 0;
    if (g_glue.exchange(s) != s) say("peça de aerodinâmica: garagem %u, nível %d", garage, s);
}

void register_aero_part() {
// Ícone de carroceria do jogo. Não existe versão LG: o próprio UpgradeTypes 38 usa o pequeno nos dois campos.
#define AERO_ICONS "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Conversion\\conversion_body_Icon.swatchbin", \
                   "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Conversion\\conversion_body_Icon.swatchbin"
    static const FH3UpgradeStage stages[] = {
        {L"Aerodinâmica de fábrica", L"Sem força extra: o carro salta e balança normalmente.", 0, AERO_ICONS},
        {L"Aero Ativa de Rua", L"Nível 1: segura um pouco o carro no chão em alta velocidade e reduz os saltos.", 10000, AERO_ICONS},
        {L"Aero Ativa Esportiva", L"Nível 2: segura o carro no chão em alta velocidade e corta boa parte dos saltos.", 10000, AERO_ICONS},
        {L"Aero Ativa de Corrida", L"Nível 3: força máxima para baixo. O carro fica colado na pista e quase não salta.", 10000, AERO_ICONS},
    };
    static_assert(sizeof stages / sizeof *stages == et::kGlueLevels);
    FH3UpgradeDef d{};
    d.size = sizeof d;
    d.id = "enhancedtuning.aero";   // não mudar: é a chave das peças já compradas
    d.name = L"Aerodinâmica Ativa";
    d.description = L"Empurra o carro contra a pista em alta velocidade, em lombadas e em rampas. Vale só para este carro e não muda o visual.";
    d.area = 5;           // UpgradeAreas 5 = Aerodinâmica e aparência
    d.icon = "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Conversion\\conversion_body_Icon.swatchbin";
    d.icon_large = "GAME:\\Media\\UI\\Textures\\Data_Bound\\Upgrade_Parts\\Conversion\\conversion_body_Icon.swatchbin";
    d.stage_count = et::kGlueLevels;
    d.stages = stages;
    d.on_stage = on_aero_stage;
    d.preferred_slot = -1;
    d.camera_part = 9;    // câmera do aerofólio traseiro (UpgradeTypes 25, PartEnum 9)
    g_aero_part = g_api->register_upgrade(g_mod, &d);
#undef AERO_ICONS
    if (g_aero_part < 0) say("não consegui registrar a peça \"Aerodinâmica Ativa\" (veja a linha do platform acima); sem cola na pista");
}

void on_hotkey(void*, const char*) {
    const bool on = !g_enabled;
    g_enabled = on;
    save_settings();
    if (g_api->set_setting) g_api->set_setting(g_mod, "Enabled", on ? 1 : 0);
    retune_live(on ? "atalho: Aprimoramento Avançado LIGADO" : "atalho: Aprimoramento Avançado DESLIGADO");
}
void on_rebind(void*, const char*, uint32_t vk, uint32_t mods, uint32_t pad) {
    g_hotkey_vk = vk; g_hotkey_mods = mods; g_hotkey_pad = pad;
    save_settings();
}

// Na página MODS ficam ligar/desligar, o log e o atalho; torque, aderência e aerodinâmica são peças da oficina.
void add_rows() {
    FH3Setting en{};
    en.size = sizeof en; en.key = "Enabled"; en.label = "Ativado";
    en.description = "Liga ou desliga na hora todo o Aprimoramento Avançado: torque, aderência e aerodinâmica ativa (atalho: F7). Desligado, o carro volta a ser como o de fábrica. As peças ficam na Oficina de Aprimoramentos, em Motor, Pneus e aros e Aerodinâmica e aparência.";
    en.value = g_enabled ? 1 : 0; en.on_change = on_change;
    texto_menu::add_setting(g_api, g_mod, en);

    FH3Setting dbg{};
    dbg.size = sizeof dbg; dbg.key = "DebugLog"; dbg.label = "Registro de diagnóstico";
    dbg.description = "Grava no arquivo platform.log os valores aplicados ao carro e, a cada 10 segundos, o que a aderência extra fez.";
    dbg.value = g_debug ? 1 : 0; dbg.on_change = on_change;
    texto_menu::add_setting(g_api, g_mod, dbg);

    FH3Hotkey hk{};
    hk.size = sizeof hk; hk.key = "Toggle"; hk.label = "Ligar/desligar o Aprimoramento Avançado";
    hk.vk = g_hotkey_vk; hk.modifiers = g_hotkey_mods; hk.pad_chord = g_hotkey_pad;
    hk.on_press = on_hotkey; hk.on_rebind = on_rebind;
    texto_menu::add_hotkey(g_api, g_mod, hk);
}

}  // namespace

FH3MOD_EXPORT int fh3mod_init(const FH3ModApi* api) {
    if (api->api_version < 17) return 1;   // aba de tunagem própria (17), upgrade_garage_for_car (14), atalhos (9), hook_call (3)
    g_api = api;

    FH3ModInfo info{};
    info.size             = sizeof info;
    info.name             = "Aprimoramento Avançado";
    info.version          = ET_VERSION;
    info.github_repo      = nullptr;
    info.platform_version = FH3MOD_PLATFORM_VERSION;
    info.check_updates    = 0;
    info.description      = "Peças na oficina: torque do motor de até 2x, pneus com aderência extra de até 3x e aerodinâmica ativa. O jogo salvo não é alterado.";
    info.offline_only     = 1;
    g_mod = texto_menu::register_mod(api, info);
    if (!g_mod) return 0;

    g_ini = api->azimuth_dir;
    g_ini += L"\\fh3-mods\\EnhancedTuning.ini";
    load_settings();
    drop_old_settings();
    save_settings();
    add_rows();
    register_tire_part();
    register_torque_part();
    register_aero_part();
    say("Aprimoramento Avançado %s: torque, aderência e aerodinâmica pela oficina, %s", ET_VERSION,
        g_enabled ? "ATIVADO" : "desativado");

    g_stop   = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_thread = CreateThread(nullptr, 0, install, nullptr, 0, nullptr);
    {
        wchar_t me[MAX_PATH] = {};
        HMODULE self = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&list_watcher), &self);
        GetModuleFileNameW(self, me, MAX_PATH);
        const wchar_t* slash = std::wcsrchr(me, L'\\');
        for (const wchar_t* c = slash ? slash + 1 : me; *c; ++c) g_dll_name += wchar_t(*c >= L'A' && *c <= L'Z' ? *c + 32 : *c);
        if (g_dll_name.empty()) g_dll_name = L"enhancedtuning.dll";
    }
    g_list_thread = CreateThread(nullptr, 0, list_watcher, nullptr, 0, nullptr);
    return 0;
}

// Desligar ou recarregar: sai da física do NitroSystem II e para a thread; o platform desliga o hook em seguida.
FH3MOD_EXPORT void fh3mod_shutdown(void) {
    g_enabled = false;
    if (g_set_tick && GetModuleHandleW(L"NitroSystemII.dll")) g_set_tick(nullptr);
    g_set_tick = nullptr;
    if (g_stop) SetEvent(g_stop);
    if (g_thread) {
        WaitForSingleObject(g_thread, 5000);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    if (g_list_thread) {
        WaitForSingleObject(g_list_thread, 5000);
        CloseHandle(g_list_thread);
        g_list_thread = nullptr;
    }
    if (g_stop) { CloseHandle(g_stop); g_stop = nullptr; }
}

// O NitroSystem II pergunta se o carro do jogador está no ar (para não aumentar o torque com as rodas soltas).
extern "C" __declspec(dllexport) int EnhancedTuning_PlayerAirborne(void) { return g_player_air.load(std::memory_order_relaxed); }
