// 1.27.0: árvores quebráveis. O carro derruba qualquer árvore em que bater com alguma velocidade.
//
// No jogo, o tronco das árvores comuns faz parte da malha de colisão do chão (superfícies TREE_*, 85 a 90) e o desenho
// vem de listas de cenário repetido, sem ligação entre os dois. Este arquivo faz a ligação pela posição (nos dados do
// mapa, 99,8% dos triângulos de tronco ficam a menos de 2,5 m do pé de uma árvore desenhada).
//
// Tudo é do próprio jogo (cópia do exe de 5 jun 2018, base 0x140000000):
//   - game+0x23179B0 (R, D, ...): monta o desenho R de um pedaço de cenário D. Em D: caixa do pedaço (+0xD0 e +0xE0) e duas
//     listas de camadas de 0x70 bytes (instâncias de 32 bytes em +0/+8, nome em +0x48, modelo em +0x68):
//       +0x88: imagens das árvores ao longe (australia_trees_*). Vão para um buffer de vídeo fixo em [R+0x30]+0x40*i+0x10,
//              que também fica guardado nos itens de desenho (lista em [R+0x48]).
//       +0xA0: modelos 3D (TREE_*_3D). Ficam em memória comum, em [R+0xD50]+0x58*i+0x18, e o jogo copia os 24 bytes de
//              cada árvore visível a cada quadro (game+0x2333D63). Mudar ali já muda o desenho.
//     As listas de D são esvaziadas no fim da montagem, por isso são copiadas antes.
//   - game+0x231B030: destruidor de R.
//   - instância: u16 x,y,z (fração da caixa), u16 escala (0 = não existe), 4 bytes, eixo X e eixo para cima em 10:10:10.
//   - game+0x1D3254B: logo depois do teste de contato entre um corpo (rsi) e um triângulo do mundo (rdi = 0). al = 0 descarta
//     o contato. [rbp+0x210] = triângulo: tipo 3 em +0, vértices em +0x10/+0x20/+0x30, superfície em +0x60.
//   - corpo: velocidade +0x10, velocidade angular +0x20, posição +0x30, lados +0x70 (direita), +0x80 (cima) e +0x90
//     (frente), +0x158 = 1 em carros.
//   - visibilidade: cada modelo 3D tem 0x60 bytes em [R+0xD50]+0x58*i (montados em game+0x231E5C0): caixa (+0 e +0x10), caixa
//     espelhada na altura do pé, para reflexos (+0x20 e +0x30), e posição para a distância (+0x40). Sem acompanhar a árvore, o
//     jogo a esconde quando a caixa antiga sai da tela (era a piscada da 1.27.0).
//
// 1.27.1: a árvore derrubada é um corpo de verdade: a batida a arranca do chão, e ela voa, gira, cai, rola e é empurrada
// pelos carros. O carro recebe o tranco de volta (velocidade e giro).
//
// 1.27.2 (o usuário viu a árvore entrar no carro de ré e de lado, piscar depois de cair e ficar enterrada):
//   - game+0x1D46270 (malha, caixa mín. xmm1, caixa máx. xmm2, saída, contagem): triângulos do mapa dentro de uma caixa, até
//     0x1000, 0x80 bytes cada (vértices +0/+0x10/+0x20, superfície +0x70). É a consulta que o jogo faz para cada carro; aqui
//     ela também busca o chão em volta da árvore solta, com a mesma malha e na mesma hora.
//   - corpo+0x170: forma do carro (tipo em +0; 6 = lista de formas em +8, quantas em +0x10). game+0x1D40D40 (forma, saída,
//     direção) devolve o ponto mais distante dela: dá a caixa de verdade de cada carro.
//   - a atualização do carro (game+0x18B8D20) recebe em xmm1 a duração do quadro e roda no começo dele: a árvore tem de sair
//     também do caminho que o carro ainda vai andar nesse quadro.
//   - a árvore é desenhada uma vez por quadro, já fora do carro, com a caixa de visibilidade justa: o jogo soma essas caixas
//     para montar as sombras, e a caixa enorme da 1.27.1 mexia nelas.
//   - game+0x1A80E20: cria um buffer de vídeo (a mesma chamada da montagem, game+0x2321BA4).
//
// 1.27.3: som e impacto.
//   - som das árvores que já quebravam: evento BRK_FOLIAGE_Lrg_Tree de AudioCollisionInfo.xml. O objeto dos sons de batida
//     ([game+0x4E728F0]) guarda em +0x38/+0x40 os nomes (hash) dos objetos quebráveis e em +0x30 um par por nome: CRC32 do
//     grupo e do evento, em minúsculas (game+0x196B0A0). game+0x1989E80 (objeto, índice, posição, -, -, velocidade) toca o
//     som; o volume sai da velocidade. É o que o jogo chama quando uma árvore dele quebra (game+0x419110).
//   - os pedidos do jogo passam por uma fila sem trava, que não é para outras threads. Por isso o som sai de
//     game+0x199FF90, a atualização desse mesmo objeto, uma vez por quadro, na thread do áudio.
//   - paredes, muros e guard-rails (triângulos em pé da mesma consulta do chão) também seguram a árvore.
//
// 1.28.0: a árvore derrubada se parte em três (base, meio e copa), e cada pedaço é um corpo separado: voa, cai, rola, é
// empurrado e fica no chão. Os três andam juntos na lista g_broken (part 0, 1 e 2); só o primeiro guarda as ligações com o
// desenho. O desenho dos pedaços está em arvores_partes.h; se ele não puder ser instalado, a árvore cai inteira, como na 1.27.3.
//
// A colisão roda em várias threads; todo o estado fica atrás de g_lock. A física das árvores roda na atualização dos carros.
// __try não funciona nesta compilação: nada aqui depende dele.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>
#include <immintrin.h>
#include <windows.h>

namespace trees {

constexpr uint32_t kBuild = 0x23179B0, kDestroy = 0x231B030, kContact = 0x1D3254B, kMakeBuffer = 0x1A80E20, kDevice = 0x4E76A00,
                   kMesh = 0x1D46270, kFarthest = 0x1D40D40, kSoundTick = 0x199FF90, kSoundPlay = 0x1989E80;
constexpr float kFind = 2.5f;          // do triângulo do tronco ao pé da árvore, na horizontal
constexpr float kSame = 0.6f;          // imagem distante e modelo 3D da mesma árvore
constexpr float kMinSpeed = 5.0f;      // m/s (18 km/h): abaixo disso a árvore segura o carro
constexpr float kLoseSpeed = 0.03f;    // parte da velocidade que o carro perde ao derrubar uma (pedido do usuário: 3%)
constexpr float kCarMass = 1400, kBounce = 0.1f, kGravity = 9.81f;
constexpr float kFeelFallen = 0.01f;   // atropelar uma árvore já caída tira no máximo isto da velocidade
constexpr float kNear = 350.0f;        // com um carro a menos disso, a árvore continua caída
constexpr double kRegrow = 15.0;       // segundos sem carro por perto até ela voltar
constexpr double kRetire = 3.0;        // segundos até soltar um buffer trocado: o quadro em andamento ainda pode usar
constexpr size_t kMaxBroken = 1200;    // corpos: 400 árvores em três pedaços
constexpr float kSplitHeight = 2.5f;   // tocos e troncos deitados não se partem

struct Check { uint32_t rva; uint8_t b[16]; };
constexpr Check kChecks[] = {
    {0x23179B0, {0x48, 0x89, 0x4C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0xC7, 0x44, 0x24, 0x20, 0xFE}},
    {0x231B030, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x05, 0xA7, 0x8C, 0x40}},
    {0x1D32546, {0xE8, 0x25, 0xCA, 0x03, 0x00, 0x84, 0xC0, 0x0F, 0x84, 0xE0, 0x05, 0x00, 0x00, 0xC6, 0x85, 0x08}},
    {0x1A80E20, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0x84, 0x24, 0xA8, 0x00, 0x00, 0x00, 0x48, 0x8B}},
    {0x2321B8D, {0x41, 0xB9, 0x18, 0x00, 0x00, 0x00, 0x44, 0x8B, 0xC3, 0x48, 0x8D, 0x95, 0x08, 0x01, 0x00, 0x00}},
    {0x1D46270, {0x40, 0x53, 0xB8, 0x90, 0x00, 0x01, 0x00, 0xE8, 0xC4, 0xA4, 0xA8, 0xFF, 0x48, 0x2B, 0xE0, 0x48}},
    {0x1D40D40, {0x48, 0x8B, 0xC4, 0x53, 0x48, 0x81, 0xEC, 0xA0, 0x00, 0x00, 0x00, 0xC5, 0xF8, 0x29, 0x70, 0xE8}},
    {0x199FF90, {0x4C, 0x8B, 0xDC, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x60, 0x49, 0xC7}},
    {0x1989E80, {0x48, 0x8B, 0xC4, 0x55, 0x57, 0x41, 0x56, 0x48, 0x8D, 0x68, 0xD8, 0x48, 0x81, 0xEC, 0x10, 0x01}},
    {0x2333D79, {0x49, 0x8B, 0x55, 0x30, 0x48, 0x8B, 0xCD, 0x4D, 0x8B, 0x06, 0x4C, 0x8B, 0xCA, 0x4C, 0x0F, 0xAF}},
};

