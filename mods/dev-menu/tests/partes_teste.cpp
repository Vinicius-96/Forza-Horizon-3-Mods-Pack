// Teste fora do jogo das árvores que se partem em três (1.28.0). Usa o cenário de mentira de arvores_teste.cpp.
// Uso: partes_teste <amostra.bin> <pasta com .modelbin> <parte>
//   j: seleção, envio e desenho com o CÓDIGO REAL do jogo (pasta = caminho do exe); f: sem desenho, volta a cair inteira
//   m: divisão dos modelos reais; x: modelos estragados; d: desenho; 0, 1, 2: física de frente, de ré e de lado; r: volta, som e limites; t: várias threads
#define main arvores_main
#include "arvores_teste.cpp"
#undef main
#include <array>
#include <filesystem>
#include <set>
#include <random>

struct CBuf { void** vt; std::atomic<int> refs; std::vector<char> data; };
static std::atomic<int> g_calive{0};
static uint32_t c_add(void* o) { return uint32_t(++static_cast<CBuf*>(o)->refs); }
static uint32_t c_rel(void* o) { CBuf* b = static_cast<CBuf*>(o); const int n = --b->refs; if (n < 0) { puts("FALHA referência a mais"); exit(2); } if (!n) { --g_calive; delete b; } return uint32_t(n); }
static void* c_vt[3] = {nullptr, (void*)c_add, (void*)c_rel};
static CBuf* cbuf(const void* p, size_t n) { ++g_calive; CBuf* b = new CBuf{c_vt, {1}, std::vector<char>(n)}; if (p) memcpy(b->data.data(), p, n); return b; }
static void* make2(void* dev, void** out, uint32_t n, uint32_t stride, const void* d, uint32_t a, uint32_t b, const char* nm) {
    if (d) return make(dev, out, n, stride, d, a, b, nm);
    if (stride != 24 || a != 2 || b != 0x10000) { puts("FALHA argumentos do buffer"); exit(2); }
    *out = cbuf(nullptr, size_t(n) * 24); return out;
}
static void* make_consts(void*, void** out, uint64_t n, const void* const* d, uint32_t a, uint32_t b, const char*, uint32_t k) { if (a || b || k != 0x14 || d[1]) { puts("FALHA argumentos das constantes"); exit(2); } *out = cbuf(d[0], n); return out; }
static void fake_consts(char* l) { at<void*>(l, 0x20) = cbuf(at<char*>(l, 0x10), at<size_t>(l, 0) * at<size_t>(l, 8)); free(at<char*>(l, 0x10)); at<char*>(l, 0x10) = nullptr; l[0x18] = 1; }
static void jump(uint32_t rva, void* to) { unsigned char* q = (unsigned char*)g_base + rva; q[0] = 0x48; q[1] = 0xB8; memcpy(q + 2, &to, 8); q[10] = 0xFF; q[11] = 0xE0; }

// cada camada 3D: um grupo com todas as árvores dela, na ordem, e dois níveis de detalhe
static void* build2(char* r, char* d, uint32_t a, uint32_t b) {
    std::vector<size_t> n; for (char* c = at<char*>(d, 0xA0); c < at<char*>(d, 0xA8); c += 0x70) n.push_back(size_t(at<char*>(c, 8) - at<char*>(c, 0)) / 32);
    fake_build(r, d, a, b);
    if (n.empty()) return r;
    char* l = r + 0xD70; const size_t cn = 2; at<size_t>(l, 0) = 0x100; at<size_t>(l, 8) = cn; char* q = zeros(0x100 * cn); at<char*>(l, 0x10) = q;
    for (size_t i = 0; i < cn; ++i) { float* v = (float*)(q + 0x100 * i); const float nr = i ? 60.f : 0.f, fr = i ? 300.f : 70.f; v[0] = nr; v[1] = nr + 10; v[2] = fr; v[3] = fr - 10; memcpy(v + 4, d + 0xD0, 32); v[12] = 1; v[16] = nr; v[17] = fr; }
    consts_detour(l);
    char* g = zeros(0x68 * n.size()); at<char*>(r, 0x788) = g; at<char*>(r, 0x790) = g + 0x68 * n.size();
    for (size_t i = 0; i < n.size(); ++i) { char* e = g + 0x68 * i; at<int>(e, 0x40) = 0; at<void*>(e, 0x48) = malloc(24 * n[i] + 1); at<size_t>(e, 0x50) = 24; at<void*>(e, 0x60) = cbuf(nullptr, 24 * n[i] + 1); }
    return r;
}
static void* destroy2(char* r, uint32_t f) {
    for (char* e = at<char*>(r, 0x788); e < at<char*>(r, 0x790); e += 0x68) { free(at<void*>(e, 0x48)); c_rel(at<void*>(e, 0x60)); }
    if (at<void*>(r, 0xD90)) c_rel(at<void*>(r, 0xD90));
    return fake_destroy(r, f);
}
static int g_maps;
static int fake_map(void*, void* b, uint32_t s, uint32_t k, uint32_t f, void* out) { if (s || k != 4 || f) { puts("FALHA map"); exit(2); } ++g_maps; auto& v = static_cast<CBuf*>(b)->data; memset(v.data(), 0xCC, v.size()); at<void*>(out, 0) = v.data(); return 0; }
static void fake_unmap(void*, void*, uint32_t) { --g_maps; }

// ---- modelos -------------------------------------------------------------------------------------------------------------
struct Loaded { std::vector<char> gs; char model[0x200]; std::vector<std::array<uint32_t, 5>> meshes; };
static Loaded* g_now_loading; static std::vector<std::array<uint32_t, 5>> meshes_of(const char* d, size_t n) {
    std::vector<std::array<uint32_t, 5>> r; uint32_t k; memcpy(&k, d + 16, 4);
    for (uint32_t i = 0; i < k; ++i) { uint32_t t, o, s; memcpy(&t, d + 20 + 24 * i, 4); memcpy(&o, d + 32 + 24 * i, 4); memcpy(&s, d + 36 + 24 * i, 4); if (t != tag4("Mesh") || o + 57 > n) continue; uint32_t v[4]; memcpy(v, d + o + 25, 16); r.push_back({v[0], v[2], v[1], 0, 0}); }
    return r; }
static void* fake_load(char* m, void*, char*, void*, uint64_t, uint64_t, uint64_t, uint64_t) {
    Loaded& l = *g_now_loading; l.gs.assign(0x1C0 * l.meshes.size() + 1, 0); at<char*>(m, 0x98) = l.gs.data(); at<size_t>(m, 0xA0) = l.meshes.size();
    for (size_t i = 0; i < l.meshes.size(); ++i) { char* g = l.gs.data() + 0x1C0 * i; at<char*>(g, 0xA0) = m; at<uint32_t>(g, 0x160) = l.meshes[i][0]; at<uint32_t>(g, 0x168) = l.meshes[i][1]; at<uint32_t>(g, 0x164) = l.meshes[i][2]; }
    return m; }
static std::vector<char> slurp(const std::filesystem::path& p) { FILE* f = _wfopen(p.c_str(), L"rb"); std::vector<char> v(size_t(std::filesystem::file_size(p))); fread(v.data(), 1, v.size(), f); fclose(f); return v; }
static void load_model(char* file, size_t n, Loaded* l) { alignas(8) char bundle[0x40] = {}; uint32_t hs; memcpy(&hs, file + 8, 4); at<char*>(bundle, 0x18) = file; at<char*>(bundle, 0x20) = file + 20; at<char*>(bundle, 0x28) = file + hs; memcpy(bundle + 0x30, file + 16, 4); l->meshes = meshes_of(file, n); g_now_loading = l; load_detour(l->model, nullptr, bundle, nullptr, 0, 0, 0, 0); }

