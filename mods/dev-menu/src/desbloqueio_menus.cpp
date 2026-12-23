// Desbloqueio de Menus para Forza Horizon 3 (FH3 Mod Platform).
//
// No começo da campanha o jogo apaga (desativa) abas dos menus: a aba Carros do menu de pausa no mundo aberto e a
// aba Concessionária da garagem. Este mod deixa essas duas abas ativas.
//
// Como funciona: o estado de uma aba ou botão é definido por game+0x16A4CF0 (página, nome, estado), documentada pelo
// FH3 Mod Platform (docs/fh3-game-notes.md). O mod troca só as três chamadas que desativam a aba PART_GROUP_Autoshow
// (detalhes acima de install()). Antes de interceptar, confere os bytes de cada chamada; se algo não bater, não
// instala nada e diz por quê no platform.log. Nenhum arquivo do jogo é modificado; nada vai para o save.
#include "fh3mod.h"
#include "texto_menu.h"   // acentos na aba MODS
// 1.26.0: tudo o que vem do jogo (vagas de Byron Bay, perfis e HUD do minimapa, rota da Golias (Asfalto), grid da
// largada, tiles do mapa nítido e com relevo, imagens do minimapa inteiro) é montado ao rodar, a partir da cópia do jogo
// de quem instalou (src/gerador). Antes ia dentro da DLL, gerado na compilação; agora a DLL só tem o nosso código.
#include "gerador/gerador.h"
#include "clima_calc.h"       // 1.21.0: seção Clima e Horário
#include "areas_colisao.h"    // 1.23.0: sem colisão nas áreas de drift e de velocidade
#include "arvores.h"          // 1.27.0: árvores quebráveis
#include "fx_biblioteca.h"     // 1.24.0: biblioteca de efeitos (limites da chuva do clima)

#include <windows.h>
#include <bcrypt.h>
#include <mmreg.h>
#include <objbase.h>


#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifndef DM_VERSION
#define DM_VERSION "0.1.0"
#endif

namespace {

const FH3ModApi* g_api = nullptr;
FH3Mod* g_mod          = nullptr;
HANDLE g_stop          = nullptr;
HANDLE g_thread        = nullptr;
std::wstring g_ini;    // fh3-mods\DesbloqueioMenus.ini

std::atomic<bool> g_cars{true}, g_dealer{true}, g_debug{true}, g_goliath{true}, g_minimap{true}, g_goliath_solo{true}, g_no_traffic{true}, g_sharp_map{true}, g_relief_map{true}, g_minimap_tilt{true}, g_minimap_full{true}, g_goliath_asphalt{true};
std::atomic<int> g_log_budget{200};   // linhas de diagnóstico por sessão

// 1.26.0: arquivos montados a partir do jogo (src/gerador).
std::wstring g_media;          // pasta media do jogo (ao lado do executável)
gerador::Dados g_dados;        // montados em fh3mod_init, antes de qualquer apply_*
HANDLE g_gen_thread = nullptr; // imagens que faltam em fh3-mods\DevMenu, em segundo plano
std::atomic<bool> g_gen_stop{false};

void say(const char* fmt, ...) {
    char line[512];
    va_list a;
    va_start(a, fmt);
    std::vsnprintf(line, sizeof line, fmt, a);
    va_end(a);
    if (g_api && g_mod) g_api->log(g_mod, line);
}

// 1.25.2: memória do jogo lida e escrita pelo sistema. __try/__except compila, mas NÃO pega nada neste compilador
// (llvm-mingw, testado em 22/12); fora dos hooks de instrução (que o platform protege), um endereço que o jogo já
// liberou fecharia o jogo. ReadProcessMemory/WriteProcessMemory no próprio processo só devolvem false.
bool mem_read(const void* at, void* out, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), at, out, n, &got) && got == n;
}
bool mem_write(void* at, const void* in, size_t n) {
    SIZE_T put = 0;
    return WriteProcessMemory(GetCurrentProcess(), at, in, n, &put) && put == n;
}

// Copia o nome do botão com proteção (ponteiro do jogo). Devolve false se não for uma string legível.
bool read_name(const void* p, char* out, size_t n) {
    out[0] = 0;
    if (!p) return false;
    __try {
        const char* s = static_cast<const char*>(p);
        size_t i = 0;
        for (; i + 1 < n && s[i]; ++i) {
            if (s[i] < 0x20 || s[i] > 0x7E) { out[0] = 0; return false; }
            out[i] = s[i];
        }
        out[i] = 0;
        return i > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = 0;
        return false;
    }
}

void diag(const char* fmt, ...) {
    if (!g_debug || g_log_budget.fetch_sub(1) <= 0) return;
    char line[512];
    va_list a;
    va_start(a, fmt);
    std::vsnprintf(line, sizeof line, fmt, a);
    va_end(a);
    say("%s", line);
}

// Interceptação por chamada (hook_call). As funções de estado já são interceptadas pelo próprio platform, que não
// aceita uma segunda interceptação nelas (MH_ERROR_ALREADY_CREATED), então o mod troca só as chamadas que desativam
// a aba (grupo PART_GROUP_Autoshow, estado 1 = aba apagada):
//   game+0x159D73C  menu de pausa (0x159D120): desativa a aba Carros quando uma condição da campanha não vale;
//   game+0x159D44B  menu de pausa (0x159D120): bloco que desativa várias abas de uma vez (Social, Clubes, Rivais...);
//   game+0x147BADC  garagem (0x147B840): desativa a aba Concessionária (flag da página +0x539).
// O detour chama a função original com estado 0 (aba ativa). Qualquer outra chamada fica como o jogo quer.
// O popup "recurso bloqueado" (game+0x16A9A80) é só registrado no log, para diagnóstico.
// ---------------------------------------------------------------------------------------------------------------
using SetStateFn = void (*)(void* page, const void* name, int value);
using PopupFn    = void (*)(void* page, const void* name);
SetStateFn g_pause_a = nullptr, g_pause_b = nullptr, g_garage = nullptr;
PopupFn g_popup = nullptr;
std::atomic<int> g_said_pause{0}, g_said_garage{0};

void pause_common(SetStateFn orig, void* page, const void* name, int state, const char* where) {
    if (g_cars && state != 0) {
        if (g_said_pause.fetch_add(1) < 3) diag("menu de pausa (%s): aba Carros ativada (o jogo pedia estado %d)", where, state);
        state = 0;
    }
    orig(page, name, state);
}
void pause_a_detour(void* page, const void* name, int state) { pause_common(g_pause_a, page, name, state, "0x159D73C"); }
void pause_b_detour(void* page, const void* name, int state) { pause_common(g_pause_b, page, name, state, "0x159D44B"); }
void garage_detour(void* page, const void* name, int state) {
    if (g_dealer && state != 0) {
        if (g_said_garage.fetch_add(1) < 3) diag("garagem: aba Concessionária ativada (o jogo pedia estado %d)", state);
        state = 0;
    }
    g_garage(page, name, state);
}

void popup_detour(void* page, const void* name) {
    char n[96];
    if (read_name(name, n, sizeof n)) say("popup de recurso bloqueado para %s", n);
    g_popup(page, name);
}


// ---------------------------------------------------------------------------------------------------------------
// Conferência dos bytes (cópia do exe de 5 jun 2018). Cada chamada: mov r8d,1 / lea rdx,"PART_GROUP_Autoshow" /
// mov rcx,rdi / call game+0x16A4CF0.
// ---------------------------------------------------------------------------------------------------------------
struct Guard { uint32_t rva; const char* what; uint8_t b[21]; };
const Guard kSites[] = {
    {0x159D72C, "menu de pausa, aba Carros",
     {0x41, 0xB8, 0x01, 0, 0, 0, 0x48, 0x8D, 0x15, 0xA7, 0xCD, 0x96, 0x01, 0x48, 0x8B, 0xCF, 0xE8, 0xAF, 0x75, 0x10, 0x00}},
    {0x159D43B, "menu de pausa, bloco de abas",
     {0x41, 0xB8, 0x01, 0, 0, 0, 0x48, 0x8D, 0x15, 0x98, 0xD0, 0x96, 0x01, 0x48, 0x8B, 0xCF, 0xE8, 0xA0, 0x78, 0x10, 0x00}},
    {0x147BACC, "garagem, aba Concessionária",
     {0x41, 0xB8, 0x01, 0, 0, 0, 0x48, 0x8D, 0x15, 0x07, 0xEA, 0xA8, 0x01, 0x48, 0x8B, 0xCF, 0xE8, 0x0F, 0x92, 0x22, 0x00}},
};
// Popup: começo da função (o platform não a intercepta; aceita também um JMP de outro hook)
const uint8_t kPopupTail[] = {0x48, 0x8B, 0xD9, 0xE8, 0x42, 0x11, 0xCD, 0xFF, 0x48, 0x8B, 0xD0, 0x48};

// ---------------------------------------------------------------------------------------------------------------
// 1.2.0: sem tráfego, ligando e desligando na hora. game+0x23E1D70 lê AI/Densities.xml (GameTunableSettings.zip) para um
// objeto (rcx): cada <Density> vira um registro de 40 bytes {min, max, speed, spawnAwayChance, spawnInDistance,
// spawnOutDistance, allowedVehicles, tag} no vetor (begin, end, cap) em objeto+8+tipo*24, tipo 2 = "traffic" (carros de
// tráfego), 1 = "festival" (drivatars que rodam pelo mundo), 4 = outro. O mod intercepta essa leitura, guarda o objeto e
// os min/max originais, e põe 0 neles (como as estradas "empty" do jogo) ou devolve os originais quando a opção muda.
// ---------------------------------------------------------------------------------------------------------------
constexpr uint32_t kDensParseRva = 0x23E1D70;
const uint8_t kDensParseBytes[] = {0x48, 0x8B, 0xC4, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
                                   0x48, 0x8D, 0x68, 0xA1, 0x48, 0x81, 0xEC, 0xF0, 0x00, 0x00, 0x00};
constexpr const char* kDensitiesPath = "GameTunableSettings/AI/Densities.xml";   // a 1.1.0 trocava o arquivo; agora não

struct DensRec { char* mgr; char* begin; float* p; float min, max; int type; };
using DensParseFn = uint64_t (*)(void* mgr, void* xml, void* ctx);
DensParseFn g_dens_parse = nullptr;
SRWLOCK g_dens_lock = SRWLOCK_INIT;
std::vector<DensRec> g_dens;               // protegido por g_dens_lock
std::atomic<bool> g_dens_hooked{false};

// Põe 0 (sem tráfego) ou os valores originais em todos os registros guardados. Chamar com g_dens_lock exclusivo.
int write_densities_locked(bool off) {
    int n = 0;
    for (const DensRec& r : g_dens) {
        // só escreve se o registro ainda está no vetor atual do objeto (o jogo pode ter refeito ou descartado a tabela).
        // 1.25.2: pelo sistema; a opção é mudada no menu, e o objeto pode ter sido liberado (troca de mapa)
        char* v[2] = {};
        if (!mem_read(r.mgr + 8 + r.type * 24, v, sizeof v)) continue;
        char* const b = v[0];
        char* const e = v[1];
        char* const p = reinterpret_cast<char*>(r.p);
        if (b != r.begin || p < b || p + 8 > e) continue;
        const float val[2] = {off ? 0.0f : r.min, off ? 0.0f : r.max};
        if (mem_write(p, val, sizeof val)) ++n;
    }
    return n;
}

// Lê os registros de um objeto de densidades recém-preenchido. Devolve quantos guardou.
int capture_densities(char* mgr, int* traffic, int* festival) {
    int got = 0;
    *traffic = *festival = 0;
    const int types[] = {1, 2, 4};
    for (int t : types) {
        char* v[2] = {};
        if (!mem_read(mgr + 8 + t * 24, v, sizeof v)) continue;
        char* const begin = v[0];
        char* const end   = v[1];
        if (!begin || end < begin || (end - begin) % 40 != 0 || (end - begin) / 40 > 64) continue;
        for (char* e = begin; e < end; e += 40) {
            float* p = reinterpret_cast<float*>(e);
            float mm[2] = {};
            if (!mem_read(p, mm, sizeof mm)) continue;
            const float mn = mm[0], mx = mm[1];
            if (!(mn >= 0.0f && mn <= 100.0f && mx >= 0.0f && mx <= 100.0f)) continue;   // não parece uma densidade
            g_dens.push_back({mgr, begin, p, mn, mx, t});
            ++got;
            if (t == 2) ++*traffic;
            if (t == 1) ++*festival;
        }
    }
    return got;
}