struct Inst { uint16_t pos[3], scale; uint32_t extra, ax, up, tail; };
static_assert(sizeof(Inst) == 24);
struct Vec3 { float x, y, z; };
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 limit(Vec3 a, float most) { const float l = len(a); return l > most ? a * (most / l) : a; }

// Corpo de um carro, como o jogo guarda. side/up/front são os lados do carro no mundo.
// lo/hi: caixa dele nesses lados, a partir de pos (o centro de massa não fica no meio do carro).
struct Car { Vec3 pos, vel, side, up, front, lo{-0.95f, -0.7f, -2.25f}, hi{0.95f, 0.7f, 2.25f}; };

struct Layer {
    char* r;                    // desenho dono desta camada
    int index;
    bool image;                 // lista das imagens distantes (buffer de vídeo)
    bool dirty = false;
    bool wide = false;          // modelo 3D que pode ser desenhado em pedaços
    uint64_t id = 0;            // único: um endereço pode ser reaproveitado por outra camada
    float lo[3], size[3];
    std::vector<Inst> orig;     // como veio do jogo
};
struct Bounds { float v[20]; };   // os primeiros 0x50 bytes da visibilidade
struct Ref { Layer* layer; uint32_t i; Bounds bounds; int slot = -1; };   // slot: os pedaços desenhados no lugar dela
struct Tri { Vec3 a, b, c, n; };
struct Broken {
    uint64_t id = 0;
    int part = -1;              // -1: árvore inteira; 0, 1, 2: pedaço (sempre os três seguidos na lista)
    float from = 0, to = 1;     // trecho da altura que este corpo ocupa
    std::vector<Tri> land, under;   // chão em volta; a parte dele que a árvore pode tocar neste quadro
    Vec3 land_lo{}, land_hi{};  // região em que land vale
    bool want_land = true, draw = false;
    float lying = 0;            // há quanto tempo está deitada no chão
    Vec3 pos;                   // pé da árvore em pé
    double start, near_t;
    bool rest = false;          // parada no chão
    std::vector<Ref> refs;
    float height = 0, crown = 0;   // altura e raio da copa
    Vec3 foot{}, vel{}, spin{};    // pé agora; velocidade do centro de massa; giro
    Vec3 rot[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};   // para onde foram os eixos x, y e z
    Vec3 ground{0, 1, 0};
    Vec3 lo{}, hi{};               // até onde o pé pode ir (a posição é uma fração da caixa do pedaço)
    float still = 0;
    std::vector<Tri> walls, near_walls;   // paredes em volta; as que ela pode tocar neste quadro
    float thud = 0;                // batida mais forte deste quadro (m/s) e onde foi
    Vec3 thud_at{};
    double quiet = 0, felt = 0;    // até quando não repete o som, nem o tranco no carro
};
struct Retired { void* buffer; double t; };

using BuildFn = void* (*)(char*, char*, uint32_t, uint32_t);
using DestroyFn = void* (*)(char*, uint32_t);
using MakeFn = void* (*)(void* device, void** out, uint32_t count, uint32_t stride, const void* data, uint32_t a, uint32_t b, const char* name);

inline double clock_now() {
    static const double k = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1.0 / double(f.QuadPart); }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) * k;
}

inline char* g_base = nullptr;
inline BuildFn g_build = nullptr;
inline DestroyFn g_destroy = nullptr;
inline double (*g_now)() = &clock_now;
inline std::atomic<bool> g_on{false};
inline std::atomic<bool> g_work{false};     // há árvore caída, camada a refazer ou buffer a soltar
inline std::atomic<uint32_t> g_fallen{0}, g_missed{0}, g_made{0}, g_failed{0}, g_seen{0};   // contagens para o registro
inline std::atomic<uint32_t> g_layers3d{0}, g_layers_img{0};
inline std::atomic<int> g_miss_x{0}, g_miss_y{0}, g_miss_z{0};   // onde foi o último tronco sem árvore

inline SRWLOCK g_lock = SRWLOCK_INIT;       // protege tudo daqui para baixo
inline std::vector<std::unique_ptr<Layer>> g_layers;
inline std::vector<Broken> g_broken;
inline std::vector<Retired> g_retired;
inline double g_last_tick = 0, g_last_step = 0;
struct Seen { const void* who; Car car; bool now; Vec3 dv{}, dw{}; };   // dv, dw: tranco a entregar ao carro
inline std::vector<Seen> g_cars;            // os carros, com a posição deste quadro
inline bool g_stepped = false;              // a física deste quadro já rodou
inline std::atomic<bool> g_want_land{false};
inline std::atomic<uint32_t> g_splits{0};   // árvores partidas
inline std::atomic<uint32_t> g_lands{0}, g_land_tris{0};
inline uint64_t g_next_broken = 0;
inline bool g_making = false;
inline uint64_t g_next_id = 0;

// ---- som ---------------------------------------------------------------------------------------------------------------------
struct Sound { Vec3 at, vel; };
inline SRWLOCK g_sound_lock = SRWLOCK_INIT;   // só da fila de sons; pode ser pega com g_lock na mão, nunca o contrário
inline std::vector<Sound> g_sounds;
inline std::atomic<bool> g_has_sound{false};
inline std::atomic<uint32_t> g_played{0};
inline std::atomic<int> g_sound_index{-1};
constexpr size_t kMaxSounds = 6;              // por quadro
constexpr uint32_t kTreeSound = 0xB6821297, kTreeGroup = 0x120650DF;   // CRC32 de brk_foliage_lrg_tree e do grupo dele

inline void say_sound(Vec3 at, Vec3 vel) {
    AcquireSRWLockExclusive(&g_sound_lock);
    if (g_sounds.size() < kMaxSounds) g_sounds.push_back({at, vel});
    g_has_sound = true;
    ReleaseSRWLockExclusive(&g_sound_lock);
}

using SoundTickFn = void (*)(char*);
using SoundPlayFn = void (*)(char* sounds, int index, const float* at, const float* a, const float* b, const float* vel);
inline SoundTickFn g_sound_tick = nullptr;
inline SoundPlayFn g_sound_play = nullptr;

inline int sound_index(char* sounds) {   // os índices mudam quando o mapa é carregado: confere sempre
    const char* const names = *reinterpret_cast<const char* const*>(sounds + 0x38);
    const char* const end = *reinterpret_cast<const char* const*>(sounds + 0x40);
    const uint32_t* const pairs = *reinterpret_cast<const uint32_t* const*>(sounds + 0x30);
    if (!names || !pairs || end <= names || end - names > 4 * 20000) return -1;
    const int n = int((end - names) / 4), was = g_sound_index;
    const auto good = [&](int i) { return pairs[2 * i] == kTreeGroup && pairs[2 * i + 1] == kTreeSound; };
    if (was >= 0 && was < n && good(was)) return was;
    for (int i = 0; i < n; ++i) if (good(i)) return i;
    return -1;
}

inline void sound_detour(char* sounds) {   // thread do áudio
    g_sound_tick(sounds);
    if (!g_has_sound.load(std::memory_order_relaxed)) return;
    std::vector<Sound> list;
    AcquireSRWLockExclusive(&g_sound_lock);
    list.swap(g_sounds);
    g_has_sound = false;
    ReleaseSRWLockExclusive(&g_sound_lock);
    const int i = sound_index(sounds);
    g_sound_index = i;
    if (i < 0) return;
    for (const Sound& s : list) {
        alignas(16) const float at[4] = {s.at.x, s.at.y, s.at.z, 1}, a[4] = {len(s.vel), 0, 0, 0}, b[4] = {0, 1, 0, 0}, v[4] = {s.vel.x, s.vel.y, s.vel.z, 0};
        g_sound_play(sounds, i, at, a, b, v);
        ++g_played;
    }
}

struct Locked {
    Locked() { AcquireSRWLockExclusive(&g_lock); }
    ~Locked() { ReleaseSRWLockExclusive(&g_lock); }
};