static int models(const char* dir) {
    g_load = &fake_load; int files = 0, trees_ = 0, same = 0, cover = 0, right = 0, outside = 0, three = 0; size_t total_tri = 0; double spent = 0, worst = 0;
    for (auto& e : std::filesystem::directory_iterator(dir)) {
        const auto was = slurp(e.path()); auto now = was; auto* l = new Loaded{}; const uint32_t before = g_models; const double t0 = clock_now(); load_model(now.data(), now.size(), l); const double dt = clock_now() - t0; spent += dt; worst = std::max(worst, dt); ++files;
        if (g_models == before) { ck((e.path().filename().string() + ": não é árvore, fica igual").c_str(), e.path().filename().string().rfind("australia", 0) == 0 ? true : now == was); same += now == was; continue; }
        ++trees_; uint32_t k; memcpy(&k, was.data() + 16, 4); size_t io = 0, is = 0, po = 0; for (uint32_t i = 0; i < k; ++i) { uint32_t h[6]; memcpy(h, was.data() + 20 + 24 * i, 24); if (h[0] == tag4("IndB")) io = h[3] + 16, is = h[4] - 16; if (h[0] == tag4("VerB")) for (uint32_t m = 0; m < (h[1] >> 16); ++m) { uint32_t t; memcpy(&t, was.data() + h[2] + 8 * m, 4); uint16_t o; memcpy(&o, was.data() + h[2] + 8 * m + 6, 2); int32_t id; memcpy(&id, was.data() + h[2] + 8 * m + o, 4); if (t == tag4("Id  ") && id == -1) po = h[3] + 16; } }
        bool ok_rest = !memcmp(was.data(), now.data(), io) && !memcmp(was.data() + io + is, now.data() + io + is, was.size() - io - is); bool ok_same = ok_rest, ok_cover = true, ok_right = true; uint32_t part_n[3] = {};
        float top = 0; std::vector<std::array<float, 3>> geo; uint32_t mi = 0; for (uint32_t i = 0; i < k; ++i) { uint32_t h[6]; memcpy(h, was.data() + 20 + 24 * i, 24); if (h[0] != tag4("Mesh")) continue; const char* m = was.data() + h[3]; float sy, ty; memcpy(&sy, m + h[4] - 28, 4); memcpy(&ty, m + h[4] - 12, 4); top = std::max(top, sy + ty); int32_t base; memcpy(&base, m + 29, 4); uint32_t n; memcpy(&n, m + 53, 4); float v0 = 0; for (uint32_t j = 0; j < n; ++j) { int32_t id; memcpy(&id, m + 57 + 16 * j, 4); uint32_t o; memcpy(&o, m + 69 + 16 * j, 4); if (id == -1) v0 = float(int(o / 8) + base); } geo.push_back({sy, ty, v0}); }
        for (auto& me : l->meshes) { const char* g = l->gs.data() + 0x1C0 * mi; const auto it = g_cuts.find(g); if (it == g_cuts.end()) { ok_cover = false; break; } const Cut& c = it->second; using T = std::array<uint16_t, 3>; std::multiset<T> a, b; std::vector<int> seen(me[1], 0);
            for (uint32_t t = 0; t < me[1]; t += 3) { T x, y; memcpy(&x, was.data() + io + 2 * (me[0] + t), 6); memcpy(&y, now.data() + io + 2 * (me[0] + t), 6); a.insert(x); b.insert(y); } ok_same &= a == b; total_tri += me[1] / 3;
            for (int p = 0; p < 3; ++p) for (auto& s : c.part[p]) { part_n[p] += s.count; for (uint32_t t = 0; t < s.count; ++t) { if (s.first + t < me[0] || s.first + t >= me[0] + me[1]) { ok_cover = false; break; } ++seen[s.first + t - me[0]]; }
                for (uint32_t t = 0; t < s.count; t += 3) { float y = 0; for (int q = 0; q < 3; ++q) { uint16_t ix; memcpy(&ix, now.data() + io + 2 * (s.first + t + q), 2); int16_t sn; memcpy(&sn, now.data() + po + 8 * (int(geo[mi][2]) + ix) + 2, 2); y += sn / 32767.f * geo[mi][0] + geo[mi][1]; } const float z = y / 3 / top * 3; const int w = z < 1 ? 0 : z < 2 ? 1 : 2; if (w != p && fabsf(z - roundf(z)) > 1e-4f) ok_right = false; } }
            for (int s : seen) ok_cover &= s == 1; ++mi; }
        same += ok_same; cover += ok_cover; right += ok_right; three += (part_n[0] && part_n[1] && part_n[2]) || top < kSplitHeight; if (!(part_n[0] && part_n[1] && part_n[2])) printf("  %s: altura %.2f m, triângulos por terço %u %u %u\n", e.path().filename().string().c_str(), top, part_n[0] / 3, part_n[1] / 3, part_n[2] / 3); if (!ok_same || !ok_cover || !ok_right) { ++outside; printf("  ruim: %s %d %d %d\n", e.path().filename().string().c_str(), ok_same, ok_cover, ok_right); }
    }
    printf("  %d arquivos, %d de árvore (%d com triângulos nos três pedaços), %zu triângulos; %.2f ms por modelo, pior %.2f ms; recusados %u\n", files, trees_, three, total_tri, spent / files * 1e3, worst * 1e3, g_models_bad.load());
    ck("todos os modelos de árvore foram divididos", trees_ >= 75 && !g_models_bad); ck("mesmos triângulos, nada mais mudou", same >= trees_ && !outside); ck("os três pedaços cobrem cada malha, sem repetir", cover == trees_); ck("cada triângulo no seu terço da altura", right == trees_); ck("os três pedaços têm o que desenhar", three == trees_);
    return 0;
}
static int broken_models(const char* dir) {   // arquivo estragado: não pode ler nem escrever fora (a página seguinte é proibida)
    g_load = [](char* m, void*, char*, void*, uint64_t, uint64_t, uint64_t, uint64_t) -> void* { return m; }; std::mt19937 rnd(5); std::vector<std::vector<char>> all; for (auto& e : std::filesystem::directory_iterator(dir)) if (std::filesystem::file_size(e.path()) < 300000) all.push_back(slurp(e.path()));
    int turns = 0, still = 0; const double t0 = clock_now(); while (clock_now() - t0 < 25) { const auto& o = all[rnd() % all.size()]; const size_t pages = (o.size() + 4095) / 4096; char* p = (char*)VirtualAlloc(nullptr, (pages + 1) * 4096, MEM_RESERVE, PAGE_NOACCESS); VirtualAlloc(p, pages * 4096, MEM_COMMIT, PAGE_READWRITE); char* d = p + pages * 4096 - o.size(); memcpy(d, o.data(), o.size()); uint32_t hs, bn; memcpy(&hs, d + 8, 4); memcpy(&bn, d + 16, 4);
        const uint32_t size0 = uint32_t(o.size()); for (int k = 1 + rnd() % 3; k--;) { const uint32_t b = rnd() % bn; uint32_t mo; memcpy(&mo, o.data() + 20 + 24 * b + 12, 4); const int where = rnd() % 3; const uint32_t at_ = where == 0 ? 20 + rnd() % (hs - 20) : where == 1 ? 20 + 24 * b + rnd() % 24 : mo + rnd() % 120; if (at_ + 4 > size0) continue; if (rnd() & 1) d[at_] = char(rnd()); else { const uint32_t v = rnd() & 1 ? 0xFFFFFFFF - rnd() % 64 : rnd() % 2 ? size0 - rnd() % 64 : rnd(); memcpy(d + at_, &v, 4); } }
        alignas(8) char bundle[0x40] = {}, model[0x200] = {}; at<char*>(bundle, 0x18) = d; at<char*>(bundle, 0x20) = d + 20; at<char*>(bundle, 0x28) = d + hs; at<uint32_t>(bundle, 0x30) = bn; const uint32_t bad = g_models_bad; load_detour(model, nullptr, bundle, nullptr, 0, 0, 0, 0); still += g_models_bad == bad; ++turns; VirtualFree(p, 0, MEM_RELEASE); }
    // memória só de leitura
    { const auto& o = all[0]; char* p = (char*)VirtualAlloc(nullptr, o.size(), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); memcpy(p, o.data(), o.size()); DWORD x; VirtualProtect(p, o.size(), PAGE_READONLY, &x); alignas(8) char bundle[0x40] = {}, model[0x200] = {}; uint32_t hs; memcpy(&hs, p + 8, 4); at<char*>(bundle, 0x18) = p; at<char*>(bundle, 0x20) = p + 20; at<char*>(bundle, 0x28) = p + hs; memcpy(bundle + 0x30, p + 16, 4); const uint32_t bad = g_models_bad; load_detour(model, nullptr, bundle, nullptr, 0, 0, 0, 0); ck("cópia só de leitura: não escreve", !memcmp(p, o.data(), o.size())); (void)bad; }
    printf("  %d arquivos estragados, %d recusados\n", turns, turns - still); ck("arquivos estragados não derrubam nada", turns > 500); return 0;
}

// ---- cenário e desenho -----------------------------------------------------------------------------------------------------
static std::map<uint32_t, Piece> ps; static std::map<uint32_t, char*> rs; static std::vector<Vec3> tris;
static bool setup(const char* file) {
    FILE* f = fopen(file, "rb"); if (!f) return false; uint32_t n; fread(&n, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i) { uint32_t id; char nm[48]; Src s; fread(&id, 4, 1, f); fread(nm, 48, 1, f); fread(s.box, 32, 1, f); fread(&s.n, 4, 1, f); s.name = nm; s.raw.resize(32 * s.n); fread(s.raw.data(), 32, s.n, f); Piece& p = ps[id]; memcpy(p.box, s.box, 32); if (s.n) (s.name.rfind("australia", 0) == 0 ? p.img : p.tri).push_back(s); }
    fread(&n, 4, 1, f); std::vector<float> tv(9 * n); fread(tv.data(), 36, n, f); fclose(f); for (uint32_t i = 0; i < n; ++i) { const float* v = &tv[9 * i]; tris.push_back({(v[0] + v[3] + v[6]) / 3, (v[1] + v[4] + v[7]) / 3, (v[2] + v[5] + v[8]) / 3}); }
    g_build = (BuildFn)&build2; g_destroy = (DestroyFn)&destroy2; g_make_consts = &fake_consts; g_now = &fake_now; g_mesh = &fake_mesh; g_on = true; g_can_split = true; ++g_models; jump(kMakeBuffer, (void*)&make2); jump(kMakeConsts, (void*)&make_consts);
    for (auto& [id, p] : ps) rs[id] = load(p); size_t w = 0, t = 0; for (auto& l : g_layers) if (!l->image) { ++t; w += l->wide; }
    printf("  camadas 3D %zu, prontas para pedaços %zu; recusadas %u\n", t, w, g_failed.load()); ck("todo modelo 3D pode ser desenhado em pedaços", w == t && t > 300 && !g_no_consts && g_failed == 0); return true;
}
alignas(16) static char g_ctx[0x800];
struct Shot { const void* mesh; uint32_t first, count; Vec3 pos; Inst inst; uint32_t id; const void* consts; };
static std::vector<Shot> g_shots; static const char* g_mesh_obj; static std::atomic<long> g_state_live{0}; static int g_calls;
static void shoot(const Node* l, uint32_t first, uint32_t count) { for (; l; l = l->next) { char* i = const_cast<char*>(l->item->b); const CBuf* v = at<CBuf*>(i, 0x18); const CBuf* c = at<CBuf*>(i, 0x20); const float* k = (const float*)(c->data.data() + 16 * at<uint32_t>(i, 0x30)); const uint32_t s = at<uint32_t>(i, 4), n = at<uint32_t>(i, 8); if ((s + n) * 24 > v->data.size() || at<uint32_t>(i, 0xC) != 24 || at<uint32_t>(i, 0x34) != 16) { puts("FALHA item fora do buffer"); exit(2); }
    for (uint32_t j = 0; j < n; ++j) { Inst x; memcpy(&x, v->data.data() + 24 * (s + j), 24); if (!x.scale) continue; g_shots.push_back({g_mesh_obj, first, count, {k[4] + (k[8] - k[4]) * x.pos[0] / 65535, k[5] + (k[9] - k[5]) * x.pos[1] / 65535, k[6] + (k[10] - k[6]) * x.pos[2] / 65535}, x, j, c}); } } }
