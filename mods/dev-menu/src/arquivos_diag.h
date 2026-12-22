// arquivos_diag.h - diagnóstico (1.25.0): quando o jogo abre os arquivos que os mods entregam (pasta mediaoverride).
// Incluído dentro do namespace anônimo do mod. Só com o "Registro de diagnóstico" ligado.
//
// Para saber quais opções podem valer sem reiniciar: um arquivo que o jogo só abre ao iniciar (o banco, as vagas da
// Golias) precisa de reinício; um que ele abre de novo durante o jogo (por exemplo os tiles do mapa ao abrir o mapa, ou o
// HUD depois de uma corrida) passa a valer na próxima vez que ele for aberto. O log mostra cada arquivo nas 3 primeiras
// aberturas e depois a cada 10, com os segundos desde que o jogo começou.

namespace arqdiag {

using CreateFileWFn = HANDLE(WINAPI*)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
using CreateFile2Fn = HANDLE(WINAPI*)(LPCWSTR, DWORD, DWORD, DWORD, void*);
CreateFileWFn g_cfw = nullptr;
CreateFile2Fn g_cf2 = nullptr;
std::mutex g_mx;
std::unordered_map<std::wstring, int> g_count;
std::atomic<int> g_lines{0};
ULONGLONG g_t0 = 0;
thread_local bool t_inside = false;

bool is_override(LPCWSTR p) {
    static const wchar_t kKey[] = L"mediaoverride";
    if (!p) return false;
    for (; *p; ++p) {
        int i = 0;
        while (kKey[i] && p[i] && (p[i] | 0x20) == kKey[i]) ++i;
        if (!kKey[i]) return true;
    }
    return false;
}

void note(LPCWSTR path, DWORD access, const char* api) {
    if (!g_debug || t_inside || (access & (GENERIC_WRITE | FILE_WRITE_DATA | DELETE)) || !is_override(path)) return;
    t_inside = true;
    int n = 0;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        n = ++g_count[path];
    }
    if ((n <= 3 || n % 10 == 0) && g_lines.fetch_add(1) < 600) {
        const wchar_t* tail = path;
        for (const wchar_t* p = path; *p; ++p) if ((p[0] | 0x20) == L'm' && is_override(p)) { tail = p; break; }
        char u8[400];
        const int len = WideCharToMultiByte(CP_UTF8, 0, tail, -1, u8, sizeof u8 - 1, nullptr, nullptr);
        u8[len > 0 ? len : 0] = 0;
        say("arquivo aberto pelo jogo (%s, vez %d, %.1f s): %s", api, n, (GetTickCount64() - g_t0) / 1000.0, u8);
    }
    t_inside = false;
}

HANDLE WINAPI cfw_detour(LPCWSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t) {
    note(p, a, "CreateFileW");
    return g_cfw(p, a, s, sa, c, f, t);
}
HANDLE WINAPI cf2_detour(LPCWSTR p, DWORD a, DWORD s, DWORD c, void* x) {
    note(p, a, "CreateFile2");
    return g_cf2(p, a, s, c, x);
}

std::atomic<bool> g_installed{false};
void install() {   // 1.25.2: também ao ligar o registro de diagnóstico no menu; só uma vez
    if (g_installed.exchange(true)) return;
    g_t0 = GetTickCount64();
    HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
    if (!kb) return;
    void* a = reinterpret_cast<void*>(GetProcAddress(kb, "CreateFileW"));
    void* b = reinterpret_cast<void*>(GetProcAddress(kb, "CreateFile2"));
    int ok = 0;
    if (a) if (FH3Hook* h = g_api->hook_function(g_mod, "diagnóstico: CreateFileW", a, reinterpret_cast<void*>(&cfw_detour), reinterpret_cast<void**>(&g_cfw)))
        ok += g_api->enable_hooks(g_mod, h);
    if (b) if (FH3Hook* h = g_api->hook_function(g_mod, "diagnóstico: CreateFile2", b, reinterpret_cast<void*>(&cf2_detour), reinterpret_cast<void**>(&g_cf2)))
        ok += g_api->enable_hooks(g_mod, h);
    say("diagnóstico de arquivos: %d de 2 ganchos (registra quando o jogo abre os arquivos da mediaoverride)", ok);
}

}  // namespace arqdiag