template <class T> T& at(void* p, size_t off) { return *reinterpret_cast<T*>(static_cast<char*>(p) + off); }
inline void add_ref(void* o) { (*reinterpret_cast<uint32_t (***)(void*)>(o))[1](o); }
inline void drop_ref(void* o) { (*reinterpret_cast<uint32_t (***)(void*)>(o))[2](o); }

}  // namespace trees
#include "arvores_partes.h"
namespace trees {

inline bool code_ok(const char* base, uint32_t* bad) {
    for (const Check& c : kChecks)
        if (std::memcmp(base + c.rva, c.b, sizeof c.b) != 0) { *bad = c.rva; return false; }
    return true;
}

inline bool tree_name(const char* s, size_t n) {
    if (n >= 15 && _strnicmp(s, "australia_trees", 15) == 0) return true;
    if (n < 5 || _strnicmp(s, "TREE_", 5) != 0) return false;
    for (size_t i = 5; i + 4 <= n; ++i) if (_strnicmp(s + i, "Root", 4) == 0) return false;   // raízes soltas não tombam
    return true;
}

inline Vec3 place(const Layer& l, const Inst& i) {
    return {l.lo[0] + l.size[0] * i.pos[0] / 65535.0f, l.lo[1] + l.size[1] * i.pos[1] / 65535.0f, l.lo[2] + l.size[2] * i.pos[2] / 65535.0f};
}

inline Vec3 turn(const Broken& b, Vec3 v) { return b.rot[0] * v.x + b.rot[1] * v.y + b.rot[2] * v.z; }

inline uint32_t turn_packed(const Broken& b, uint32_t packed) {   // eixo 10:10:10
    const auto part = [&](int j) { return float(packed >> (10 * j) & 1023) / 1023.0f * 2 - 1; };
    const Vec3 r = turn(b, {part(0), part(1), part(2)});
    const float v[3] = {r.x, r.y, r.z};
    uint32_t out = packed & 0xC0000000u;
    for (int j = 0; j < 3; ++j) {
        const float q = std::floor((v[j] + 1) * 0.5f * 1023 + 0.5f);
        out |= uint32_t(q < 0 ? 0 : q > 1023 ? 1023 : q) << (10 * j);
    }
    return out;
}

inline Inst* live3d(const Layer& l) { return at<Inst*>(at<char*>(l.r, 0xD50) + 0x58 * size_t(l.index), 0x18); }

inline Bounds* live_bounds(const Layer& l, uint32_t i) {
    return reinterpret_cast<Bounds*>(at<char*>(at<char*>(l.r, 0xD50) + 0x58 * size_t(l.index), 0) + 0x60 * size_t(i));
}

// O registro de desenho da árvore o, levada pelo corpo b. mid: altura em que o desenho deve ficar mais certo.
// wide: quanto a caixa usada neste desenho passa da caixa do cenário.
inline Inst pose(const Layer& l, const Inst& o, const Broken& b, float mid, float wide) {
    Inst n = o;
    n.ax = turn_packed(b, o.ax);
    n.up = turn_packed(b, o.up);
    // os eixos só têm 10 bits: na copa de uma árvore alta isso dá degraus de alguns centímetros. O pé compensa.
    const auto part = [&](int j) { return float(n.up >> (10 * j) & 1023) / 1023.0f * 2 - 1; };
    const auto was = [&](int j) { return float(o.up >> (10 * j) & 1023) / 1023.0f * 2 - 1; };
    const Vec3 fix = (turn(b, {was(0), was(1), was(2)}) - Vec3{part(0), part(1), part(2)}) * mid;
    const Vec3 p = place(l, o) + (b.foot - b.pos) + fix;
    const float v[3] = {p.x, p.y, p.z};
    for (int j = 0; j < 3; ++j) {
        const float size = l.size[j] + 2 * wide, q = size > 0 ? (v[j] - l.lo[j] + wide) / size * 65535.0f + 0.5f : 0;
        n.pos[j] = size > 0 ? uint16_t(q < 0 ? 0 : q > 65535 ? 65535 : q) : o.pos[j];
    }
    return n;
}
inline float drawn_height(const Ref& r) { return std::fmin(std::fmax(r.bounds.v[5] - r.bounds.v[17], 0.0f), 60.0f); }

struct Around { float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}; };
// Junta a caixa original (entre as alturas y0 e y1, a partir do pé), levada pelo corpo b.
inline void around(const Ref& ref, const Broken& b, float y0, float y1, Around* a) {
    const float* const s = ref.bounds.v;
    const Vec3 foot{s[16], s[17], s[18]}, at_now = foot + (b.foot - b.pos);
    for (int c = 0; c < 8; ++c) {
        const Vec3 q = at_now + turn(b, {s[c & 1 ? 4 : 0] - foot.x, c & 2 ? y1 : y0, s[c & 4 ? 6 : 2] - foot.z});
        const float e[3] = {q.x, q.y, q.z};
        for (int j = 0; j < 3; ++j) { a->lo[j] = std::fmin(a->lo[j], e[j]); a->hi[j] = std::fmax(a->hi[j], e[j]); }
    }
}
inline void set_bounds(const Ref& ref, const Around& a, Vec3 at_now) {   // com uma folga para o quadro em andamento
    const float c[3] = {at_now.x, at_now.y, at_now.z};
    Bounds w = ref.bounds;
    for (int j = 0; j < 3; ++j) { w.v[j] = w.v[8 + j] = a.lo[j] - 0.25f; w.v[4 + j] = w.v[12 + j] = a.hi[j] + 0.25f; w.v[16 + j] = c[j]; }
    w.v[9] = 2 * c[1] - w.v[5];
    w.v[13] = 2 * c[1] - w.v[1];
    *live_bounds(*ref.layer, ref.i) = w;
}

// Põe o desenho e a visibilidade onde a árvore está.
inline void write3d(const Ref& ref, const Broken& b) {
    const Layer& l = *ref.layer;
    const float* const s = ref.bounds.v;
    Around a;
    around(ref, b, s[1] - s[17], s[5] - s[17], &a);
    set_bounds(ref, a, Vec3{s[16], s[17], s[18]} + (b.foot - b.pos));
    live3d(l)[ref.i] = pose(l, l.orig[ref.i], b, 0.5f * drawn_height(ref), 0);
}
// O mesmo para uma árvore em pedaços: b são os três, em ordem. Na lista do jogo fica só a marca; a caixa cobre os três.
inline void write_parts(Ref& ref, const Broken* b) {
    const Layer& l = *ref.layer;
    if (!g_can_split.load(std::memory_order_relaxed)) { free_slot(ref.slot); ref.slot = -1; }   // desistiu dos pedaços (check_parts)
    else if (l.wide && ref.slot < 0) ref.slot = take_slot();
    if (ref.slot < 0) { write3d(ref, b[0]); return; }
    const float* const s = ref.bounds.v;
    const Inst& o = l.orig[ref.i];
    const float h = drawn_height(ref), low = s[1] - s[17], high = s[5] - s[17], more = 0.1f * h + 0.5f;   // folhas passam do corte
    Inst n[kParts];
    Around a;
    for (int k = 0; k < kParts; ++k) {
        n[k] = pose(l, o, b[k], 0.5f * (b[k].from + b[k].to) * h, kWide);
        around(ref, b[k], k ? std::fmax(low, b[k].from * h - more) : low, k < kParts - 1 ? std::fmin(high, b[k].to * h + more) : high, &a);
    }
    {
        DrawLock lock;
        std::memcpy(g_slots[size_t(ref.slot)].part, n, sizeof n);
    }
    const Vec3 mid = b[1].foot + b[1].rot[1] * (0.5f * h);
    const float c[3] = {mid.x, mid.y, mid.z};   // um pedaço levado para longe por um carro não pode esticar a caixa sem fim
    for (int j = 0; j < 3; ++j) { a.lo[j] = std::fmax(a.lo[j], c[j] - 90); a.hi[j] = std::fmin(a.hi[j], c[j] + 90); }
    set_bounds(ref, a, {mid.x, b[0].pos.y, mid.z});
    Inst& live = live3d(l)[ref.i];
    const Inst mark = hidden(o, ref.slot);
    if (std::memcmp(&live, &mark, sizeof mark) != 0) {
        reinterpret_cast<volatile uint16_t&>(live.scale) = 0;   // primeiro some, depois recebe a marca: o quadro em andamento pode estar lendo
        live = mark;
    }
}
inline void reset3d(Ref& ref) {
    live3d(*ref.layer)[ref.i] = ref.layer->orig[ref.i];
    *live_bounds(*ref.layer, ref.i) = ref.bounds;
    free_slot(ref.slot);
    ref.slot = -1;
}