static void* fake_range(void* m, uint8_t* w, uint32_t* c, uint32_t* o, uint32_t* s, uint32_t* b, uint64_t*) { char* g = (char*)m; if (w) *w = 0; if (c) *c = at<uint32_t>(g, 0x168); if (o) *o = 0; if (s) *s = at<uint32_t>(g, 0x160); if (b) *b = at<uint32_t>(g, 0x164); return m; }
static U fake_range3(void* m, void*, uint32_t* c, uint32_t* s, uint32_t* b) { fake_range(m, nullptr, c, nullptr, s, b, nullptr); return 7; }
struct State { void** vt; long uses, weak; }; static void* st_vt[2] = {(void*)+[](void*) { ++g_state_live; }, (void*)+[](void*) { g_state_live += 100; }};
static U fd1(U self, U, U, U mesh, U e, U, U, U list, U st) { if (self != 11 || e != 5) exit(3); ++g_calls; uint32_t c, s, b; range_detour((void*)mesh, nullptr, &c, nullptr, &s, &b, nullptr); shoot((const Node*)list, s, c); State* o = (State*)at<U>((void*)st, 8); if (o && !--o->uses) { ((void (*)(void*))o->vt[0])(o); if (!--o->weak) ((void (*)(void*))o->vt[1])(o); } return 41; }
static U fd2(U self, U, U, U, U list, U, U) { ++g_calls; shoot((const Node*)list, at<uint32_t>((void*)self, 0x10), at<uint32_t>((void*)self, 0xC)); return 42; }
static U fd3(U self, U, U, U mesh, U e, U list, U) { if (self != 13 || e != 5) exit(3); ++g_calls; uint32_t c, s, b; range3_detour((void*)mesh, nullptr, &c, &s, &b); shoot((const Node*)list, s, c); return 43; }

static int drawing() {
    g_draw1 = &fd1; g_draw2 = &fd2; g_draw3 = &fd3; g_range = &fake_range; g_range3 = &fake_range3; at<void*>(g_ctx, 0x450) = (void*)&fake_map; at<void*>(g_ctx, 0x458) = (void*)&fake_unmap; const Vec3 away{9e4f, 0, 0};
    alignas(8) static char mesh[0x1C0], plain[0x1C0], model[0x200]; for (char* m : {mesh, plain}) { at<char*>(m, 0xA0) = model; at<uint32_t>(m, 0x160) = 300; at<uint32_t>(m, 0x168) = 900; at<uint32_t>(m, 0x164) = 17; }
    { Cut c{model, 300, 900, 17, {}}; c.part[0] = {{300, 90}, {600, 60}}; c.part[1] = {{390, 210}}; c.part[2] = {{660, 540}}; g_cuts.emplace(mesh, c); }
    // derruba várias árvores espalhadas; um quadro completo por camada
    int felled = 0; for (size_t i = 0; i < tris.size() && felled < 60; i += tris.size() / 90) { float v[3] = {20, 0, 6}; const uint32_t was = g_splits; hit(tris[i], true, v); felled += g_splits != was; }
    printf("  derrubadas partidas: %d; corpos %zu\n", felled, g_broken.size()); ck("cada árvore vira três corpos", felled == 60 && g_broken.size() >= 180); for (int i = 0; i < 25; ++i) { T += 0.0166; frame(car_at(tris[0])); for (auto& b : g_broken) b.near_t = T; }
    const auto frame_all = [&](int kind, const char* m, int skip, std::map<const Layer*, std::vector<Shot>>* got) { bool ids = true; std::vector<Item> items; items.reserve(20000);
        for (auto& l : g_layers) { if (l->image) continue; char* g = at<char*>(l->r, 0x788) + 0x68 * l->index; const Inst* src = live3d(*l); Inst* cpu = at<Inst*>(g, 0x48); int n = 0; std::vector<uint32_t> order; for (uint32_t i = 0; i < l->orig.size(); ++i) if (!skip || (i * 7 + l->index) % 5) { cpu[n++] = src[i]; order.push_back(i); } at<int>(g, 0x40) = n; if (!n) continue; CBuf* vb = at<CBuf*>(g, 0x60); memcpy(vb->data.data(), cpu, 24 * n); upload_parts(g, g_ctx);
            // dois itens (dois níveis de detalhe) dividem a lista
            const uint32_t cut = n / 3; Item it[2]{}; for (int k = 0; k < 2; ++k) { char* i = it[k].b; at<uint32_t>(i, 4) = k ? cut : 0; at<uint32_t>(i, 8) = k ? n - cut : cut; at<uint32_t>(i, 0xC) = 24; at<void*>(i, 0x18) = vb; at<void*>(i, 0x20) = at<void*>(l->r, 0xD90); at<uint32_t>(i, 0x30) = 16 * k; at<uint32_t>(i, 0x34) = 16; } Node nd[2] = {{&it[0], &nd[1]}, {&it[1], nullptr}}; g_shots.clear(); g_mesh_obj = m; U ret = 0;
            State st{st_vt, 1, 1}; struct { U p; U c; } sp{99, (U)&st}; g_state_live = 0;
            if (kind == 1) { ret = draw1_detour(11, 0, 0, (U)m, 5, 0, 0, (U)nd, (U)&sp); ids &= ret == 41 && g_state_live == 101 && st.uses == 0 && st.weak == 0; } else if (kind == 2) { char self[0xB8] = {}; at<uint32_t>(self, 0xC) = 900; at<uint32_t>(self, 0x10) = 300; ret = draw2_detour((U)self, 0, 0, (U)m, (U)nd, 0, 0); ids &= ret == 42 && at<uint32_t>(self, 0xC) == 900; } else { ret = draw3_detour(13, 0, 0, (U)m, 5, (U)nd, 0); ids &= ret == 43; }
            (*got)[l.get()] = g_shots; if (t_mesh) ids = false; }
        return ids; };
    for (int kind = 1; kind <= 3; ++kind) { std::map<const Layer*, std::vector<Shot>> got; g_calls = 0; const bool ids = frame_all(kind, mesh, 0, &got); size_t whole = 0, parts = 0, want_whole = 0, want_parts = 0; bool place_ok = true, once = true, spans = true, count_ok = true; float off = 0, turn_off = 0;
        for (auto& [l, sh] : got) { std::map<uint32_t, const Broken*> cut_; for (auto& b : g_broken) if (b.part <= 0) for (auto& r : b.refs) if (r.layer == l) cut_[r.i] = &b; want_whole += l->orig.size() - cut_.size(); size_t here = 0; std::map<uint32_t, std::vector<const Shot*>> by; for (auto& s : sh) if (s.count == 900) ++here; else by[s.id].push_back(&s); whole += here; count_ok &= here == l->orig.size() - cut_.size();
            const uint32_t half = uint32_t(l->orig.size() / 3); for (auto& [i, b] : cut_) { ++want_parts; const uint32_t id = i < half ? i : i - half; uint32_t cover = 0; std::set<uint32_t> firsts; for (const Shot* s : by[id]) { const int k = s->first == 300 || s->first == 600 ? 0 : s->first == 390 ? 1 : 2; const Broken& q = b[k]; const float h = drawn_height(*std::find_if(b->refs.begin(), b->refs.end(), [&](const Ref& r) { return r.layer == l && r.i == i; })), at_h = h * (q.from + q.to) / 2; const Vec3 up0 = dir(l->orig[i].up), want = place(*l, l->orig[i]) + (q.foot - q.pos) + turn(q, up0) * at_h, have = s->pos + dir(s->inst.up) * at_h; if (len(want - have) > 0.05f && len(want - have) < 50) { place_ok = false; } if (len(want - have) >= 50) continue; off = std::max(off, len(want - have)); turn_off = std::max(turn_off, len(turn(q, up0) - dir(s->inst.up))); place_ok &= s->inst.scale == l->orig[i].scale; cover += s->count; once &= firsts.insert(s->first).second; ++parts; } spans &= cover == 900; } }
        printf("  desenho %d: inteiras %zu de %zu, trechos de pedaço %zu (4 por árvore: %zu), erro de posição até %.3f m, de eixo %.4f; chamadas %d\n", kind, whole, want_whole, parts, 4 * want_parts, off, turn_off, g_calls);
        ck("as outras árvores: inteiras, uma vez, no mesmo lugar", whole == want_whole && count_ok); ck("a quebrada: três pedaços que somam o modelo todo", parts == 4 * want_parts && spans && once); ck("cada pedaço no lugar do seu corpo", place_ok); ck("retorno, referências e estado certos", ids && !g_maps); }
    { std::map<const Layer*, std::vector<Shot>> got; const bool ids = frame_all(1, plain, 0, &got); size_t n = 0, want = 0; for (auto& [l, sh] : got) { n += sh.size(); want += l->orig.size(); } ck("modelo não dividido: árvore inteira, uma vez", ids && n == want); }
    { std::map<const Layer*, std::vector<Shot>> got; frame_all(1, mesh, 1, &got); size_t n = 0; for (auto& [l, sh] : got) for (auto& s : sh) n += s.count != 900; ck("só as visíveis são desenhadas", n > 0); }
    // caixa de visibilidade contém os três pedaços
    { bool ok = true; for (auto& b : g_broken) { const Broken* lead = &b - std::max(b.part, 0); for (auto& r : lead->refs) { if (r.layer->image || b.part < 0) continue; const float* v = live_bounds(*r.layer, r.i)->v; const Vec3 base = place(*r.layer, r.layer->orig[r.i]) - b.pos; for (float q : {b.from, (b.from + b.to) / 2, b.to}) { const Vec3 p = b.foot + base + b.rot[1] * (q * drawn_height(r)); ok &= p.x >= v[0] && p.y >= v[1] && p.z >= v[2] && p.x <= v[4] && p.y <= v[5] && p.z <= v[6]; } } } ck("a visibilidade cobre os três pedaços", ok); }
    // custo por quadro com as árvores à vista
    { std::map<const Layer*, std::vector<Shot>> got; const uint32_t ups = g_uploads; const double t0 = clock_now(); for (int k = 0; k < 20; ++k) for (auto& l : g_layers) if (!l->image) upload_parts(at<char*>(l->r, 0x788) + 0x68 * l->index, g_ctx); printf("  copiar os pedaços de um quadro (todas as camadas, %u com pedaços): %.3f ms\n", (g_uploads - ups) / 20, (clock_now() - t0) / 20 * 1e3); }
    g_on = false; run(6, away); std::map<const Layer*, std::vector<Shot>> got; const bool ids = frame_all(1, mesh, 0, &got); size_t n = 0, want = 0; for (auto& [l, sh] : got) { for (auto& s : sh) n += s.count == 900; want += l->orig.size(); } ck("desligar: todas inteiras de novo", ids && n == want && g_broken.empty() && pristine());
    run(6, away); ck("nenhum buffer sobrando", !g_used_slots && !g_hit_comps && g_comps.empty() && !g_work && g_alive == int(g_layers_img.load())); const int before = g_calive; for (auto& [id, r] : rs) destroy_detour(r, 1); g_on = true; T += 5; frame(car_at(away)); run(5, away); printf("  constantes e listas vivas: %d -> %d\n", before, g_calive.load()); ck("cenário descarregado: nada fica para trás", g_calive == 0 && g_consts.empty() && !g_alive); return 0;
}