uint64_t dens_parse_detour(void* mgr, void* xml, void* ctx) {
    const uint64_t r = g_dens_parse(mgr, xml, ctx);
    if (!mgr) return r;
    int traffic = 0, festival = 0, got = 0;
    AcquireSRWLockExclusive(&g_dens_lock);
    // o mesmo objeto lido de novo: os vetores dele podem ter mudado de lugar, então descarta tudo o que era dele
    char* const m = static_cast<char*>(mgr);
    std::vector<DensRec> keep;
    for (const DensRec& d : g_dens)
        if (d.mgr != m) keep.push_back(d);
    g_dens.swap(keep);
    got = capture_densities(m, &traffic, &festival);
    if (g_no_traffic) write_densities_locked(true);
    ReleaseSRWLockExclusive(&g_dens_lock);
    say("densidades lidas pelo jogo: %d registros (%d de tráfego, %d de drivatars)%s", got, traffic, festival,
        g_no_traffic ? " -> zerados (sem tráfego)" : "");
    return r;
}

void apply_traffic_live() {
    AcquireSRWLockExclusive(&g_dens_lock);
    const int n = write_densities_locked(g_no_traffic);
    ReleaseSRWLockExclusive(&g_dens_lock);
    if (!g_dens_hooked) say("sem tráfego: o hook não está instalado; nada mudou (veja as linhas acima)");
    else if (n == 0) say("sem tráfego = %s: o jogo ainda não leu as densidades; vale quando ler", g_no_traffic ? "ligado" : "desligado");
    else say("sem tráfego = %s: %d densidades %s na hora", g_no_traffic ? "ligado" : "desligado", n,
             g_no_traffic ? "zeradas (os carros que já estão perto somem ao sair de alcance)" : "de volta ao normal");
}

void install_areas(char* game);   // definida mais abaixo
void install_trees(char* game);

void install_traffic(char* game) {
    if (std::memcmp(game + kDensParseRva, kDensParseBytes, sizeof kDensParseBytes) != 0) {
        say("game+0x%X não é o código esperado: a opção Sem tráfego não vai funcionar", kDensParseRva);
        return;
    }
    FH3Hook* h = g_api->hook_function(g_mod, "densidades de tráfego", game + kDensParseRva,
                                      reinterpret_cast<void*>(&dens_parse_detour), reinterpret_cast<void**>(&g_dens_parse));
    if (!h || !g_api->enable_hooks(g_mod, h)) {
        say("sem tráfego: não consegui instalar o hook (veja as linhas do platform acima)");
        return;
    }
    g_dens_hooked = true;
    say("sem tráfego: hook instalado em game+0x%X (opção %s)", kDensParseRva, g_no_traffic ? "ligada" : "desligada");
}

// ---------------------------------------------------------------------------------------------------------------
// 1.0.0: Golias sem pilotos em tempo de execução. A função game+0x25090E0 monta cada corrida a partir de uma linha do
// SELECT <tabela>.CareerRaceId, ..., <tabela>.NumberOfAIDrivers, ..., <tabela>.TrackId FROM <tabela> (o exe monta a
// consulta com o nome da tabela: CareerRaces para as do jogo, Profile0_CareerRaces para os eventos criados pelo
// jogador, que por isso escapavam do gatilho da 0.9.0). Em game+0x2509429 (mov [rdi+48h],eax) eax é o
// NumberOfAIDrivers que o jogo acabou de ler com a função virtual +0x118 da linha (*rsi), a mesma que o mod usa para
// ler o TrackId da linha. TrackId 1185 = Golias: eax vira 0.
// ---------------------------------------------------------------------------------------------------------------
constexpr uint32_t kAiStoreRva = 0x2509429;
const uint8_t kAiStoreBytes[] = {
    0x48, 0x8B, 0x0E, 0x48, 0x8B, 0x01, 0x48, 0x8D, 0x55, 0xB0, 0xFF, 0x90, 0x18, 0x01, 0x00, 0x00,   // mov rcx,[rsi]; mov rax,[rcx]; lea rdx,[rbp-50h]; call [rax+118h]
    0x89, 0x47, 0x48, 0x48, 0x8B, 0x45, 0xC8, 0x48, 0x83, 0xF8, 0x10};                                  // mov [rdi+48h],eax; mov rax,[rbp-38h]; cmp rax,10h
constexpr int kGoliathTrack = 1185;
constexpr int kAsphaltTrack = 1257;   // 1.11.0: Golias (asfalto), pista nova criada pelo mod (Tracks.id 1257, Route 2501)

struct MsvcString { char buf[16]; uint64_t size; uint64_t cap; };   // std::string do jogo (SSO até 15 caracteres)
using GetIntFn = int (*)(void* row, const MsvcString* column);
std::atomic<int> g_said_ai{0}, g_said_other{0};

