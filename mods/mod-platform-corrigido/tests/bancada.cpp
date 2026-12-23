// Bancada: um "azimuth.exe" mínimo que carrega o DINPUT8.dll da própria pasta, como o Azimuth faz, sem jogo nenhum.
// Fecha a janela de aviso da plataforma (guardando o texto) e sai depois de argv[1] segundos.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
static BOOL CALLBACK kid(HWND h, LPARAM f) { wchar_t t[2048]; if (GetWindowTextW(h, t, 2048) > 3) { char u[6144]; WideCharToMultiByte(CP_UTF8, 0, t, -1, u, sizeof u, 0, 0); std::fprintf((FILE*)f, "AVISO: %s\n", u); } return TRUE; }
int main(int c, char** v) {
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); *wcsrchr(p, L'\\') = 0; lstrcatW(p, L"\\DINPUT8.dll");
    FILE* f = std::fopen("bancada.txt", "wb"); HMODULE m = LoadLibraryW(p);
    std::fprintf(f, "DINPUT8: %s (%lu)\n", m ? "carregada" : "RECUSADA", m ? 0 : GetLastError());
    const ULONGLONG t0 = GetTickCount64(), s = (c > 1 ? std::atoi(v[1]) : 5) * 1000ull;
    while (GetTickCount64() - t0 < s) {
        HWND w = FindWindowW(L"#32770", L"FH3 Mod Platform"); DWORD pid = 0;
        if (w && GetWindowThreadProcessId(w, &pid) && pid == GetCurrentProcessId()) { std::fprintf(f, "aviso aos %llu ms\n", GetTickCount64() - t0); EnumChildWindows(w, kid, (LPARAM)f); PostMessageW(w, WM_CLOSE, 0, 0); Sleep(200); }
        Sleep(50);
    }
    std::fclose(f); ExitProcess(0);
}