// Pedaços da mesma árvore: b tem de ser o primeiro deles, já na lista (ou uma árvore inteira).
inline void attach(Broken& b, Layer& l) {
    if (b.part > 0) return;
    if (b.pos.x < l.lo[0] - kSame || b.pos.x > l.lo[0] + l.size[0] + kSame || b.pos.z < l.lo[2] - kSame || b.pos.z > l.lo[2] + l.size[2] + kSame) return;
    for (uint32_t i = 0; i < l.orig.size(); ++i) {
        if (!l.orig[i].scale) continue;
        const Vec3 p = place(l, l.orig[i]);
        const float x = p.x - b.pos.x, z = p.z - b.pos.z;
        if (x * x + z * z > kSame * kSame || std::fabs(p.y - b.pos.y) > 3) continue;
        Ref ref{&l, i, {}};
        if (l.image) {
            l.dirty = true;
        } else {
            ref.bounds = *live_bounds(l, i);
            const float* const v = ref.bounds.v;
            b.height = std::fmax(b.height, std::fmin(v[5] - v[17], 60.0f));
            b.crown = std::fmax(b.crown, std::fmin(std::fmin(v[4] - v[0], v[6] - v[2]) * 0.5f, 12.0f));
            const Vec3 end{l.lo[0] + l.size[0], l.lo[1] + l.size[1], l.lo[2] + l.size[2]};
            const bool first = b.lo.x >= b.hi.x;
            if (b.part < 0) b.lo = first ? Vec3{l.lo[0], l.lo[1], l.lo[2]} : Vec3{std::fmax(b.lo.x, l.lo[0]), std::fmax(b.lo.y, l.lo[1]), std::fmax(b.lo.z, l.lo[2])};
            if (b.part < 0) b.hi = first ? end : Vec3{std::fmin(b.hi.x, end.x), std::fmin(b.hi.y, end.y), std::fmin(b.hi.z, end.z)};
        }
        b.refs.push_back(ref);
        if (l.image) continue;
        if (b.part == 0) write_parts(b.refs.back(), &b);   // cenário que voltou com a árvore já caída
        else if (b.foot.x != b.pos.x || b.foot.z != b.pos.z || b.rot[1].y != 1) write3d(ref, b);
    }
}

inline void restore(Broken& b) {
    for (Ref& r : b.refs) {
        if (r.layer->image) r.layer->dirty = true;
        else reset3d(r);
    }
}

// Árvore mais próxima do ponto. O pé fica abaixo do ponto tocado (o tronco sobe a partir dele).
inline bool find(const Vec3& p, Vec3* out) {
    float best = kFind * kFind;
    bool ok = false;
    for (const auto& l : g_layers) {
        if (p.x < l->lo[0] - kFind || p.x > l->lo[0] + l->size[0] + kFind || p.z < l->lo[2] - kFind || p.z > l->lo[2] + l->size[2] + kFind) continue;
        for (const Inst& i : l->orig) {
            if (!i.scale) continue;
            const Vec3 q = place(*l, i);
            const float x = q.x - p.x, z = q.z - p.z, d = x * x + z * z;
            if (d >= best || p.y < q.y - 4 || p.y > q.y + 40) continue;
            best = d;
            *out = q;
            ok = true;
        }
    }
    return ok;
}

inline Broken* broken_at(const Vec3& p) {
    for (Broken& b : g_broken) {
        const float x = b.pos.x - p.x, z = b.pos.z - p.z;
        if (x * x + z * z <= kSame * kSame && std::fabs(b.pos.y - p.y) <= 3) return &b;
    }
    return nullptr;
}

// ---- física de uma árvore solta -------------------------------------------------------------------------------------------
// Um tronco comprido, com o centro de massa a 35% da altura e a mesma inércia para todos os lados. Massa 1: só importam
// velocidades. foot acompanha o pé.
inline float tall(const Broken& b) { return b.height > 1 ? b.height : 6; }
inline float span(const Broken& b) { return tall(b) * (b.to - b.from); }   // comprimento deste corpo
inline float trunk(const Broken& b) { return std::fmin(0.12f + 0.012f * tall(b), 0.45f) * (b.part > 0 ? 1 - 0.25f * float(b.part) : 1); }   // raio do tronco
inline float inertia(const Broken& b) { const float k = b.part < 0 ? 0.28f * tall(b) : std::fmax(0.3f * span(b), 0.5f); return k * k; }
inline float max_spin(const Broken& b) { return std::fmin(std::fmax(60 / span(b), 4.0f), 9.0f); }   // rad/s: as grandes giram devagar
inline float middle(const Broken& b) { return b.part < 0 ? 0.35f : 0.5f * (b.from + b.to); }   // centro de massa, em parte da altura
inline Vec3 along(const Broken& b, float q) { return b.foot + b.rot[1] * (q * tall(b)); }     // ponto do tronco na parte q da altura
inline Vec3 arm(const Broken& b) { return b.rot[1] * (middle(b) * tall(b)); }

inline void kick(Broken& b, Vec3 r, Vec3 j) {   // impulso j no ponto r a partir do centro de massa
    b.vel = b.vel + j;
    b.spin = b.spin + cross(r, j) * (1 / inertia(b));
}
inline void push(Broken& b, Vec3 r, Vec3 j) {
    kick(b, r, j);
    b.vel = limit(b.vel, 150);
    b.spin = limit(b.spin, max_spin(b));
}
inline float ease(const Broken& b, Vec3 r, Vec3 n) { const Vec3 c = cross(r, n); return 1 + dot(c, c) / inertia(b); }   // 1 / massa sentida em r

// Batida de um ponto da árvore em algo que anda a `other`: n aponta para onde a árvore é empurrada.
inline void bump(Broken& b, Vec3 r, Vec3 n, Vec3 other, float bounce, float rough) {
    const Vec3 v = b.vel + cross(b.spin, r) - other;
    const float in = dot(v, n);
    if (in >= 0) return;
    const float j = -(1 + (in < -1 ? bounce : 0)) * in / ease(b, r, n);
    push(b, r, n * j);
    const Vec3 side = v - n * in;
    const float s = len(side);
    if (s > 1e-3f) { const Vec3 t = side * (1 / s); push(b, r, t * -std::fmin(rough * j, s / ease(b, r, t))); }
}

inline void keep_inside(Broken& b) {   // a posição não passa da caixa do pedaço
    if (b.lo.x >= b.hi.x) return;
    const auto axis = [](float& p, float& v, float lo, float hi) { if (p < lo) { p = lo; v = std::fmax(v, 0.0f); } else if (p > hi) { p = hi; v = std::fmin(v, 0.0f); } };
    axis(b.foot.x, b.vel.x, b.lo.x, b.hi.x);
    axis(b.foot.y, b.vel.y, b.lo.y, b.hi.y);
    axis(b.foot.z, b.vel.z, b.lo.z, b.hi.z);
}

inline void rotate(Broken& b, Vec3 by) {
    const float w = len(by);
    if (w < 1e-6f) return;
    const Vec3 a = by * (1 / w);
    const float c = std::cos(w), s = std::sin(w);
    for (Vec3& x : b.rot) x = x * c + cross(a, x) * s + a * (dot(a, x) * (1 - c));
    b.rot[1] = b.rot[1] * (1 / len(b.rot[1]));
    b.rot[0] = b.rot[0] - b.rot[1] * dot(b.rot[0], b.rot[1]);
    b.rot[0] = b.rot[0] * (1 / len(b.rot[0]));
    b.rot[2] = cross(b.rot[0], b.rot[1]);
}

// Altura do chão embaixo de p. Vale a superfície mais alta que não esteja bem acima de p (uma ponte por cima não conta).
inline float land_under(const Broken& b, Vec3 p, Vec3* n) {
    float best = -1e9f, above = 1e9f;
    Vec3 above_n{0, 1, 0};
    for (const Tri& t : b.under) {
        const float d = (t.b.x - t.a.x) * (t.c.z - t.a.z) - (t.c.x - t.a.x) * (t.b.z - t.a.z);
        const float u = ((p.x - t.a.x) * (t.c.z - t.a.z) - (t.c.x - t.a.x) * (p.z - t.a.z)) / d;
        const float v = ((t.b.x - t.a.x) * (p.z - t.a.z) - (p.x - t.a.x) * (t.b.z - t.a.z)) / d;
        if (!(u >= -1e-3f && v >= -1e-3f && u + v <= 1.002f)) continue;
        const float y = t.a.y + u * (t.b.y - t.a.y) + v * (t.c.y - t.a.y);
        if (y <= p.y + 1.2f) { if (y > best) { best = y; *n = t.n; } }
        else if (y < above) { above = y; above_n = t.n; }
    }
    if (best > -1e8f) return best;
    if (above < 1e8f) { *n = above_n; return above; }
    *n = b.ground;   // sem chão conhecido ali: o plano em que ela estava
    return b.pos.y - ((p.x - b.pos.x) * b.ground.x + (p.z - b.pos.z) * b.ground.z) / b.ground.y;
}