// ---- física dos pedaços ------------------------------------------------------------------------------------------------------
static int physics(int way) {
    static const char* const kWay[] = {"de frente", "de ré", "de lado"}; const bool V = getenv("V"); const Vec3 away{9e4f, 0, 0}; const size_t n = tris.size(); int cases = 0, loss = 0, wrong = 0, stand = 0, wild = 0, shake = 0, near_ = 0; float deep = 0, bury = 0, flo = 0, settle = 0, sum = 0, peak = 0, apart = 0, turn_ = 0; float far_ = 0;
    for (float sp : {6.f, 12.f, 25.f, 45.f, 80.f}) for (float off : {-0.8f, -0.3f, 0.4f, 0.9f}) for (int k = 0; k < 12; ++k) { if (way && sp > 30) continue;
        g_on = false; run(0.1, away); g_on = true; T += 5; Vec3 t = tris[(size_t(k) * 7919 + 131) % n], root; if (!find(t, &root)) continue; set_land(root, (k % 3 - 1) * 0.3f, (k % 4 - 1.5f) * 0.2f, (k % 5) * 0.2f);
        const Vec3 d = {cosf(k * .7f), 0, sinf(k * .7f)}, sd = cross({0, 1, 0}, d); const float yaw = way == 0 ? 0 : way == 1 ? 3.14159f : 1.5708f, half = way == 0 ? 2.05f : way == 1 ? 2.55f : 0.97f; auto on_land = [](Vec3 p) { p.y = land_y(p.x, p.z) + 0.6f; return p; };
        Vec3 pos = on_land(root - d * (half + 0.1f) - sd * (off * (way == 2 ? 2 : 1))); float v[3] = {d.x * sp, 0, d.z * sp}, w[3] = {}; t.y = root.y + 0.5f;
        if (!contact(t, true, car_at(pos, d * sp, yaw), v, w)) continue; if (g_broken.size() != 3) { if (g_broken.size() == 1 && g_broken[0].height < kSplitHeight) continue; ++wrong; continue; }
        ++cases; loss += fabs(sqrtf(v[0] * v[0] + v[2] * v[2]) / sp - 0.97f) > 1e-3f || len({w[0], w[1], w[2]}) > 0.61f; Vec3 vel{v[0], 0, v[2]}, last[3]; for (int q = 0; q < 3; ++q) last[q] = along(g_broken[q], middle(g_broken[q])); float in = 0, big = 0; int in_part = 0; const float speed0 = len(vel); float cv = speed0;
        for (int i = 0; i < 240; ++i) { T += 0.0166; const Vec3 next = on_land(pos + vel * 0.0166f); vel.y = (next.y - pos.y) / 0.0166f; const Car c = car_at(pos, vel, yaw); vel.y = 0; frame(c); if (g_broken.size() != 3) { ++wrong; break; }
          for (int q = 0; q < 3; ++q) { const Broken& b = g_broken[q]; const Vec3 m = along(b, middle(b)); peak = std::max(peak, m.y - land_y(m.x, m.z) - middle(b) * tall(b)); for (float h = b.from * tall(b); h <= b.to * tall(b); h += 0.2f) for (const Vec3& at_pos : {pos, next}) { const Vec3 e = b.foot + b.rot[1] * h - at_pos; const float x = dot(e, c.side), y = dot(e, c.up), z = dot(e, c.front), g = std::min({x - c.lo.x, c.hi.x - x, z - c.lo.z, c.hi.z - z, c.hi.y - y, y - c.lo.y}); if (g > in) { in = g; in_part = q; } }
            const float j2 = len(m - last[q]); last[q] = m; big = std::max(big, j2 - 2.2f * sp * 0.0166f - 9.81f * 0.0166f * std::min(i * 0.0166f, 3.f)); } pos = next; } (void)cv;
        const Vec3 far_car = {pos.x + 150, pos.y, pos.z}; float t_rest = 0; int back = 0; Vec3 up0[3], dl[3]{}; for (int q = 0; q < 3; ++q) up0[q] = g_broken[q].rot[1];
        const auto resting = [] { return g_broken[0].rest && g_broken[1].rest && g_broken[2].rest; }; while (!resting() && t_rest < 14) { float ly[3]; for (int q = 0; q < 3; ++q) ly[q] = g_broken[q].lying; T += 0.0166; t_rest += 0.0166f; frame(car_at(far_car)); for (int q = 0; q < 3; ++q) { const Vec3 u = g_broken[q].rot[1], du = u - up0[q]; if (ly[q] > 0.3f && len(du) > 1e-4f) { back += dot(du, dl[q]) < 0; dl[q] = du; } up0[q] = u; } }
        float low = 0, gap = 0; bool up_ = false; for (int q = 0; q < 3; ++q) { const Broken& b = g_broken[q]; float g1 = 1e9f; for (float a = 0; a <= 1.001f; a += 0.05f) { const Vec3 p = along(b, b.from + (b.to - b.from) * a); const float g = p.y - land_y(p.x, p.z); low = std::max(low, -g); g1 = std::min(g1, g); } gap = std::max(gap, g1); up_ |= !b.rest || fabs(b.rot[1].y) > 0.8f; far_ = std::max(far_, len(along(b, middle(b)) - b.pos)); }
        // separados de verdade: as pontas que eram juntas ficaram longe ou viradas
        float sep = 1e9f, tn = 1e9f; for (int q = 0; q < 2; ++q) { const Broken &a = g_broken[q], &b = g_broken[q + 1]; const float e = len(along(a, a.to) - along(b, b.from)), c = acosf(std::min(1.f, fabsf(dot(a.rot[1], b.rot[1])))) * 57.3f; sep = std::min(sep, e); tn = std::min(tn, c); if (e < 0.5f && c < 8) ++near_; } apart += sep; turn_ += tn;
        if (V && (in > .15f || low > .3f || gap > 1.f || t_rest > 5 || back > 8 || big > .8f || up_)) printf("   %s v=%.0f lado %.1f k=%d alt %.0f copa %.1f: dentro %.2f (pedaço %d), enterrada %.2f, no ar %.2f, assenta %.1f s, vaivém %d, salto %.2f, paradas %d%d%d, up %.2f %.2f %.2f\n", kWay[way], sp, off, k, tall(g_broken[0]), g_broken[0].crown, in, in_part, low, gap, t_rest, back, big, g_broken[0].rest, g_broken[1].rest, g_broken[2].rest, g_broken[0].rot[1].y, g_broken[1].rot[1].y, g_broken[2].rot[1].y);
        deep = std::max(deep, in); bury = std::max(bury, low); flo = std::max(flo, gap); settle = std::max(settle, t_rest); sum += t_rest; wild += big > 0.8f; shake += back > 8; stand += up_; }
    printf("  %-9s %3d batidas: entra no carro até %.2f m; enterrado até %.2f m; no ar até %.2f m; assenta em %.1f s (média %.1f); saltos %d, vaivém %d, de pé %d; pontas a %.1f m e %.0f graus em média, ainda juntas %d; foi até %.0f m; subiu até %.1f m\n", kWay[way], cases, deep, bury, flo, settle, sum / cases, wild, shake, stand, apart / cases, turn_ / cases, near_, far_, peak);
    ck("sempre três pedaços", cases > 120 && !wrong); ck("nenhum pedaço fica dentro do carro", deep < 0.2f); ck("não ficam enterrados nem no ar", bury < 0.3f && flo < 1.8f); ck("assentam rápido, sem vaivém e sem saltos", settle < 7 && !shake && !wild); ck("terminam deitados e parados", !stand); ck("ficam separados no chão", near_ <= cases / 50); ck("carro perde 3% e leva tranco leve", !loss);
    g_on = false; run(5, away); ck("tudo volta inteiro", g_broken.empty() && pristine() && !g_used_slots); return 0;
}

