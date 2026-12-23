// Teste fora do jogo da opção de colisão nas áreas. Roda o código real do exe (pilha de predefinições, checagem de carro
// encostado e estado do corpo) com carros simulados. Simulado: componentes das áreas, memória e o contato fino de malhas.
// Uso: areas_teste <exe do jogo>. Ligar com -Wl,--image-base=0x7ff600000000.
#include "../src/areas_colisao.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
static char* const B = reinterpret_cast<char*>(0x140000000ull);
static int bad, total;
static void ck(const char* n, bool ok) { ++total; bad += !ok; printf("%s %s\n", ok ? "ok   " : "FALHA", n); }
static void jmp(uint32_t rva, void* to) { unsigned char* q = (unsigned char*)B + rva; q[0] = 0x48; q[1] = 0xB8; memcpy(q + 2, &to, 8); q[10] = 0xFF; q[11] = 0xE0; }
static void* g_alloc(size_t n) { return calloc(1, n); }
static void g_free(void* p) { free(p); }
static int touch(void*, void*) { return 1; }      // malhas encostadas quando as esferas (código real) se cruzam
static long long zero() { return 0; }
static LONG CALLBACK veh(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) { printf("  [falha em %p, chamado de %p]\n", e->ExceptionRecord->ExceptionAddress, *(void**)e->ContextRecord->Rsp); fflush(stdout); }
    return EXCEPTION_CONTINUE_SEARCH;
}
static void* vt_stub[0x400];
static float NONE;
struct Car {
    char *m, *body, *col;
    Car() {
        m = (char*)calloc(1, 0x9000); char* b = (char*)calloc(1, 0xE000); body = b + 0x4B0; col = m + 0x7280;
        *(void**)m = vt_stub; *(void**)body = B + 0x4682608; *(char**)(m + 0x71E8) = body;
        *(float*)(b + 0x15C) = 2.5f;                       // raio
        *(char**)(m + 0x110) = (char*)calloc(1, 0x400);
        for (int o : {8, 0x18}) { void** s = (void**)calloc(1, 0x20); s[0] = s[1] = s; *(void**)(col + o) = s; }
    }
    void pos(float x, float z) { float p[3] = {x, 0, z}; memcpy(body - 0x480, p, 12); }
    int off() { return (unsigned char)body[-6]; }
    void init() { void* self = m; ((void (*)(void*, void*))(B + 0x189FDA0))(col, &self); }
    float alpha() { return *(float*)(col + 0x60); }
    int depth() { return (int)*(size_t*)(col + 0x10); }
};
struct Comp { char* m; int a; Comp(int k) : m((char*)calloc(1, 0x1000)), a(k) {} };
struct Entity { Car* car; };
static LONG g_refs;
static void rc0(void*) {} static void* rcvt[2] = {(void*)rc0, (void*)rc0};
struct Rc { void** vt; LONG s, w; } g_rc{rcvt, 1, 1};
static char g_link[0x100];
static void* entity_car(void* e, areas::Shared* out) { *(char**)(g_link + 0xC8) = ((Entity*)e)->car->m; InterlockedIncrement(&g_rc.s); ++g_refs; out->p = g_link; out->rc = &g_rc; return out; }
static Entity g_ent;
template <int A> void o_start(void* c, void* e) { *(void**)((char*)c + areas::kCarOffset[A]) = e; ((char*)c)[areas::kActiveOffset[A]] = 1; }
template <int A> void o_end(void* c, void*) { *(void**)((char*)c + areas::kCarOffset[A]) = nullptr; ((char*)c)[areas::kActiveOffset[A]] = 0; }
template <int A> void o_abort(void* c, void* x) { if (((char*)c)[areas::kActiveOffset[A]]) areas::end_detour<A>(c, x); }
template <int A> void o_rewind(void* c, void* x) { if (((char*)c)[areas::kActiveOffset[A]] != ((char*)c)[areas::kActiveOffset[A] + 1]) areas::end_detour<A>(c, x); }
static void o_update(char* col, float) { ((void (*)(void*))(B + 0x18B94C0))(col); }
static void frame(Car& c, int n = 1) { while (n--) areas::collidable_update_detour(c.col, 0.0166f); }
static int g_ev[6];
static void drive(Car& c, float from, float to) { for (float z = from; from < to ? z <= to : z >= to; z += from < to ? 5 : -5) { c.pos(0, z); frame(c); } }