struct Touch { Vec3 r, n, side{}; float gap, start, j = 0, at = 0, rough = 0.7f; };
struct Point { float at, crown; };
constexpr Point kPoints[] = {{0, 0}, {0.18f, 0}, {0.35f, 0.3f}, {0.55f, 0.9f}, {0.75f, 1}, {0.95f, 0.45f}};
inline float crown_at(float q) {   // o contorno da copa entre esses pontos
    for (size_t i = 1; i < std::size(kPoints); ++i)
        if (q <= kPoints[i].at) return kPoints[i - 1].crown + (kPoints[i].crown - kPoints[i - 1].crown) * (q - kPoints[i - 1].at) / (kPoints[i].at - kPoints[i - 1].at);
    return kPoints[std::size(kPoints) - 1].crown;
}
inline int points(const Broken& b, Point* out) {   // onde este corpo encosta nas coisas
    if (b.part < 0) { std::copy(std::begin(kPoints), std::end(kPoints), out); return int(std::size(kPoints)); }
    constexpr int n = 4;
    for (int i = 0; i < n; ++i) { const float q = std::fmin(b.from + (b.to - b.from) * float(i) / (n - 1), 0.97f); out[i] = {q, crown_at(q)}; }
    return n;
}
inline int touches(const Broken& b, Touch* out, float reach) {
    const float h = tall(b), crown = std::fmin(b.crown * 0.45f, (b.part < 0 ? 0.16f : 0.12f) * h), wood = trunk(b);
    const Vec3 mid = b.foot + arm(b);
    Point list[std::size(kPoints)];
    int n = 0;
    for (int i = 0, many = points(b, list); i < many; ++i) {
        const Point q = list[i];
        const Vec3 p = b.foot + b.rot[1] * (q.at * h);
        Vec3 up;
        const float y = land_under(b, p, &up), r = q.at > 0 ? std::fmax(wood, q.crown * crown) : 0;
        const float gap = (p.y - y) * up.y - r;
        if (gap < reach) out[n++] = {p - up * r - mid, up, {}, gap, 0, 0, q.at, q.crown > 0 || b.part >= 0 ? 0.9f : 0.55f};   // galhos agarram, tronco inteiro desliza, ponta quebrada finca
    }
    return n;
}

inline Vec3 closest(const Tri& t, Vec3 p) {   // ponto do triângulo mais perto de p
    const Vec3 ab = t.b - t.a, ac = t.c - t.a, ap = p - t.a;
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return t.a;
    const Vec3 bp = p - t.b;
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return t.b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return t.a + ab * (d1 / (d1 - d3));
    const Vec3 cp = p - t.c;
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return t.c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return t.a + ac * (d2 / (d2 - d6));
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) return t.b + (t.c - t.b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    const float k = 1 / (va + vb + vc);
    return t.a + ab * (vb * k) + ac * (vc * k);
}

// Paredes perto da árvore: no máximo um contato por ponto, com a mais próxima.
inline int wall_touches(const Broken& b, Touch* out, float reach) {
    if (b.near_walls.empty()) return 0;
    const float h = tall(b), wood = trunk(b);
    const Vec3 mid = b.foot + arm(b);
    Point list[std::size(kPoints)];
    int n = 0;
    for (int i = 0, many = points(b, list); i < many; ++i) {
        const Point q = list[i];
        const Vec3 p = b.foot + b.rot[1] * (q.at * h);
        float best = wood + reach;
        Vec3 to{};
        for (const Tri& t : b.near_walls) {
            const Vec3 d = p - closest(t, p);
            const float l = len(d);
            if (l < best && l > 1e-4f) { best = l; to = d * (1 / l); }
        }
        if (best < wood + reach) out[n++] = {p - to * wood - mid, to, {}, best - wood, 0, 0, q.at, 0.5f};
    }
    return n;
}

// Um passo curto. Os contatos com o chão são resolvidos juntos, em várias voltas: um não desfaz o outro (isso tremia).
inline void move(Broken& b, float dt) {
    b.draw = true;
    b.vel.y -= kGravity * dt;
    b.vel = b.vel * (1 / (1 + (b.part < 0 ? 0.011f : 0.025f) * len(b.vel) * dt));   // resistência do ar: a copa freia (cai a uns 30 m/s no máximo; os pedaços, a uns 20)
    Touch t[2 * std::size(kPoints)];
    const float reach = 0.05f + (len(b.vel) + len(b.spin) * span(b)) * dt;
    int n = touches(b, t, reach);
    n += wall_touches(b, t + n, reach);
    for (int i = 0; i < n; ++i) t[i].start = dot(b.vel + cross(b.spin, t[i].r), t[i].n);
    for (int turn = 0; turn < 12; ++turn)
        for (int i = 0; i < n; ++i) {
            Touch& c = t[i];
            const float want = c.gap > 0 ? -c.gap / dt : c.start < -1.5f ? -0.2f * c.start : 0;
            const float in = dot(b.vel + cross(b.spin, c.r), c.n);
            const float j = std::fmax(c.j + (want - in) / ease(b, c.r, c.n), 0.0f);
            kick(b, c.r, c.n * (j - c.j));
            c.j = j;
            const Vec3 v = b.vel + cross(b.spin, c.r), side = v - c.n * dot(v, c.n);
            const float s = len(side);
            if (s < 1e-5f) continue;
            const Vec3 now = limit(c.side - side * (1 / ease(b, c.r, side * (1 / s))), c.rough * c.j);
            kick(b, c.r, now - c.side);
            c.side = now;
        }
    for (int i = 0; i < n; ++i)
        if (t[i].j > 0 && t[i].gap < 0.05f && -t[i].start > b.thud) { b.thud = -t[i].start; b.thud_at = b.foot + arm(b) + t[i].r; }
    b.vel = limit(b.vel, 150);
    b.spin = limit(b.spin, max_spin(b));
    const Vec3 mid = b.foot + arm(b) + b.vel * dt;
    rotate(b, b.spin * dt);
    b.foot = mid - arm(b);
    // o que ainda estiver dentro do chão sai devagar, girando junto
    int m = touches(b, t, 0);
    m += wall_touches(b, t + m, 0);
    for (int i = 0; i < m; ++i) {
        const float k = std::fmin(-t[i].gap - 0.01f, 3 * dt) * 0.5f / ease(b, t[i].r, t[i].n);
        if (k <= 0) continue;
        const Vec3 at_mid = b.foot + arm(b) + t[i].n * k;
        rotate(b, cross(t[i].r, t[i].n) * (k / inertia(b)));
        b.foot = at_mid - arm(b);
    }
    keep_inside(b);
    const int k = touches(b, t, 0.05f);
    const bool touch = k > 0;
    const bool leaning = touch && wall_touches(b, t + k, 0.05f) > 0;   // apoiada numa parede: pode ficar assim, sem deitar
    const bool held = k > 1 && t[0].at <= middle(b) && t[k - 1].at >= middle(b);   // apoiada dos dois lados do centro de massa
    const bool piece = b.part >= 0;             // curtos e cheios de galhos quebrados: rolam menos
    b.spin = b.spin * std::exp((touch ? piece ? -2.5f : -1.2f : -0.3f) * dt);
    if (touch) b.vel = b.vel * std::exp((piece ? -1.2f : -0.5f) * dt);
    const float up = b.rot[1].y;
    if (touch && !leaning && std::fabs(up) > 0.6f && len(b.spin) < 0.8f) {   // de pé (ou de ponta-cabeça) e quase parada: tomba para onde já pende, ou para onde ia
        Vec3 to{b.rot[1].x, 0, b.rot[1].z};
        if (len(to) < 0.05f) to = len(b.vel) > 0.05f ? Vec3{b.vel.x, 0, b.vel.z} : b.rot[0];
        const float l = len(to);
        if (l > 1e-4f) b.spin = b.spin + cross({0, 1, 0}, to * (1 / l)) * ((up > 0 ? 1.5f : -2.5f) * dt);
    }
    // deitada: para de vez assim que fica lenta. Quanto mais tempo no chão, menos ela pode se arrastar.
    b.lying = touch && (std::fabs(up) < 0.75f || leaning) ? b.lying + dt : 0;
    const float ease_off = 1 + b.lying * (piece ? 1.0f : 0.5f);
    b.still = (held || leaning || b.lying > (piece ? 3 : 6)) && b.lying > 0 && len(b.vel) < 0.3f * ease_off && len(b.spin) < 0.12f * ease_off ? b.still + dt : 0;
    const bool edge = b.lo.x < b.hi.x && b.foot.y <= b.lo.y && !touch;   // no fundo da caixa do pedaço não há como descer mais
    if (edge && len(b.vel) < 1) b.still += dt;
    if (b.still > (edge ? 1 : 0.1f)) { b.rest = true; b.vel = b.spin = {}; }
}

