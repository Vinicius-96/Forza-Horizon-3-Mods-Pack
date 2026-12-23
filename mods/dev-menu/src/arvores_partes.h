// 1.28.0: a árvore derrubada se parte em três. Este arquivo cuida do desenho; a física está em arvores.h, que o inclui.
//
// O jogo desenha cada modelo inteiro, com um registro de 24 bytes por árvore (Inst). Para desenhar um pedaço só:
//   - game+0x1EC0380 (modelo, saída, pacote, ...): monta um modelo a partir do arquivo já na memória. Antes disso, os triângulos
//     de cada modelo de árvore são postos em ordem de altura (terço de baixo, do meio e de cima), na cópia em memória. São os
//     mesmos triângulos: a árvore em pé continua igual. Nenhum arquivo do jogo muda.
//   - a árvore quebrada fica com escala 0 na lista do jogo (não aparece), com um número escondido na posição. Depois que o jogo
//     manda a lista do quadro para a placa de vídeo (rbp = grupo, rsi = contexto), os três pedaços vão para um
//     buffer nosso, nos mesmos lugares da lista. O jogo tem duas cópias dessa função: game+0x232D1A0 (kUploadAll, as 28 filas de
//     uma vez, antes de desenhar o mapa) e game+0x232D7E0 (kUpload, uma fila). A 1.28.0 só acompanhava a segunda: nada aparecia.
//   - as três funções que desenham essas listas (kDraw1..3) são chamadas de novo, uma vez por pedaço, com cópias dos itens que
//     apontam para o nosso buffer, e só com os triângulos daquele terço (kRange e kRange3 dizem ao jogo quais desenhar).
//   - constantes de cada lista (game+0x2323430 cria; 0x80 bytes úteis por nível de detalhe): distâncias em que ele aparece e some
//     (+0), caixa do pedaço de cenário (+0x10 e +0x20). A posição é uma fração dessa caixa. Os pedaços da árvore usam uma cópia
//     com a caixa maior (a origem do pedaço de cima pode ficar debaixo do chão) e sem sumir na troca de nível de detalhe.
// Os deslocamentos e as contas do desenho foram conferidos no exe e nos shaders do próprio jogo.
#pragma once