static int rest_() {
    const Vec3 away{9e4f, 0, 0}; Vec3 q; size_t pick = 0; for (; pick < tris.size(); pick += 5) { if (!find(tris[pick], &q)) continue; Broken p{}; p.pos = p.foot = q; bool a = false, b = false; for (auto& l : g_layers) attach(p, *l); for (auto& r : p.refs) (r.layer->image ? a : b) = true; if (a && b && p.height > 5) break; } for (auto& l : g_layers) l->dirty = false; remember();
    const Vec3 P = tris[pick]; set_land(q, 0, 0, 0); float v[3] = {25, 0, 0}; hit(P, true, v); ck("partiu em três", g_broken.size() == 3 && g_broken[0].part == 0 && g_broken[2].part == 2); const Vec3 by{P.x + 60, P.y, P.z}; run(10, by); ck("parados no chão", g_broken[0].rest && g_broken[1].rest && g_broken[2].rest); const size_t refs = g_broken[0].refs.size();
    { std::vector<Inst> a; for (auto& s : g_slots) a.insert(a.end(), s.part, s.part + 3); run(2, by); std::vector<Inst> b; for (auto& s : g_slots) b.insert(b.end(), s.part, s.part + 3); ck("parados não tremem", a.size() == b.size() && !memcmp(a.data(), b.data(), a.size() * 24)); }
    { for (auto& [id, r] : rs) destroy_detour(r, 1); ck("cenário descarregado", g_layers.empty() && g_broken.size() == 3 && !g_used_slots && g_consts.empty()); const Vec3 f1 = g_broken[1].foot; run(0.2, by); for (auto& [id, p] : ps) rs[id] = load(p); int mark = 0; for (auto& r : g_broken[0].refs) if (!r.layer->image) mark += r.slot >= 0 && live3d(*r.layer)[r.i].scale == 0 && live3d(*r.layer)[r.i].pos[2] == kMark; ck("cenário de volta: continua em pedaços", g_broken.size() == 3 && g_broken[0].refs.size() == refs && mark > 0 && len(f1 - g_broken[1].foot) < 1e-4f && int(g_used_slots) == mark); g_bb.clear(); }
    for (int k = 0; k < 3; ++k) { const Broken b = g_broken[k]; const Vec3 m = along(b, middle(b)), s0 = [&] { Vec3 x = cross(b.rot[1], {0, 1, 0}); return x * (1 / len(x)); }(); std::vector<Vec3> was; for (auto& x : g_broken) was.push_back(along(x, middle(x))); Vec3 c = m - s0 * 7.f; float cv[3] = {s0.x * 9, 0, s0.z * 9}, cw[3] = {}; for (int i = 0; i < 70; ++i) { T += 0.0166; c = c + Vec3{cv[0], 0, cv[2]} * 0.0166f; c.y = O.y + 0.6f; alignas(16) static char out[kMeshMost * 0x80]; uint32_t mn; mesh_detour((void*)&O, _mm_setzero_ps(), _mm_setzero_ps(), out, &mn); tick(&ID, car_at(c, {cv[0], 0, cv[2]}), 0.0166f, cv, cw); } const float left = sqrtf(cv[0] * cv[0] + cv[2] * cv[2]); printf("  empurrar o pedaço %d a 9 m/s: andou %.1f m; carro fica com %.2f m/s\n", k, len(along(g_broken[k], middle(b)) - m), left); ck("cada pedaço é empurrado sozinho, com tranco de no máximo 2%", len(along(g_broken[k], middle(b)) - m) > 0.4f && left > 9 * 0.98f - 0.01f); run(9, by); }
    run(20, by); ck("perto do carro: não volta", g_broken.size() == 3); run(16, away); run(5, by); ck("longe: volta inteira", g_broken.empty() && pristine() && !g_used_slots);
    // toco baixo: inteiro
    { int low = 0, low_whole = 0; for (size_t i = 0; i < tris.size(); i += 3) { g_on = false; frame(car_at(by)); g_on = true; float w[3] = {25, 0, 0}; if (!hit(tris[i], true, w) || g_broken.empty()) continue; if (g_broken[0].height < kSplitHeight) { ++low; low_whole += g_broken.size() == 1; } if (i > 9000) break; } printf("  baixas demais para partir: %d\n", low); ck("tocos não se partem", low == low_whole); g_on = false; run(5, away); g_on = true; }
    // limite
    const uint32_t f0 = g_fallen;
    for (size_t i = 0; i < tris.size() && g_fallen < f0 + 1500; i += 3) { float w[3] = {25, 0, 5}; hit(tris[i], true, w); } bool groups = true; for (size_t i = 0; i < g_broken.size(); ++i) if (g_broken[i].part >= 0) { groups &= i + 2 < g_broken.size() && g_broken[i].part == 0 && g_broken[i + 1].part == 1 && g_broken[i + 2].part == 2; i += 2; } printf("  derrubadas %u, corpos %zu\n", g_fallen.load(), g_broken.size()); ck("limite respeitado, pedaços sempre juntos", g_broken.size() <= kMaxBroken && g_broken.size() > kMaxBroken - 10 && groups);
    { double worst = 0, sum = 0; for (int i = 0; i < 600; ++i) { T += 0.0166; const double a = clock_now(); frame(car_at(P)); const double e = clock_now() - a; sum += e; worst = std::max(worst, e); } printf("  atualização com o limite cheio: média %.2f ms, pior %.2f ms\n", sum / 600 * 1e3, worst * 1e3); }
    g_on = false; run(20, P); ck("tudo volta com o limite cheio", g_broken.empty() && pristine() && !g_used_slots); ck("nada pendente", !g_work && g_alive == int(g_layers_img.load())); return 0;
}
static int threads() {
    // referência pelo cenário e número da camada: as camadas são recarregadas e um endereço pode ser reaproveitado
    const auto boxes = [] { std::map<std::pair<uint32_t, int>, std::string> m; for (auto& [id, r] : rs) for (auto& l : g_layers) if (l->r == r && !l->image) m[{id, l->index}].assign((char*)live_bounds(*l, 0), 0x60 * l->orig.size()); return m; }; const auto boxes0 = boxes(); g_bb.clear();
    g_draw1 = &fd1; g_range = &fake_range; at<void*>(g_ctx, 0x450) = (void*)+[](void*, void* b, uint32_t, uint32_t, uint32_t, void* out) -> int { at<void*>(out, 0) = static_cast<CBuf*>(b)->data.data(); return 0; }; at<void*>(g_ctx, 0x458) = (void*)+[](void*, void*, uint32_t) {};
    const Vec3 car = tris[0]; const size_t n = tris.size(); g_now = &clock_now; g_last_tick = g_last_step = 0; std::atomic<bool> stop{false}; std::vector<std::thread> th; std::atomic<uint32_t> drawn{0}; static SRWLOCK scene = SRWLOCK_INIT;   // o jogo também não descarrega o que está desenhando
    for (int k = 0; k < 2; ++k) th.emplace_back([&, k] { unsigned s = 7 * k + 1; while (!stop) { s = s * 1103515245 + 12345; float v[3] = {20, 0, float(k)}; hit(tris[(s >> 8) % n], true, v); } });
    for (int k = 0; k < 2; ++k) th.emplace_back([&, k] { static const int ids[2] = {}; alignas(16) static thread_local char out[kMeshMost * 0x80]; uint32_t m; while (!stop) { mesh_detour((void*)&O, _mm_setzero_ps(), _mm_setzero_ps(), out, &m); tick(&ids[k], car_at(car), 0.0166f); } });
    th.emplace_back([&] { unsigned s = 3; while (!stop) { s = s * 1103515245 + 12345; auto it = std::next(rs.begin(), (s >> 8) % rs.size()); AcquireSRWLockExclusive(&scene); destroy_detour(it->second, 1); it->second = load(ps[it->first]); ReleaseSRWLockExclusive(&scene); Sleep(1); } });
    alignas(8) static char mesh[0x1C0], model[0x200]; at<char*>(mesh, 0xA0) = model; at<uint32_t>(mesh, 0x160) = 0; at<uint32_t>(mesh, 0x168) = 9; { Cut c{model, 0, 9, 0, {}}; for (int k = 0; k < 3; ++k) c.part[k] = {{uint32_t(3 * k), 3}}; g_cuts.emplace(mesh, c); }
    static thread_local int dummy; (void)dummy; static std::atomic<uint32_t> shots{0}; g_draw1 = [](U, U, U, U mesh_, U, U, U, U list, U) -> U { uint32_t c, s, b; range_detour((void*)mesh_, nullptr, &c, nullptr, &s, &b, nullptr); for (const Node* l = (const Node*)list; l; l = l->next) { char* i = const_cast<char*>(l->item->b); const auto& d = at<CBuf*>(i, 0x18)->data; if ((at<uint32_t>(i, 4) + at<uint32_t>(i, 8)) * 24 > d.size()) { puts("FALHA desenho fora do buffer"); exit(2); } shots += c == 3; } return 0; };
    for (int k = 0; k < 2; ++k) th.emplace_back([&, k] { unsigned s = 11 * k + 5; while (!stop) { s = s * 1103515245 + 12345; AcquireSRWLockShared(&scene); auto it = std::next(rs.begin(), (s >> 8) % rs.size()); if (int(it->first & 1) == k) { char* r = it->second; int li = 0; for (char* g = at<char*>(r, 0x788); g < at<char*>(r, 0x790); g += 0x68, ++li) { char* e = at<char*>(r, 0xD50) + 0x58 * li; const int m = int((at<char*>(e, 8) - at<char*>(e, 0)) / 0x60); memcpy(at<void*>(g, 0x48), at<void*>(e, 0x18), 24 * m); at<int>(g, 0x40) = m; upload_parts(g, g_ctx); Item x{}; at<uint32_t>(x.b, 8) = m; at<uint32_t>(x.b, 0xC) = 24; at<void*>(x.b, 0x18) = at<void*>(g, 0x60); at<void*>(x.b, 0x20) = at<void*>(r, 0xD90); Node nd{&x, nullptr}; U sp[2] = {1, 0}; draw1_detour(11, 0, 0, (U)mesh, 5, 0, 0, (U)&nd, (U)sp); ++drawn; } } ReleaseSRWLockShared(&scene); } });
    Sleep(8000); stop = true; for (auto& t : th) t.join(); g_on = false; int turns = 0; for (; turns < 3000 && g_work; ++turns) { frame(car_at(car)); Sleep(9); }
    printf("  derrubadas %u, partidas %u, listas desenhadas %u, com pedaços %u; sobras: corpos %zu, lugares %u, buffers %zu\n", g_fallen.load(), g_splits.load(), drawn.load(), shots.load(), g_broken.size(), g_used_slots.load(), g_comps.size());
    ck("8 s com várias threads: as caixas voltam byte a byte", boxes() == boxes0 && boxes0.size() > 300); ck("8 s com várias threads: tudo volta", g_broken.empty() && pristine() && !g_work && !g_used_slots && g_comps.empty() && g_alive == int(g_layers_img.load()) && shots > 100); for (auto& [id, r] : rs) destroy_detour(r, 1); g_on = false; for (turns = 0; turns < 3000 && g_work; ++turns) { frame(car_at(car)); Sleep(3); } ck("nenhuma referência sobrando", g_calive == 0 && g_alive == 0); return 0;
}