template <int A> void run(Car& me, Car& other, Car& traffic) {
    using namespace areas;
    printf("--- %s\n", A ? "velocidade" : "drift");
    Comp c(A); Comp idle(A);
    auto start = [&] { start_detour<A>(c.m, &g_ent); };
    auto finish = [&] { end_detour<A>(c.m, nullptr); };
    auto rewind = [&](bool back_in) { c.m[kActiveOffset[A] + 1] = back_in; if (back_in) *(void**)(c.m + kCarOffset[A]) = &g_ent;
        if (back_in) c.m[kActiveOffset[A]] = 1; else c.m[kActiveOffset[A] + 1] = !c.m[kActiveOffset[A]] ? 0 : 0;
        rewind_detour<A>(idle.m, nullptr); rewind_detour<A>(c.m, nullptr); };
    other.pos(500, 500); traffic.pos(-500, 500); me.pos(0, 0); frame(me);
    const int d0 = me.depth();
    ck("fora da area: colisao ligada", me.off() == 0);
    start(); drive(me, 0, 600);
    ck("dentro: colisao desligada", me.off() == 2 && me.alpha() == 0.5f);
    ck("dentro: os outros carros nao mudam", other.off() == 0 && traffic.off() == 0);
    finish(); drive(me, 605, 610);
    ck("saiu: colisao volta", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    start(); drive(me, 0, 600); other.pos(0, 600); me.pos(0, 600); frame(me); finish(); frame(me, 5);
    ck("saiu dentro de um Drivatar: espera", me.off() == 2);
    other.pos(500, 500); frame(me, 3); ck("Drivatar se afastou: colisao volta", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    start(); drive(me, 0, 600); traffic.pos(0, 600); me.pos(0, 600); frame(me); finish(); frame(me, 5);
    ck("saiu dentro de um carro de trafego: espera", me.off() == 2);
    traffic.pos(-500, 500); frame(me, 3); ck("trafego se afastou: colisao volta", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    // voltar no tempo
    start(); drive(me, 0, 400); me.pos(0, 200); rewind(true); bool ok = true;
    for (float z = 200; z < 600; z += 5) { me.pos(0, z); frame(me); ok &= me.off() == 2; }
    ck("voltou no tempo ainda na area: nunca religa", ok);
    finish(); frame(me, 3); ck("depois sai: colisao volta", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    start(); drive(me, 0, 600); finish(); drive(me, 600, 640); me.pos(0, 500); rewind(true); frame(me, 3);
    ck("ja tinha saido e voltou no tempo para dentro: desligada", me.off() == 2 && me.alpha() == 0.5f);
    finish(); frame(me, 3); ck("saiu de novo: volta", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    start(); drive(me, 0, 100); me.pos(0, -20); rewind(false); ok = true;
    for (float z = -20; z < 100; z += 5) { me.pos(0, z); frame(me); ok &= me.off() == 2; }
    ck("a volta no tempo cancelou a area: continua desligada perto dela", ok);
    start(); drive(me, 0, 300); ck("entrou de novo: desligada", me.off() == 2 && me.alpha() == 0.5f);
    finish(); frame(me, 3); ck("e volta ao sair", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    // viagem rapida
    start(); drive(me, 0, 300); travel_detour<A>(c.m, nullptr); frame(me, 30);
    ck("viagem rapida dentro da area: continua desligada", me.off() == 2 && c.m[kActiveOffset[A]] == 0);
    me.pos(20, 10); frame(me, 30); ck("chegou de novo na area: continua desligada", me.off() == 2 && me.alpha() == 0.5f);
    me.pos(3000, 3000); frame(me, 3); ck("chegou longe da area: colisao normal", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    // corrida e carregamento
    me.pos(0, 0); start(); drive(me, 0, 300); travel_detour<A>(c.m, nullptr); frame(me); race_detour<A>(c.m, nullptr); frame(me, 2);
    ck("corrida perto da area: colisao normal", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    me.pos(0, 0); start(); drive(me, 0, 300); race_detour<A>(c.m, nullptr); frame(me, 2);
    ck("corrida durante a area: colisao normal", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    me.pos(0, 0); start(); drive(me, 0, 300); me.pos(9000, 0); frame(me, 3);
    ck("carregamento sem aviso: colisao normal longe da area", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    finish();
    // opcao na hora
    me.pos(0, 0); g_on = false; start(); drive(me, 0, 50); ck("opcao normal: colisao ligada na area", me.off() == 0);
    g_on = true; frame(me); ck("mudou na hora: desligou", me.off() == 2 && me.alpha() == 0.5f);
    g_on = false; frame(me, 2); ck("mudou na hora: ligou", me.off() == 0 && me.alpha() == 1.0f && me.depth() == d0);
    g_on = true; finish(); frame(me, 2);
}

int main(int, char** v) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    HANDLE f = CreateFileA(v[1], GENERIC_READ, 1, nullptr, 3, 0, nullptr), mp = CreateFileMappingA(f, nullptr, PAGE_READONLY, 0, 0, nullptr);
    char* s = (char*)MapViewOfFile(mp, FILE_MAP_READ, 0, 0, 0);
    auto* nt = (IMAGE_NT_HEADERS64*)(s + *(int*)(s + 60));
    if (VirtualAlloc(B, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE) != B) return printf("base ocupada\n"), 2;
    memcpy(B, s, nt->OptionalHeader.SizeOfHeaders);
    auto* h = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) memcpy(B + h[i].VirtualAddress, s + h[i].PointerToRawData, std::min(h[i].SizeOfRawData, h[i].Misc.VirtualSize));
    AddVectoredExceptionHandler(1, veh);
    uint32_t w = 0; ck("os 14 trechos conferem com o executavel real", areas::code_ok(B, &w));
    NONE = *(float*)(B + 0x3561D74);
    jmp(0x1EDBD00, (void*)g_alloc); jmp(0x3680C0, (void*)g_free); jmp(0x17D0388, (void*)g_free); jmp(0x1D744D0, (void*)touch); jmp(areas::kEntityCar, (void*)entity_car);
    // funções do Windows que o exe importa
    for (auto* im = (IMAGE_IMPORT_DESCRIPTOR*)(B + nt->OptionalHeader.DataDirectory[1].VirtualAddress); im->Name; ++im) {
        HMODULE m = LoadLibraryA(B + im->Name);
        auto* o = (ULONG_PTR*)(B + im->OriginalFirstThunk); auto* t = (ULONG_PTR*)(B + im->FirstThunk);
        for (; *o; ++o, ++t) if (void* p = m && !(*o >> 63) ? (void*)GetProcAddress(m, B + *o + 2) : nullptr) *t = (ULONG_PTR)p;
    }
    *(void**)(B + 0x2CF0908) = (void*)memcmp;
    for (void*& p : vt_stub) p = (void*)zero;
    // predefinições do jogo (collidablepresets.xml): alfa, colisão (1 ligada, 2 desligada)
    struct P { const char* n; float a; int c; } ps[] = {{"default", 0, 2}, {"default_local", 1, 1}, {"intersection", NONE, 2}, {"tag_ghosting", 0.5f, 2}};
    char* pv = (char*)calloc(4, 0x48);
    for (int i = 0; i < 4; ++i) { char* p = pv + i * 0x48; *(float*)p = ps[i].a; *(int*)(p + 4) = ps[i].c; for (int o = 0xC; o < 0x1C; o += 4) *(float*)(p + o) = NONE; if (i == 3) *(float*)(p + 0x10) = 0.5f; strcpy(p + 0x20, ps[i].n); *(size_t*)(p + 0x30) = strlen(ps[i].n); *(size_t*)(p + 0x38) = 15; }
    *(char**)(B + 0x4E6C1D8) = pv; *(char**)(B + 0x4E6C1E0) = pv + 4 * 0x48;
    Car me, other, traffic; Car* cars[] = {&me, &other};
    char* mgr = (char*)calloc(1, 0x400); char* list[2] = {me.m, other.m}; char* tr[1] = {traffic.body};
    char* lv[2] = {(char*)list, (char*)(list + 2)}; char* tv[2] = {(char*)tr, (char*)(tr + 1)};
    *(void**)(mgr + 0x70) = lv; *(void**)(mgr + 0x250) = tv;
    for (Car* c : cars) { c->init(); areas::GameString n{}; strcpy(n.text, "default_local"); n.size = 13; n.capacity = 15; ((char (*)(void*, void*))(B + 0x18A90D0))(c->col, &n); }
    for (Car* c : cars) *(char**)(c->m + 0x120) = mgr;
    areas::g_base = B; areas::g_report = [](int e) { ++g_ev[e]; }; areas::g_collidable_update = o_update; g_ent.car = &me;
#define ORIG(A) areas::g_start[A] = o_start<A>; areas::g_end[A] = o_end<A>; areas::g_travel[A] = o_abort<A>; areas::g_race[A] = o_abort<A>; areas::g_rewind[A] = o_rewind<A>;
    ORIG(0) ORIG(1)
    run<0>(me, other, traffic); run<1>(me, other, traffic);
    ck("referencias devolvidas ao jogo", g_rc.s == 1 && g_refs > 0);
    ck("o jogo aceitou todas as mudancas", g_ev[2] == 0);
    printf("%d testes, %d falhas\n", total, bad);
    return bad;
}