bool row_track(void* row, int* track) {
    __try {
        void** vt  = *static_cast<void***>(row);
        GetIntFn f = reinterpret_cast<GetIntFn>(vt[0x118 / 8]);
        MsvcString s{};
        std::memcpy(s.buf, "TrackId", 8);
        s.size = 7;
        s.cap  = 15;
        *track = f(row, &s);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void ai_store_hook(FH3Context* ctx, void*) {
    if (!g_goliath_solo && !g_goliath_asphalt) return;
    void* row = nullptr;
    __try { row = *reinterpret_cast<void**>(ctx->rsi); } __except (EXCEPTION_EXECUTE_HANDLER) { return; }
    int track = 0;
    if (!row || !row_track(row, &track)) return;
    const int ai = static_cast<int>(static_cast<uint32_t>(ctx->rax));
    if ((track == kGoliathTrack && g_goliath_solo) || (track == kAsphaltTrack && g_goliath_asphalt)) {
        if (g_said_ai.fetch_add(1) < 20)
            say("%s: corrida carregada com %d pilotos da IA -> 0", track == kAsphaltTrack ? "Golias (asfalto)" : "Golias", ai);
        ctx->rax = 0;
    } else if (g_said_other.fetch_add(1) < 3) {   // 1.25.2: o contador não subia e a linha saía em toda corrida
        diag("corrida carregada: pista %d, %d pilotos da IA (sem mudança)", track, ai);
    }
}

void install_goliath_solo(char* game) {
    // 1.25.0: sempre instalado; o hook confere as opções a cada corrida carregada, então ligar e desligar vale na hora
    if (g_api->api_version < 7 || !g_api->hook_instruction) {
        say("Golias sem pilotos: este platform não tem hook_instruction (API 7); fica só a mudança no banco");
        return;
    }
    // 1.25.2: desde a 1.25.0 o banco não muda mais com a API 7: sem o hook a opção não faz nada (a mensagem dizia o contrário)
    if (std::memcmp(game + kAiStoreRva - 16, kAiStoreBytes, sizeof kAiStoreBytes) != 0) {
        say("game+0x%X não é o código esperado: Golias sem Drivatars NÃO vai funcionar (a Golias fica com os pilotos da IA)", kAiStoreRva);
        return;
    }
    FH3Hook* h = g_api->hook_instruction(g_mod, "Golias sem pilotos", game + kAiStoreRva, &ai_store_hook, nullptr);
    if (!h || !g_api->enable_hooks(g_mod, h)) {
        say("Golias sem Drivatars: não consegui instalar o hook (veja as linhas do platform acima); a opção NÃO vai funcionar");
        return;
    }
    say("Golias sem pilotos: hook instalado em game+0x%X (vale para a oficial e os eventos criados)", kAiStoreRva);
}

// O XML e o PVS de grid_asfalto.pl usam FINISH_LINE_2501. Logo após cmovne,
// RAX ainda aponta para FINISH_LINE_. O número da rota fica intacto.
constexpr uint32_t kPrefixRva = 0x8A902B;
const uint8_t kPrefixBytes[] = {
    0x48,0x8d,0x05,0x7b,0x76,0x51,0x02, 0x48,0x8d,0x15,0x84,0x76,0x51,0x02,
    0x45,0x84,0xf6,0x48,0x0f,0x45,0xd0, 0x48,0xc7,0x85,0xc8,1,0,0,0x0f,0,0,0};
constexpr int kAsphaltRoute = 2501;
bool g_grid_ready = false; // definido antes de iniciar a thread de hooks
// A rota original continua na pilha mesmo quando o argumento em EDX muda.
int gantry_route(const FH3Context* ctx) {
    return *reinterpret_cast<const int*>(ctx->rsp + 0x30);
}

void gantry_prefix_hook(FH3Context* ctx, void*) {
    if (g_grid_ready && g_goliath_asphalt && gantry_route(ctx) == kAsphaltRoute)
        ctx->rdx = ctx->rax;
}

// 1.13.1, diagnóstico (só registra no log, não muda nada): o usuário não viu pórtico nenhum na Golias (Asfalto), embora
// o log mostre a troca do nome. Depois de montar os nomes, a função confere [rax+0x2E2D] (+0x8A90C1; se != 0 pula a
// busca), procura o FINISH_LINE_ (resultado em [rbp+0x3E0], conferido em +0x8A9163) e o START_LINE_ ([rbp+0x400],
// +0x8A9312); se acha, grava "finish_gantry_object"/"start_gantry_object" = GameplayObjectID.
constexpr uint32_t kGantryFlagRva = 0x8A90C1, kGantryFoundFinishRva = 0x8A9163, kGantryFoundStartRva = 0x8A9312;
const uint8_t kGantryFlagBytes[]        = {0x80, 0xB8, 0x2D, 0x2E, 0x00, 0x00, 0x00};
const uint8_t kGantryFoundFinishBytes[] = {0x48, 0x83, 0xBD, 0xE0, 0x03, 0x00, 0x00, 0x00};
const uint8_t kGantryFoundStartBytes[]  = {0x48, 0x83, 0xBD, 0x00, 0x04, 0x00, 0x00, 0x00};
bool gantry_target(int route) { return route == 2500 || route == kAsphaltRoute; }

// 0x242B850 copia string, código e dois bytes da chave. Em 0x74BD40
// a chave começa em nó+0x20. Não reter ponteiros do jogo.
bool gantry_name(uint64_t key, char (&name)[64]) {
    const auto* s = reinterpret_cast<const MsvcString*>(key);
    if (!s->size || s->size >= sizeof name || s->size > s->cap) return false;
    const char* p = s->buf;
    if (s->cap >= 16) std::memcpy(&p, s->buf, sizeof p);
    return read_name(p, name, sizeof name) && std::strlen(name) == s->size;
}

void gantry_key_hook(FH3Context* ctx, void* loading) {
    __try {
        int route = loading ? 0 : gantry_route(ctx);
        if (!loading && !gantry_target(route)) return;
        uint64_t key = ctx->rbp + (loading ? 0x330 : 0x818);
        char name[64]{};
        bool ok = gantry_name(key, name);
        if (loading && (!ok || (std::strcmp(name,"FINISH_LINE_2500") &&
            std::strcmp(name,"FINISH_LINE_2501") && std::strcmp(name,"FINISH_LINE_1371")))) return;
        uint64_t manager = loading ? ctx->r15 : *reinterpret_cast<const uint64_t*>(ctx->rax);
        say("Portico %s rota=%d tabela=%p chave=%s codigo=%08X flags=%04X",
            loading ? "XML" : "busca", route, reinterpret_cast<void*>(manager + 0x50),
            ok ? name : "ilegivel", *reinterpret_cast<const unsigned*>(key+0x20),
            unsigned(*reinterpret_cast<const uint16_t*>(key+0x24)));
        if (loading) return;
        // Percurso limitado da mesma árvore de 0x74BCF0. Sentinela em +0x19.
        auto ptr = [](uint64_t p) { return *reinterpret_cast<const uint64_t*>(p); };
        uint64_t todo[64];
        unsigned n=1, count=0, lines=0, original=0, asphalt=0;
        todo[0]=ptr(ptr(manager+0x50)+8);
        while (n && count < 4096 && n < 64) {
            uint64_t node=todo[--n];
            if (*reinterpret_cast<const uint8_t*>(node+0x19)) continue;
            ++count;
            if (gantry_name(node+0x20,name) && !std::strncmp(name,"FINISH_LINE_",12)) {
                ++lines;
                unsigned status=ptr(node+0x48) ? 2 : 1;
                if (!std::strcmp(name,"FINISH_LINE_2500")) original=status;
                if (!std::strcmp(name,"FINISH_LINE_2501")) asphalt=status;
            }
            todo[n++]=ptr(node);
            todo[n++]=ptr(node+0x10);
        }
        say("Portico rota=%d nos=%u finish=%u 2500=%u 2501=%u (0 ausente, 1 nulo, 2 objeto) %s",
            route,count,lines,original,asphalt,n ? "parcial" : "completo");
    } __except (EXCEPTION_EXECUTE_HANDLER) { say("Portico: leitura interrompida"); }
}

std::atomic<int> gridRace{0};
std::atomic<unsigned> gridSamples{0};
void gantry_flag_hook(FH3Context* ctx, void*) {
    int route = gantry_route(ctx);
    gridRace=route;
    gridSamples=0;
    if (!gantry_target(route)) return;
    uint8_t f = *reinterpret_cast<const uint8_t*>(ctx->rax + 0x2E2D);
    say("Portico rota=%d trava=%u", route, unsigned(f));
}
void gantry_found_hook(FH3Context* ctx, void* user) {
    int route = gantry_route(ctx);
    if (!gantry_target(route)) return;
    bool start = user != nullptr;
    uint64_t r = *reinterpret_cast<const uint64_t*>(ctx->rbp + (start ? 0x400 : 0x3E0));
    say("Portico rota=%d resultado %s=%s", route, start ? "largada" : "chegada", r ? "ENCONTRADO" : "NAO encontrado");
}

// Ordem do bloco SVPF, conferida por auditar_portico.pl. As seis cópias
// ficam no fim do vetor lido em 1BAD858 (passo 0x70 em 1B9B955).
constexpr unsigned gridFirst=53783, gridEnd=53789;
constexpr unsigned gridSources[]={2473,3164,33019,33383,39802,42170};
constexpr unsigned gridModels[]={32901,33592,35893,36257,11896,11271};
#include "grid_visual.h"
template<class T> T& grid_field(uintptr_t at) { return *reinterpret_cast<T*>(at); }

bool check_grid_records(uintptr_t world) {
    const auto first=grid_field<uintptr_t>(world+0xfb40);
    const auto end=grid_field<uintptr_t>(world+0xfb48);
    if (!first || end<=first || end-first!=gridEnd*0x70u) return false;
    for (unsigned i=0;i<6;i++) {
        auto src=first+gridSources[i]*0x70u;
        auto dst=first+(gridFirst+i)*0x70u;
        if (grid_field<unsigned>(src+0x60)!=gridModels[i] ||
            grid_field<unsigned>(dst+0x60)!=gridModels[i] ||
            grid_field<int>(dst+0x64)!=-1 || !grid_field<uintptr_t>(dst+0x68)) return false;
    }
    return true;
}

// 1DC8B50, 1DD03A3 e 1DC8F20 acumulam as transições por zona.
// O índice reverso guarda a posição + 1. A fila é zerada em 1E03346.
// Copiar o byte inteiro preserva as transições nos dois sentidos.
int mirror_grid_queue(uintptr_t q, unsigned& mask) {
    const auto rows=grid_field<uintptr_t>(q);
    const auto reverse=grid_field<uintptr_t>(q+0x18);
    const auto capacity=grid_field<unsigned>(q+0x30);
    auto& count=grid_field<unsigned>(q+0x38);
    if (!rows || !reverse || capacity>gridEnd || count>capacity ||
        grid_field<unsigned>(q+0x34)!=gridEnd) return -1;
    unsigned ids[6]{}, pending=0;
    uint8_t states[6]{};
    for (unsigned i=0;i<6;i++) {
        const unsigned target=gridFirst+i;
        const unsigned slot=grid_field<unsigned>(reverse+4*gridSources[i]);
        if (!slot || grid_field<unsigned>(reverse+4*target)) continue;
        if (slot>count) return -1;
        const auto row=rows+8*(slot-1);
        if (grid_field<unsigned>(row+4)!=gridSources[i]) return -1;
        const auto state=grid_field<uint8_t>(row);
        if (!state) continue;
        ids[pending]=target;
        states[pending++]=state;
        mask|=1u<<i;
    }
    if (capacity-count<pending) return -2;
    for (unsigned i=0;i<pending;i++) {
        auto row=rows+8*(count+i);
        grid_field<uint8_t>(row)=states[i];
        grid_field<unsigned>(row+4)=ids[i];
        grid_field<unsigned>(reverse+4*ids[i])=count+i+1;
    }
    count+=pending;
    return int(pending);
}

std::atomic<bool> gridFault{false};
std::atomic<unsigned> gridLogs{0}, gridLoaded{0};
// Após o laço de carga, antes das remoções. 1DD3310 lê o byte +9C,
// 1D446D0 pula a instância se zero. Não alterar flags nem reter objetos.
struct GridStatus {
    unsigned present=0, model=0, enabled=0, bounds=0, linked=0, hidden=0, ready=0;
};
GridStatus grid_status(uintptr_t world, bool copy) {
    GridStatus result;
    auto instances=grid_field<uintptr_t>(world+0x1eea8);
    auto records=grid_field<uintptr_t>(world+0xfb40);
    if (!instances || !records) return result;
    for (unsigned i=0;i<6;++i) {
        unsigned idx=copy?gridFirst+i:gridSources[i], bit=1u<<i;
        auto obj=grid_field<uintptr_t>(instances+16*idx);
        if (!obj) continue;
        result.present|=bit;
        if (auto m=grid_field<uintptr_t>(obj+0x60)) {
            result.model|=bit;
            if (grid_field<uint8_t>(m+0x39)) result.hidden|=bit;
            if (grid_field<uintptr_t>(m+0x30)) result.ready|=bit;
        }
        if (grid_field<uint8_t>(obj+0x9c)) result.enabled|=bit;
        if (!std::memcmp(reinterpret_cast<void*>(obj),reinterpret_cast<void*>(records+112*idx),96))
            result.bounds|=bit;
        if (grid_field<uintptr_t>(obj+0x70)) result.linked|=bit;
    }
    return result;
}
// 1.16.0: peças visuais (formato e pontos em grid_visual.h).
std::atomic<bool> g_grid_visual{false};
std::atomic<unsigned> g_grid_zones{0}, g_grid_found{0}, g_grid_moved{0}, g_grid_bad{0};
char* g_game=nullptr;
void grid_zone_hook(FH3Context* ctx, void*) {      // 1E5A0B3: RBP gerente, R13 zona recém-lida, R15 índice
    if (!g_grid_visual) return;
    __try {
        if (grid_field<unsigned>(ctx->rbp+0xfac4)!=kPieces+kNewPieces ||
            grid_field<unsigned>(ctx->rbp+0xfad0)!=kSlots+kNewPieces) return;
        if (extend_grid_zone(ctx->r13,reinterpret_cast<GridResize>(g_game+0x1bb9840),
                             reinterpret_cast<GridResize>(g_game+0x1bbb260)) && g_grid_zones.fetch_add(1)<6)
            say("Grid2501: zona %u recebeu as %u pecas visuais",unsigned(ctx->r15),kNewPieces);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        g_grid_visual=false;
        say("Grid2501: leitura de zona interrompida, pecas visuais suspensas");
    }
}
void grid_lookup_hook(FH3Context* ctx, void*) {    // 1E042C0: EBX = etiqueta a localizar no pacote
    const unsigned piece=unsigned(ctx->rbx)-kPieces;
    if (piece>=kNewPieces) return;
    ctx->rbx=kGridPieces[piece].id;
    g_grid_found|=1u<<piece;
}
void grid_piece_hook(FH3Context* ctx, void*) {     // 23454E8: RBX = tarefa, dados ainda não interpretados
    __try {
        const unsigned piece=grid_field<unsigned>(ctx->rbx+0x118)-kPieces;
        if (piece>=kNewPieces) return;
        const auto a=grid_field<uintptr_t>(ctx->rbx+0x130), b=grid_field<uintptr_t>(ctx->rbx+0x138);
        const bool ok=a && b>a && move_grid_piece(reinterpret_cast<uint8_t*>(a),b-a,piece);
        const unsigned bit=1u<<piece, before=(ok?g_grid_moved:g_grid_bad).fetch_or(bit);
        if (!(before&bit)) say("Grid2501: peca %u (copia da %u) %s, %u bytes",kPieces+piece,kGridPieces[piece].id,
            ok?"movida para o asfalto":"NAO reconhecida",unsigned(b-a));
    } __except(EXCEPTION_EXECUTE_HANDLER) { say("Grid2501: leitura de peca interrompida"); }
}
void log_grid_pieces(uintptr_t world) {
    const auto first=grid_field<uintptr_t>(world+0x1eee8), end=grid_field<uintptr_t>(world+0x1eef0);
    unsigned present=0, built=0, ready=0;
    if (first && end>=first+16ull*(kPieces+kNewPieces)) for (unsigned i=0;i<kNewPieces;i++) {
        const auto slot=grid_field<uintptr_t>(first+16ull*(kPieces+i));
        if (!slot) continue;
        present|=1u<<i;
        const auto asset=grid_field<uintptr_t>(slot+0x30);
        if (!asset) continue;
        built|=1u<<i;
        if (grid_field<uintptr_t>(asset+0x40) && grid_field<uint8_t>(asset+0x48)==3) ready|=1u<<i;
    }
    say("Grid2501: pecas visuais zonas=%u localizadas=%03X movidas=%03X erro=%03X vaga=%03X montadas=%03X prontas=%03X",
        g_grid_zones.load(),g_grid_found.load(),g_grid_moved.load(),g_grid_bad.load(),present,built,ready);
}
void install_grid_visual(char* game) {
    const uint8_t lookup[]={0x8b,0x5f,0xfc,0x8b,0xd3,0x49,0x8b,0x4f,8,0xe8,0xd5,0xf3,0xfc,0xff,0x8b,0xf0,0x83,0xf8,0xff};
    const uint8_t zone[]={0xc6,0x85,0x58,0xfc,0,0,0,0x81,0xbd,0x58,0x2b,2,0,0x2a,2,0,0,0x75,0x47,0x41,0x81,0xff,0x90,3};
    const uint8_t piece[]={0x48,0x8d,0x8b,0x20,1,0,0,0x4c,0x8d,0x44,0x24,0x58,0x48,0x8d,0x54,0x24,0x28,0xe8,0x22,0,0,0};
    const uint8_t grow[]={0x48,0x89,0x4c,0x24,8,0x57,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff};
    if (std::memcmp(game+0x1e042bd,lookup,sizeof lookup) || std::memcmp(game+0x1e5a0ac,zone,sizeof zone) ||
        std::memcmp(game+0x23454e8,piece,sizeof piece) || std::memcmp(game+0x1bb9840,grow,sizeof grow) ||
        std::memcmp(game+0x1bbb260,grow,sizeof grow)) {
        say("Grid2501: instrucoes diferentes, sem pecas visuais");
        return;
    }
    g_game=game;
    auto hook=[&](const char* name, unsigned at, FH3InstructionFn fn) {
        auto* h=g_api->hook_instruction(g_mod,name,game+at,fn,nullptr);
        if (h && g_api->enable_hooks(g_mod,h)) return true;
        say("Grid2501: falha em %s, sem pecas visuais",name);
        return false;
    };
    // A zona só recebe as peças se a busca e a mudança de lugar já estiverem ligadas.
    if (hook("Grid2501 busca de peca",0x1e042c0,&grid_lookup_hook) &&
        hook("Grid2501 peca",0x23454e8,&grid_piece_hook) &&
        hook("Grid2501 zona",0x1e5a0b3,&grid_zone_hook)) {
        g_grid_visual=true;
        say("Grid2501: pecas visuais ligadas (%u)",kNewPieces);
    }
}
void inspect_grid(FH3Context* ctx, void*) {
    static std::atomic<uint64_t> next{0};
    int route=gridRace.load();
    if (!gantry_target(route) || gridSamples>=45 || !g_grid_ready) return;
    auto now=GetTickCount64();
    if (now<next) return;
    __try {
        if (!check_grid_records(ctx->rsi)) return;
        next=now+1000;
        log_grid_pieces(ctx->rsi);
        auto a=grid_status(ctx->rsi,false), b=grid_status(ctx->rsi,true);
        say("Grid2501: rota=%d amostra=%u praia/asfalto presentes=%02X/%02X modelo=%02X/%02X byte9C=%02X/%02X matriz_caixa=%02X/%02X proximo=%02X/%02X oculto=%02X/%02X pronto=%02X/%02X",
            route,gridSamples.fetch_add(1),a.present,b.present,a.model,b.model,a.enabled,b.enabled,
            a.bounds,b.bounds,a.linked,b.linked,a.hidden,b.hidden,a.ready,b.ready);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        gridSamples=45;
        say("Grid2501: leitura das instancias interrompida");
    }
}
void grid_stream_hook(FH3Context* ctx, void* stage) {
    if (!g_grid_ready || gridFault) return;
    __try {
        if (stage) {
            // 1DE1C76 e 1E03B9E têm o gerente em RSI.
            if (stage==&gridLoaded) {
                const unsigned idx=unsigned(ctx->rax);
                if (idx>=gridFirst && idx<gridEnd && check_grid_records(ctx->rsi)) {
                    unsigned bit=1u<<(idx-gridFirst);
                    unsigned prev=gridLoaded.fetch_or(bit);
                    if (!(prev&bit)) say("Grid2501: motor solicitou instancia %u, mascara=%02X",idx,prev|bit);
                }
            } else {
                auto world=ctx->rsi;
                auto bytes=grid_field<uintptr_t>(world+0xfb48)-grid_field<uintptr_t>(world+0xfb40);
                say("Grid2501: leitor PVS registros=%llu par original/copia valido=%d",
                    (unsigned long long)(bytes/0x70),int(check_grid_records(world)));
            }
            return;
        }
        // 1E03346: R13 aponta à fila em RBP+F648. Fim da composição
        // em 1E034C2, antes do consumo em 1E03B90 e 1E03C10.
        if (ctx->r13!=ctx->rbp+0xf648 || !check_grid_records(ctx->rbp)) return;
        unsigned mask=0;
        int n=mirror_grid_queue(ctx->r13,mask);
        if ((n || gridLogs.load()==0) && gridLogs.fetch_add(1)<24)
            say("Grid2501: fila espelhada=%d mascara=%02X",n,mask);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        gridFault=true;
        say("Grid2501: acesso interrompido, espelhamento suspenso");
    }
}

void install_grid_stream(char* game) {
    if (!g_grid_ready) return;
    const uint8_t read[]={0xe8,0xfa,0xba,0xdc,0xff,0x48,0x8d,0x5e,0x10,0x48,0x63,0x96,0xdc,0xfa,0,0};
    const uint8_t queue[]={0xe8,0x3e,0x58,0xfc,0xff,0x4c,0x8d,0x85,0x94,6,2,0,0x48,0x8b,0xcd,0x48,0x8d,0x95,0xc0,6,2,0};
    const uint8_t consume[]={0x8b,0x43,4,0x48,0x8d,0x54,0x24,0x30,0x48,0x8b,0xce,0x89,0x44,0x24,0x30,0xe8,0x51,0xb5,0xfc,0xff};
    if (std::memcmp(game+0x1de1c71,read,sizeof read) ||
        std::memcmp(game+0x1e034bd,queue,sizeof queue) ||
        std::memcmp(game+0x1e03b9b,consume,sizeof consume)) {
        say("Grid2501: instrucoes diferentes, sem hooks de streaming");
        return;
    }
    auto hook=[&](const char* name, unsigned at, void* user) {
        auto* h=g_api->hook_instruction(g_mod,name,game+at,&grid_stream_hook,user);
        if (!h || !g_api->enable_hooks(g_mod,h)) say("Grid2501: falha em %s",name);
    };
    hook("Grid2501 leitura",0x1de1c76,&gridLogs);
    hook("Grid2501 consumo",0x1e03b9e,&gridLoaded);
    hook("Grid2501 fila",0x1e034c2,nullptr);
    const uint8_t after[]={0x49,0x8b,0xce,0xc7,0x86,0x2c,0x36,2,0,7,0,0,0,0xe8,0x15,0x3a,0xc3,0xff};
    if (!std::memcmp(game+0x1e03bb9,after,sizeof after)) {
        auto* h=g_api->hook_instruction(g_mod,"Grid2501 estado",game+0x1e03bbc,&inspect_grid,nullptr);
        if (!h || !g_api->enable_hooks(g_mod,h)) say("Grid2501: falha no diagnostico de estado");
    } else say("Grid2501: assinatura de estado divergente");
    install_grid_visual(game);
}

void install_gantry(char* game) {
    if (!g_goliath_asphalt) return;
    if (g_api->api_version < 9 || !g_api->playing_online || g_api->playing_online()) return;
    if (g_api->api_version < 7 || !g_api->hook_instruction) { say("Golias (asfalto): sem hook_instruction (API 7), fica sem pórtico"); return; }
    install_grid_stream(game);
    if (std::memcmp(game + 0x8A9016, kPrefixBytes, sizeof kPrefixBytes) != 0 ||
        std::memcmp(game + 0x2DC0698, "FINISH_LINE_", sizeof "FINISH_LINE_") != 0) {
        say("Golias (asfalto): o código do pórtico não é o esperado (outra versão do jogo?); fica sem pórtico");
        return;
    }
    FH3Hook* b = g_api->hook_instruction(g_mod, "Golias (asfalto): prefixo de chegada", game + kPrefixRva, &gantry_prefix_hook, nullptr);
    if (!b || !g_api->enable_hooks(g_mod, b)) {
        say("Golias (asfalto): não consegui instalar o hook do pórtico (veja as linhas do platform acima)");
        return;
    }
    say("Golias (asfalto): hook de prefixo em game+0x%X", kPrefixRva);
    if (std::memcmp(game + kGantryFlagRva, kGantryFlagBytes, sizeof kGantryFlagBytes) != 0 ||
        std::memcmp(game + kGantryFoundFinishRva, kGantryFoundFinishBytes, sizeof kGantryFoundFinishBytes) != 0 ||
        std::memcmp(game + kGantryFoundStartRva, kGantryFoundStartBytes, sizeof kGantryFoundStartBytes) != 0) {
        say("Golias (asfalto) diag: código da busca do pórtico não é o esperado; sem diagnóstico");
        return;
    }
    static int one = 1;
    const uint8_t xml[] = {0x49,0x8d,0x4f,0x50,0x4c,0x8d,0x85,0x30,3,0,0,0x48,0x8d,0x95,0x58,3,0,0,0xe8,0xc9,0x1c,0xfe,0xff};
    const uint8_t query[] = {0x4c,0x8d,0x85,0x18,8,0,0,0x48,0x8d,0x95,0xe0,3,0,0,0x48,0x8b,8,0xe8,0xd2,0x2b,0xea,0xff};
    if (!std::memcmp(game+0x751F50,xml,sizeof xml) && !std::memcmp(game+0x8A9108,query,sizeof query)) {
        auto* loadHook=g_api->hook_instruction(g_mod,"Portico XML",game+0x751F54,&gantry_key_hook,&one);
        auto* queryHook=g_api->hook_instruction(g_mod,"Portico busca",game+0x8A9108,&gantry_key_hook,nullptr);
        if (!loadHook || !g_api->enable_hooks(g_mod,loadHook)) say("Portico: falha no hook XML");
        if (!queryHook || !g_api->enable_hooks(g_mod,queryHook)) say("Portico: falha no hook busca");
    } else say("Portico: bytes diferentes, sem diagnostico de chaves");
    FH3Hook* d[3] = {
        g_api->hook_instruction(g_mod, "Golias (asfalto): diag trava do pórtico", game + kGantryFlagRva, &gantry_flag_hook, nullptr),
        g_api->hook_instruction(g_mod, "Golias (asfalto): diag busca chegada", game + kGantryFoundFinishRva, &gantry_found_hook, nullptr),
        g_api->hook_instruction(g_mod, "Golias (asfalto): diag busca largada", game + kGantryFoundStartRva, &gantry_found_hook, &one)};
    for (FH3Hook* h : d) if (!h || !g_api->enable_hooks(g_mod, h)) say("Golias (asfalto) diag: um hook de diagnóstico não instalou");
}

#include "arquivos_diag.h" // 1.25.0: diagnóstico de quando o jogo abre os arquivos dos mods
#include "fx_arquivo.h"    // 1.24.0: limites da chuva do clima (biblioteca de efeitos, na memória)
#include "clima_tempo.h"

DWORD WINAPI install(LPVOID) {
    char* game = nullptr;
    while (!(game = static_cast<char*>(g_api->wait_for_code(1000))))
        if (WaitForSingleObject(g_stop, 0) == WAIT_OBJECT_0) return 0;
    g_menu_game = game;
    install_fx(game);   // primeiro: pega a biblioteca de efeitos o quanto antes
    install_goliath_solo(game);
    install_gantry(game);
    install_traffic(game);
    install_areas(game);
    install_trees(game);
    install_weather(game);
    for (const Guard& g : kSites) {
        if (std::memcmp(game + g.rva, g.b, sizeof g.b) != 0) {
            say("game+0x%X (%s) não é o código esperado: outra versão do jogo? Nada foi instalado; os menus ficam como o jogo quer",
                g.rva, g.what);
            return 0;
        }
    }
    void* const call_a = game + 0x159D72C + 16;
    void* const call_b = game + 0x159D43B + 16;
    void* const call_g = game + 0x147BACC + 16;
    FH3Hook* a = g_api->hook_call(g_mod, "aba Carros (pausa)", call_a, reinterpret_cast<void*>(&pause_a_detour), reinterpret_cast<void**>(&g_pause_a));
    FH3Hook* b = g_api->hook_call(g_mod, "bloco de abas (pausa)", call_b, reinterpret_cast<void*>(&pause_b_detour), reinterpret_cast<void**>(&g_pause_b));
    FH3Hook* c = g_api->hook_call(g_mod, "aba Concessionária (garagem)", call_g, reinterpret_cast<void*>(&garage_detour), reinterpret_cast<void**>(&g_garage));
    if (!a || !b || !c || !g_api->enable_hooks(g_mod, nullptr)) {
        for (FH3Hook* h : {a, b, c}) if (h) g_api->disable_hooks(g_mod, h);
        say("não consegui interceptar os menus (veja as linhas do platform acima); nada foi alterado");
        return 0;
    }
    // diagnóstico opcional; se falhar, o desbloqueio continua valendo
    const uint8_t* p = reinterpret_cast<const uint8_t*>(game + 0x16A9A80);
    if ((p[0] == 0x40 || p[0] == 0xE9) && std::memcmp(p + 6, kPopupTail, sizeof kPopupTail) == 0) {
        FH3Hook* d = g_api->hook_function(g_mod, "popup de botão travado", game + 0x16A9A80, reinterpret_cast<void*>(&popup_detour),
                                          reinterpret_cast<void**>(&g_popup));
        if (d) g_api->enable_hooks(g_mod, d);
    }
    say("pronto: 3 conferências de código ok; aba Carros %s, Concessionária %s",
        g_cars ? "destravada" : "como o jogo quer", g_dealer ? "destravada" : "como o jogo quer");
    return 0;
}

// 1.23.0: sem colisão com tráfego e Drivatars nas áreas de drift e de velocidade (areas_colisao.h)
void areas_report(int event) {
    if (event == 0) diag("áreas: modo fantasma ligado");
    else if (event == 1) diag("áreas: modo fantasma desligado, colisão devolvida");
    else if (event == 3) diag("áreas: volta no tempo ou viagem rápida dentro da área; o modo fantasma continua perto dela");
    else if (event == 4) diag("áreas: entrou em uma área de drift ou de velocidade");
    else if (event == 5) diag("áreas: uma área começou, mas não achei o carro");
    else diag("áreas: o jogo não aceitou a mudança de colisão");
}

void install_areas(char* game) {
    uint32_t bad = 0;
    if (!areas::code_ok(game, &bad)) {
        say("game+0x%X não é o código esperado: a opção de colisão nas áreas não vai funcionar", bad);
        return;
    }
    areas::g_base = game;
    areas::g_report = &areas_report;
    // antes de tudo: sem isto nada liga nem desliga. O começo da função é do Sistema Nitro; a chamada de dentro dela é livre
    FH3Hook* up = g_api->hook_call(g_mod, "áreas: atualização do carro", game + areas::kCarUpdateCall,
                                   reinterpret_cast<void*>(&areas::collidable_update_detour), reinterpret_cast<void**>(&areas::g_collidable_update));
    if (!up || !g_api->enable_hooks(g_mod, up)) {
        say("áreas: não consegui instalar o hook da atualização do carro (veja as linhas do platform acima)");
        return;
    }
    struct Item { const char* name; uint32_t rva; void* fn; void* orig; };
    #define AREA(name, rva, fn, orig) {name, rva, reinterpret_cast<void*>(&areas::fn), &areas::orig}
    const Item list[] = {   // os inícios por último: sem os outros, nenhuma área desliga a colisão
        AREA("áreas: fim (drift)", areas::kEnd[0], end_detour<0>, g_end[0]),
        AREA("áreas: fim (velocidade)", areas::kEnd[1], end_detour<1>, g_end[1]),
        AREA("áreas: viagem rápida (drift)", areas::kTravel[0], travel_detour<0>, g_travel[0]),
        AREA("áreas: viagem rápida (velocidade)", areas::kTravel[1], travel_detour<1>, g_travel[1]),
        AREA("áreas: corrida (drift)", areas::kRace[0], race_detour<0>, g_race[0]),
        AREA("áreas: corrida (velocidade)", areas::kRace[1], race_detour<1>, g_race[1]),
        AREA("áreas: volta no tempo (drift)", areas::kRewind[0], rewind_detour<0>, g_rewind[0]),
        AREA("áreas: volta no tempo (velocidade)", areas::kRewind[1], rewind_detour<1>, g_rewind[1]),
        AREA("áreas: início (drift)", areas::kStart[0], start_detour<0>, g_start[0]),
        AREA("áreas: início (velocidade)", areas::kStart[1], start_detour<1>, g_start[1]),
    };
    #undef AREA
    for (const Item& i : list) {
        FH3Hook* h = g_api->hook_function(g_mod, i.name, game + i.rva, i.fn, reinterpret_cast<void**>(i.orig));
        if (!h || !g_api->enable_hooks(g_mod, h)) {
            say("%s: não consegui instalar o hook; a opção não vai funcionar (veja as linhas do platform acima)", i.name);
            return;
        }
    }
    say("áreas de drift e de velocidade: pronto (modo fantasma %s)", areas::g_on ? "ativado" : "desativado");
}

// 1.27.0: árvores quebráveis (arvores.h)
trees::Car trees_car(const char* body) {
    const auto v = [body](int at) { trees::Vec3 r; std::memcpy(&r, body + at, sizeof r); return r; };
    trees::Car c{v(0x30), v(0x10), v(0x70), v(0x80), v(0x90)};
    if (body[0x158] == 1)
        trees::car_box(*reinterpret_cast<const char* const*>(body + 0x170), reinterpret_cast<trees::FarthestFn>(trees::g_base + trees::kFarthest), &c.lo, &c.hi);
    return c;
}
void trees_contact_hook(FH3Context* c, void*) {
    if (!uint8_t(c->rax) || c->rdi || !trees::g_on.load(std::memory_order_relaxed)) return;   // sem contato, ou contra outro corpo
    const char* const tri = *reinterpret_cast<const char**>(c->rbp + 0x210);
    if (tri[0] != 3) return;
    const uint32_t surface = *reinterpret_cast<const uint32_t*>(tri + 0x60);
    if (surface < 85 || surface > 90) return;   // TREE_* de surfaceTypes.xml
    ++trees::g_seen;
    const float* const v = reinterpret_cast<const float*>(tri + 0x10);
    const trees::Vec3 mid{(v[0] + v[4] + v[8]) / 3, (v[1] + v[5] + v[9]) / 3, (v[2] + v[6] + v[10]) / 3};
    char* const body = reinterpret_cast<char*>(c->rsi);
    if (trees::contact(mid, body[0x158] == 1, trees_car(body), reinterpret_cast<float*>(body + 0x10), reinterpret_cast<float*>(body + 0x20))) c->rax &= ~uint64_t(0xFF);
}

void trees_upload_hook(FH3Context* c, void*) {   // rbp = grupo, rsi = contexto de vídeo
    trees::upload_parts(reinterpret_cast<char*>(c->rbp), *reinterpret_cast<char**>(c->rsi + 0x20));
}

void trees_car_tick(char* car, float dt) {
    if (trees::g_work.load(std::memory_order_relaxed)) {
        char* const iface = *reinterpret_cast<char**>(car + areas::kCarBody);
        if (iface) {
            char* const body = iface - 0x4B0;
            const trees::Car c = trees_car(body);
            trees::tick(car, c, dt, reinterpret_cast<float*>(body + 0x10), reinterpret_cast<float*>(body + 0x20));
            static std::atomic<int> shown{0};
            if (shown < 3 && shown.fetch_add(1) < 3)
                diag("árvores: carro de %.2f x %.2f x %.2f m (frente %.2f, traseira %.2f), quadro de %.1f ms", c.hi.x - c.lo.x, c.hi.y - c.lo.y,
                     c.hi.z - c.lo.z, c.hi.z, -c.lo.z, dt * 1000);
        }
    }
    static std::atomic<bool> drawn{false};
    if (!drawn && trees::g_part_draws && !drawn.exchange(true)) say("árvores: o jogo está desenhando os pedaços");
    if (trees::g_gave_up && trees::g_gave_up.exchange(false))
        say("árvores: o jogo não desenhou os pedaços (listas %u, desenhos %u, sem constantes %u); elas voltam a cair inteiras", trees::g_uploads.load(), trees::g_part_draws.load(), trees::g_no_consts.load());
    static std::atomic<uint32_t> said{0}, missed{0};
    static std::atomic<ULONGLONG> last{0};
    const ULONGLONG now = GetTickCount64();
    const uint32_t f = trees::g_fallen, m = trees::g_missed;
    ULONGLONG t = last;
    if ((f == said && m == missed) || now - t < 5000 || !last.compare_exchange_strong(t, now)) return;
    said = f;
    missed = m;
    diag("árvores: %u derrubadas; contatos com tronco %u, sem árvore por perto %u; camadas 3D %u, imagens distantes %u (refeitas %u, falhas %u); chão buscado %u vezes (último: %u triângulos); sons %u (índice %d); último tronco sem árvore em (%d, %d, %d)",
         f, trees::g_seen.load(), m, trees::g_layers3d.load(), trees::g_layers_img.load(), trees::g_made.load(), trees::g_failed.load(), trees::g_lands.load(), trees::g_land_tris.load(),
         trees::g_played.load(), trees::g_sound_index.load(), trees::g_miss_x.load(), trees::g_miss_y.load(), trees::g_miss_z.load());
    if (trees::g_splits)
        diag("árvores: %u partidas em três; modelos divididos %u (recusados %u); listas com pedaços %u, desenhos de pedaço %u, de árvore inteira %u; sem constantes %u",
             trees::g_splits.load(), trees::g_models.load(), trees::g_models_bad.load(), trees::g_uploads.load(), trees::g_part_draws.load(), trees::g_whole_draws.load(), trees::g_no_consts.load());
}

// 1.28.0: o desenho dos três pedaços. Sem ele, as árvores caem inteiras.
void install_tree_parts(char* game) {
    uint32_t bad = 0;
    if (!trees::parts_code_ok(game, &bad)) { say("game+0x%X não é o código esperado: as árvores vão cair inteiras, sem se partir", bad); return; }
    struct { const char* name; uint32_t rva; void* fn; void** orig; } const list[] = {
        {"árvores: triângulos a desenhar", trees::kRange, reinterpret_cast<void*>(&trees::range_detour), reinterpret_cast<void**>(&trees::g_range)},
        {"árvores: triângulos a desenhar (sombra)", trees::kRange3, reinterpret_cast<void*>(&trees::range3_detour), reinterpret_cast<void**>(&trees::g_range3)},
        {"árvores: desenho 1", trees::kDraw1, reinterpret_cast<void*>(&trees::draw1_detour), reinterpret_cast<void**>(&trees::g_draw1)},
        {"árvores: desenho 2", trees::kDraw2, reinterpret_cast<void*>(&trees::draw2_detour), reinterpret_cast<void**>(&trees::g_draw2)},
        {"árvores: desenho 3", trees::kDraw3, reinterpret_cast<void*>(&trees::draw3_detour), reinterpret_cast<void**>(&trees::g_draw3)},
        {"árvores: constantes do cenário", trees::kConsts, reinterpret_cast<void*>(&trees::consts_detour), reinterpret_cast<void**>(&trees::g_make_consts)},
        {"árvores: leitura de modelo", trees::kLoad, reinterpret_cast<void*>(&trees::load_detour), reinterpret_cast<void**>(&trees::g_load)},
    };
    for (const auto& i : list) {
        FH3Hook* h = g_api->hook_function(g_mod, i.name, game + i.rva, i.fn, i.orig);
        if (!h || !g_api->enable_hooks(g_mod, h)) { say("%s: não consegui instalar; as árvores vão cair inteiras, sem se partir", i.name); return; }
    }
    for (const uint32_t at : {trees::kUploadAll, trees::kUpload}) {
        FH3Hook* u = g_api->hook_instruction(g_mod, "árvores: lista do quadro", game + at, &trees_upload_hook, nullptr);
        if (!u || !g_api->enable_hooks(g_mod, u)) { say("árvores: sem a lista do quadro; elas vão cair inteiras, sem se partir"); return; }
    }
    trees::g_can_split = true;
    say("árvores: vão se partir em três");
}

void install_trees(char* game) {
    uint32_t bad = 0;
    if (!trees::code_ok(game, &bad)) {
        say("game+0x%X não é o código esperado: a opção Árvores quebráveis não vai funcionar", bad);
        return;
    }
    if (!areas::g_collidable_update) { say("árvores: sem a atualização do carro, a opção não vai funcionar"); return; }
    trees::g_base = game;
    install_tree_parts(game);
    // a ordem importa: nada quebra antes de haver quem acompanhe o fim de cada pedaço de cenário
    FH3Hook* a = g_api->hook_function(g_mod, "árvores: fim de um pedaço de cenário", game + trees::kDestroy,
                                      reinterpret_cast<void*>(&trees::destroy_detour), reinterpret_cast<void**>(&trees::g_destroy));
    if (!a || !g_api->enable_hooks(g_mod, a)) { say("árvores: não consegui instalar (fim do cenário); a opção não vai funcionar"); return; }
    FH3Hook* b = g_api->hook_function(g_mod, "árvores: montagem de um pedaço de cenário", game + trees::kBuild,
                                      reinterpret_cast<void*>(&trees::build_detour), reinterpret_cast<void**>(&trees::g_build));
    if (!b || !g_api->enable_hooks(g_mod, b)) { say("árvores: não consegui instalar (montagem do cenário); a opção não vai funcionar"); return; }
    FH3Hook* m = g_api->hook_function(g_mod, "árvores: chão do mapa", game + trees::kMesh, reinterpret_cast<void*>(&trees::mesh_detour), reinterpret_cast<void**>(&trees::g_mesh));
    if (!m || !g_api->enable_hooks(g_mod, m)) say("árvores: sem a consulta do chão; as árvores caem num chão plano");
    trees::g_sound_play = reinterpret_cast<trees::SoundPlayFn>(game + trees::kSoundPlay);
    FH3Hook* s = g_api->hook_function(g_mod, "árvores: som", game + trees::kSoundTick, reinterpret_cast<void*>(&trees::sound_detour), reinterpret_cast<void**>(&trees::g_sound_tick));
    if (!s || !g_api->enable_hooks(g_mod, s)) say("árvores: sem o som da batida; o resto funciona");
    areas::g_car_tick = &trees_car_tick;
    FH3Hook* c = g_api->hook_instruction(g_mod, "árvores: contato com o tronco", game + trees::kContact, &trees_contact_hook, nullptr);
    if (!c || !g_api->enable_hooks(g_mod, c)) { say("árvores: não consegui instalar (contato); a opção não vai funcionar"); return; }
    say("árvores quebráveis: pronto (%s)", trees::g_on ? "ativado" : "desativado");
}

// ---------------------------------------------------------------------------------------------------------------
// Configuração (fh3-mods\DesbloqueioMenus.ini) e página MODS
// ---------------------------------------------------------------------------------------------------------------
int ini_int(const wchar_t* key, int def) { return (int)GetPrivateProfileIntW(L"Desbloqueio", key, def, g_ini.c_str()); }
void ini_put(const wchar_t* key, bool v) { WritePrivateProfileStringW(L"Desbloqueio", key, v ? L"1" : L"0", g_ini.c_str()); }

void load_settings() {
    g_cars   = ini_int(L"AbaCarros", 1) != 0;
    g_dealer = ini_int(L"Concessionaria", 1) != 0;
    g_debug  = ini_int(L"DebugLog", 1) != 0;
    g_goliath = ini_int(L"Golias", 1) != 0;
    g_goliath_solo = ini_int(L"GoliasSemPilotos", 1) != 0;
    g_minimap = ini_int(L"MinimapaComMapa", 1) != 0;
    g_no_traffic = ini_int(L"SemTrafego", 1) != 0;
    areas::g_on = ini_int(L"FantasmaAreas", 1) != 0;
    trees::g_on = ini_int(L"ArvoresQuebraveis", 1) != 0;
    g_sharp_map = ini_int(L"MapaNitido", 1) != 0;
    g_relief_map = ini_int(L"MapaRelevo", 1) != 0;
    g_minimap_tilt = ini_int(L"MinimapaInclinado", 1) != 0;
    g_minimap_full = ini_int(L"MinimapaInteiro", 1) != 0;
    g_goliath_asphalt = ini_int(L"GoliasAsfalto", 1) != 0;
}

void save_settings() {
    ini_put(L"AbaCarros", g_cars);
    ini_put(L"Concessionaria", g_dealer);
    ini_put(L"DebugLog", g_debug);
    ini_put(L"Golias", g_goliath);
    ini_put(L"GoliasSemPilotos", g_goliath_solo);
    ini_put(L"MinimapaComMapa", g_minimap);
    ini_put(L"SemTrafego", g_no_traffic);
    // 1.25.1: quantidades de tráfego (1.24.0) e fumaça dos pneus removidas a pedido do usuário; apaga as chaves antigas
    for (const wchar_t* k : {L"TrafegoQtd", L"DrivatarsQtd", L"FumacaPneus"}) WritePrivateProfileStringW(L"Desbloqueio", k, nullptr, g_ini.c_str());
    ini_put(L"FantasmaAreas", areas::g_on);
    ini_put(L"ArvoresQuebraveis", trees::g_on);
    ini_put(L"MapaNitido", g_sharp_map);
    ini_put(L"MapaRelevo", g_relief_map);
    ini_put(L"MinimapaInclinado", g_minimap_tilt);
    ini_put(L"MinimapaInteiro", g_minimap_full);
    ini_put(L"GoliasAsfalto", g_goliath_asphalt);
    WritePrivateProfileStringW(L"Desbloqueio", L"MinimapaSemEsticar", nullptr, g_ini.c_str());   // 1.6.0: removida
    WritePrivateProfileStringW(L"Desbloqueio", L"Clima", nullptr, g_ini.c_str());   // 1.10.0: removida
    WritePrivateProfileStringW(L"Desbloqueio", L"TamanhoMinimapa", nullptr, g_ini.c_str());   // 1.9.0: removida
    WritePrivateProfileStringW(L"Desbloqueio", L"ViagemGratis", nullptr, g_ini.c_str());   // 0.7.0: removida
    WritePrivateProfileStringW(L"Desbloqueio", L"ViagemQualquerLugar", nullptr, g_ini.c_str());   // 0.6.0: removida
}

// Golias de Byron Bay: a vaga slot_17 (coleções 208/209, rota "Circuito Golias" = Tracks.id 1185) exige o festival de
// Byron Bay no nível 5. O platform troca o arquivo por uma cópia com nível 1, pela pasta mediaoverride do Extra Options;
// o arquivo original do jogo fica intacto e volta a valer com a opção desligada.
// 1.12.0: o mesmo arquivo ganha a slot_18 (Golias (Asfalto), coleções 92501/92502) quando essa opção está ligada. O
// ícone de uma vaga fica na largada da corrida de exibição dela (CampaignSlotPositionRefComponent ->
// template_race_exhibition, em templates_festival.xml), por isso a Golias (Asfalto) larga no asfalto. 1.13.0: o ícone parecia seguir o ponto 0 da .owt (era o mesmo da Golias); agora a .owt começa na largada, no pórtico FINISH_LINE_4005.
const char kByronPath[] = "EntityModel/Entities/Australia/byron_bay_campaign_slots.xml";
void apply_goliath() {
    const std::vector<uint8_t>* v = nullptr;
    if (g_goliath && g_goliath_asphalt) v = &g_dados.vagas.golias_asfalto;
    else if (g_goliath) v = &g_dados.vagas.golias;
    else if (g_goliath_asphalt) v = &g_dados.vagas.so_asfalto;
    if (v && !g_dados.vagas_ok) {
        g_api->clear_file(g_mod, kByronPath);
        say("Golias: não consegui montar as vagas de Byron Bay a partir do jogo (veja a linha \"gerador\" acima); fica como no jogo");
        return;
    }
    const unsigned char* data = v ? v->data() : nullptr;
    const size_t size = v ? v->size() : 0;
    if (!data) {
        g_api->clear_file(g_mod, kByronPath);
        say("Golias: vagas de Byron Bay de volta ao normal (nível 5); vale ao iniciar o jogo");
        return;
    }
    if (g_api->set_file(g_mod, kByronPath, data, size))
        say("Golias: vagas de Byron Bay prontas (Golias %s, Golias (Asfalto) %s); vale ao iniciar o jogo",
            g_goliath ? "desde o nível 1" : "no nível 5 como no jogo", g_goliath_asphalt ? "com ícone próprio, nível 1" : "desligada");
    else
        say("Golias: não consegui substituir %s (veja a linha do platform acima)", kByronPath);
}

// 1.11.0/1.12.0: Golias (Asfalto), uma corrida separada da Golias original, com ícone próprio em Byron Bay (slot_18).
// tools/golias_asfalto.pl monta, a partir da cópia do jogo do usuário:
//  - Route2501.owt: a linha da Golias (Route2500) com o trecho na areia da praia trocado pelo asfalto paralelo (a rota
//    4004 do jogo usa essa estrada) e uma curva de 71 m no T;
//  - Route2501.nav: a rede da IA igual à da Route2500 (a corrida não tem IA) e o bloco RVAN refeito: largada e chegada
//    no asfalto (a Golias larga na areia), grid de 16 atrás dela, os 86 checkpoints fora do trecho trocado e novos a
//    cada ~480 m no asfalto.
// No banco: Tracks 1257 (cópia da 1185, Route 2501, nomes novos em Tracks.str); exibição 92501 = corrida 925001 (cópia
// da 420); campeonato 92502 = 925002 (cópia da 424) + 925003..925006 (cópias das outras 4 corridas do campeonato 209).
// Não confirmado no jogo: se o jogo aceita rota nova servida pela mediaoverride e se o ícone novo aparece.
const char kAsphaltOwt[] = "openworld/australia/aitracks/Route2501.owt";
const char kAsphaltNav[] = "openworld/australia/aitracks/Route2501.nav";
constexpr uint64_t kTracksStr = 0xE384D5E9ull;   // hash da tabela Tracks.str (os nomes da Golias estão nela)
constexpr uint32_t kAsphaltKey[5] = {0x6A5F0001u, 0x6A5F0002u, 0x6A5F0003u, 0x6A5F0004u, 0x6A5F0005u};   // chaves livres em Tracks.str

std::string str_ref(uint32_t key) {
    char b[32];
    std::snprintf(b, sizeof b, "_&%llu", static_cast<unsigned long long>((kTracksStr << 32) | key));
    return b;
}

// 1.26.0: Australia_00.pvs e GameObjs.xml do grid são montados a partir do jogo (src/gerador/dados.h, antes
// tools/grid_asfalto.pl e a pasta fh3-mods\DevMenu\Grid2501). Originais e resultado conferidos pelo SHA-256.
bool apply_grid() {
    constexpr char pvs[] = "tracks/australia/ribbon_00/Australia_00.pvs";
    constexpr char xml[] = "tracks/australia/ribbon_00/GameObjs.xml";
    if (g_goliath_asphalt && ini_int(L"Grid2501",1) && g_api->api_version >= 9 &&
        g_api->playing_online && !g_api->playing_online()) {
        std::vector<uint8_t> a, b;
        std::string erro = "pasta media do jogo não encontrada";
        if (!g_media.empty() && gerador::montar_grid(g_media, b, a, erro)) {
            // Vagas para as peças visuais novas, conferidas antes de mudar (o arquivo em disco fica igual).
            const unsigned totals[2]={kPieces,kSlots}, grown[2]={kPieces+kNewPieces,kSlots+kNewPieces};
            if (std::memcmp(b.data()+16,totals,8)==0) std::memcpy(b.data()+16,grown,8);
            else say("Grid2501: cabecalho do PVS diferente, sem pecas visuais");
            if (g_api->set_file(g_mod,xml,a.data(),a.size()) && g_api->set_file(g_mod,pvs,b.data(),b.size())) {
                say("Grid2501: XML e PVS entregues, 6 registros extras, FINISH_LINE_2501");
                return true;
            }
            say("Grid2501: falha ao entregar arquivos");
        } else say("Grid2501: não consegui montar a partir do jogo: %s", erro.c_str());
    }
    g_api->clear_file(g_mod,pvs);
    g_api->clear_file(g_mod,xml);
    say("Grid2501: sem substituição de cenário");
    return false;
}

void apply_goliath_asphalt() {
    if (!g_goliath_asphalt) {
        g_api->clear_file(g_mod, kAsphaltOwt);
        g_api->clear_file(g_mod, kAsphaltNav);
        say("Golias (asfalto): desligada (vale ao iniciar o jogo)");
        return;
    }
    if (!g_dados.golias_ok) {
        g_api->clear_file(g_mod, kAsphaltOwt);
        g_api->clear_file(g_mod, kAsphaltNav);
        say("Golias (asfalto): não consegui montar a rota a partir do jogo (veja a linha \"gerador\" acima); corrida não criada");
        return;
    }
    const bool a = g_api->set_file(g_mod, kAsphaltOwt, g_dados.golias_owt.data(), g_dados.golias_owt.size());
    const bool b = g_api->set_file(g_mod, kAsphaltNav, g_dados.golias_nav.data(), g_dados.golias_nav.size());
    if (!a || !b) {
        g_api->clear_file(g_mod, kAsphaltOwt);
        g_api->clear_file(g_mod, kAsphaltNav);
        say("Golias (asfalto): não consegui entregar a rota ao jogo (veja a linha do platform acima); corrida não criada");
        return;
    }
    if (g_api->api_version >= 10 && g_api->add_string_key) {
        g_api->add_string_key(g_mod, "Tracks.str", kAsphaltKey[0], L"Golias (Asfalto)");
        g_api->add_string_key(g_mod, "Tracks.str", kAsphaltKey[1], L"Golias (Asfalto)");
        g_api->add_string_key(g_mod, "Tracks.str", kAsphaltKey[2], L"GOLIAS (ASFALTO)");
        g_api->add_string_key(g_mod, "Tracks.str", kAsphaltKey[3],
                              L"A Golias inteira no asfalto: a largada e a chegada ficam na estrada, e o trajeto não desce para a praia.");
        g_api->add_string_key(g_mod, "Tracks.str", kAsphaltKey[4], L"Campeonato Golias (Asfalto)");
    }
    const std::string k0 = str_ref(kAsphaltKey[0]);
    const std::string sql =
        "CREATE TEMP TABLE DM_GoliasAsfaltoT AS SELECT * FROM Tracks WHERE id = 1185;"
        "UPDATE DM_GoliasAsfaltoT SET id = 1257, Route = 2501, DisplayName = '" + k0 +
        "', ShortDisplayName = '" + str_ref(kAsphaltKey[1]) + "', ShortDisplayNameAllCaps = '" + str_ref(kAsphaltKey[2]) +
        "', Description = '" + str_ref(kAsphaltKey[3]) + "';"
        "INSERT OR REPLACE INTO Tracks SELECT * FROM DM_GoliasAsfaltoT;"
        "DROP TABLE DM_GoliasAsfaltoT;"
        "CREATE TEMP TABLE DM_GoliasAsfaltoC AS SELECT * FROM CareerRaces WHERE CareerRaceId IN (420, 424, 425, 426, 427, 428);"
        "UPDATE DM_GoliasAsfaltoC SET TrackId = 1257, NumberOfAIDrivers = 0, Name = '" + k0 + "' WHERE CareerRaceId IN (420, 424);"
        "UPDATE DM_GoliasAsfaltoC SET CareerRaceId = CASE CareerRaceId WHEN 420 THEN 925001 WHEN 424 THEN 925002 "
        "ELSE CareerRaceId + 924578 END;"
        "INSERT OR REPLACE INTO CareerRaces SELECT * FROM DM_GoliasAsfaltoC;"
        "DROP TABLE DM_GoliasAsfaltoC;"
        "CREATE TEMP TABLE DM_GoliasAsfaltoK AS SELECT * FROM CareerRaceCollections WHERE CareerRaceCollectionId IN (208, 209);"
        "UPDATE DM_GoliasAsfaltoK SET Name = CASE CareerRaceCollectionId WHEN 208 THEN '" + k0 + "' ELSE '" +
        str_ref(kAsphaltKey[4]) + "' END, CareerRaceCollectionId = CareerRaceCollectionId + 92293;"
        "INSERT OR REPLACE INTO CareerRaceCollections SELECT * FROM DM_GoliasAsfaltoK;"
        "DROP TABLE DM_GoliasAsfaltoK;"
        "INSERT OR REPLACE INTO CareerRacesInCollection (CareerRacesInCollectionId, CareerRaceCollectionId, CareerRaceId) VALUES "
        "(925101, 92501, 925001), (925102, 92502, 925002), (925103, 92502, 925003), (925104, 92502, 925004), "
        "(925105, 92502, 925005), (925106, 92502, 925006);"
        "CREATE TRIGGER IF NOT EXISTS DM_GoliasAsfaltoSemPilotos AFTER INSERT ON CareerRaces "
        "WHEN NEW.TrackId = 1257 AND NEW.NumberOfAIDrivers <> 0 "
        "BEGIN UPDATE CareerRaces SET NumberOfAIDrivers = 0 WHERE CareerRaceId = NEW.CareerRaceId; END;";
    g_api->add_sql(g_mod, sql.c_str());
    say("Golias (asfalto): rota Route2501 e .nav (largada no asfalto), pista 1257, exibição 92501 e campeonato 92502 prontos, "
        "sem pilotos da IA na Golias (Asfalto) (vale ao iniciar o jogo)");
}

// 0.5.0: minimapa com o mapa (o terreno desenhado do mapa grande, como um GPS), nos três mapas.
// 1.26.0: os perfis são montados a partir do jogo (g_dados, src/gerador/dados.h).
struct HudFile { const char* path; const std::vector<uint8_t>* data; };
const HudFile kHudFiles[] = {
    {"UI/MapProfiles/MapProfileHud.xml", &g_dados.hud_australia},
    {"UI/MapProfiles/MapProfileHudMountain.xml", &g_dados.hud_mountain},
    {"UI/MapProfiles/MapProfileHudOpusIsland.xml", &g_dados.hud_opus_island},
};
// 1.4.0: mapa nítido. Os tiles mais detalhados da Austrália (Map_Australia.zip, nível 3: 8x8 tiles BC7 de 1024 px,
// ~2,4 m por pixel) ficam esticados ~1,75x no minimapa. 1.6.0: ampliados para 2048 (Lanczos-3) e aguçados, no formato
// do jogo, em fh3-mods\DevMenu\MapaNitido\Map_Australia. O mod só os entrega ao jogo com set_file. O mapa grande usa os
// mesmos tiles e também fica mais nítido.
// 1.18.0: "Mapa com relevo": a partir dos tiles nítidos, os 64 do nível 3 e os 4 do nível 1 (mapa afastado) com luz e
// sombra do terreno, em fh3-mods\DevMenu\MapaRelevo\Map_Australia. Tem prioridade sobre o nítido.
// 1.25.0: Map_Australia_mip tem os mesmos tiles com mipmaps (o nível 0 é igual byte a byte e os níveis menores tiram a
// cintilação do minimapa). Sem essa pasta, o mod usa os tiles de um nível só.
// 1.26.0: todos esses tiles (e as imagens do minimapa inteiro) são gerados pelo próprio mod, a partir do jogo de quem
// instalou, em segundo plano (gen_worker, src/gerador/gerador.h); arquivos já prontos não são refeitos.
constexpr long long kTile1024 = 87 + 256LL * 256 * 16, kTile2048 = 87 + 512LL * 512 * 16;
constexpr long long kTile1024Mip = 1402967, kTile2048Mip = 5597271;
std::vector<uint8_t> read_map_tile_in(const wchar_t* folder, const wchar_t* sub, const char* name);
std::vector<uint8_t> read_map_tile(const wchar_t* folder, const char* name) {
    std::vector<uint8_t> d = read_map_tile_in(folder, L"Map_Australia_mip", name);
    return d.empty() ? read_map_tile_in(folder, L"Map_Australia", name) : d;
}
std::vector<uint8_t> read_map_tile_in(const wchar_t* folder, const wchar_t* sub, const char* name) {
    std::vector<uint8_t> data;
    const std::wstring path = std::wstring(g_api->azimuth_dir) + L"\\fh3-mods\\DevMenu\\" + folder + L"\\" + sub + L"\\" +
                              std::wstring(name, name + std::strlen(name));
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return data;
    LARGE_INTEGER sz{};
    DWORD got = 0;
    if (GetFileSizeEx(f, &sz) && (sz.QuadPart == kTile1024 || sz.QuadPart == kTile2048 || sz.QuadPart == kTile1024Mip || sz.QuadPart == kTile2048Mip)) {
        data.resize(size_t(sz.QuadPart));
        if (!ReadFile(f, data.data(), DWORD(data.size()), &got, nullptr) || got != data.size() ||
            std::memcmp(data.data(), "burG", 4) != 0)
            data.clear();
    }
    CloseHandle(f);
    return data;
}
// 1.26.0: um conjunto só é usado inteiro (relevo: 4 + 64 tiles; nítido: 64). Enquanto o mod ainda está gerando, usar o
// que já existe deixaria o mapa remendado (pedaços com relevo e pedaços do jogo).
bool map_set_complete(const wchar_t* folder, bool with_level1) {
    const std::wstring base = std::wstring(g_api->azimuth_dir) + L"\\fh3-mods\\DevMenu\\" + folder;
    for (int level : {1, 3}) {
        if (level == 1 && !with_level1) continue;
        const int side = level == 1 ? 2 : 8;
        for (int a = 0; a < side; ++a)
            for (int b = 0; b < side; ++b) {
                const std::wstring nm = gerador::larga(gerador::nome_tile(level, a, b));
                if (!gerador::arquivo_pronto(base + L"\\Map_Australia_mip\\" + nm, level == 1 ? kTile1024Mip : kTile2048Mip) &&
                    !gerador::arquivo_pronto(base + L"\\Map_Australia\\" + nm, level == 1 ? kTile1024 : kTile2048)) return false;
            }
    }
    return true;
}
void apply_map_tiles() {
    bool sharp = g_sharp_map, relief = g_relief_map;
    if (relief && !map_set_complete(L"MapaRelevo", true)) {
        relief = false;
        say("mapa com relevo: os tiles ainda não estão todos prontos (são gerados em segundo plano); nesta sessão fica %s",
            sharp ? "o mapa nítido, se estiver pronto" : "o mapa do jogo");
    }
    if (sharp && !map_set_complete(L"MapaNitido", false)) {
        sharp = false;
        say("mapa nítido: os tiles ainda não estão todos prontos (são gerados em segundo plano); nesta sessão fica o mapa do jogo");
    }
    int relief_ok = 0, sharp_ok = 0, fail = 0, mips = 0;
    for (int level : {1, 3}) {
        const int side = level == 1 ? 2 : 8;
        for (int a = 0; a < side; ++a)
            for (int b = 0; b < side; ++b) {
                char name[32], media[96];
                std::snprintf(name, sizeof name, "%d-%d-%d.swatchbin", level, a, b);
                std::snprintf(media, sizeof media, "ui/textures/data_bound/Map_Australia/%s", name);
                std::vector<uint8_t> data;
                bool from_relief = false;
                if (relief) { data = read_map_tile(L"MapaRelevo", name); from_relief = !data.empty(); }
                if (data.empty() && sharp && level == 3) data = read_map_tile(L"MapaNitido", name);
                if (data.empty()) {
                    g_api->clear_file(g_mod, media);   // fica o tile do jogo
                    if (relief || (sharp && level == 3)) ++fail;
                    continue;
                }
                if (data.size() == size_t(kTile1024Mip) || data.size() == size_t(kTile2048Mip)) ++mips;
                if (!g_api->set_file(g_mod, media, data.data(), data.size())) ++fail;
                else if (from_relief) ++relief_ok;
                else ++sharp_ok;
            }
    }
    if (!sharp && !relief) say("mapa da Austrália: sem nítido e sem relevo nesta sessão, o jogo usa os tiles originais (vale ao iniciar o jogo)");
    else say("mapa da Austrália: %d tiles com relevo, %d só nítidos, %d com mipmaps (sem cintilação), %d falharam (vale ao iniciar o jogo)",
             relief_ok, sharp_ok, mips, fail);
}


// 1.5.0 subia a câmera do minimapa (Controls/HUDAnnaControl.xaml) para 920-1530 m; ficou longe demais. Na 1.6.0 a câmera
// volta a ser a do jogo (300-500 m) e quem tira o esticado são os tiles 2048 do mapa nítido. Limpa a troca antiga.
constexpr const char* kAnnaPath = "UI/Controls/HUDAnnaControl.xaml";
// 1.18.0: inclinação do minimapa. Só MinElevation/MaxElevation mudam (60 -> 55 graus); vale ao iniciar o jogo.
// 1.20.0: "Minimapa inteiro": círculo completo com o esfumado do jogo a 10 px do aro (era 12) e o botão ANNA ao lado do
// mapa. Troca o layout e cinco imagens, tudo ou nada. 1.26.0: layout montado a partir do jogo (g_dados.anna) e imagens
// geradas pelo mod em fh3-mods\DevMenu\MinimapaInteiro (gen_worker).
bool deliver_full_minimap(bool want) {
    static const char* const kImages[] = {"Minimap_OpacityMask", "Minimap_OpacityMask_WithDestination", "Minimap_OpacityMask_MapOnly",
                                          "Minimap_OpacityMask_MapOnly_WithDestination", "ANNA_Glow_On"};
    constexpr DWORD kSize = 102487;   // BC7 320x320, igual às do jogo
    size_t ok = 0;
    if (want)
        for (const char* m : kImages) {
            const std::string media = std::string("ui/textures/Anthem/HUD/") + m + ".swatchbin";
            const std::wstring path = std::wstring(g_api->azimuth_dir) + L"\\fh3-mods\\DevMenu\\MinimapaInteiro\\" + std::wstring(m, m + std::strlen(m)) + L".swatchbin";
            std::vector<uint8_t> d(kSize + 1);
            DWORD got = 0;
            HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (f != INVALID_HANDLE_VALUE) { if (!ReadFile(f, d.data(), kSize + 1, &got, nullptr)) got = 0; CloseHandle(f); }
            if (got == kSize && std::memcmp(d.data(), "burG", 4) == 0 && g_api->set_file(g_mod, media.c_str(), d.data(), got)) ++ok;
        }
    if (ok == std::size(kImages)) return true;
    for (const char* m : kImages) g_api->clear_file(g_mod, (std::string("ui/textures/Anthem/HUD/") + m + ".swatchbin").c_str());
    if (want) say("minimapa inteiro: só %d de 5 imagens prontas; fica o minimapa do jogo (as que faltam são geradas em segundo plano e valem na próxima vez que o jogo abrir)", int(ok));
    return false;
}
void apply_minimap_layout() {
    if (!g_dados.anna_ok && (g_minimap_full || g_minimap_tilt))
        say("minimapa: não consegui montar o layout a partir do jogo (veja a linha \"gerador\" acima); fica o do jogo");
    const bool full = deliver_full_minimap(g_minimap_full && g_dados.anna_ok), tilt = g_minimap_tilt && g_dados.anna_ok;
    if (!full && !tilt) { g_api->clear_file(g_mod, kAnnaPath); say("minimapa: layout e inclinação do jogo (60 graus)"); return; }
    const std::vector<uint8_t>& x = !full ? g_dados.anna.inclinado : tilt ? g_dados.anna.inteiro_incl : g_dados.anna.inteiro60;
    if (g_api->set_file(g_mod, kAnnaPath, x.data(), x.size()))
        say("minimapa: %s, inclinação de %d graus (vale ao iniciar o jogo)", full ? "inteiro com ANNA à direita" : "layout do jogo", tilt ? 55 : 60);
    else say("minimapa: não consegui mudar o layout (veja a linha do platform acima)");
}

// 1.7.0-1.8.0 tinham a opção "Tamanho do minimapa" (escala no HUDAnnaControl.xaml); removida na 1.9.0 a pedido do
// usuário. O mod devolve o HUD original do jogo (clear_file no início).

void apply_minimap() {
    int ok = 0;
    if (g_minimap && !g_dados.perfis_ok) say("minimapa com o mapa: não consegui montar os perfis a partir do jogo (veja a linha \"gerador\" acima)");
    for (const HudFile& f : kHudFiles) {
        if (!g_minimap || !g_dados.perfis_ok) { g_api->clear_file(g_mod, f.path); continue; }
        if (g_api->set_file(g_mod, f.path, f.data->data(), f.data->size())) ++ok;
        else say("minimapa: não consegui substituir %s (veja a linha do platform acima)", f.path);
    }
    if (g_minimap) say("minimapa com o mapa: %d de 3 perfis prontos (vale ao iniciar o jogo)", ok);
    else say("minimapa: de volta ao normal (vale ao iniciar o jogo)");
}

// 1.26.0: imagens que faltam em fh3-mods\DevMenu (Minimapa inteiro, Mapa nítido, Mapa com relevo), geradas a partir do
// jogo em segundo plano, com prioridade baixa e poucas threads, para não pesar no jogo. Só a primeira vez demora (dezenas
// de minutos com 3 threads); depois tudo já está pronto e nada é refeito. O que ficar pronto vale na próxima vez que o
// jogo abrir (o jogo lê esses arquivos ao carregar o mapa e o HUD). Sai cedo se o mod for descarregado.
DWORD WINAPI gen_worker(LPVOID) {
    gerador::Pedido p;
    p.minimapa_inteiro = g_minimap_full;
    p.nitido = g_sharp_map;
    p.relevo = g_relief_map;
    p.threads = std::clamp(std::thread::hardware_concurrency() / 4, 1u, 4u);
    p.fundo = true;
    p.parar = &g_gen_stop;
    const std::wstring dir = std::wstring(g_api->azimuth_dir) + L"\\fh3-mods\\DevMenu";
    const DWORD t0 = GetTickCount();
    const gerador::Resultado r = gerador::gerar_imagens(g_media, dir, p, [](const std::string& s) { say("gerador: %s", s.c_str()); });
    const unsigned seg = unsigned((GetTickCount() - t0) / 1000);
    if (r.parado) say("gerador: interrompido (o jogo descarregou o mod); %d arquivos gerados, o resto continua da próxima vez", r.gerados);
    else if (r.gerados) say("gerador: %d arquivos gerados a partir do jogo em %u s (%d falhas); valem a partir da próxima vez que o jogo abrir", r.gerados, seg, r.falhas);
    else if (r.falhas) say("gerador: %d falhas ao gerar as imagens (veja as linhas acima)", r.falhas);
    else say("gerador: imagens do mapa e do minimapa já prontas (%d arquivos)", r.prontos);
    return 0;
}

void on_change(void*, const char* key, int value) {
    const bool v = value != 0;
    if (std::strcmp(key, "AbaCarros") == 0) g_cars = v;
    else if (std::strcmp(key, "Concessionaria") == 0) g_dealer = v;
    else if (std::strcmp(key, "DebugLog") == 0) { g_debug = v; if (v) arqdiag::install(); }   // 1.25.2: vale também ligado no menu
    else if (std::strcmp(key, "Golias") == 0) { g_goliath = v; save_settings(); apply_goliath(); return; }
    else if (std::strcmp(key, "GoliasSemPilotos") == 0) { g_goliath_solo = v; save_settings(); say("Golias sem pilotos = %s (vale na hora, a partir da próxima corrida carregada)", v ? "ligado" : "desligado"); return; }
    else if (std::strcmp(key, "MinimapaComMapa") == 0) { g_minimap = v; save_settings(); apply_minimap(); return; }
    else if (std::strcmp(key, "Trafego") == 0) { g_no_traffic = !v; save_settings(); apply_traffic_live(); return; }
    else if (std::strcmp(key, "FantasmaAreas") == 0) {
        areas::g_on = v;
        save_settings();
        say("modo fantasma nas áreas = %s (vale na hora)", v ? "ativado" : "desativado");
        return;
    }
    else if (std::strcmp(key, "ArvoresQuebraveis") == 0) {
        trees::g_on = v;   // desligar põe de volta as árvores caídas na próxima atualização dos carros
        save_settings();
        say("árvores quebráveis = %s (vale na hora)", v ? "ativado" : "desativado");
        return;
    }
    else if (std::strcmp(key, "MapaNitido") == 0) { g_sharp_map = v; save_settings(); apply_map_tiles(); return; }
    else if (std::strcmp(key, "MapaRelevo") == 0) { g_relief_map = v; save_settings(); apply_map_tiles(); return; }
    else if (std::strcmp(key, "MinimapaInclinado") == 0) { g_minimap_tilt = v; save_settings(); apply_minimap_layout(); return; }
    else if (std::strcmp(key, "MinimapaInteiro") == 0) { g_minimap_full = v; save_settings(); apply_minimap_layout(); return; }
    else if (std::strcmp(key, "GoliasAsfalto") == 0) {
        g_goliath_asphalt = v;
        save_settings();
        apply_goliath_asphalt();   // 1.11.1: religar devolve os arquivos da rota (a 1.11.0 só os apagava)
        apply_goliath();           // 1.12.0: a vaga (ícone) da Golias (Asfalto) fica no mesmo arquivo da Golias
        return;
    }
    save_settings();
    say("%s = %s (vale da próxima vez que o menu abrir)", key, v ? "ligado" : "desligado");
}

void add_row(const char* key, const char* label, const char* desc, bool value, int restart = 0) {
    menu_section_row(label);
    FH3Setting s{};
    s.needs_restart = restart;
    s.size        = sizeof s;
    s.key         = key;
    s.label       = label;
    s.description = desc;
    s.value       = value ? 1 : 0;
    s.on_change   = on_change;
    texto_menu::add_setting(g_api, g_mod, s);
}


}  // namespace

FH3MOD_EXPORT int fh3mod_init(const FH3ModApi* api) {
    if (api->api_version < 3) return 1;   // hook_function, wait_for_code
    g_api = api;

    FH3ModInfo info{};
    info.size             = sizeof info;
    info.name             = "Dev Menu";
    info.version          = DM_VERSION;
    info.platform_version = FH3MOD_PLATFORM_VERSION;
    info.check_updates    = 0;
    info.description      = "Libera a aba Carros do menu de pausa, a aba Concessionária da garagem e a corrida Golias de Byron Bay. Também tira os Drivatars da Golias, cria a corrida Golias (Asfalto), mostra o mapa no minimapa, pode remover todo o tráfego e controla o clima e o horário. Nenhum arquivo original do jogo é modificado.";
    info.offline_only     = 1;
    g_mod = texto_menu::register_mod(api, info);
    if (!g_mod) return 0;

    g_ini = api->azimuth_dir;
    g_ini += L"\\fh3-mods\\DesbloqueioMenus.ini";
    load_settings();
    save_settings();
    if (g_debug) arqdiag::install();   // 1.25.0: antes de qualquer arquivo, para ver também os lidos ao iniciar
    wx_load();
    fx_load_original();   // limites da chuva do clima, na memória (fx_arquivo.h)
    // 1.26.0: monta, a partir do jogo, o que os apply_* entregam (menos de 1 s; nada vai junto do mod)
    g_media = gerador::pasta_media_do_jogo(g_api ? g_api->game_dir : nullptr);   // 1.26.1: pasta do jogo da plataforma
    if (g_media.empty()) say("gerador: não achei a pasta media do jogo; Golias, minimapa e mapa ficam como no jogo");
    else {
        const DWORD t0 = GetTickCount();
        gerador::montar_dados(g_media, g_dados, [](const std::string& s) { say("gerador: %s", s.c_str()); });
        say("gerador: dados montados a partir do jogo em %lu ms (vagas %s, perfis %s, HUD %s, Golias (Asfalto) %s)", GetTickCount() - t0,
            g_dados.vagas_ok ? "ok" : "FALHOU", g_dados.perfis_ok ? "ok" : "FALHOU", g_dados.anna_ok ? "ok" : "FALHOU", g_dados.golias_ok ? "ok" : "FALHOU");
    }
    apply_goliath();
    apply_minimap();
    g_api->clear_file(g_mod, kDensitiesPath);   // 1.1.0 trocava o arquivo; agora o jogo lê o original e o mod zera na memória
    apply_map_tiles();
    apply_minimap_layout();

    // 0.8.0: Golias sem os drivatars. As duas corridas da Golias (CareerRaces 420 e 424, coleções 208/209, Tracks.id 1185)
    // têm NumberOfAIDrivers = 11; com 0 você corre sozinho. O banco é lido ao iniciar o jogo.
    // 1.25.0: com hook_instruction (API 7) quem tira os pilotos é só o hook (ai_store_hook), na hora; o banco fica o do
    // jogo, para que desligar a opção também valha sem reiniciar. Sem a API 7, o banco como antes.
    if (g_goliath_solo && api->api_version < 7) {
        g_api->add_sql(g_mod, "UPDATE CareerRaces SET NumberOfAIDrivers = 0 WHERE CareerRaceId IN (420, 424) AND TrackId = 1185;");
        // 0.9.0: eventos criados pelo jogador (blueprint, "evento de <gamertag>") entram em CareerRaces na hora, com o
        // INSERT INTO ... SELECT Id AS CareerRaceId, storedName AS Name, ..., numOfAIDrivers AS NumberOfAIDrivers (exe).
        // O gatilho zera os pilotos de qualquer corrida inserida na pista da Golias.
        g_api->add_sql(g_mod,
            "CREATE TRIGGER IF NOT EXISTS DM_GoliasSemPilotos AFTER INSERT ON CareerRaces "
            "WHEN NEW.TrackId = 1185 AND NEW.NumberOfAIDrivers <> 0 "
            "BEGIN UPDATE CareerRaces SET NumberOfAIDrivers = 0 WHERE CareerRaceId = NEW.CareerRaceId; END;");
        say("Golias: sem pilotos da IA (vale ao iniciar o jogo)");
    }
    apply_goliath_asphalt();
    g_grid_ready = apply_grid();


    menu_section("SecaoMenus", "Carros e Concessionária",
                 "Abre e fecha as opções que liberam a aba Carros e a Concessionária. Fechar só esconde as opções.");
    add_row("AbaCarros", "Liberar a aba Carros",
            "Mantém liberada a aba Carros do menu de pausa no mundo aberto.", g_cars);
    add_row("Concessionaria", "Liberar a Concessionária",
            "Mantém liberada a aba Concessionária da garagem.", g_dealer);
    menu_section("SecaoGolias", "Golias",
                 "Abre e fecha as opções da corrida Golias. Fechar só esconde as opções.");
    add_row("Golias", "Liberar a Golias",
            "Mostra no mapa a corrida Golias (Circuito Golias), de Byron Bay, sem precisar levar o festival de lá ao nível 5. Vale a partir da próxima vez que o jogo for iniciado.", g_goliath, 1);
    add_row("GoliasSemPilotos", "Golias sem Drivatars",
            "Tira os Drivatars (pilotos da IA) da corrida Golias oficial e dos eventos criados por jogadores nessa pista: você corre sozinho. Vale na hora, a partir da próxima corrida que você começar.", g_goliath_solo);
    add_row("GoliasAsfalto", "Golias (Asfalto)",
            "Cria uma corrida separada, com ícone próprio em Byron Bay. É a Golias inteira no asfalto: a largada e a chegada ficam na estrada, e o trajeto não desce para a praia. Tem exibição e campeonato, sem Drivatars. A Golias original não muda. Vale a partir da próxima vez que o jogo for iniciado.", g_goliath_asphalt, 1);
    menu_section("SecaoMapa", "Mapa e Minimapa",
                 "Abre e fecha as opções do mapa e do minimapa. Fechar só esconde as opções.");
    add_row("MinimapaComMapa", "Mapa no minimapa",
            "Mostra no minimapa o desenho do mapa grande (praias, florestas e cidades) por baixo das estradas e dos ícones, como em um GPS. Vale a partir da próxima vez que o jogo for iniciado.", g_minimap, 1);
    add_row("MapaNitido", "Mapa nítido",
            "Usa imagens do mapa da Austrália com o dobro da resolução, no minimapa e no mapa grande, para que ele não fique borrado. Gasta um pouco mais de memória de vídeo. Vale a partir da próxima vez que o jogo for iniciado.", g_sharp_map, 1);
    add_row("MapaRelevo", "Mapa com relevo",
            "Desenha luz e sombra nos morros e vales do mapa da Austrália, no minimapa e no mapa grande. Já inclui as imagens do Mapa nítido. Vale a partir da próxima vez que o jogo for iniciado.", g_relief_map, 1);
    add_row("MinimapaInclinado", "Minimapa mais inclinado",
            "Inclina um pouco a câmera do minimapa, para mostrar mais do caminho à frente. Desligado, usa a inclinação original do jogo. Vale a partir da próxima vez que o jogo for iniciado.", g_minimap_tilt, 1);
    add_row("MinimapaInteiro", "Minimapa inteiro",
            "Mostra o círculo completo do minimapa e coloca o botão da ANNA ao lado, no canto inferior direito. Desligado, usa o formato original do jogo. Vale a partir da próxima vez que o jogo for iniciado.", g_minimap_full, 1);
    menu_section_end();
    wx_add_rows();   // seção Clima e Horário
    // a linha diz se há tráfego; a opção guardada (SemTrafego) é o contrário
    add_row("Trafego", "Tráfego",
            "Ativado, o mundo aberto tem os carros de tráfego e os Drivatars que circulam pelas estradas. Desativado, as estradas ficam vazias. Vale na hora.", !g_no_traffic);
    add_row("FantasmaAreas", "Modo fantasma",
            "Ativado, o seu carro fica no modo fantasma dentro das áreas de drift e de velocidade: translúcido e sem bater nos carros de tráfego e nos Drivatars. Voltar no tempo ou usar a viagem rápida dentro da área não desliga o modo fantasma. Vale na hora.", areas::g_on);
    add_row("ArvoresQuebraveis", "Árvores quebráveis",
            "Ativado, os carros derrubam as árvores em que baterem a mais de 18 km/h, perdendo só 3% da velocidade. A árvore se parte em três pedaços, que caem, ficam no chão e podem ser empurrados. Elas voltam quando você se afasta. Desativado, as árvores grandes param o carro, como no jogo original. Vale na hora.", trees::g_on);
    add_row("DebugLog", "Registro de diagnóstico",
            "Grava no arquivo platform.log o que o mod faz, para ajudar a encontrar problemas.", g_debug);

    say("Dev Menu %s carregado", DM_VERSION);
    g_stop   = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_thread = CreateThread(nullptr, 0, install, nullptr, 0, nullptr);
    g_wx_thread = CreateThread(nullptr, 0, wx_worker, nullptr, 0, nullptr);
    if (!g_media.empty() && (g_minimap_full || g_sharp_map || g_relief_map))
        g_gen_thread = CreateThread(nullptr, 0, gen_worker, nullptr, 0, nullptr);
    return 0;
}

FH3MOD_EXPORT void fh3mod_shutdown(void) {
    if (g_stop) SetEvent(g_stop);
    g_gen_stop = true;
    if (g_gen_thread) {
        // a codificação confere o pedido a cada linha de blocos: sai em menos de 1 s
        WaitForSingleObject(g_gen_thread, 15000);
        CloseHandle(g_gen_thread);
        g_gen_thread = nullptr;
    }
    if (g_wx_thread) {
        WaitForSingleObject(g_wx_thread, 3000);
        CloseHandle(g_wx_thread);
        g_wx_thread = nullptr;
    }
    if (g_thread) {
        WaitForSingleObject(g_thread, 5000);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    if (g_stop) { CloseHandle(g_stop); g_stop = nullptr; }
}