// O carro empurra a árvore (solta ou já parada): nunca ficam um dentro do outro. A caixa inclui o que o carro ainda vai
// andar neste quadro.
inline bool hit_by(Broken& b, const Car& car, float dt, float* hard = nullptr, Vec3* where = nullptr) {   // true: mexeu nela. hard: força da batida (m/s)
    const float h = tall(b), r = trunk(b);
    const Vec3 d = b.foot - car.pos, ahead{dot(car.vel, car.side) * dt, dot(car.vel, car.up) * dt, dot(car.vel, car.front) * dt};
    if (dot(d, d) > (h + 10) * (h + 10)) return false;
    const Vec3 lo = car.lo + Vec3{std::fmin(ahead.x, 0.0f) - r, std::fmin(ahead.y, 0.0f) - r, std::fmin(ahead.z, 0.0f) - r};
    const Vec3 hi = car.hi + Vec3{std::fmax(ahead.x, 0.0f) + r, std::fmax(ahead.y, 0.0f) + r, std::fmax(ahead.z, 0.0f) + r};
    bool moved = false;
    float room = 0.35f + 1.2f * len(car.vel) * dt;   // sai rápido, mas sem salto
    const int steps = int(span(b) / 0.3f) + 1;
    for (int turns = 0; turns < 4 && room > 0.001f; ++turns) {
        float best = 0;
        Vec3 n{}, at_point{};
        for (int i = 0; i <= steps; ++i) {
            const Vec3 p = along(b, b.from + (b.to - b.from) * float(i) / float(steps)), q = p - car.pos;
            const float x = dot(q, car.side), y = dot(q, car.up), z = dot(q, car.front);
            if (x <= lo.x || x >= hi.x || y <= lo.y || y >= hi.y || z <= lo.z || z >= hi.z) continue;
            // sai pelo lado mais perto; nunca por baixo do carro
            const float o[5] = {x - lo.x, hi.x - x, z - lo.z, hi.z - z, hi.y - y};
            const Vec3 to[5] = {car.side * -1.0f, car.side, car.front * -1.0f, car.front, car.up};
            int k = 0;
            for (int j = 1; j < 5; ++j) if (o[j] < o[k]) k = j;
            if (o[k] <= best) continue;
            best = o[k];
            at_point = p;
            n = to[k];
        }
        if (best <= 0) break;
        if (b.rest && best < 0.03f) break;
        if (b.rest) b.want_land = true;
        b.rest = false;
        b.still = b.lying = 0;
        const Vec3 arm_at = at_point - (b.foot + arm(b));
        const float in = -dot(b.vel + cross(b.spin, arm_at) - car.vel, n);
        if (hard && in > *hard) { *hard = in; *where = at_point; }
        bump(b, arm_at, n, car.vel, 0.1f, 0.3f);
        b.vel.y = std::fmin(b.vel.y, std::fmax(8.0f, car.vel.y + 3));   // o capô não a joga a dezenas de metros de altura
        const float out = std::fmin(best + 0.005f, room);
        room -= out;
        b.foot = b.foot + n * out;
        keep_inside(b);
        moved = b.draw = true;
    }
    return moved;
}

// ---- chão em volta da árvore ---------------------------------------------------------------------------------------------
using MeshFn = void(__vectorcall*)(void* mesh, __m128 lo, __m128 hi, char* out, uint32_t* count);
inline MeshFn g_mesh = nullptr;
constexpr uint32_t kMeshMost = 0x1000;

inline void check_land(Broken& b) {   // pede outro chão quando a árvore chega perto da borda do que tem
    const Vec3 low = along(b, b.from), top = along(b, b.to);
    const auto out = [&](float p, float q, float lo, float hi, float edge) { return std::fmin(p, q) < lo + edge || std::fmax(p, q) > hi - edge; };
    if (out(low.x, top.x, b.land_lo.x, b.land_hi.x, 4) || out(low.z, top.z, b.land_lo.z, b.land_hi.z, 4)) b.want_land = true;
    if (b.want_land) g_want_land = true;
}

// Roda dentro da consulta que o jogo faz para um carro: a malha é a mesma e está valendo agora.
inline void fetch_land(void* mesh) {
    static SRWLOCK busy = SRWLOCK_INIT;
    alignas(16) static char tris[kMeshMost * 0x80];
    if (!g_want_land.load(std::memory_order_relaxed) || !TryAcquireSRWLockExclusive(&busy)) return;
    uint64_t id = 0;
    Vec3 lo{}, hi{};
    {
        Locked lock;
        for (Broken& b : g_broken) {
            if (!b.want_land || b.rest) continue;
            const float h = span(b);
            const Vec3 here = along(b, 0.5f * (b.from + b.to)), mid = here + limit(b.vel * 0.4f, 25);   // um pouco adiante, para onde ela vai
            const float w = std::fmin(0.5f * h + 12, 34.0f);
            lo = {mid.x - w, std::fmin(here.y, b.pos.y) - h - 25, mid.z - w};
            hi = {mid.x + w, std::fmax(here.y, b.pos.y) + h + 10, mid.z + w};
            id = b.id;
            break;
        }
        if (!id) g_want_land = false;
    }
    if (id) {
        uint32_t n = 0;
        g_mesh(mesh, _mm_setr_ps(lo.x, lo.y, lo.z, 0), _mm_setr_ps(hi.x, hi.y, hi.z, 0), tris, &n);
        std::vector<Tri> land, walls;
        if (n <= kMeshMost) {
            land.reserve(n);
            for (uint32_t i = 0; i < n; ++i) {
                char* const t = tris + 0x80 * size_t(i);
                const uint32_t surface = at<uint32_t>(t, 0x70);
                if (surface >= 85 && surface <= 90) continue;   // troncos
                Tri x{at<Vec3>(t, 0), at<Vec3>(t, 0x10), at<Vec3>(t, 0x20), {}};
                x.n = cross(x.b - x.a, x.c - x.a);
                const float l = len(x.n);
                if (!(l > 1e-6f)) continue;
                x.n = x.n * ((x.n.y < 0 ? -1 : 1) / l);
                (x.n.y > 0.25f ? land : walls).push_back(x);
            }
        }
        ++g_lands;
        g_land_tris = uint32_t(land.size());
        Locked lock;
        for (Broken& b : g_broken) {
            if (b.id != id) continue;
            b.land.swap(land);
            b.walls.swap(walls);
            b.land_lo = lo;
            b.land_hi = hi;
            b.want_land = false;
        }
    }
    ReleaseSRWLockExclusive(&busy);
}
inline void __vectorcall mesh_detour(void* mesh, __m128 lo, __m128 hi, char* out, uint32_t* count) {
    g_mesh(mesh, lo, hi, out, count);
    fetch_land(mesh);
}

// Caixa do carro nos lados dele, pela forma de colisão do jogo. false: forma desconhecida (fica a caixa padrão).
using FarthestFn = void* (*)(const void* shape, float* out, const float* dir);
inline bool car_box(const char* shape, FarthestFn farthest, Vec3* lo, Vec3* hi) {
    if (!shape) return false;
    const char* one[1] = {shape};
    const char* const* list = one;
    uint32_t n = 1;
    if (shape[0] == 6) {
        list = *reinterpret_cast<const char* const* const*>(shape + 8);
        n = *reinterpret_cast<const uint32_t*>(shape + 0x10);
        if (!list || n > 64) return false;
    }
    float a[3] = {1e9f, 1e9f, 1e9f}, z[3] = {-1e9f, -1e9f, -1e9f};
    for (uint32_t i = 0; i < n; ++i) {
        const char* const s = list[i];
        if (!s || !(s[0] == 0 || s[0] == 1 || s[0] == 2 || s[0] == 5 || s[0] == 8)) continue;
        for (int j = 0; j < 3; ++j)
            for (const float way : {-1.0f, 1.0f}) {
                alignas(16) float dir[4] = {}, out[4] = {};
                dir[j] = way;
                farthest(s, out, dir);
                a[j] = std::fmin(a[j], out[j]);
                z[j] = std::fmax(z[j], out[j]);
            }
    }
    const float x = z[0] - a[0], y = z[1] - a[1], l = z[2] - a[2];
    if (!(x > 1 && x < 4 && y > 0.4f && y < 4 && l > 2 && l < 9 && a[0] < 0 && z[0] > 0 && a[2] < 0 && z[2] > 0)) return false;
    *lo = {a[0], a[1], a[2]};
    *hi = {z[0], z[1], z[2]};
    return true;
}

// Parte a árvore w em três, cada pedaço com o movimento que aquele trecho dela já tinha, mais um pouco para se separarem.
inline bool split(Broken&& w) {
    if (!g_can_split.load(std::memory_order_relaxed) || !g_models.load(std::memory_order_relaxed) || w.height < kSplitHeight) return false;
    for (const Ref& r : w.refs) if (!r.layer->image && !r.layer->wide) return false;
    const Vec3 com = arm(w), v = w.vel, s = w.spin;
    std::vector<Ref> refs = std::move(w.refs);
    w.refs.clear();
    const float side = w.id & 1 ? 1.0f : -1.0f;   // para que lado cada um se vira: varia de árvore para árvore
    const Vec3 flat{v.x, 0, v.z}, ahead = len(flat) > 0.1f ? flat * (1 / len(flat)) : Vec3{1, 0, 0}, across = cross({0, 1, 0}, ahead);
    if (w.lo.x < w.hi.x) { const float more = kWide - 2; w.lo = w.lo - Vec3{more, more, more}; w.hi = w.hi + Vec3{more, more, more}; }
    const size_t first = g_broken.size();
    for (int k = 0; k < kParts; ++k) {
        Broken b = w;
        b.part = k;
        b.from = float(k) / kParts;
        b.to = float(k + 1) / kParts;
        if (k) b.id = ++g_next_broken;
        const float way = k == 0 ? 0.35f : k == 1 ? -1.0f : 1.0f;
        b.vel = v + cross(s, arm(b) - com) + across * (1.4f * way * side);
        b.spin = limit(s + Vec3{0, 1.1f * way * side, 0} + ahead * (0.5f * way * side), max_spin(b));
        g_broken.push_back(std::move(b));
    }
    g_broken[first].refs = std::move(refs);
    ++g_splits;
    return true;
}

