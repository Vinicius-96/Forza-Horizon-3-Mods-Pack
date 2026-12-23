// 1.23.0: dentro das áreas de drift e de velocidade o carro do jogador não bate em tráfego nem em Drivatars.
//
// Tudo é do próprio jogo (cópia do exe de 5 jun 2018, base 0x140000000):
//   - cada carro tem um "colidível" em carro+0x7280 com uma pilha de predefinições de collidablepresets.xml.
//     game+0x18A90D0 (colidível, std::string*) põe uma; game+0x1887C10 (idem) tira. O corpo físico guarda o estado, e o
//     teste de contato entre dois corpos (game+0x1D37F20 e cópias) pula o par se um deles está com colisão desligada.
//   - ao tirar, game+0x18B94C0 vê se há carro encostado (carros e tráfego) e só devolve a colisão quando ficar livre.
//   - "tag_ghosting": o modo fantasma do jogo (Rei do Playground): colisão desligada e carro com metade da transparência.
//   - início: DriftZoneActivated (game+0x67C760, componente, evento) e SpeedZoneActivated (game+0x947990). O carro fica no
//     componente: +0x818 (drift) e +0x5D0 (velocidade), entidade -> game+0x2FD4E0 -> +0xC8.
//   - fim: game+0x66D4C0 e game+0x93A4E0 limpam o componente (completar, sair, viajar, entrar em corrida, voltar no tempo).
//   - viagem rápida (FastTravelInitiated): 0x67DFA0 e 0x945A60. Fim da volta no tempo (FinalizeMulligan): 0x67E220 e
//     0x945CC0; o jogo restaura antes disso o "área ativa" (+0x829 e +0x5E1), sem repetir o evento de início.
//   - corrida (RaceEncounterBegin e ActivationPointEntered): 0x67F5B0 e 0x945210.
//   - game+0x18B8D67: chamada de 0x18B94C0 (colidível) na atualização do carro (0x18B8D20), onde a predefinição é posta e
//     tirada. O começo de 0x18B8D20 já é usado pelo Sistema Nitro e não aceita um segundo hook.
//
// Estados: fora; dentro; presa. "Presa" vem da volta no tempo ou da viagem rápida: a colisão continua desligada enquanto o
// carro estiver a até kNear metros do trajeto feito na área, e volta quando ele estiver longe dali.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>
#include <windows.h>

namespace areas {

constexpr uint32_t kSetPreset = 0x18A90D0, kRemovePreset = 0x1887C10, kEntityCar = 0x2FD4E0, kCarUpdateCall = 0x18B8D67, kCollidableUpdate = 0x18B94C0;
constexpr uint32_t kStart[2] = {0x67C760, 0x947990}, kEnd[2] = {0x66D4C0, 0x93A4E0}, kTravel[2] = {0x67DFA0, 0x945A60};
constexpr uint32_t kRewind[2] = {0x67E220, 0x945CC0}, kRace[2] = {0x67F5B0, 0x945210};
constexpr uint32_t kCarOffset[2] = {0x818, 0x5D0}, kActiveOffset[2] = {0x829, 0x5E1};
constexpr uint32_t kCollidable = 0x7280, kEntityToCar = 0xC8, kCarBody = 0x71E8;
constexpr int kBodyPos = 0x30 - 0x4B0;   // o jogo lê a posição do corpo assim em game+0x1D745C0
constexpr float kStep = 15.0f, kNear = 60.0f, kJump = 200.0f;

struct Check { uint32_t rva; uint8_t b[12]; };
constexpr Check kChecks[] = {
    {0x67C760, {0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41}},
    {0x947990, {0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x53, 0x56, 0x57, 0x41, 0x56, 0x41}},
    {0x66D4C0, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0xC7, 0x44, 0x24, 0x20, 0xFE}},
    {0x93A4E0, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0xC7, 0x44, 0x24, 0x20, 0xFE}},
    {0x67DFA0, {0x80, 0xB9, 0x29, 0x08, 0x00, 0x00, 0x00, 0x74, 0x07, 0xB2, 0x01, 0xE9}},
    {0x945A60, {0x80, 0xB9, 0xE1, 0x05, 0x00, 0x00, 0x00, 0x74, 0x07, 0xB2, 0x01, 0xE9}},
    {0x67E220, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0xB6, 0x81, 0x2A, 0x08, 0x00}},
    {0x945CC0, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0xB6, 0x81, 0xE2, 0x05, 0x00}},
    {0x67F5B0, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x80, 0xB9, 0x29, 0x08, 0x00, 0x00}},
    {0x945210, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x80, 0xB9, 0xE1, 0x05, 0x00, 0x00}},
    {0x18B8D67, {0xE8, 0x54, 0x07, 0x00, 0x00, 0x48, 0x8B, 0x07, 0x48, 0x8B, 0xCF, 0xFF}},
    {0x18A90D0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x4C, 0x8B, 0xC2, 0x48, 0x8B, 0xD9}},
    {0x1887C10, {0x48, 0x8B, 0xC4, 0x53, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x4C, 0x8B}},
    {0x2FD4E0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x81, 0xC1, 0x98, 0x00, 0x00}},
};

