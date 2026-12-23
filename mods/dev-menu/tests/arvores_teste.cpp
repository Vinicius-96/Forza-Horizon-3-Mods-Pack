// Teste fora do jogo das árvores quebráveis, com camadas e triângulos de tronco reais do mapa.
// Simulado: a montagem do pedaço (mesmos deslocamentos do jogo), os buffers de vídeo e os carros.
// Uso: arvores_teste <amostra.bin>
#include "../src/arvores.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <map>
#include <string>
#include <thread>
using namespace trees;
static int bad_n, total;
static void ck(const char* n, bool ok) { ++total; bad_n += !ok; printf("%s %s\n", ok ? "ok   " : "FALHA", n); }
static std::atomic<int> g_alive{0};
struct Buf { void** vt; std::atomic<int> refs; std::vector<Inst> data; };
static uint32_t b_add(void* o) { return uint32_t(++static_cast<Buf*>(o)->refs); }
static uint32_t b_rel(void* o) { Buf* b = static_cast<Buf*>(o); const int n = --b->refs; if (n < 0) { puts("FALHA referência a mais"); exit(2); } if (!n) { --g_alive; delete b; } return uint32_t(n); }
static void* b_vt[3] = {nullptr, (void*)b_add, (void*)b_rel};
static void* make(void*, void** out, uint32_t n, uint32_t stride, const void* d, uint32_t a, uint32_t b, const char*) {
    if (stride != 24 || a != 2 || b != 0x10000) { puts("FALHA argumentos do buffer"); exit(2); }
    Buf* x = new Buf{b_vt, {1}, {}}; x->data.assign((const Inst*)d, (const Inst*)d + n); ++g_alive; *out = x; return out;
}
struct Src { std::string name; float box[8]; std::vector<char> raw; uint32_t n; };
struct Piece { std::vector<Src> img, tri; float box[8]; };
static char* zeros(size_t n) { return (char*)calloc(1, n); }
static char* make_d(const Piece& p) {
    char* d = zeros(0x200); memcpy(d + 0xD0, p.box, 32);
    for (int k = 0; k < 2; ++k) {
        const auto& v = k ? p.tri : p.img; char* a = zeros(0x70 * v.size() + 1);
        for (size_t i = 0; i < v.size(); ++i) {
            char* c = a + 0x70 * i; char* q = (char*)malloc(v[i].raw.size() + 1); memcpy(q, v[i].raw.data(), v[i].raw.size());
            at<char*>(c, 0) = q; at<char*>(c, 8) = q + v[i].raw.size(); at<char*>(c, 0x48) = _strdup(v[i].name.c_str());
            at<size_t>(c, 0x58) = v[i].name.size(); at<size_t>(c, 0x60) = 63; at<void*>(c, 0x68) = d;
        }
        at<char*>(d, k ? 0xA0 : 0x88) = a; at<char*>(d, k ? 0xA8 : 0x90) = a + 0x70 * v.size();
    }
    return d;
}
static void* fake_build(char* r, char* d, uint32_t, uint32_t) {   // o que game+0x23218E0, 0x231DC30 e 0x2327FF0 deixam em R
    at<char*>(r, 8) = d;
    const size_t ni = (at<char*>(d, 0x90) - at<char*>(d, 0x88)) / 0x70, nt = (at<char*>(d, 0xA8) - at<char*>(d, 0xA0)) / 0x70;
    char* e = zeros(0x40 * ni + 1); at<char*>(r, 0x30) = e; at<char*>(r, 0x38) = e + 0x40 * ni;
    char* g = zeros(0x20); at<char*>(r, 0x48) = g; at<char*>(r, 0x50) = g + 0x20;
    char* it = zeros(0x38 * ni + 1); at<char*>(g, 0) = it; at<char*>(g, 8) = it + 0x38 * ni;
    for (size_t i = 0; i < ni; ++i) {
        char* c = at<char*>(d, 0x88) + 0x70 * i; const size_t n = (at<char*>(c, 8) - at<char*>(c, 0)) / 32;
        std::vector<Inst> v(n); for (size_t k = 0; k < n; ++k) memcpy(&v[k], at<char*>(c, 0) + 32 * k, 24);
        make(nullptr, &at<void*>(e + 0x40 * i, 0x10), uint32_t(n), 24, v.data(), 2, 0x10000, ""); at<uint32_t>(e + 0x40 * i, 8) = uint32_t(n);
        char* t = it + 0x38 * i; at<void*>(t, 8) = c; at<char*>(t, 0x10) = e + 0x40 * i;
        char* q = zeros(0x38 * 2); at<char*>(t, 0x20) = q; at<char*>(t, 0x28) = q + 0x70;
        for (int j = 0; j < 2; ++j) { at<void*>(q + 0x38 * j, 0x18) = at<void*>(e + 0x40 * i, 0x10); b_add(at<void*>(q + 0x38 * j, 0x18)); }
        at<char*>(c, 8) = at<char*>(c, 0);   // o jogo esvazia a lista
    }
    char* f = zeros(0x58 * nt + 1); at<char*>(r, 0xD50) = f; at<char*>(r, 0xD58) = f + 0x58 * nt;
    for (size_t i = 0; i < nt; ++i) {
        char* c = at<char*>(d, 0xA0) + 0x70 * i; const size_t n = (at<char*>(c, 8) - at<char*>(c, 0)) / 32;
        char* bb = zeros(0x60 * n + 1); at<char*>(f + 0x58 * i, 0) = bb; at<char*>(f + 0x58 * i, 8) = bb + 0x60 * n;
        for (size_t k = 0; k < n; ++k) { const uint16_t* q = (const uint16_t*)(at<char*>(c, 0) + 32 * k); float* w = (float*)(bb + 0x60 * k); const float* L = &at<float>(d, 0xD0), *H = &at<float>(d, 0xE0);
            for (int j = 0; j < 3; ++j) { w[16 + j] = L[j] + (H[j] - L[j]) * q[j] / 65535.f; w[j] = w[16 + j] - (j == 1 ? 0.5f : 3); w[4 + j] = w[16 + j] + (j == 1 ? 5.f + 5 * (i % 5) : 3); }
            for (int j = 0; j < 8; ++j) w[8 + j] = w[j]; w[9] = 2 * w[17] - w[5]; w[13] = 2 * w[17] - w[1]; w[20] = 1; ((char*)w)[0x58] = 1; }
        Inst* v = (Inst*)malloc(24 * n + 1); for (size_t k = 0; k < n; ++k) memcpy(v + k, at<char*>(c, 0) + 32 * k, 24);
        at<Inst*>(f + 0x58 * i, 0x18) = v; at<char*>(c, 8) = at<char*>(c, 0);
    }
    return r;
}
static void* fake_destroy(char* r, uint32_t) {
    char* g = at<char*>(r, 0x48);
    for (char* t = at<char*>(g, 0); t < at<char*>(g, 8); t += 0x38) for (char* q = at<char*>(t, 0x20); q < at<char*>(t, 0x28); q += 0x38) b_rel(at<void*>(q, 0x18));
    for (char* e = at<char*>(r, 0x30); e < at<char*>(r, 0x38); e += 0x40) b_rel(at<void*>(e, 0x10));
    for (char* f = at<char*>(r, 0xD50); f < at<char*>(r, 0xD58); f += 0x58) { memset(at<void*>(f, 0x18), 0xDD, 24); free(at<void*>(f, 0x18)); memset(at<void*>(f, 0), 0xDD, at<char*>(f, 8) - at<char*>(f, 0)); free(at<void*>(f, 0)); }
    memset(r, 0xDD, 0xDC0); free(r); return r;
}
static char* load(const Piece& p) { char* r = zeros(0xDC0); build_detour(r, make_d(p), 0, 0); return r; }
static double T = 100; static double fake_now() { return T; }
static float WALL = 0;   // parede em x = O.x + WALL, 6 m de altura
static Vec3 O{}, G{}; static float W = 0;   // chão de mentira: passa por O, com inclinação G e ondas de altura W
static float land_y(float x, float z) { x -= O.x; z -= O.z; return O.y + 12 * (G.x * sinf(x / 12) + G.z * sinf(z / 12)) + W * (sinf(x * .35f) + sinf(z * .27f + x * .1f)); }
static void set_land(Vec3 o, float gx, float gz, float w) { O = o; G = {gx, 0, gz}; W = w; }
static void __vectorcall fake_mesh(void* m, __m128 lo, __m128 hi, char* out, uint32_t* n) {
    float a[4], b[4]; _mm_storeu_ps(a, lo); _mm_storeu_ps(b, hi); *n = 0; if (m != (void*)&O) abort();
    for (int x = int(floorf(a[0] / 2)); x * 2 < b[0]; ++x) for (int z = int(floorf(a[2] / 2)); z * 2 < b[2]; ++z) {
        Vec3 q[4]; for (int k = 0; k < 4; ++k) { q[k].x = 2.f * (x + (k & 1)); q[k].z = 2.f * (z + (k >> 1)); q[k].y = land_y(q[k].x, q[k].z); }
        for (int t = 0; t < 2 && *n < kMeshMost; ++t) { char* e = out + 0x80 * size_t((*n)++); memset(e, 0, 0x80); at<Vec3>(e, 0) = q[t ? 1 : 0]; at<Vec3>(e, 0x10) = q[t ? 3 : 1]; at<Vec3>(e, 0x20) = q[2]; at<uint32_t>(e, 0x70) = 1; }
        if (*n < kMeshMost && !(x % 5) && !(z % 5)) { char* e = out + 0x80 * size_t((*n)++); memset(e, 0, 0x80); for (int k = 0; k < 3; ++k) { at<Vec3>(e, 0x10 * k) = q[k]; at<Vec3>(e, 0x10 * k).y += 3; } at<uint32_t>(e, 0x70) = 87; }   // tronco: tem de ser ignorado
    }
    if (WALL) for (int z = int(floorf(a[2] / 3)); z * 3 < b[2]; ++z) for (int t = 0; t < 2 && *n < kMeshMost; ++t) { char* e = out + 0x80 * size_t((*n)++); memset(e, 0, 0x80); const float x = O.x + WALL, y0 = O.y - 1, y1 = O.y + 6, z0 = 3.f * z, z1 = z0 + 3; at<Vec3>(e, 0) = t ? Vec3{x, y1, z1} : Vec3{x, y0, z0}; at<Vec3>(e, 0x10) = {x, y0, z1}; at<Vec3>(e, 0x20) = {x, y1, z0}; at<uint32_t>(e, 0x70) = 1; }
}
static std::vector<std::pair<int, float>> g_heard; static char* g_heard_obj;
static void fake_play(char* o, int i, const float* at, const float*, const float*, const float* v) { if (o != g_heard_obj || at[3] != 1) abort(); g_heard.push_back({i, sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])}); }
static void fake_sound_tick(char* o) { if (o != g_heard_obj) abort(); }
static const int ID = 0;
static void frame(const Car& c, float dt = 0.0166f) { alignas(16) static thread_local char out[kMeshMost * 0x80]; uint32_t n; const __m128 z = _mm_setzero_ps(); mesh_detour((void*)&O, z, z, out, &n); tick(&ID, c, dt); }
static Car car_at(Vec3 p, Vec3 v = {}, float yaw = 0) { Vec3 f = v; f.y = 0; f = len(f) > .1f ? f * (1 / len(f)) : Vec3{0, 0, 1}; const float a = cosf(yaw), b = sinf(yaw); f = {f.x * a + f.z * b, 0, f.z * a - f.x * b}; Car c{p, v, cross({0, 1, 0}, f), {0, 1, 0}, f}; c.lo = {-0.97f, -0.45f, -2.55f}; c.hi = {0.97f, 0.8f, 2.05f}; return c; }
static void run(double s, Vec3 car) { for (double e = T + s; T < e;) { T += 0.0166; frame(car_at(car)); } }
static bool hit(Vec3 t, bool is_car, float* v, float* w = nullptr) { float z[3] = {}; Vec3 V{v[0], v[1], v[2]}; return contact(t, is_car, car_at(t - (len(V) > .1f ? V * (2.3f / len(V)) : Vec3{}), V), v, w ? w : z); }
static std::map<Layer*, std::vector<char>> g_bb;
static void remember() { g_bb.clear(); for (auto& l : g_layers) if (!l->image) { char* q = (char*)live_bounds(*l, 0); g_bb[l.get()].assign(q, q + 0x60 * l->orig.size()); } }
static bool pristine() {
    for (auto& l : g_layers) {
        const Inst* v = l->image ? static_cast<Buf*>(at<void*>(at<char*>(l->r, 0x30) + 0x40 * l->index, 0x10))->data.data() : live3d(*l);
        if (memcmp(v, l->orig.data(), 24 * l->orig.size())) return false;
        if (!l->image && g_bb.count(l.get()) && memcmp(live_bounds(*l, 0), g_bb[l.get()].data(), 0x60 * l->orig.size())) return false;
    }
    return true;
}
static Vec3 dir(uint32_t w) { return {(w & 1023) / 1023.f * 2 - 1, (w >> 10 & 1023) / 1023.f * 2 - 1, (w >> 20 & 1023) / 1023.f * 2 - 1}; }

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const char part = argc > 2 ? argv[2][0] : 0;   // 0..2: só batidas de frente, ré ou lado; 3: só o resto; sem isso, tudo
    FILE* f = fopen(argv[1], "rb"); if (!f) return 2;
    uint32_t n; std::map<uint32_t, Piece> ps; fread(&n, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t id; char nm[48]; Src s; fread(&id, 4, 1, f); fread(nm, 48, 1, f); fread(s.box, 32, 1, f); fread(&s.n, 4, 1, f);
        s.name = nm; s.raw.resize(32 * s.n); fread(s.raw.data(), 32, s.n, f); Piece& p = ps[id]; memcpy(p.box, s.box, 32);
        if (s.n) (s.name.rfind("australia", 0) == 0 ? p.img : p.tri).push_back(s);
    }
    fread(&n, 4, 1, f); std::vector<float> tv(9 * n); fread(tv.data(), 36, n, f); fclose(f);
    std::vector<Vec3> tris(n); for (uint32_t i = 0; i < n; ++i) { const float* v = &tv[9 * i]; tris[i] = {(v[0] + v[3] + v[6]) / 3, (v[1] + v[4] + v[7]) / 3, (v[2] + v[5] + v[8]) / 3}; }
    g_base = (char*)VirtualAlloc(nullptr, 0x5000000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    { unsigned char* q = (unsigned char*)g_base + kMakeBuffer; void* to = (void*)&make; q[0] = 0x48; q[1] = 0xB8; memcpy(q + 2, &to, 8); q[10] = 0xFF; q[11] = 0xE0; at<void*>(g_base, kDevice) = q; }
    g_build = (BuildFn)&fake_build; g_destroy = (DestroyFn)&fake_destroy; g_now = &fake_now; g_on = true; g_mesh = &fake_mesh;

    std::map<uint32_t, char*> rs; for (auto& [id, p] : ps) rs[id] = load(p);
    printf("pedaços %zu, camadas 3D %u, imagens %u, recusadas %u, triângulos %u\n", ps.size(), g_layers3d.load(), g_layers_img.load(), g_failed.load(), n);
    ck("todas as camadas registradas", g_failed == 0 && g_layers.size() > 1000);
    remember(); ck("cenário intacto depois de registrar", pristine());
    uint32_t found = 0, up_ok = 0; Vec3 q; const double t0 = clock_now();
    for (auto& t : tris) found += find(t, &q);
    printf("  troncos com árvore: %.2f%%; busca média %.1f us\n", 100.0 * found / n, (clock_now() - t0) / n * 1e6);
    ck("mais de 99,5% dos troncos têm árvore", found > 0.995 * n);
    size_t trees3 = 0; for (auto& l : g_layers) for (auto& i : l->orig) { ++trees3; up_ok += dir(i.up).y > 0.75f; }
    printf("  eixo para cima correto em %u de %zu\n", up_ok, trees3); ck("eixo para cima no campo certo", up_ok > 0.98 * trees3);
    ck("nomes", tree_name("TREE_Global_Palm_01_3D", 22) && !tree_name("TREE_Rainforest_Root_03_3D", 26) && !tree_name("Rock_01", 7) && tree_name("australia_trees_0_blended", 25));

    // uma árvore que tenha modelo 3D e imagem distante
    size_t pick = 0; Broken probe{}; for (; pick < tris.size(); pick += 5) {
        if (!find(tris[pick], &q)) continue; probe = Broken{}; probe.pos = probe.foot = q; bool a = false, b = false;
        for (auto& l : g_layers) attach(probe, *l);
        for (auto& r : probe.refs) (r.layer->image ? a : b) = true;
        if (a && b) break;
    }
    for (auto& l : g_layers) l->dirty = false;
    ck("achou árvore com 3D e imagem distante", pick < tris.size());
    find(tris[pick], &q); set_land(q, 0, 0, 0); const Vec3 P = tris[pick]; float slow[3] = {3, 0, 1}, fast[3] = {-20, 0, 15}, other[3] = {30, 0, 0}, spin[3] = {};
    g_on = false; ck("desligado: sólida", !hit(P, true, fast) && fast[0] == -20); g_on = true;
    ck("devagar: sólida", !hit(P, true, slow)); ck("objeto que não é carro: sólida", !hit(P, false, other));
    ck("longe de árvores: sólida", !hit({P.x, P.y + 500, P.z}, true, other));
    ck("rápido: derruba", hit(P, true, fast, spin) && g_broken.size() == 1); ck("perde 3% da velocidade", fabs(fast[0] + 19.4f) < 0.01f && fabs(fast[2] - 14.55f) < 0.01f); { float g = len({spin[0], spin[1], spin[2]}); printf("  giro do carro %.2f rad/s\n", g); ck("batida no meio: o carro não gira", g < 0.02f); }
    ck("depois passa até devagar", hit(P, true, slow) && slow[0] == 3 && g_fallen == 1);
    const Broken b0 = g_broken[0]; const Vec3 car = P;
    auto lean = [&] { return acosf(std::min(1.f, g_broken[0].rot[1].y)) * 57.3f; };
    auto drawn = [&] { bool ok = true; for (auto& r : g_broken[0].refs) if (!r.layer->image) { const Broken& b = g_broken[0]; const Inst& w = live3d(*r.layer)[r.i]; const Vec3 p = place(*r.layer, w), q0 = place(*r.layer, r.layer->orig[r.i]); const float* v = live_bounds(*r.layer, r.i)->v;
        ok &= len(p - q0 - (b.foot - b.pos)) < 0.03f + 0.002f * tall(b) && fabs(dot(dir(w.up), dir(w.ax))) < 0.03f && w.scale == r.layer->orig[r.i].scale;
        for (float h : {0.f, 0.5f * (r.bounds.v[5] - r.bounds.v[17]), r.bounds.v[5] - r.bounds.v[17]}) { const Vec3 t = p + dir(w.up) * h; ok &= t.x >= v[0] && t.y >= v[1] && t.z >= v[2] && t.x <= v[4] && t.y <= v[5] && t.z <= v[6]; } } return ok; };
    // o carro segue em frente a 24 m/s; a árvore não pode ficar dentro dele
    bool seen = true, inside = false, sane = true; float top = 0, jump = 0, first = 0, need = 0, far_ = 0; Vec3 c = P - Vec3{-0.8f, 0, 0.6f} * 2.3f, last = b0.foot, lastup = {0, 1, 0};
    for (int i = 0; i < 240; ++i) { T += 0.0166; c = c + Vec3{-19.4f, 0, 14.55f} * 0.0166f; const Car k = car_at(c, {-19.4f, 0, 14.55f}); if (!i) need = k.hi.z + 24.25f * 0.0166f + trunk(b0) - dot(b0.foot - k.pos, k.front); frame(k); const Broken& b = g_broken[0]; seen &= drawn();
        for (float h = 0; h <= tall(b); h += 0.4f) { const Vec3 q = b.foot + b.rot[1] * h - k.pos; inside |= fabs(dot(q, k.side)) < 0.6f && fabs(dot(q, k.up)) < 0.35f && fabs(dot(q, k.front)) < 1.7f; }
        sane &= std::isfinite(b.foot.x + b.foot.y + b.foot.z + b.spin.x) && fabs(len(b.rot[1]) - 1) < 1e-3f; top = std::max(top, b.foot.y - b.pos.y); (i ? jump : first) = std::max(i ? jump : first, len(b.foot - last)); far_ = std::max(far_, len(b.foot - b.pos)); lastup = b.rot[1]; last = b.foot;
        if (i % 20 == 0 && i < 200) printf("  t=%.2f s: pé a %.1f m, altura %.1f, inclinação %.0f\n", i * 0.0166, len(b.foot - b.pos), b.foot.y - b.pos.y, lean()); }
    printf("  foi até %.1f m, pé subiu %.1f m, maior passo por quadro %.2f m; 1º quadro %.2f m (para sair do carro: %.2f)\n", far_, top, jump, first, need);
    ck("a árvore é arrancada e lançada", far_ > 2); ck("nunca fica dentro do carro", !inside); ck("sem saltos", jump < 0.7f && first < need + 0.15f && sane);
    ck("desenho e caixa de visibilidade acompanham", seen);
    const Vec3 away = {P.x + 100, P.y, P.z}; run(12, away); printf("  parada: %d, inclinação %.0f\n", g_broken[0].rest, lean()); ck("para deitada no chão", g_broken[0].rest && lean() > 60 && lean() < 110);
    { const Inst w = live3d(*std::find_if(b0.refs.begin(), b0.refs.end(), [](const Ref& r) { return !r.layer->image; })->layer)[std::find_if(b0.refs.begin(), b0.refs.end(), [](const Ref& r) { return !r.layer->image; })->i]; run(1, away); const auto r = std::find_if(b0.refs.begin(), b0.refs.end(), [](const Ref& x) { return !x.layer->image; }); ck("parada não treme", !memcmp(&w, &live3d(*r->layer)[r->i], 24)); }
    { const Vec3 m = g_broken[0].foot + g_broken[0].rot[1] * (tall(g_broken[0]) * .35f), f0 = g_broken[0].foot, s0 = cross(g_broken[0].rot[1], {0, 1, 0}); Vec3 q = m - s0 * 6.f; for (int i = 0; i < 90; ++i) { T += 0.0166; q = q + s0 * 0.1f; Vec3 qq = q; qq.y = b0.pos.y + 0.6f; frame(car_at(qq, s0 * 6.f)); } ck("árvore caída é empurrada pelo carro", len(g_broken[0].foot - f0) > 0.5f); run(12, away); }
    bool hidden = true; for (auto& r : g_broken[0].refs) if (r.layer->image) { char* e = at<char*>(r.layer->r, 0x30) + 0x40 * r.layer->index; hidden &= static_cast<Buf*>(at<void*>(e, 0x10))->data[r.i].scale == 0; char* it = at<char*>(at<char*>(r.layer->r, 0x48), 0) + 0x38 * r.layer->index; hidden &= at<void*>(at<char*>(it, 0x20) + 0x38, 0x18) == at<void*>(e, 0x10); }
    ck("imagem distante some, também nos itens de desenho", hidden);
    size_t changed = 0; for (auto& l : g_layers) { const Inst* v = l->image ? static_cast<Buf*>(at<void*>(at<char*>(l->r, 0x30) + 0x40 * l->index, 0x10))->data.data() : live3d(*l); for (size_t i = 0; i < l->orig.size(); ++i) changed += !!memcmp(v + i, &l->orig[i], 24); }
    ck("só essa árvore mudou", changed == b0.refs.size());
    // o pedaço sai da memória e volta
    { const size_t before = g_broken[0].refs.size(); for (auto& [id, r] : rs) destroy_detour(r, 1); ck("cenário descarregado", g_layers.empty() && g_broken[0].refs.empty());
      run(0.1, car); for (auto& [id, p] : ps) rs[id] = load(p); const Inst* w = nullptr; for (auto& r : g_broken[0].refs) if (!r.layer->image) w = &live3d(*r.layer)[r.i]; ck("pedaço recarregado: continua caída", g_broken.size() == 1 && g_broken[0].refs.size() == before && w && dir(w->up).y < 0.6f); g_bb.clear(); run(0.5, car); }
    run(20, car); ck("perto do carro: não volta", g_broken.size() == 1);
    T += 60; frame(car_at({9e4f, 0, 0})); ck("pausa longa: não volta de repente", g_broken.size() == 1);
    run(16, {9e4f, 0, 0}); run(5, car); ck("longe: volta inteira", g_broken.empty() && pristine());
    fast[0] = -20; hit(P, true, fast); run(2, car); g_on = false; run(5, car); ck("desligar na hora: volta inteira", g_broken.empty() && pristine()); g_on = true;
    ck("nada pendente e sem buffer sobrando", !g_work && g_alive == int(g_layers_img.load()));
    // várias velocidades, terrenos, árvores e lados do carro; frente, ré e de lado
    if (part != '3') { static const char* const kWay[] = {"de frente", "de ré", "de lado"}; const bool V = getenv("V"); int all = 0, any_stand = 0; float all_deep = 0, all_bury = 0, all_float = 0, all_settle = 0; int all_loss = 0, all_box = 0, all_jump = 0, all_shake = 0;
      for (int way = 0; way < 3; ++way) { if (part && part != '0' + way) continue; int cases = 0, loss = 0, stand = 0, box = 0, wild = 0, shake = 0, slowed = 0; float deep = 0, bury = 0, flo = 0, settle = 0, sum = 0, peak = 0;
       for (float sp : {6.f, 12.f, 25.f, 45.f, 80.f}) for (float off : {-0.8f, -0.3f, 0.4f, 0.9f}) for (int k = 0; k < 12; ++k) { if (way && sp > 30) continue;
        g_on = false; run(0.1, away); g_on = true; T += 5;
        Vec3 t = tris[(size_t(k) * 7919 + 131) % n], root; if (!find(t, &root)) continue; set_land(root, (k % 3 - 1) * 0.3f, (k % 4 - 1.5f) * 0.2f, (k % 5) * 0.2f);
        const Vec3 d = {cosf(k * .7f), 0, sinf(k * .7f)}, sd = cross({0, 1, 0}, d); const float yaw = way == 0 ? 0 : way == 1 ? 3.14159f : 1.5708f, half = way == 0 ? 2.05f : way == 1 ? 2.55f : 0.97f;
        auto on_land = [](Vec3 p) { p.y = land_y(p.x, p.z) + 0.6f; return p; };
        Vec3 pos = on_land(root - d * (half + 0.1f) - sd * (off * (way == 2 ? 2 : 1))); float v[3] = {d.x * sp, 0, d.z * sp}, w[3] = {}; t.y = root.y + 0.5f;
        if (!contact(t, true, car_at(pos, d * sp, yaw), v, w) || g_broken.size() != 1) continue;
        ++cases; loss += fabs(sqrtf(v[0] * v[0] + v[2] * v[2]) / sp - 0.97f) > 1e-3f || len({w[0], w[1], w[2]}) > 0.61f;
        Vec3 vel{v[0], 0, v[2]}; Vec3 last = g_broken[0].foot; float in = 0, big = 0; bool b_box = false;
        for (int i = 0; i < 240; ++i) { T += 0.0166; const Vec3 next = on_land(pos + vel * 0.0166f); vel.y = (next.y - pos.y) / 0.0166f; const Car c = car_at(pos, vel, yaw); vel.y = 0; frame(c); const Broken& b = g_broken[0]; peak = std::max(peak, b.foot.y - land_y(b.foot.x, b.foot.z));
          for (float h = 0; h <= tall(b); h += 0.2f) for (const Vec3& at_pos : {pos, next}) { const Vec3 q = b.foot + b.rot[1] * h - at_pos; const float x = dot(q, c.side), y = dot(q, c.up), z = dot(q, c.front);
            in = std::max(in, std::min({x - c.lo.x, c.hi.x - x, z - c.lo.z, c.hi.z - z, c.hi.y - y, y - c.lo.y})); }
          pos = next; const float j2 = len(b.foot - last); last = b.foot; big = std::max(big, j2 - 2.2f * sp * 0.0166f);
          for (auto& r : b.refs) if (!r.layer->image) { const Vec3 p = place(*r.layer, live3d(*r.layer)[r.i]) - (place(*r.layer, r.layer->orig[r.i]) - b.pos); b_box |= len(p - b.foot) > 0.03f + 0.002f * tall(b); } }
        // assentar longe do carro: tempo e tremida (o desenho volta para trás)
        const Vec3 far_car = {pos.x + 150, pos.y, pos.z}; float t_rest = 0; int back = 0; Vec3 up0 = g_broken[0].rot[1], dlast{};
        while (!g_broken[0].rest && t_rest < 12) { const float lying = g_broken[0].lying; T += 0.0166; t_rest += 0.0166f; frame(car_at(far_car)); const Vec3 u = g_broken[0].rot[1], du = u - up0; if (lying > 0.3f && len(du) > 1e-4f) { back += dot(du, dlast) < 0; dlast = du; } up0 = u; }
        const Broken& b = g_broken[0]; float low = 0, gap = 1e9f; for (float a = 0; a <= 1.001f; a += 0.05f) { const Vec3 p = b.foot + b.rot[1] * (a * tall(b)); const float g = p.y - land_y(p.x, p.z); low = std::max(low, -g); gap = std::min(gap, g); }
        if (V && (in > .15f || low > .3f || gap > .6f || t_rest > 5 || back > 6 || big > .8f || !b.rest || fabs(b.rot[1].y) > .75f)) printf("   %s v=%.0f lado %.1f k=%d alt %.0f copa %.1f: dentro %.2f, enterrada %.2f, no ar %.2f, assenta %.1f s, vaivém %d, salto %.2f, parada %d, up %.2f\n", kWay[way], sp, off, k, tall(b), b.crown, in, low, gap, t_rest, back, big, b.rest, b.rot[1].y);
        deep = std::max(deep, in); bury = std::max(bury, low); flo = std::max(flo, gap); settle = std::max(settle, t_rest); sum += t_rest; wild += big > 0.8f; box += b_box; shake += back > 6; stand += !b.rest || fabs(b.rot[1].y) > 0.75f; slowed += len(b.foot - b.pos) < 0.3f; }
       printf("  %-9s %3d batidas: entra no carro até %.2f m; enterrada até %.2f m; no ar até %.2f m; assenta em %.1f s (média %.1f); saltos %d, vaivém %d, de pé %d, parada no lugar %d; pé subiu até %.1f m\n", kWay[way], cases, deep, bury, flo, settle, sum / cases, wild, shake, stand, slowed, peak);
       all += cases; all_loss += loss; all_box += box; all_jump += wild; all_shake += shake; any_stand += stand + slowed; all_deep = std::max(all_deep, deep); all_bury = std::max(all_bury, bury); all_float = std::max(all_float, flo); all_settle = std::max(all_settle, settle); }
      ck("frente, ré e lado: não entra no carro", all > (part ? 130 : 400) && all_deep < 0.2f); ck("terreno irregular: não fica enterrada nem no ar", all_bury < 0.3f && all_float < 0.6f); ck("assenta rápido e sem vaivém", all_settle < 6 && !all_shake);
      ck("sem saltos", !all_jump); ck("carro perde 3% e leva tranco leve", !all_loss); ck("desenho acompanha", !all_box); ck("sempre termina deitada e parada", !any_stand);
      g_on = false; run(5, away); ck("depois das batidas: tudo inteiro", g_broken.empty() && pristine()); g_on = true; g_fallen = 0; }
    if (part && part != '3') { printf("%d de %d ok\n", total - bad_n, total); return bad_n != 0; }
    // forma do carro
    { struct Box { char type; char pad[15]; float lo[3], hi[3]; }; static Box one{8, {}, {-1, -.5f, -2.4f}, {.9f, .7f, .1f}}, two{8, {}, {-.8f, -.4f, 0}, {1, .8f, 2}}; const char* kids[2] = {(char*)&one, (char*)&two}; alignas(8) char group[32] = {6}; at<const char**>(group, 8) = kids; at<uint32_t>(group, 16) = 2;
      const FarthestFn far_ = [](const void* s, float* o, const float* d) -> void* { const Box* b = (const Box*)s; for (int j = 0; j < 3; ++j) o[j] = d[j] < 0 ? b->lo[j] : b->hi[j]; return o; }; Vec3 lo{}, hi{}; const bool ok = car_box(group, far_, &lo, &hi);
      ck("caixa do carro pela forma do jogo", ok && lo.x == -1 && lo.z == -2.4f && hi.x == 1 && hi.y == .8f && hi.z == 2 && !car_box(nullptr, far_, &lo, &hi)); }
    // som: o objeto do jogo de mentira, com a árvore no índice 3
    { static uint32_t names[5] = {9, 8, 7, 6, 5}, pairs[10] = {1, 2, kTreeGroup, 4, 5, kTreeSound, kTreeGroup, kTreeSound, 7, 8}; static char obj[0x80]; g_heard_obj = obj; at<void*>(obj, 0x30) = pairs; at<void*>(obj, 0x38) = names; at<void*>(obj, 0x40) = names + 5; g_sound_tick = &fake_sound_tick; g_sound_play = &fake_play;
      g_on = false; run(1, away); g_on = true; g_cars.clear(); g_sounds.clear(); g_has_sound = false; set_land(q = [&] { Vec3 o; find(P, &o); return o; }(), 0, 0, 0); float v[3] = {25, 0, 0}; hit(P, true, v); sound_detour(obj);
      ck("som da batida, na velocidade do carro", g_heard.size() == 1 && g_heard[0].first == 3 && fabs(g_heard[0].second - 25) < 0.1f); g_heard.clear();
      for (int i = 0; i < 700; ++i) { T += 0.0166; frame(car_at(away)); sound_detour(obj); } float loud = 0; for (auto& h : g_heard) loud = std::max(loud, h.second); printf("  sons da queda: %zu, mais forte %.1f m/s\n", g_heard.size(), loud);
      ck("som ao cair no chão, sem repetir demais", g_heard.size() >= 1 && g_heard.size() <= 8 && loud > 3 && loud < 40 && g_broken[0].rest); g_heard.clear();
      for (int i = 0; i < 60; ++i) { T += 0.0166; frame(car_at(away)); sound_detour(obj); } ck("parada: silêncio", g_heard.empty());
      // atropelar a árvore caída: som e um tranco pequeno, uma vez
      { const Vec3 m = g_broken[0].foot + g_broken[0].rot[1] * (tall(g_broken[0]) * .35f), s0 = cross(g_broken[0].rot[1], {0, 1, 0}); const Vec3 d = s0 * (1 / len(s0)); Vec3 c = m - d * 8.f; float cv[3] = {d.x * 15, 0, d.z * 15}, cw[3] = {}; for (int i = 0; i < 40; ++i) { T += 0.0166; c = c + Vec3{cv[0], 0, cv[2]} * 0.0166f; c.y = O.y + 0.6f; tick(&ID, car_at(c, {cv[0], 0, cv[2]}), 0.0166f, cv, cw); sound_detour(obj); }
        const float left = sqrtf(cv[0] * cv[0] + cv[2] * cv[2]); printf("  atropelar a caída a 15 m/s: sobra %.2f m/s, giro %.2f, sons %zu\n", left, len({cw[0], cw[1], cw[2]}), g_heard.size()); ck("árvore caída: som e tranco de no máximo 1%", left < 15 && left >= 14.8f && len({cw[0], cw[1], cw[2]}) < 0.35f && !g_heard.empty()); }
      at<void*>(obj, 0x40) = names + 3; g_heard.clear(); say_sound(P, {9, 0, 0}); sound_detour(obj); ck("mapa sem esse som: não toca nada", g_heard.empty() && g_sound_index == -1); at<void*>(obj, 0x38) = nullptr; say_sound(P, {9, 0, 0}); sound_detour(obj); ck("tabela ainda vazia: não toca nada", g_heard.empty()); }
    // parede 7 m adiante: a árvore bate e fica do lado de cá
    { int through = 0, cases = 0, stuck = 0; float far_ = 0; for (float sp : {10.f, 25.f, 45.f, 70.f}) for (int k = 0; k < 10; ++k) { g_on = false; run(0.1, away); g_on = true; T += 5; g_cars.clear(); Vec3 t = tris[(size_t(k) * 7919 + 131) % n], root; if (!find(t, &root)) continue; set_land(root, 0, 0, 0); WALL = 7; float v[3] = {sp, 0, 0}, w[3] = {}; t.y = root.y + 0.5f;
        const Vec3 stop_{root.x - 60, root.y + .6f, root.z}; if (!contact(t, true, car_at(root - Vec3{2.2f, 0, 0}, {sp, 0, 0}), v, w)) continue; ++cases; bool over = false; for (int i = 0; i < 900 && !(g_broken[0].rest); ++i) { T += 0.0166; frame(car_at(stop_)); const Broken& b = g_broken[0]; for (float a : {0.f, .18f, .35f, .55f, .75f, .95f}) { const Vec3 p = b.foot + b.rot[1] * (a * tall(b)); if (p.y > O.y + 5.8f) over = over || p.x > O.x + WALL; else if (!over) far_ = std::max(far_, p.x - (O.x + WALL)); } } through += far_ > 0.15f; stuck += !g_broken[0].rest; }
      WALL = 0; printf("  parede: %d batidas, passou até %.2f m\n", cases, far_); ck("parede segura a árvore", cases > 30 && !through); ck("junto da parede também para", stuck == 0); g_on = false; run(5, away); g_on = true; g_cars.clear(); }
    { Tri t{{0, 0, 0}, {4, 0, 0}, {0, 4, 0}, {}}; ck("ponto mais perto do triângulo", len(closest(t, {1, 1, 3}) - Vec3{1, 1, 0}) < 1e-5f && len(closest(t, {-1, -1, 0})) < 1e-5f && len(closest(t, {4, 4, 0}) - Vec3{2, 2, 0}) < 1e-5f && len(closest(t, {2, -3, 0}) - Vec3{2, 0, 0}) < 1e-5f && len(closest(t, {9, 0, 0}) - Vec3{4, 0, 0}) < 1e-5f); }
    // vários carros no mesmo quadro: a física roda uma vez por quadro
    { float v[3] = {20, 0, 0}; const int ids[3] = {}; g_cars.clear(); g_stepped = false; set_land({P.x, P.y - .5f, P.z}, 0, 0, 0); hit(P, true, v); const float y0 = 1; (void)y0; g_broken[0].vel = {0, 0, 0}; g_broken[0].spin = {}; g_broken[0].foot.y += 40; g_broken[0].hi.y += 500; const float h0 = g_broken[0].foot.y; const Vec3 off_{P.x + 150, P.y, P.z};
      for (int i = 0; i < 30; ++i) { T += 0.0166; for (int k = 0; k < 3; ++k) if (!(k == 2 && i > 20)) tick(&ids[k], car_at(off_), 0.0166f); } const float fell = h0 - g_broken[0].foot.y, want = 0.5f * 9.81f * powf(30 * 0.0166f, 2); printf("  3 carros, 30 quadros: caiu %.2f m (certo: %.2f)\n", fell, want); ck("tempo certo com vários carros", fabs(fell - want) < 0.25f); g_on = false; run(5, away); g_cars.clear(); g_on = true; g_fallen = 0; }
    remember(); for (size_t i = 0; i < tris.size() && g_fallen < 1500; i += 3) { float v[3] = {25, 0, 5}; hit(tris[i], true, v); }
    printf("  derrubadas em sequência: %u, guardadas %zu\n", g_fallen.load(), g_broken.size()); ck("limite de árvores caídas", g_broken.size() <= kMaxBroken);
    { double worst = 0; for (int i = 0; i < 600; ++i) { T += 0.0166; const double a = clock_now(); frame(car_at(car)); worst = std::max(worst, clock_now() - a); } printf("  pior atualização com o limite cheio: %.2f ms\n", worst * 1e3); }
    g_on = false; run(20, car); ck("tudo volta com o limite cheio", g_broken.empty() && pristine()); g_on = true;
    // várias threads: colisões, atualização, cenário entrando e saindo
    g_bb.clear(); g_now = &clock_now; g_last_tick = g_last_step = 0; std::atomic<bool> stop{false}; std::vector<std::thread> th;
    for (int k = 0; k < 3; ++k) th.emplace_back([&, k] { unsigned s = 7 * k + 1; while (!stop) { s = s * 1103515245 + 12345; float v[3] = {20, 0, float(k)}; hit(tris[(s >> 8) % n], true, v); } });
    for (int k = 0; k < 2; ++k) th.emplace_back([&, k] { static const int ids[2] = {}; alignas(16) static thread_local char out[kMeshMost * 0x80]; uint32_t m; while (!stop) { mesh_detour((void*)&O, _mm_setzero_ps(), _mm_setzero_ps(), out, &m); tick(&ids[k], car_at(car), 0.0166f); } });
    th.emplace_back([&] { unsigned s = 3; while (!stop) { s = s * 1103515245 + 12345; auto it = std::next(rs.begin(), (s >> 8) % rs.size()); destroy_detour(it->second, 1); it->second = load(ps[it->first]); } });
    Sleep(8000); stop = true; for (auto& t : th) t.join();
    g_on = false; int turns = 0; for (; turns < 3000 && g_work; ++turns) { frame(car_at(car)); Sleep(9); }
    size_t dirty = 0; for (auto& l : g_layers) dirty += l->dirty;
    printf("  atualizações até assentar %d; caídas %zu, a refazer %zu, a soltar %zu, buffers %d de %u, intacto %d, derrubadas %u, feitos %u, camadas %zu\n", turns, g_broken.size(), dirty, g_retired.size(), g_alive.load(), g_layers_img.load(), pristine(), g_fallen.load(), g_made.load(), g_layers.size());
    ck("8 s com várias threads: tudo volta", g_broken.empty() && pristine() && !g_work && g_alive == int(g_layers_img.load()));
    printf("%d de %d ok\n", total - bad_n, total); return bad_n != 0;
}