// ---- o jogo não desenha os pedaços: a árvore não pode ficar invisível ----------------------------------------------------
static int never_drawn() {
    float v[3] = {20, 0, 6}; for (size_t i = 0; i < tris.size() && g_splits < 5; i += 97) hit(tris[i], true, v); ck("partidas", g_splits == 5 && g_broken.size() >= 15);
    const auto unseen = [] { int n = 0; for (auto& b : g_broken) for (auto& r : b.refs) if (!r.layer->image) n += live3d(*r.layer)[r.i].scale == 0; return n; };
    run(0.5, tris[0]); const int before = unseen(); run(2.5, tris[0]); printf("  árvores escondidas: %d, depois de 3 s sem desenho: %d\n", before, unseen()); ck("volta a mostrar a árvore inteira", before > 0 && !unseen() && !g_can_split && g_gave_up && !g_used_slots);
    const size_t n = g_broken.size(); for (size_t i = 13; i < tris.size() && g_broken.size() == n; i += 101) hit(tris[i], true, v); ck("as próximas caem inteiras", g_broken.size() == n + 1 && g_broken.back().part < 0);
    g_on = false; run(6, {9e4f, 0, 0}); ck("tudo volta", g_broken.empty() && pristine()); return 0;
}

// ---- com o código do jogo --------------------------------------------------------------------------------------------------
static char* const B = reinterpret_cast<char*>(0x140000000ull); static char* g_near; static int g_real_uploads[2]; static bool g_hook_all = true;
static LONG CALLBACK veh(EXCEPTION_POINTERS* e) { if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) { char* a = (char*)e->ExceptionRecord->ExceptionAddress; printf("  [falha em %s%llX, endereço %llX]\n", a >= B && a < B + 0x6000000 ? "game+0x" : "", (unsigned long long)(a >= B && a < B + 0x6000000 ? a - B : (long long)a), (unsigned long long)e->ExceptionRecord->ExceptionInformation[1]); auto* sp = (uint64_t*)e->ContextRecord->Rsp; for (int i = 0, k = 0; i < 200 && k < 6; ++i) if (sp[i] > (uint64_t)B && sp[i] < (uint64_t)B + 0x2CF0000) { printf("   game+0x%llX\n", (unsigned long long)(sp[i] - (uint64_t)B)); ++k; } fflush(stdout); exit(3); } return EXCEPTION_CONTINUE_SEARCH; }
static void put_jmp(char* at_, char* to) { at_[0] = char(0xE9); const int32_t d = int32_t(to - at_ - 5); memcpy(at_ + 1, &d, 4); }
static char* abs_jmp(char* p, const void* to) { p[0] = char(0xFF); p[1] = 0x25; memset(p + 2, 0, 4); memcpy(p + 6, &to, 8); return p + 14; }
static void* hook(uint32_t rva, int bytes, void* detour) {   // como o MinHook: 5 bytes no lugar, os originais num desvio
    char* const old = g_near; memcpy(g_near, B + rva, bytes); g_near = abs_jmp(g_near + bytes, B + rva + bytes); char* const relay = g_near; g_near = abs_jmp(g_near, detour); put_jmp(B + rva, relay); return old; }
template <int K> static void seen_upload(char* group, char* wrap) { ++g_real_uploads[K]; if (K || g_hook_all) upload_parts(group, *reinterpret_cast<char**>(wrap + 0x20)); }
static void hook_mid(uint32_t rva, void* fn) {   // como hook_instruction: salva os registradores, chama fn(rbp, rsi), segue
    char* const t = g_near; const unsigned char save[] = {0x9C, 0x50, 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xE9, 0x48, 0x89, 0xF2, 0x48, 0xB8};
    char* p = t; memcpy(p, save, sizeof save); p += sizeof save; memcpy(p, &fn, 8); p += 8; const unsigned char back[] = {0xFF, 0xD0, 0x48, 0x83, 0xC4, 0x20, 0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58, 0x5A, 0x59, 0x58, 0x9D}; memcpy(p, back, sizeof back); p += sizeof back; memcpy(p, B + rva, 7); p += 7; g_near = abs_jmp(p, B + rva + 7); put_jmp(B + rva, t); }
static bool map_exe(const char* file) {
    HANDLE f = CreateFileA(file, GENERIC_READ, 1, nullptr, 3, 0, nullptr), mp = CreateFileMappingA(f, nullptr, PAGE_READONLY, 0, 0, nullptr); char* s = (char*)MapViewOfFile(mp, FILE_MAP_READ, 0, 0, 0); if (!s) { puts("sem o exe"); return false; }
    auto* nt = (IMAGE_NT_HEADERS64*)(s + *(int*)(s + 60)); const size_t size = (nt->OptionalHeader.SizeOfImage + 0xFFFF) & ~size_t(0xFFFF); if (VirtualAlloc(B, size + 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE) != B) { puts("base ocupada"); return false; }
    memcpy(B, s, nt->OptionalHeader.SizeOfHeaders); auto* h = IMAGE_FIRST_SECTION(nt); for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) memcpy(B + h[i].VirtualAddress, s + h[i].PointerToRawData, std::min(h[i].SizeOfRawData, h[i].Misc.VirtualSize));
    for (auto* im = (IMAGE_IMPORT_DESCRIPTOR*)(B + nt->OptionalHeader.DataDirectory[1].VirtualAddress); im->Name; ++im) { HMODULE m = LoadLibraryA(B + im->Name); auto* o = (ULONG_PTR*)(B + im->OriginalFirstThunk); auto* t = (ULONG_PTR*)(B + im->FirstThunk); for (; *o; ++o, ++t) if (void* p = m && !(*o >> 63) ? (void*)GetProcAddress(m, B + *o + 2) : nullptr) *t = (ULONG_PTR)p; }
    g_near = B + size; AddVectoredExceptionHandler(1, veh); return true; }