struct GameString { char text[16]; uint64_t size, capacity; };   // std::string do MSVC; 15 letras cabem sem alocar
struct Shared { char* p; void* rc; };
struct Pos { float x, y, z; };
enum State { kOutside, kInside, kHeld };

char* g_base = nullptr;
std::atomic<bool> g_on{true};
std::atomic<int> g_state{kOutside};
std::atomic<char*> g_car{nullptr};       // carro que entrou na área
std::atomic<bool> g_new_trail{false};
// 1.25.2: carro que ficou com o modo fantasma quando outro entrou na área (g_car trocou). Só é solto na atualização
// dele mesmo (prova de que ainda existe); se o jogo já o liberou, não há o que soltar.
std::atomic<char*> g_stale{nullptr};
// só a atualização do carro g_car usa o que vem abaixo
char* g_applied = nullptr;               // carro em que este mod pôs a predefinição
Pos g_trail[1024], g_last{};
int g_trail_n = 0;
thread_local bool t_hold = false;        // o fim que vier agora é de volta no tempo ou viagem rápida

using Fn2 = void (*)(void*, void*);
using CarFn = void (*)(char*);
Fn2 g_start[2]{}, g_end[2]{}, g_travel[2]{}, g_rewind[2]{}, g_race[2]{};
using UpdateFn = void (*)(char*, float);   // a duração do quadro ainda está em xmm1 nessa chamada (game+0x18B8D59)
UpdateFn g_collidable_update = nullptr;
UpdateFn g_car_tick = nullptr;             // 1.27.0: chamada na atualização de cada carro (árvores quebráveis)
void (*g_report)(int event) = nullptr;   // 0 desligou, 1 devolveu, 2 o jogo não aceitou, 3 presa, 4 entrou, 5 sem carro

bool code_ok(const char* base, uint32_t* bad) {
    for (const Check& c : kChecks)
        if (std::memcmp(base + c.rva, c.b, sizeof c.b) != 0) { *bad = c.rva; return false; }
    return true;
}

void release(void* rc) {   // solta a referência que kEntityCar entregou
    if (!rc) return;
    void** const vt = *static_cast<void***>(rc);
    volatile LONG* const n = reinterpret_cast<volatile LONG*>(static_cast<char*>(rc) + 8);
    if (InterlockedDecrement(&n[0]) == 0) {
        reinterpret_cast<void (*)(void*)>(vt[0])(rc);
        if (InterlockedDecrement(&n[1]) == 0) reinterpret_cast<void (*)(void*)>(vt[1])(rc);
    }
}

char* component_car(void* component, int area) {
    __try {
        char* const entity = *reinterpret_cast<char**>(static_cast<char*>(component) + kCarOffset[area]);
        if (!entity) return nullptr;
        Shared s{};
        reinterpret_cast<void* (*)(void*, Shared*)>(g_base + kEntityCar)(entity, &s);
        char* const car = s.p ? *reinterpret_cast<char**>(s.p + kEntityToCar) : nullptr;
        release(s.rc);
        return car;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; }
}

bool active(void* component, int area) { return static_cast<char*>(component)[kActiveOffset[area]] != 0; }