// Contato de um corpo com um triângulo de tronco: true = o corpo passa. O carro que derruba leva o tranco (vel e spin).
inline bool contact(const Vec3& tri, bool is_car, const Car& car, float* vel, float* spin) {
    if (!g_on.load(std::memory_order_relaxed)) return false;
    Locked lock;
    Vec3 tree;
    if (!find(tri, &tree)) { ++g_missed; g_miss_x = int(tri.x); g_miss_y = int(tri.y); g_miss_z = int(tri.z); return false; }
    if (broken_at(tree)) return true;
    const float speed = std::sqrt(vel[0] * vel[0] + vel[2] * vel[2]);
    if (!is_car || !(speed >= kMinSpeed) || !(speed < 1000)) return false;
    while (g_broken.size() + kParts > kMaxBroken) {   // a mais antiga volta
        restore(g_broken.front());
        g_broken.erase(g_broken.begin(), g_broken.begin() + (g_broken.front().part < 0 ? 1 : kParts));
    }
    const double now = g_now();
    if (now - g_last_step > 0.05) g_last_step = now;   // o relógio da física estava parado: não avançar tudo de uma vez
    Broken b;
    b.id = ++g_next_broken;
    b.pos = b.foot = tree;
    b.start = b.near_t = now;
    if (car.up.y > 0.85f) b.ground = car.up;   // a inclinação do chão é a do carro
    for (const auto& l : g_layers) attach(b, *l);
    // a árvore: batida no tronco, na altura do para-choque, com o peso de uma árvore desse tamanho
    const Vec3 along = Vec3{vel[0], 0, vel[2]} * (1 / speed);
    const float h = tall(b), mass = std::fmin(std::fmax(3 * h * h, 30.0f), 900.0f);
    const float at_height = std::fmin(std::fmax(tri.y - tree.y, 0.3f), 0.9f);
    const Vec3 r = Vec3{0, at_height, 0} - arm(b);
    // a árvore sai para o lado em que o carro a acertou: frente, traseira ou lateral
    const Vec3 rel = tree - car.pos;
    const auto part = [](float p, float lo, float hi) { return std::fmin(std::fmax((2 * p - lo - hi) / (hi - lo), -1.0f), 1.0f); };
    const float fx = part(dot(rel, car.side), car.lo.x, car.hi.x), fz = part(dot(rel, car.front), car.lo.z, car.hi.z);
    const Vec3 face = std::fabs(fx) > std::fabs(fz) ? car.side * (fx < 0 ? -1.0f : 1.0f) : car.front * (fz < 0 ? -1.0f : 1.0f);
    Vec3 n = along + car.side * (0.35f * fx);
    if (dot(face, along) > 0) n = n + face * 0.4f;
    n.y = 0;
    n = n * (1 / len(n));
    say_sound({tree.x, tri.y, tree.z}, {vel[0], 0, vel[2]});
    b.quiet = now + 0.6;
    b.felt = now + 3;   // derrubar custa os 3% e mais nada
    push(b, r, n * ((1 + kBounce) * dot(Vec3{vel[0], 0, vel[2]}, n) / (ease(b, r, n) + mass / kCarMass)));
    b.vel.y += 0.05f * speed;
    // o carro: perde 3% e gira conforme o lado e a altura em que bateu
    const Vec3 lost = along * (-kLoseSpeed * speed);
    vel[0] += lost.x;
    vel[2] += lost.z;
    Vec3 where = tri - car.pos;
    where.y *= 0.3f;
    const Vec3 kick = limit(cross(limit(where, 2.5f), lost) * 0.5f, 0.6f);
    spin[0] += kick.x;
    spin[1] += kick.y;
    spin[2] += kick.z;
    b.draw = true;
    if (!split(std::move(b))) g_broken.push_back(std::move(b));
    g_want_land = true;
    ++g_fallen;
    g_work = true;
    return true;
}

// ---- montagem e fim dos pedaços de cenário ---------------------------------------------------------------------------
struct GameLayer { Inst* p; size_t n; };

inline void collect(char* d, bool image, std::vector<std::unique_ptr<Layer>>* out) {
    char* const begin = at<char*>(d, image ? 0x88 : 0xA0);
    char* const end = at<char*>(d, image ? 0x90 : 0xA8);
    const float* const lo = &at<float>(d, 0xD0);
    const float* const hi = &at<float>(d, 0xE0);
    int index = 0;
    for (char* c = begin; c && c < end; c += 0x70, ++index) {
        char* const inst = at<char*>(c, 0);
        const size_t n = size_t(at<char*>(c, 8) - inst) / 32, len = at<size_t>(c, 0x58);
        if (!inst || !n || n > 200000 || !at<void*>(c, 0x68) || len > 512) continue;
        if (!tree_name(at<size_t>(c, 0x60) >= 16 ? at<const char*>(c, 0x48) : c + 0x48, len)) continue;
        auto l = std::make_unique<Layer>();
        l->index = index;
        l->image = image;
        for (int j = 0; j < 3; ++j) { l->lo[j] = lo[j]; l->size[j] = hi[j] - lo[j]; }
        l->orig.resize(n);
        for (size_t i = 0; i < n; ++i) std::memcpy(&l->orig[i], inst + 32 * i, sizeof(Inst));
        out->push_back(std::move(l));
    }
}

inline bool built_ok(const Layer& l) {   // a montagem guardou esta camada com o mesmo tamanho?
    const size_t i = size_t(l.index);
    if (l.image) {
        char* const b = at<char*>(l.r, 0x30);
        if (!b || b + 0x40 * (i + 1) > at<char*>(l.r, 0x38)) return false;
        return at<uint32_t>(b + 0x40 * i, 8) == l.orig.size() && at<void*>(b + 0x40 * i, 0x10);
    }
    char* const b = at<char*>(l.r, 0xD50);
    if (!b || b + 0x58 * (i + 1) > at<char*>(l.r, 0xD58)) return false;
    char* const e = b + 0x58 * i;
    return at<void*>(e, 0x18) && size_t(at<char*>(e, 8) - at<char*>(e, 0)) / 0x60 >= l.orig.size() &&
           std::memcmp(at<void*>(e, 0x18), l.orig.data(), sizeof(Inst)) == 0;
}

inline void* build_detour(char* r, char* d, uint32_t a, uint32_t b) {
    std::vector<std::unique_ptr<Layer>> fresh;
    if (d) { collect(d, true, &fresh); collect(d, false, &fresh); }
    if (g_can_split && std::any_of(fresh.begin(), fresh.end(), [](const auto& l) { return !l->image; })) { t_build = r; t_box = d; }
    void* const ret = g_build(r, d, a, b);
    t_build = nullptr;
    if (fresh.empty()) return ret;
    const bool wide = has_consts(r);
    Locked lock;
    for (auto& l : fresh) {
        l->r = r;
        l->id = ++g_next_id;
        if (!built_ok(*l)) { ++g_failed; continue; }
        l->wide = wide && !l->image;
        for (Broken& br : g_broken) attach(br, *l);   // o pedaço voltou com uma árvore já caída
        if (l->dirty) g_work = true;
        ++(l->image ? g_layers_img : g_layers3d);
        g_layers.push_back(std::move(l));
    }
    return ret;
}

inline void forget(char* r) {
    Locked lock;
    bool any = false;
    for (const auto& l : g_layers) any |= l->r == r;
    if (!any) return;
    for (Broken& b : g_broken) std::erase_if(b.refs, [r](const Ref& x) {
        if (x.layer->r != r) return false;
        free_slot(x.slot);
        return true;
    });
    std::erase_if(g_layers, [r](const std::unique_ptr<Layer>& l) {
        if (l->r != r) return false;
        --(l->image ? g_layers_img : g_layers3d);
        return true;
    });
}
inline void* destroy_detour(char* r, uint32_t flags) {
    forget(r);
    forget_draw(r);
    if (g_draw_dirty) g_work = true;
    return g_destroy(r, flags);
}

// ---- atualização: queda, volta e imagens distantes ---------------------------------------------------------------------
inline void swap_slot(void** slot, void* fresh, double now) {   // o lugar passa a ter a sua própria referência
    add_ref(fresh);
    void* const old = InterlockedExchangePointer(slot, fresh);
    if (old) g_retired.push_back({old, now});
}