namespace trees {

constexpr uint32_t kDraw1 = 0x1E6CBC0, kDraw2 = 0x1E5D480, kDraw3 = 0x1E62B90, kRange = 0x1EBEB60, kRange3 = 0x1EC39D0, kLoad = 0x1EC0380,
                   kConsts = 0x2323430, kUpload = 0x232D8C9, kUploadAll = 0x232D289, kMakeConsts = 0x1A7F9A0;
constexpr float kWide = 128;            // quanto a caixa dos pedaços passa da do cenário, para cada lado
constexpr int kParts = 3;
constexpr uint16_t kMark = 0xF3D1;      // na posição z de uma árvore quebrada (escala 0)

constexpr Check kPartChecks[] = {
    {0x1E6CBC0, {0x48, 0x8B, 0xC4, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0x68, 0xB8}},
    {0x1E6D0C0, {0x49, 0x8B, 0x3E, 0x89, 0x5D, 0x70, 0x4C, 0x8B, 0x56, 0x20, 0x48, 0x8D, 0x47, 0x0C, 0x4C, 0x8D}},
    {0x1E6D235, {0x49, 0x8B, 0x5C, 0x24, 0x08, 0x48, 0x85, 0xDB, 0x74, 0x2A, 0x83, 0xCF, 0xFF, 0x8B, 0xC7, 0xF0}},
    {0x1E5D480, {0x48, 0x8B, 0xC4, 0x55, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0x68, 0xA9, 0x48}},
    {0x1E62B90, {0x48, 0x8B, 0xC4, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0x68, 0xB1, 0x48, 0x81, 0xEC, 0xA0}},
    {0x1EBEB60, {0x83, 0xB9, 0x58, 0x01, 0x00, 0x00, 0x00, 0x0F, 0x8C, 0x88, 0x00, 0x00, 0x00, 0x48, 0x85, 0xD2}},
    {0x1EC39D0, {0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x48, 0x20, 0x4C, 0x89, 0x40, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54}},
    {0x1EC0380, {0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x48, 0x20, 0x48, 0x89, 0x50, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54}},
    {0x2323430, {0x4C, 0x8B, 0xDC, 0x57, 0x48, 0x83, 0xEC, 0x60, 0x49, 0xC7, 0x43, 0xD8, 0xFE, 0xFF, 0xFF, 0xFF}},
    {0x232D8C9, {0x48, 0x8B, 0x46, 0x20, 0x45, 0x33, 0xC0, 0x48, 0x8B, 0x55, 0x60, 0x48, 0x8B, 0xC8, 0xFF, 0x90}},
    {0x232D289, {0x48, 0x8B, 0x46, 0x20, 0x45, 0x33, 0xC0, 0x48, 0x8B, 0x55, 0x60, 0x48, 0x8B, 0xC8, 0xFF, 0x90}},
    {0x1A7F9A0, {0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x53, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x49, 0xC7, 0x43, 0xD0}},
};
inline bool parts_code_ok(const char* base, uint32_t* bad) {
    for (const Check& c : kPartChecks)
        if (std::memcmp(base + c.rva, c.b, sizeof c.b) != 0) { *bad = c.rva; return false; }
    return true;
}

inline std::atomic<bool> g_can_split{false};   // todos os hooks do desenho estão instalados
inline std::atomic<uint32_t> g_models{0}, g_models_bad{0}, g_uploads{0}, g_part_draws{0}, g_whole_draws{0}, g_no_consts{0};   // para o registro

// ---- modelos: triângulos em ordem de altura ------------------------------------------------------------------------------
struct Span { uint32_t first, count; };
struct Cut { const void* model; uint32_t start, count, base; std::vector<Span> part[kParts]; };   // first conta do mesmo começo que start
inline SRWLOCK g_cut_lock = SRWLOCK_INIT;
inline std::unordered_map<const void*, Cut> g_cuts;   // por malha do jogo (0x1C0 bytes)

// Arquivo de modelo já na memória. head: cabeçalho, com a tabela dos blocos; data: os dados, que no arquivo vêm logo depois.
struct Bundle {
    const char* head; char* data; uint32_t head_size, size, n;
    template <class T> T h(uint32_t at) const { T v; std::memcpy(&v, head + at, sizeof v); return v; }
    struct Blob { uint32_t tag, meta, metas, at, size; };
    bool blob(uint32_t i, Blob* b) const {
        const uint32_t o = 20 + 24 * i;
        if (o + 24 > head_size) return false;
        *b = {h<uint32_t>(o), h<uint32_t>(o + 8), h<uint16_t>(o + 6), h<uint32_t>(o + 12), h<uint32_t>(o + 16)};
        return b->at >= head_size && b->at <= size && b->size <= size - b->at;
    }
    char* raw(const Blob& b) const { return data + (b.at - head_size); }
    bool meta(const Blob& b, uint32_t tag, const char** p, uint32_t* len) const {
        for (uint32_t k = 0; k < b.metas; ++k) {
            const uint32_t o = b.meta + 8 * k;
            if (b.meta > head_size || o + 8 > head_size) return false;
            if (h<uint32_t>(o) != tag) continue;
            const uint32_t at = o + h<uint16_t>(o + 6), n = h<uint16_t>(o + 4) >> 4;
            if (at > head_size || n > head_size - at) return false;
            *p = head + at;
            *len = n;
            return true;
        }
        return false;
    }
};
constexpr uint32_t tag4(const char (&s)[5]) { return uint32_t(uint8_t(s[0])) << 24 | uint32_t(uint8_t(s[1])) << 16 | uint32_t(uint8_t(s[2])) << 8 | uint8_t(s[3]); }

// true: é uma árvore e foi dividida. out: uma entrada por malha, na ordem do arquivo. Só escreve depois de conferir tudo.
// notree: o modelo não é de árvore (não é uma falha).
inline bool cut_model(const Bundle& f, std::vector<Cut>* out, bool* notree) {
    *notree = true;
    struct Part { uint32_t start, count, base, at; int64_t v0; float sy, ty; };
    std::vector<Part> ms;
    Bundle::Blob ib{}, pos{}, b;
    int ibs = 0, poss = 0;
    bool tree = false;
    for (uint32_t i = 0; i < f.n; ++i) {
        if (!f.blob(i, &b)) return false;
        const char* p;
        uint32_t len;
        if (b.tag == tag4("IndB")) { if (!ibs++) ib = b; }
        else if (b.tag == tag4("VerB")) { if (f.meta(b, tag4("Id  "), &p, &len) && len == 4 && at<int32_t>(const_cast<char*>(p), 0) == -1) { ++poss; pos = b; } }
        else if (b.tag == tag4("Mesh")) tree |= f.meta(b, tag4("Name"), &p, &len) && len >= 5 && _strnicmp(p, "TREE_", 5) == 0;
    }
    if (!tree) return false;
    *notree = false;
    if (ibs != 1 || poss != 1 || ib.size < 16 || pos.size < 16) return false;
    char* const ir = f.raw(ib);
    const char* const pr = f.raw(pos);
    const uint32_t icount = at<uint32_t>(ir, 0), wide = at<uint16_t>(ir, 8), vcount = at<uint32_t>(const_cast<char*>(pr), 0), vstride = at<uint16_t>(const_cast<char*>(pr), 8);
    if ((wide != 2 && wide != 4) || uint64_t(icount) * wide > ib.size - 16 || vstride != 8 || at<uint32_t>(const_cast<char*>(pr), 12) != 13 || uint64_t(vcount) * 8 > pos.size - 16) return false;
    const auto index = [&](uint32_t i) { return wide == 2 ? uint32_t(at<uint16_t>(ir + 16, 2 * size_t(i))) : at<uint32_t>(ir + 16, 4 * size_t(i)); };
    float top = 0;
    std::vector<uint32_t> edges;
    for (uint32_t i = 0; i < f.n; ++i) {
        f.blob(i, &b);
        if (b.tag != tag4("Mesh")) continue;
        char* const m = f.raw(b);
        if (b.size < 57 + 32 || m[15] != 4) return false;
        const uint32_t ofs = at<uint32_t>(m, 21), refs = at<uint32_t>(m, 53);
        if (at<int32_t>(m, 17) != 0 || ofs % wide || !refs || refs > 8 || 57 + 16 * refs + 32 > b.size) return false;
        Part x{at<uint32_t>(m, 25), at<uint32_t>(m, 33), at<uint32_t>(m, 29), 0, -1, at<float>(m, b.size - 28), at<float>(m, b.size - 12)};
        x.at = x.start + ofs / wide;
        if (x.count % 3 || x.at > icount || x.count > icount - x.at) return false;
        for (uint32_t k = 0; k < refs; ++k) {
            char* const r = m + 57 + 16 * k;
            if (at<int32_t>(r, 0) == -1 && at<uint32_t>(r, 8) == 8 && at<uint32_t>(r, 12) % 8 == 0) x.v0 = int64_t(at<uint32_t>(r, 12) / 8) + int32_t(x.base);
        }
        if (x.v0 < 0 || !(x.sy > 0 && x.sy < 1000)) return false;
        for (uint32_t k = 0; k < x.count; ++k) if (uint64_t(x.v0) + index(x.at + k) >= vcount) return false;
        top = std::fmax(top, x.sy + x.ty);
        edges.push_back(x.at);
        edges.push_back(x.at + x.count);
        ms.push_back(x);
    }
    if (ms.empty()) return false;
    if (!(top > 0.5f && top < 100)) { *notree = true; return false; }   // galho ou tronco caído, que nunca é partido, ou as imagens distantes
    // a malha da sombra às vezes junta os triângulos de outras: a ordenação é feita em trechos que nunca cruzam o começo de nenhuma
    std::sort(edges.begin(), edges.end());
    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
    struct Run { uint32_t at, count; const Part* owner; uint32_t n[kParts]; };
    std::vector<Run> runs;
    for (size_t i = 0; i + 1 < edges.size(); ++i) {
        const Part* who = nullptr;
        for (const Part& m : ms) {
            if (edges[i] < m.at || edges[i + 1] > m.at + m.count) continue;
            if ((edges[i] - m.at) % 3 || (edges[i + 1] - m.at) % 3) return false;
            if (who && (who->v0 != m.v0 || who->sy != m.sy || who->ty != m.ty)) return false;
            who = &m;
        }
        if (who) runs.push_back({edges[i], edges[i + 1] - edges[i], who, {}});
    }
    MEMORY_BASIC_INFORMATION info;   // a cópia em memória pode ser escrita?
    for (char* p = ir + 16; p < ir + 16 + size_t(icount) * wide; p = static_cast<char*>(info.BaseAddress) + info.RegionSize)
        if (!VirtualQuery(p, &info, sizeof info) || info.State != MEM_COMMIT || !(info.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) || (info.Protect & PAGE_GUARD)) return false;
    std::vector<char> sorted;
    for (Run& r : runs) {
        const size_t tri = size_t(wide) * 3;
        char* const src = ir + 16 + size_t(r.at) * wide;
        std::vector<uint8_t> kind(r.count / 3);
        for (uint32_t t = 0; t < r.count / 3; ++t) {
            float y = 0;
            for (uint32_t k = 0; k < 3; ++k) y += at<int16_t>(const_cast<char*>(pr) + 16, 8 * size_t(r.owner->v0 + index(r.at + 3 * t + k)) + 2) / 32767.0f;
            y = (y / 3 * r.owner->sy + r.owner->ty) / top * kParts;
            kind[t] = uint8_t(y < 1 ? 0 : y < 2 ? 1 : 2);
            r.n[kind[t]] += 3;
        }
        sorted.resize(r.count * size_t(wide));
        char* to = sorted.data();
        for (int k = 0; k < kParts; ++k)
            for (uint32_t t = 0; t < r.count / 3; ++t)
                if (kind[t] == k) { std::memcpy(to, src + tri * t, tri); to += tri; }
        std::memcpy(src, sorted.data(), sorted.size());
    }
    for (const Part& m : ms) {
        Cut c{nullptr, m.start, m.count, m.base, {}};
        for (const Run& r : runs) {
            if (r.at < m.at || r.at + r.count > m.at + m.count) continue;
            uint32_t first = m.start + (r.at - m.at);
            for (int k = 0; k < kParts; ++k) {
                if (r.n[k]) c.part[k].push_back({first, r.n[k]});
                first += r.n[k];
            }
        }
        out->push_back(std::move(c));
    }
    return true;
}

using LoadFn = void* (*)(char* model, void*, char* bundle, void*, uint64_t, uint64_t, uint64_t, uint64_t);
inline LoadFn g_load = nullptr;
inline void* load_detour(char* model, void* out, char* bundle, void* a, uint64_t b, uint64_t c, uint64_t d, uint64_t e) {
    std::vector<Cut> cuts;
    bool notree = true;
    if (bundle) {
        Bundle f{at<char*>(bundle, 0x18), at<char*>(bundle, 0x28), 0, 0, 0};
        const bool sane = f.head && f.data && std::memcmp(f.head, "burG", 4) == 0 && at<const char*>(bundle, 0x20) == f.head + 20;
        if (sane) {
            f.head_size = f.h<uint32_t>(8);
            f.size = f.h<uint32_t>(12);
            f.n = f.h<uint32_t>(16);
        }
        if (sane && f.n < 4096 && f.head_size >= 20 && f.size > f.head_size && f.n == at<uint32_t>(bundle, 0x30) && !cut_model(f, &cuts, &notree) && !notree) ++g_models_bad;
    }
    void* const ret = g_load(model, out, bundle, a, b, c, d, e);
    if (cuts.empty()) return ret;
    char* const list = at<char*>(model, 0x98);
    if (!list || at<size_t>(model, 0xA0) != cuts.size()) { ++g_models_bad; return ret; }
    AcquireSRWLockExclusive(&g_cut_lock);
    bool all = true;
    for (size_t i = 0; i < cuts.size(); ++i) {
        char* const g = list + 0x1C0 * i;
        Cut& x = cuts[i];
        g_cuts.erase(g);
        const bool same = at<char*>(g, 0xA0) == model && at<uint32_t>(g, 0x160) == x.start && at<uint32_t>(g, 0x168) == x.count && at<uint32_t>(g, 0x164) == x.base;
        all &= same;
        if (!same) continue;
        x.model = model;
        g_cuts.emplace(g, std::move(x));
    }
    ReleaseSRWLockExclusive(&g_cut_lock);
    ++(all ? g_models : g_models_bad);
    return ret;
}

// ---- pedaços de cada árvore quebrada, para o desenho -----------------------------------------------------------------------
struct Slot { uint16_t round = 0; bool used = false; Inst part[kParts]; };
struct Comp { void* buffer = nullptr; uint32_t room = 0, n = 0; std::vector<uint32_t> hits; };   // buffer nosso ao lado de um do jogo: 3 listas de n
struct Consts { char* r; void* theirs; void* ours; };
inline SRWLOCK g_draw_lock = SRWLOCK_INIT;      // pode ser pega com g_lock na mão, nunca o contrário
inline std::vector<Slot> g_slots;
inline std::vector<uint32_t> g_free_slots;
inline std::unordered_map<void*, Comp> g_comps;   // por buffer de instâncias do jogo
inline std::vector<Consts> g_consts;
inline std::vector<void*> g_draw_retired;       // a soltar na próxima atualização dos carros
inline std::atomic<uint32_t> g_used_slots{0}, g_hit_comps{0};
inline std::atomic<bool> g_draw_dirty{false};   // há buffer sem uso ou a soltar

struct DrawLock {
    DrawLock() { AcquireSRWLockExclusive(&g_draw_lock); }
    ~DrawLock() { ReleaseSRWLockExclusive(&g_draw_lock); }
};

inline int take_slot() {
    DrawLock lock;
    uint32_t i;
    if (!g_free_slots.empty()) { i = g_free_slots.back(); g_free_slots.pop_back(); }
    else if (g_slots.size() < 65535) { i = uint32_t(g_slots.size()); g_slots.push_back({}); }
    else return -1;
    g_slots[i].used = true;
    ++g_used_slots;
    return int(i);
}
inline void free_slot(int i) {
    if (i < 0) return;
    DrawLock lock;
    Slot& s = g_slots[size_t(i)];
    s.used = false;
    ++s.round;
    g_free_slots.push_back(uint32_t(i));
    if (!--g_used_slots) g_draw_dirty = true;
}
inline Inst hidden(const Inst& o, int slot) {   // o que fica na lista do jogo no lugar da árvore
    Inst n = o;
    n.scale = 0;
    n.pos[0] = uint16_t(slot);
    n.pos[1] = g_slots[size_t(slot)].round;
    n.pos[2] = kMark;
    return n;
}

inline const Consts* consts_of(const void* theirs) {
    for (const Consts& c : g_consts) if (c.theirs == theirs) return &c;
    return nullptr;
}

// Logo depois que o jogo mandou a lista de um grupo para a placa de vídeo, na mesma thread e no mesmo contexto.
inline void upload_parts(char* group, char* ctx) {
    if (!g_used_slots.load(std::memory_order_relaxed) && !g_hit_comps.load(std::memory_order_relaxed)) return;
    void* const theirs = at<void*>(group, 0x60);
    const Inst* const list = at<const Inst*>(group, 0x48);
    const int n = at<int>(group, 0x40);
    if (!theirs || !list || n <= 0 || at<size_t>(group, 0x50) != sizeof(Inst)) return;
    DrawLock lock;
    static std::vector<std::pair<uint32_t, uint32_t>> found;   // lugar na lista, pedaços (protegido por g_draw_lock)
    found.clear();
    for (int i = 0; i < n; ++i) {
        const Inst& x = list[i];
        if (x.scale || x.pos[2] != kMark || x.pos[0] >= g_slots.size()) continue;
        const Slot& s = g_slots[x.pos[0]];
        if (s.used && s.round == x.pos[1]) found.push_back({uint32_t(i), x.pos[0]});
    }
    const auto it = g_comps.find(theirs);
    if (found.empty()) {
        if (it != g_comps.end() && !it->second.hits.empty()) { it->second.hits.clear(); --g_hit_comps; }
        return;
    }
    Comp& c = it != g_comps.end() ? it->second : g_comps[theirs];
    if (!c.hits.empty()) { c.hits.clear(); --g_hit_comps; }
    const uint32_t need = uint32_t(n) * kParts;
    if (c.room < need) {
        void* fresh = nullptr;
        void* const device = at<void*>(g_base, kDevice);
        const uint32_t room = (need + need / 2 + 191) / 192 * 192;
        if (device) reinterpret_cast<MakeFn>(g_base + kMakeBuffer)(device, &fresh, room, sizeof(Inst), nullptr, 2, 0x10000, "FH3DevMenu_TreeParts");
        if (!fresh) { ++g_failed; return; }
        if (c.buffer) { g_draw_retired.push_back(c.buffer); g_draw_dirty = true; }
        c.buffer = fresh;
        c.room = room;
    }
    struct { void* p; uint64_t pitch; } to{};
    using MapFn = int (*)(void* ctx, void* buffer, uint32_t sub, uint32_t kind, uint32_t flags, void* out);
    using UnmapFn = void (*)(void* ctx, void* buffer, uint32_t sub);
    if (at<MapFn>(ctx, 0x450)(ctx, c.buffer, 0, 4, 0, &to) < 0 || !to.p) { ++g_failed; return; }
    std::memset(to.p, 0, size_t(need) * sizeof(Inst));   // escala 0: os outros lugares não aparecem
    for (const auto& h : found) {
        for (int k = 0; k < kParts; ++k) static_cast<Inst*>(to.p)[size_t(k) * uint32_t(n) + h.first] = g_slots[h.second].part[k];
        c.hits.push_back(h.first);
    }
    at<UnmapFn>(ctx, 0x458)(ctx, c.buffer, 0);
    c.n = uint32_t(n);
    ++g_hit_comps;
    ++g_uploads;
}

// ---- desenho ------------------------------------------------------------------------------------------------------------
struct Item { char b[0x38]; };                  // item de desenho do jogo
struct Node { const Item* item; const Node* next; };
inline thread_local const void* t_mesh = nullptr;   // malha cujo trecho de triângulos está trocado nesta thread
inline thread_local Span t_span{};

struct Plan {
    std::vector<Item> items;                    // kParts cópias de cada item com árvore quebrada, agrupadas por pedaço
    std::vector<Node> nodes;
    std::vector<Span> part[kParts];
    size_t each = 0;
};
// false: nada quebrado nesta lista (quase sempre).
inline bool plan_parts(const Node* list, const void* mesh, Plan* p, Cut* cut) {
    if (!g_hit_comps.load(std::memory_order_relaxed)) return false;
    AcquireSRWLockShared(&g_draw_lock);
    for (int turn = 0; list && turn < 100000; list = list->next, ++turn) {
        char* const i = const_cast<char*>(list->item->b);
        const auto it = g_comps.find(at<void*>(i, 0x18));
        if (it == g_comps.end() || it->second.hits.empty()) continue;
        const Comp& c = it->second;
        const uint32_t start = at<uint32_t>(i, 4), count = at<uint32_t>(i, 8);
        if (start >= c.n || count > c.n - start) continue;
        const auto lo = std::lower_bound(c.hits.begin(), c.hits.end(), start), hi = std::lower_bound(lo, c.hits.end(), start + count);
        if (lo == hi) continue;
        const Consts* const wide = consts_of(at<void*>(i, 0x20));
        if (!wide) { ++g_no_consts; continue; }
        Item x = *list->item;                   // mesma ordem na lista: o número de cada árvore no desenho continua o mesmo
        at<void*>(x.b, 0x18) = c.buffer;
        at<void*>(x.b, 0x20) = wide->ours;
        at<uint32_t>(x.b, 8) = *(hi - 1) - start + 1;
        for (uint32_t k = 0; k < kParts; ++k) { at<uint32_t>(x.b, 4) = start + k * c.n; p->items.push_back(x); }
    }
    ReleaseSRWLockShared(&g_draw_lock);
    if (p->items.empty()) return false;
    p->each = p->items.size() / kParts;
    p->nodes.resize(p->items.size());
    for (size_t k = 0; k < kParts; ++k)
        for (size_t j = 0; j < p->each; ++j)
            p->nodes[k * p->each + j] = {&p->items[j * kParts + k], j + 1 < p->each ? &p->nodes[k * p->each + j + 1] : nullptr};
    cut->model = nullptr;
    AcquireSRWLockShared(&g_cut_lock);
    const auto it = g_cuts.find(mesh);
    char* const g = static_cast<char*>(const_cast<void*>(mesh));
    if (it != g_cuts.end() && at<const void*>(g, 0xA0) == it->second.model && at<uint32_t>(g, 0x160) == it->second.start && at<uint32_t>(g, 0x168) == it->second.count) *cut = it->second;
    ReleaseSRWLockShared(&g_cut_lock);
    return true;
}
// Chama draw(lista, trecho) para cada pedaço. Modelo que não foi dividido: a árvore inteira segue o pedaço de baixo.
template <class F> void draw_parts(const Plan& p, const Cut& cut, const void* mesh, F draw) {
    if (!cut.model) { ++g_whole_draws; draw(&p.nodes[0], Span{0, 0}); return; }
    for (size_t k = 0; k < kParts; ++k)
        for (const Span& s : cut.part[k]) {
            t_mesh = mesh;
            t_span = s;
            draw(&p.nodes[k * p.each], s);
            t_mesh = nullptr;
            ++g_part_draws;
        }
}

using U = uint64_t;
using Draw1Fn = U (*)(U, U, U, U, U, U, U, U, U);
using Draw2Fn = U (*)(U, U, U, U, U, U, U);
using Draw3Fn = U (*)(U, U, U, U, U, U, U);
inline Draw1Fn g_draw1 = nullptr;
inline Draw2Fn g_draw2 = nullptr;
inline Draw3Fn g_draw3 = nullptr;

inline U draw1_detour(U self, U b, U c, U mesh, U e, U f, U g, U list, U state) {
    Plan p;
    Cut cut;
    if (!list || !plan_parts(reinterpret_cast<const Node*>(list), reinterpret_cast<const void*>(mesh), &p, &cut)) return g_draw1(self, b, c, mesh, e, f, g, list, state);
    // state é um shared_ptr passado por valor: o jogo solta uma referência em cada chamada (game+0x1E6D235)
    struct { U p, count; } own{at<U>(reinterpret_cast<void*>(state), 0), at<U>(reinterpret_cast<void*>(state), 8)}, pass;
    volatile long* const refs = own.count ? reinterpret_cast<volatile long*>(own.count + 8) : nullptr;
    if (refs) InterlockedIncrement(refs);       // a nossa, até o fim
    const U ret = g_draw1(self, b, c, mesh, e, f, g, list, state);
    draw_parts(p, cut, reinterpret_cast<const void*>(mesh), [&](const Node* n, Span) {
        if (refs) InterlockedIncrement(refs);
        pass = own;
        g_draw1(self, b, c, mesh, e, f, g, reinterpret_cast<U>(n), reinterpret_cast<U>(&pass));
    });
    if (refs) {                                 // solta a nossa do mesmo jeito que o jogo
        void* const o = reinterpret_cast<void*>(own.count);
        if (InterlockedDecrement(refs) == 0) {
            (*reinterpret_cast<void (***)(void*)>(o))[0](o);
            if (InterlockedDecrement(refs + 1) == 0) (*reinterpret_cast<void (***)(void*)>(o))[1](o);
        }
    }
    return ret;
}
// Aqui o trecho de triângulos vem pronto no próprio objeto (+0xC quantos, +0x10 a partir de qual).
inline U draw2_detour(U self, U b, U c, U mesh, U list, U f, U g) {
    Plan p;
    Cut cut;
    const U ret = g_draw2(self, b, c, mesh, list, f, g);
    if (!list || !plan_parts(reinterpret_cast<const Node*>(list), reinterpret_cast<const void*>(mesh), &p, &cut)) return ret;
    alignas(16) char copy[0xB8];
    std::memcpy(copy, reinterpret_cast<const void*>(self), sizeof copy);
    const uint32_t start = at<uint32_t>(copy, 0x10);
    if (at<uint32_t>(copy, 0xC) != cut.count) cut.model = nullptr;
    draw_parts(p, cut, reinterpret_cast<const void*>(mesh), [&](const Node* n, Span s) {
        if (s.count) { at<uint32_t>(copy, 0xC) = s.count; at<uint32_t>(copy, 0x10) = start + (s.first - cut.start); }
        g_draw2(reinterpret_cast<U>(copy), b, c, mesh, reinterpret_cast<U>(n), f, g);
    });
    return ret;
}
inline U draw3_detour(U self, U b, U c, U mesh, U e, U list, U g) {
    Plan p;
    Cut cut;
    const U ret = g_draw3(self, b, c, mesh, e, list, g);
    if (!list || !plan_parts(reinterpret_cast<const Node*>(list), reinterpret_cast<const void*>(mesh), &p, &cut)) return ret;
    draw_parts(p, cut, reinterpret_cast<const void*>(mesh), [&](const Node* n, Span) { g_draw3(self, b, c, mesh, e, reinterpret_cast<U>(n), g); });
    return ret;
}

using RangeFn = void* (*)(void* mesh, uint8_t* wide, uint32_t* count, uint32_t* offset, uint32_t* start, uint32_t* base, uint64_t* buffer);
inline RangeFn g_range = nullptr;
inline void* range_detour(void* mesh, uint8_t* wide, uint32_t* count, uint32_t* offset, uint32_t* start, uint32_t* base, uint64_t* buffer) {
    void* const ret = g_range(mesh, wide, count, offset, start, base, buffer);
    if (t_mesh && t_mesh == mesh) {
        if (count) *count = t_span.count;
        if (start) *start = t_span.first;
    }
    return ret;
}
using Range3Fn = U (*)(void* mesh, void* ctx, uint32_t* count, uint32_t* start, uint32_t* base);
inline Range3Fn g_range3 = nullptr;
inline U range3_detour(void* mesh, void* ctx, uint32_t* count, uint32_t* start, uint32_t* base) {
    const U ret = g_range3(mesh, ctx, count, start, base);
    if (t_mesh && t_mesh == mesh) { *count = t_span.count; *start = t_span.first; }
    return ret;
}

// ---- constantes ----------------------------------------------------------------------------------------------------------
// Na montagem de um pedaço de cenário com árvores (build_detour): r e a caixa dele.
inline thread_local char* t_build = nullptr;
inline thread_local const char* t_box = nullptr;   // D: caixa em +0xD0 e +0xE0

inline bool widen(char* data, size_t stride, size_t n, const float* box) {
    for (size_t i = 0; i < n; ++i)
        if (std::memcmp(data + stride * i + 0x10, box, 12) != 0 || std::memcmp(data + stride * i + 0x20, box + 4, 12) != 0) return false;
    for (size_t i = 0; i < n; ++i) {
        float* const v = reinterpret_cast<float*>(data + stride * i);
        const float* const next = i + 1 < n ? reinterpret_cast<const float*>(data + stride * (i + 1)) : nullptr;
        // aparece desde sempre; some só no fim do último nível de detalhe (os outros são trocados pelo jogo, um pelo outro)
        const bool last = !next || !(next[0x40 / 4] > v[0x40 / 4] && next[0x40 / 4] <= v[0x44 / 4] + 1);
        for (int j = 0; j < 3; ++j) { v[4 + j] -= kWide; v[8 + j] += kWide; }
        v[0] = -2;
        v[1] = -1;
        if (!last) { v[2] = 2e9f; v[3] = 1e9f; }
    }
    return true;
}

using ConstsFn = void (*)(char* list);
using MakeConstsFn = void* (*)(void* device, void** out, uint64_t size, const void* const* data, uint32_t, uint32_t, const char* name, uint32_t);
inline ConstsFn g_make_consts = nullptr;
inline void consts_detour(char* list) {
    std::vector<char> copy;
    if (t_build && list == t_build + 0xD70 && !list[0x18] && at<char*>(list, 0x10) && !at<void*>(list, 0x20)) {
        const size_t stride = at<size_t>(list, 0), n = at<size_t>(list, 8);
        if (stride >= 0x80 && stride <= 0x1000 && n && n < 4096) {
            copy.assign(at<char*>(list, 0x10), at<char*>(list, 0x10) + stride * n);
            if (!widen(copy.data(), stride, n, reinterpret_cast<const float*>(t_box + 0xD0))) { copy.clear(); ++g_no_consts; }
        }
    }
    g_make_consts(list);
    void* const theirs = at<void*>(list, 0x20);
    void* const device = at<void*>(g_base, kDevice);
    if (copy.empty() || !theirs || !device) return;
    const void* const data[2] = {copy.data(), nullptr};
    void* ours = nullptr;
    reinterpret_cast<MakeConstsFn>(g_base + kMakeConsts)(device, &ours, copy.size(), data, 0, 0, "FH3DevMenu_TreeParts", 0x14);
    if (!ours) { ++g_no_consts; return; }
    DrawLock lock;
    g_consts.push_back({t_build, theirs, ours});
}
inline bool has_consts(const char* r) {
    AcquireSRWLockShared(&g_draw_lock);
    bool ok = false;
    for (const Consts& c : g_consts) ok |= c.r == r;
    ReleaseSRWLockShared(&g_draw_lock);
    return ok;
}

// Um pedaço de cenário vai embora: esquece os buffers dele.
inline void forget_draw(char* r) {
    DrawLock lock;
    std::erase_if(g_consts, [&](const Consts& c) {
        if (c.r != r) return false;
        g_draw_retired.push_back(c.ours);
        g_draw_dirty = true;
        return true;
    });
    if (g_comps.empty()) return;
    for (char* g = at<char*>(r, 0x788); g && g < at<char*>(r, 0x790); g += 0x68) {
        const auto it = g_comps.find(at<void*>(g, 0x60));
        if (it == g_comps.end()) continue;
        if (!it->second.hits.empty()) --g_hit_comps;
        if (it->second.buffer) { g_draw_retired.push_back(it->second.buffer); g_draw_dirty = true; }
        g_comps.erase(it);
    }
}
// O que já pode ser solto (o chamador espera o quadro em andamento). Sem nenhuma árvore quebrada, os buffers dos pedaços também vão.
inline void collect_draw(std::vector<void*>* out) {
    if (!g_draw_dirty.load(std::memory_order_relaxed)) return;
    DrawLock lock;
    if (!g_used_slots) {
        for (auto& [k, c] : g_comps) if (c.buffer) g_draw_retired.push_back(c.buffer);
        g_comps.clear();
        g_hit_comps = 0;
    }
    out->swap(g_draw_retired);
    g_draw_dirty = false;
}

}  // namespace trees