bool preset(char* car, bool add) {
    __try {
        GameString name{};
        std::memcpy(name.text, "tag_ghosting", 13);
        name.size = 12;
        name.capacity = 15;
        return reinterpret_cast<uint8_t (*)(void*, GameString*)>(g_base + (add ? kSetPreset : kRemovePreset))(car + kCollidable, &name) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

bool car_pos(char* car, Pos* out) {
    __try {
        char* const body = *reinterpret_cast<char**>(car + kCarBody);
        if (!body) return false;
        std::memcpy(out, body + kBodyPos, sizeof *out);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

float dist2(const Pos& a, const Pos& b) {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y + z * z;
}

bool near_trail(const Pos& p) {
    for (int i = 0; i < g_trail_n; ++i)
        if (dist2(p, g_trail[i]) <= kNear * kNear) return true;
    return false;
}

// Uma vez por atualização do carro que entrou na área.
void tick(char* car) {
    Pos p{};
    if (!car_pos(car, &p)) return;
    if (g_new_trail.exchange(false)) { g_trail_n = 0; g_last = p; }
    int st = g_state;
    if (st == kInside) {
        // salto sem aviso (carregamento): vale a regra de "presa", para nunca ficar desligada longe da área
        if (g_trail_n && dist2(p, g_last) > kJump * kJump) { g_state.compare_exchange_strong(st, kHeld); st = g_state; }
        else if (g_trail_n < 1024 && (g_trail_n == 0 || dist2(p, g_trail[g_trail_n - 1]) >= kStep * kStep)) g_trail[g_trail_n++] = p;
    }
    g_last = p;
    if (st == kHeld && !near_trail(p)) { g_state.compare_exchange_strong(st, kOutside); st = g_state; }
    const bool want = g_on && st != kOutside;
    if (g_applied && g_applied != car) {   // o modo fantasma ficou em outro carro: ele mesmo solta (collidable_update_detour)
        g_stale = g_applied;
        g_applied = nullptr;
    }
    if (want && g_applied != car) {
        const bool ok = preset(car, true);
        g_applied = car;   // mesmo se falhar: uma tentativa por entrada
        if (g_report) g_report(ok ? 0 : 2);
    } else if (!want && g_applied == car) {
        g_applied = nullptr;
        const bool ok = preset(car, false);
        if (g_report) g_report(ok ? 1 : 2);
    }
}

void enter(void* component, int area, bool new_trail) {
    char* const car = component_car(component, area);
    if (!car) { if (g_report) g_report(5); return; }
    if (g_car.exchange(car) != car) new_trail = true;
    if (new_trail) g_new_trail = true;
    if (g_state.exchange(kInside) == kOutside && g_report) g_report(4);
}

void hold() {
    int st = kInside;
    if (g_state.compare_exchange_strong(st, kHeld) && g_report) g_report(3);
}

void collidable_update_detour(char* collidable, float dt) {
    g_collidable_update(collidable, dt);
    char* const car = collidable - kCollidable;
    if (const UpdateFn f = g_car_tick) f(car, dt);
    if (car == g_car.load(std::memory_order_relaxed)) tick(car);
    else if (char* stale = car; g_stale.load(std::memory_order_relaxed) == car && g_stale.compare_exchange_strong(stale, nullptr)) {
        const bool ok = preset(car, false);
        if (g_report) g_report(ok ? 1 : 2);
    }
}
template <int A> void start_detour(void* component, void* event) {
    g_start[A](component, event);   // guarda o carro no componente
    enter(component, A, true);
}
template <int A> void end_detour(void* component, void* arg) {
    if (active(component, A)) {
        if (t_hold) hold();
        else g_state = kOutside;
    }
    g_end[A](component, arg);
}
template <int A> void travel_detour(void* component, void* arg) {
    t_hold = true;
    g_travel[A](component, arg);
    t_hold = false;
}
template <int A> void rewind_detour(void* component, void* arg) {
    t_hold = true;
    g_rewind[A](component, arg);
    t_hold = false;
    if (active(component, A)) enter(component, A, false);   // voltou para dentro da área, até depois de ter saído dela
}
template <int A> void race_detour(void* component, void* arg) {
    g_race[A](component, arg);
    int st = kHeld;
    g_state.compare_exchange_strong(st, kOutside);   // corrida: colisão normal
}

}  // namespace areas