// Refaz a imagem distante de uma camada: a criação do buffer roda fora de g_lock.
inline void rebuild_one(double now) {
    std::vector<Inst> data;
    Layer* target = nullptr;
    char* r = nullptr;
    int index = 0;
    uint64_t id = 0;
    {
        Locked lock;
        if (g_making) return;
        for (const auto& l : g_layers) if (l->dirty) { target = l.get(); break; }
        if (!target) return;
        g_making = true;
        target->dirty = false;
        data = target->orig;
        r = target->r;
        index = target->index;
        id = target->id;
        for (const Broken& b : g_broken)
            for (const Ref& x : b.refs) if (x.layer == target) data[x.i].scale = 0;
    }
    void* fresh = nullptr;
    void* const device = at<void*>(g_base, kDevice);
    if (device) reinterpret_cast<MakeFn>(g_base + kMakeBuffer)(device, &fresh, uint32_t(data.size()), sizeof(Inst), data.data(), 2, 0x10000, "FH3DevMenu_Trees");
    Locked lock;
    g_making = false;
    if (!fresh) { ++g_failed; return; }
    ++g_made;
    bool alive = false;
    for (const auto& l : g_layers) alive |= l->id == id;
    if (alive) {
        char* const entry = at<char*>(r, 0x30) + 0x40 * size_t(index);
        void* const old = at<void*>(entry, 0x10);
        for (char* g = at<char*>(r, 0x48); g < at<char*>(r, 0x50); g += 0x20)
            for (char* it = at<char*>(g, 0); it < at<char*>(g, 8); it += 0x38) {
                if (!at<void*>(it, 8) || at<char*>(it, 0x10) != entry) continue;
                for (char* q = at<char*>(it, 0x20); q < at<char*>(it, 0x28); q += 0x38)
                    if (at<void*>(q, 0x18) == old) swap_slot(&at<void*>(q, 0x18), fresh, now);
            }
        swap_slot(&at<void*>(entry, 0x10), fresh, now);
    }
    drop_ref(fresh);   // a referência da criação
}

// Um quadro da física, com todos os carros já no lugar. Cada árvore é desenhada uma vez, no fim.
// Há árvores em pedaços e o jogo nunca desenhou nenhum? Então elas estão invisíveis: volta a mostrar a árvore inteira.
inline std::atomic<bool> g_gave_up{false};
inline void check_parts() {
    static int waited = 0;
    if (!g_can_split.load(std::memory_order_relaxed) || !g_used_slots.load(std::memory_order_relaxed)) return;
    if (g_uploads.load(std::memory_order_relaxed) && (g_part_draws.load(std::memory_order_relaxed) || g_whole_draws.load(std::memory_order_relaxed))) { waited = 0; return; }
    if (++waited < 120) return;
    waited = 0;
    g_can_split = false;
    g_gave_up = true;
    for (Broken& b : g_broken) b.draw = true;
}

inline void step_all(double now, float dt) {
    check_parts();
    const bool on = g_on;
    std::erase_if(g_broken, [&](Broken& b) {
        if (on && now - b.near_t < kRegrow) return false;
        restore(b);
        return true;
    });
    for (size_t i = 0; i < g_broken.size(); ++i) {
        Broken& b = g_broken[i];
        Broken* const group = &b - std::max(b.part, 0);   // a árvore de que este corpo faz parte
        const int many = b.part < 0 ? 1 : kParts;
        if (!b.rest) {
            const Vec3 low = along(b, b.from), top = along(b, b.to);
            const float w = 1.5f + (len(b.vel) + max_spin(b) * span(b)) * dt;
            const auto close_to = [&](const Tri& t) {
                return std::fmax(t.a.x, std::fmax(t.b.x, t.c.x)) >= std::fmin(low.x, top.x) - w && std::fmin(t.a.x, std::fmin(t.b.x, t.c.x)) <= std::fmax(low.x, top.x) + w &&
                    std::fmax(t.a.z, std::fmax(t.b.z, t.c.z)) >= std::fmin(low.z, top.z) - w && std::fmin(t.a.z, std::fmin(t.b.z, t.c.z)) <= std::fmax(low.z, top.z) + w;
            };
            b.under.clear();
            b.near_walls.clear();
            for (const Tri& t : b.land) if (close_to(t)) b.under.push_back(t);
            for (const Tri& t : b.walls) if (close_to(t)) b.near_walls.push_back(t);
            b.thud = 0;
            const int parts = int(dt / 0.0045f) + 1;
            for (int k = 0; k < parts && !b.rest; ++k) move(b, dt / float(parts));
            if (b.rest) { b.land = b.under; std::vector<Tri>().swap(b.under); std::vector<Tri>().swap(b.walls); std::vector<Tri>().swap(b.near_walls); }   // parada: guarda só o chão debaixo dela
            if (b.thud > 3 && now >= b.quiet) { say_sound(b.thud_at, {0, -b.thud, 0}); b.quiet = now + 0.4; }
        }
        for (Seen& s : g_cars) {
            const auto near_car = [&](const Vec3& p) { const float x = p.x - s.car.pos.x, z = p.z - s.car.pos.z; return x * x + z * z < kNear * kNear; };
            if (!near_car(b.pos) && !near_car(along(b, middle(b)))) continue;   // onde ela nasceu ou onde está: pode ter ido longe no capô
            b.near_t = now;
            float hard = 0;
            Vec3 where{};
            hit_by(b, s.car, dt, &hard, &where);
            if (hard > 3 && now >= b.quiet) { say_sound(where, s.car.vel * (hard / std::fmax(len(s.car.vel), hard))); b.quiet = now + 0.6; }
            // o carro também sente a árvore caída: pouca coisa, uma vez por batida
            const float speed = len(s.car.vel);
            if (hard > 3 && speed > kMinSpeed && now >= b.felt) {
                for (int k = 0; k < many; ++k) group[k].felt = now + 0.6;
                const float h = tall(b), mass = std::fmin(std::fmax(3 * h * h, 30.0f), 900.0f);
                const Vec3 lost = s.car.vel * -std::fmin(kFeelFallen, 0.3f * mass / kCarMass * hard / speed);
                s.dv = s.dv + lost;
                s.dw = limit(s.dw + cross(limit(where - s.car.pos, 2.5f), lost) * 0.5f, 0.3f);
            }
        }
        if (b.rest) b.want_land = false;
        else check_land(b);
        if (b.part + 1 < many && b.part >= 0) continue;   // o desenho é feito uma vez, no último pedaço
        bool draw = false;
        double near_t = 0;
        for (int k = 0; k < many; ++k) { draw |= group[k].draw; group[k].draw = false; near_t = std::fmax(near_t, group[k].near_t); }
        for (int k = 0; k < many; ++k) group[k].near_t = near_t;   // os pedaços voltam juntos
        if (!draw) continue;
        for (Ref& r : group->refs) {
            if (r.layer->image) continue;
            if (b.part < 0) write3d(r, b); else write_parts(r, group);
        }
    }
}

// Chamada a cada atualização de cada carro. dt: duração do quadro, do próprio jogo.
inline void tick(const void* who, const Car& car, float dt, float* vel = nullptr, float* spin = nullptr) {   // vel, spin: do corpo do carro, para o tranco
    if (!g_work.load(std::memory_order_relaxed)) return;
    const double now = g_now();
    std::vector<void*> done;
    {
        Locked lock;
        if (now - g_last_tick > 1.0) { for (Broken& b : g_broken) b.near_t = now; g_cars.clear(); g_stepped = false; }   // jogo pausado ou carregando: não conta
        g_last_tick = now;
        if (!(dt > 0.0005f && dt < 0.2f)) dt = float(now - g_last_step);
        dt = std::fmin(std::fmax(dt, 0.0f), 0.05f);
        bool ran = false;
        const auto run = [&] { step_all(now, dt); g_last_step = now; g_stepped = ran = true; };
        Seen* mine = nullptr;
        for (Seen& s : g_cars) if (s.who == who) mine = &s;
        if (mine && mine->now) {   // este carro de novo: começou outro quadro
            std::erase_if(g_cars, [](const Seen& s) { return !s.now; });   // carros que sumiram
            if (!g_stepped) run();
            for (Seen& s : g_cars) s.now = false;
            g_stepped = false;
            mine = nullptr;
            for (Seen& s : g_cars) if (s.who == who) mine = &s;
        }
        if (mine) {
            mine->car = car;
            mine->now = true;
            if (vel && spin) {
                const Vec3 dv = mine->dv, dw = mine->dw;
                vel[0] += dv.x; vel[1] += dv.y; vel[2] += dv.z;
                spin[0] += dw.x; spin[1] += dw.y; spin[2] += dw.z;
                mine->car.vel = mine->car.vel + dv;
            }
            mine->dv = mine->dw = {};
        }
        else g_cars.push_back({who, car, true});
        bool all = true;
        for (const Seen& s : g_cars) all &= s.now;
        if (all && !g_stepped) run();
        if (!ran) return;
        std::erase_if(g_retired, [&](const Retired& r) {
            if (now - r.t < kRetire) return false;
            done.push_back(r.buffer);
            return true;
        });
        std::vector<void*> unused;
        collect_draw(&unused);
        for (void* o : unused) g_retired.push_back({o, now});
        bool dirty = false;
        for (const auto& l : g_layers) dirty |= l->dirty;
        g_work = dirty || !g_broken.empty() || !g_retired.empty() || g_draw_dirty;
    }
    for (void* o : done) drop_ref(o);
    rebuild_one(now);
}

}  // namespace trees