static uint64_t zero_() { return 0; } static void* g_zeros[0x400]; static uint64_t one_() { return 1; }
struct RealDraw { const char* mesh; uint32_t first, count, inst0, n; int32_t base; const void *vb, *consts; uint32_t vb_stride, c_ofs, c_size; }; static std::vector<RealDraw> g_real;
static void* g_any[0x200]; static void* g_pair[2]; static void* pair_() { return g_pair; } static void* any_() { return g_any; }   // objeto de mentira: qualquer método devolve 0
static char* g_ctx_real; static int query(void*, const void*, void** out) { *out = g_ctx_real; return 0; }
static const void *g_vb, *g_cb; static uint32_t g_st, g_co, g_cs;
static void rec_vb(void*, uint32_t, uint32_t n, void* const* b, const uint32_t* st, const uint32_t*) { if (n == 1) { g_vb = *b; g_st = *st; } }
static void rec_cb(void*, uint32_t, uint32_t n, void* const* b, const uint32_t* o, const uint32_t* s) { if (n == 1) { g_cb = *b; g_co = *o; g_cs = *s; } }
static void rec_draw(void*, uint64_t a, uint64_t b, uint32_t n) { g_real.push_back({g_mesh_obj, uint32_t(a), uint32_t(a >> 32), uint32_t(b >> 32), n, int32_t(uint32_t(b)), g_vb, g_cb, g_st, g_co, g_cs}); }

static int real_code(const char* exe, const char* sample) {
    if (!map_exe(exe)) return 2; g_base = B; uint32_t w = 0; ck("os trechos conferem com o exe do jogo", code_ok(B, &w) && parts_code_ok(B, &w)); if (bad_n) { printf("  game+0x%X\n", w); return 1; }
    for (void*& p : g_zeros) p = (void*)zero_; alignas(16) static char ctx[0x1000]; for (int i = 0; i < 0x1000; i += 8) at<void*>(ctx, i) = (void*)zero_; memset(ctx + 0x50, 0, 0x340); static void* cvt[8]; for (void*& p : cvt) p = (void*)zero_; cvt[0] = (void*)query; at<void*>(ctx, 0) = cvt; g_ctx_real = ctx; at<uint64_t>(ctx, 0x390) = ~0ull; g_any[0] = g_zeros; g_pair[0] = g_any;
    at<void*>(ctx, 0x450) = (void*)fake_map; at<void*>(ctx, 0x458) = (void*)fake_unmap; at<void*>(ctx, 0x470) = (void*)rec_vb; at<void*>(ctx, 0x790) = (void*)rec_cb; at<void*>(ctx, 0x480) = (void*)rec_draw;
    alignas(16) static char wrap[0x4000]; at<void*>(wrap, 0) = g_zeros; at<void*>(wrap, 0x20) = ctx; at<void*>(wrap, 0x40) = ctx;
    at<void*>(B, kDevice) = B; if (!setup(sample)) return 2; g_uploads = g_part_draws = 0; remember();
    // os ganchos do mod, nos mesmos lugares
    hook_mid(kUploadAll, (void*)seen_upload<0>); hook_mid(kUpload, (void*)seen_upload<1>);
    g_range = (RangeFn)hook(kRange, 7, (void*)range_detour); g_range3 = (Range3Fn)hook(kRange3, 7, (void*)range3_detour); g_draw1 = (Draw1Fn)hook(kDraw1, 6, (void*)draw1_detour); g_draw2 = (Draw2Fn)hook(kDraw2, 5, (void*)draw2_detour); g_draw3 = (Draw3Fn)hook(kDraw3, 6, (void*)draw3_detour);
    for (uint32_t a : {0x1EBE960u, 0x44B720u, 0x21183A0u}) jump(a, (void*)pair_); for (uint32_t a : {0x1A6A600u, 0x1A6A770u, 0x1A74A30u, 0x1A6F480u, 0x1C130F0u, 0x1EC3990u, 0x1EC34D0u, 0x1EBEAB0u}) jump(a, (void*)zero_);   // materiais e texturas
    jump(0x2328260, (void*)one_);   // teste de visibilidade: tudo à vista

    int felled = 0; for (size_t i = 0; i < tris.size() && felled < 40; i += tris.size() / 70) { float v[3] = {20, 0, 6}; const uint32_t was = g_splits; hit(tris[i], true, v); felled += g_splits != was; } g_part_draws = g_uploads = 1; for (int i = 0; i < 25; ++i) { T += 0.0166; frame(car_at(tris[0])); for (auto& b : g_broken) b.near_t = T; } g_part_draws = g_uploads = 0; ck("árvores partidas", felled == 40);

    // camadas com árvore quebrada e algumas sem; para cada uma, as estruturas que a seleção do jogo usa
    alignas(16) static char queues[28 * 0x1F48]; struct Lay { Layer* l; char *group, *vis; std::vector<char*> el; std::vector<std::vector<Item>> items; int hits; }; std::vector<std::unique_ptr<Lay>> ls;
    for (auto& l : g_layers) { if (l->image || l->orig.size() < 2) continue; std::set<uint32_t> h; for (auto& b : g_broken) for (auto& r : b.refs) if (r.layer == l.get()) h.insert(r.i); if (h.empty() && ls.size() % 9) { ls.push_back(nullptr); continue; } auto y = std::make_unique<Lay>(); y->l = l.get(); y->hits = int(h.size()); ls.push_back(std::move(y)); } std::erase_if(ls, [](auto& p) { return !p; });
    const auto select = [&](Lay& y, int queue) {   // game+0x2333490 de verdade
        Layer& l = *y.l; const size_t n = l.orig.size(); char* q = at<char*>(l.r, 0xD50) + 0x58 * l.index; at<size_t>(q, 0x30) = 24; at<uint32_t>(q, 0x40) = uint32_t(n); at<void*>(q, 0x20) = nullptr; for (size_t i = 0; i < n; ++i) at<char*>(q, 0)[0x60 * i + 0x58] = 1;
        if (!y.group) { char* g = y.group = at<char*>(l.r, 0x788) + 0x68 * l.index; const int lods = 2;
            char* lod = zeros(0x48 * lods); for (int k = 0; k < lods; ++k) { char* o = zeros(0x40); at<float>(o, 0x10) = k ? 60.f * 60 : 0; at<float>(o, 0x14) = k ? 1e12f : 70.f * 70; at<char*>(lod + 0x48 * k, 0x40) = o; } char* span_ = zeros(0x40); at<float>(span_, 0x24) = 1e12f; char* p = zeros(0x40); at<char*>(p, 0) = lod; at<char*>(p, 8) = lod + 0x48 * lods; at<char*>(p, 0x18) = span_;
            char* layer = zeros(0x30); at<char*>(layer, 8) = p; at<char*>(layer, 0x10) = q; char* top = zeros(0x40); at<char*>(top, 0) = layer; at<char*>(top, 8) = layer + 0x30; at<float>(top, 0x1C) = 1e12f; at<char*>(g, 0) = top;
            char* v = y.vis = zeros(0x50); at<char*>(g, 0x10) = v; char* e = zeros(0x50 * lods); at<char*>(v, 0) = e; at<char*>(v, 8) = e + 0x50 * lods; char* pl = zeros(8 * 16); at<char*>(v, 0x18) = at<char*>(v, 0x20) = pl; at<char*>(v, 0x28) = pl + 8 * 16; char* vv = zeros(0x10 * (n + 4)); at<char*>(v, 0x30) = at<char*>(v, 0x38) = vv; at<char*>(v, 0x40) = vv + 0x10 * (n + 4); char* gl = zeros(8 * 16); at<char*>(g, 0x28) = at<char*>(g, 0x30) = gl; at<char*>(g, 0x38) = gl + 8 * 16;
            y.items.resize(lods); for (int k = 0; k < lods; ++k) { y.items[k].resize(1); char* i = y.items[k][0].b; memset(i, 0, 0x38); at<uint32_t>(i, 0xC) = 24; at<void*>(i, 0x20) = at<void*>(l.r, 0xD90); at<uint32_t>(i, 0x30) = 16 * k; at<uint32_t>(i, 0x34) = 16; at<char*>(e + 0x50 * k, 0) = i; at<char*>(e + 0x50 * k, 8) = i + 0x38; y.el.push_back(e + 0x50 * k); } }
        char* self = zeros(0x700); at<char*>(self, 0x98) = y.group; alignas(16) float eye[4]; const Vec3 c = place(l, l.orig[n / 2]); eye[0] = c.x; eye[1] = c.y; eye[2] = c.z; eye[3] = 0; alignas(16) static char view[0x400]; for (auto* e : y.el) at<int>(e, 0x18) = 0, at<int>(e, 0x1C) = 0;
        using Sel = bool (*)(char*, char*, int, char*, float*, int, int, int, float, float, float, char*, int, char*, int, int); const bool any = ((Sel)(B + 0x2333490))(self, queues, queue, view, eye, 0, 0, 0, 0.f, 1e13f, 1.f, nullptr, -1, nullptr, 0, 0); free(self); return any; };
    const auto send = [&](bool all, int queue) { if (all) ((void (*)(char*, char*))(B + 0x232D1A0))(wrap, queues); else ((void (*)(char*, char*, int))(B + 0x232D7E0))(wrap, queues, queue); };

    // modelo: malha dividida em quatro trechos
    alignas(8) static char model[0x400], mesh[0x1C0]; static char entry[0x70 * 4]; at<char*>(mesh, 0xA0) = model; at<uint32_t>(mesh, 0x160) = 300; at<uint32_t>(mesh, 0x168) = 900; at<uint32_t>(mesh, 0x164) = 17; at<char*>(model, 0xA8) = entry; at<char*>(model, 0xB0) = entry + sizeof entry; static void* ib[2] = {cbuf(nullptr, 16), nullptr}; at<void*>(entry, 0x10) = ib;
    { Cut c{model, 300, 900, 17, {}}; c.part[0] = {{300, 90}, {600, 60}}; c.part[1] = {{390, 210}}; c.part[2] = {{660, 540}}; g_cuts.emplace(mesh, c); }
    { uint32_t c = 0, o = 0, s = 0, b = 0; ((RangeFn)(B + kRange))(mesh, nullptr, &c, &o, &s, &b, nullptr); ck("trecho normal: o do jogo", c == 900 && s == 300 && b == 17); t_mesh = mesh; t_span = {390, 210}; ((RangeFn)(B + kRange))(mesh, nullptr, &c, &o, &s, &b, nullptr); t_mesh = nullptr; ck("trecho trocado: o do pedaço", c == 210 && s == 390 && b == 17); }

    const auto frame_ = [&](bool all, bool hooked, const char* name) {
        g_hook_all = hooked; g_real_uploads[0] = g_real_uploads[1] = 0; const uint32_t ups = g_uploads; int sel = 0, with = 0; for (size_t i = 0; i < ls.size(); ++i) { sel += select(*ls[i], all ? int(i % 28) : 3); with += ls[i]->hits > 0; if (!all && i % 200 == 199) send(false, 3); }
        send(all, 3); int rest = 0; for (int k = 0; k < 28; ++k) rest += at<int>(queues + 0x1F48 * k, 0);
        printf("  %s: %zu camadas, escolhidas %d, enviadas %d + %d, com árvore quebrada %d, listas com pedaços %u\n", name, ls.size(), sel, g_real_uploads[0], g_real_uploads[1], with, g_uploads - ups); return std::array<int, 4>{sel, with, int(g_uploads - ups), rest}; };
    { const auto f = frame_(true, false, "só o gancho da 1.28.0 (o que você viu)"); ck("repete o defeito: nenhuma lista com pedaços", f[0] == int(ls.size()) && f[1] > 0 && f[2] == 0); }
    { const auto f = frame_(true, true, "envio de todas as filas"); ck("todas as filas: toda árvore quebrada recebe os pedaços", f[0] == int(ls.size()) && f[2] == f[1] && !f[3]); }
    { const auto f = frame_(false, true, "envio de uma fila"); ck("uma fila: também", f[2] == f[1] && g_real_uploads[1] == int(ls.size())); }

    // desenho: listas de verdade nas três funções
    const auto check = [&](int kind) {
        size_t whole = 0, want_whole = 0, pieces = 0, want_pieces = 0, stray = 0; bool place_ok = true, cover_ok = true; long lost = 0;
        for (auto& y : ls) { Layer& l = *y->l; std::map<uint32_t, const Broken*> cut_; for (auto& b : g_broken) if (b.part <= 0) for (auto& r : b.refs) if (r.layer == &l) cut_[r.i] = &b;
            Node nd[2] = {{&y->items[0][0], &nd[1]}, {&y->items[1][0], nullptr}}; const Node* head = nullptr; for (int k = 1; k >= 0; --k) if (at<uint32_t>(y->items[k][0].b, 8)) { nd[k].next = head; head = &nd[k]; } if (!head) { ++lost; continue; }
            g_real.clear(); g_mesh_obj = mesh; State st{st_vt, 1, 1}; struct { U p, c; } sp{(U)wrap, (U)&st}; alignas(16) static char self[0x24000]; for (size_t i = 0; i < 0x200; i += 8) at<void*>(self, i) = nullptr;
            if (kind == 1) { ((Draw1Fn)(B + kDraw1))((U)self, (U)wrap, (U)self, (U)mesh, (U)self, 0, 0, (U)head, (U)&sp); lost += st.uses != 0; } else if (kind == 2) { at<uint32_t>(self, 0xC) = 900; at<uint32_t>(self, 0x10) = 300; at<uint32_t>(self, 0x14) = 17; ((Draw2Fn)(B + kDraw2))((U)self, (U)wrap, (U)self, (U)mesh, (U)head, 0, 0); } else ((Draw3Fn)(B + kDraw3))((U)self, (U)wrap, (U)self, (U)mesh, 0, (U)head, 0);
            // um lugar da lista = uma árvore e um nível de detalhe; o de cada árvore tem de sair igual nos pedaços
            const CBuf* theirs = at<CBuf*>(y->group, 0x60); std::map<uint32_t, uint32_t> cover; std::set<const Broken*> seen;
            for (auto& d : g_real) { const auto& v = static_cast<const CBuf*>(d.vb)->data; const float* k = (const float*)(static_cast<const CBuf*>(d.consts)->data.data() + 16 * d.c_ofs); if (d.base != 17 || d.vb_stride != 24 || d.c_size != 16 || (d.inst0 + d.n) * 24 > v.size()) { ++stray; continue; }
                for (uint32_t j = 0; j < d.n; ++j) { Inst x; memcpy(&x, v.data() + 24 * (d.inst0 + j), 24); if (!x.scale) continue; if (d.vb == theirs) { whole += d.count == 900 && d.first == 300; stray += d.count != 900; continue; } ++pieces; const uint32_t slot = (d.inst0 + j) % (at<uint32_t>(y->group, 0x40)); cover[slot] += d.count;
                    const int part = d.first == 300 || d.first == 600 ? 0 : d.first == 390 ? 1 : 2; const Vec3 p{k[4] + (k[8] - k[4]) * x.pos[0] / 65535, k[5] + (k[9] - k[5]) * x.pos[1] / 65535, k[6] + (k[10] - k[6]) * x.pos[2] / 65535}; float best = 1e9f; for (auto& [i, b] : cut_) { const Broken& q = b[part]; const float h = drawn_height(*std::find_if(b->refs.begin(), b->refs.end(), [&](const Ref& r) { return r.layer == &l && r.i == i; })) * (q.from + q.to) / 2; const float o = len(p + dir(x.up) * h - (place(l, l.orig[i]) + (q.foot - q.pos) + turn(q, dir(l.orig[i].up)) * h)); best = std::min(best, o); } place_ok &= best < 0.05f; } }
            const uint32_t n = at<uint32_t>(y->group, 0x40); const Inst* sent = reinterpret_cast<const Inst*>(theirs->data.data()); size_t marks = 0; for (uint32_t i = 0; i < n; ++i) marks += !sent[i].scale; cover_ok &= marks == cut_.size() && cover.size() == marks;
            for (auto& [s, c] : cover) { int times = 0; for (auto& it : y->items) { const uint32_t a = at<uint32_t>(it[0].b, 4), m = at<uint32_t>(it[0].b, 8); times += s >= a && s < a + m; } cover_ok &= times > 0 && c == 900u * times; want_pieces += 4 * times; }   // perto da troca, os dois níveis de detalhe são desenhados
            for (auto& it : y->items) for (uint32_t i = 0; i < at<uint32_t>(it[0].b, 8); ++i) want_whole += sent[at<uint32_t>(it[0].b, 4) + i].scale != 0; }
        printf("  desenho %d (código do jogo): inteiras %zu de %zu, trechos %zu de %zu, errados %zu\n", kind, whole, want_whole, pieces, want_pieces, stray); ck("inteiras certas, pedaços completos e no lugar", whole == want_whole && pieces == want_pieces && pieces > 100 && !stray && place_ok && cover_ok && !lost); };
    frame_(true, true, "quadro para o desenho"); for (int kind : {3, 2, 1}) check(kind);
    g_part_draws = 0; return 0;
}

int main(int argc, char** argv) {
    if (argc < 4) return 2; const char part = argv[3][0];
    if (part != 'j') g_base = (char*)VirtualAlloc(nullptr, 0x5000000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); if (part != 'j') at<void*>(g_base, kDevice) = g_base;
    if (part == 'm') models(argv[2]); else if (part == 'x') broken_models(argv[2]); else if (part == 'j') real_code(argv[2], argv[1]); else { if (!setup(argv[1])) return 2; remember(); if (part != 'f') g_uploads = g_part_draws = 1; if (part == 'd') drawing(); else if (part == 'r') rest_(); else if (part == 't') threads(); else if (part == 'f') never_drawn(); else physics(part - '0'); }
    printf("%d de %d ok\n", total - bad_n, total); return bad_n != 0;
}
