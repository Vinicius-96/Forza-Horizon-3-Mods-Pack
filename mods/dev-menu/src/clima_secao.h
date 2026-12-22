// clima_secao.h - seções da página do mod que abrem e fecham (1.21.1; várias desde a 1.22.0). Incluído no namespace anônimo do mod.
// Tudo aqui roda na thread do menu, menos section_try_install.
#include "clima_secao_xaml.h"

// ---- as seções: montadas ao carregar (menu_section, linhas, menu_section_end); começam fechadas e não vão para o ini ----
struct MenuSection {
    const char* key = nullptr;
    const char* header = nullptr;
    std::string last;                              // rótulo da última linha (UTF-8)
    std::string name;                              // nome do cabeçalho na página aberta (thread do menu)
    int rows = 0;                                  // linhas depois do cabeçalho
    std::atomic<bool> open{false};
    std::atomic<uint32_t> changed_at{0};
};
MenuSection g_sections[8];
int g_section_count = 0;
bool g_section_filling = false;
std::wstring g_mount;                              // pasta Mount do jogo
std::atomic<char*> g_menu_game{nullptr};           // base do jogo, quando o código dele está pronto

void section_on_change(void*, const char* key, int v) {
    for (int i = 0; i < g_section_count; ++i)
        if (std::strcmp(g_sections[i].key, key) == 0) { g_sections[i].open = v != 0; g_sections[i].changed_at = GetTickCount(); }
}
void menu_section(const char* key, const char* header, const char* desc) {
    if (g_section_count >= int(std::size(g_sections))) return;
    MenuSection& s = g_sections[g_section_count++];
    s.key = key;
    s.header = header;
    g_section_filling = true;
    g_mount = g_api->game_dir ? g_api->game_dir : L"";
    FH3Setting row{};
    row.size = sizeof row;
    row.key = key;
    row.label = header;
    row.description = desc;
    row.on_change = section_on_change;
    texto_menu::add_setting(g_api, g_mod, row);
}
void menu_section_row(const char* label) {         // chamada por toda linha do mod; só conta dentro de uma seção
    if (!g_section_filling) return;
    ++g_sections[g_section_count - 1].rows;
    g_sections[g_section_count - 1].last = label;
}
void menu_section_end() { g_section_filling = false; }
std::vector<clima_secao::Section> menu_sections() {
    std::vector<clima_secao::Section> v;
    for (int i = 0; i < g_section_count; ++i)
        v.push_back({texto_menu::latin1(g_sections[i].header), texto_menu::latin1(g_sections[i].last.c_str()), g_sections[i].rows});
    return v;
}

constexpr uint32_t kSecRecordRva = 0x1182CB0;                      // registro da cena (o platform troca a página aqui)
constexpr uint32_t kSecPageVtRva = 0x4566590;                      // vtable da página; 179 = botões
constexpr uint32_t kSecShownRva = 0x13A19A0, kSecButtonRva = 0x14981A0;
constexpr uint32_t kSecChangeRva = 0x1EF1330;                      // seletor: muda a posição em +1/-1 (as setas chamam esta)
constexpr uint32_t kSecInputRva = 0x203E730;                       // gerenciador de entrada; +0x98 teclado, +0x40 dele o foco
constexpr uint32_t kSecFindRva = 0x20EA170, kSecStrRva = 0x2094100, kSecStrFreeRva = 0x2095E20;
constexpr int kSecAccept = 1000000;                                // A / Enter, como a página recebe
const CodeGuard kSecGuards[] = {
    {kSecChangeRva, 15, {0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57}},
    {kSecInputRva, 14, {0x40, 0x53, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0xC7, 0x44, 0x24, 0x20, 0xFE}},
    {kSecFindRva, 13, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x49, 0x8B, 0xD0, 0xE8}},
    {kSecStrRva, 14, {0x48, 0x89, 0x4C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0xC7, 0x44, 0x24}},
    {kSecStrFreeRva, 15, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0xC7, 0x44, 0x24, 0x20, 0xFE, 0xFF, 0xFF, 0xFF}},
};

char* g_sec_game = nullptr;
uint8_t* (*g_sec_record)(uint8_t*) = nullptr;
bool (*g_sec_button)(void*, int, bool) = nullptr;
bool g_sec_a_ok = true;
bool g_sec_here = false;                                           // a página aberta é uma das nossas

bool section_patch_file(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) { say("menu: não consegui ler a página do menu (erro %lu); as opções ficam todas à mostra", GetLastError()); return false; }
    std::string page;
    LARGE_INTEGER size{};
    DWORD got = 0;
    bool ok = GetFileSizeEx(f, &size) && size.QuadPart > 0 && size.QuadPart < 8 * 1024 * 1024;
    if (ok) {
        page.resize(size_t(size.QuadPart));
        ok = ReadFile(f, page.data(), DWORD(page.size()), &got, nullptr) && got == page.size();
    }
    CloseHandle(f);
    if (!ok) { say("menu: leitura incompleta da página do menu; as opções ficam todas à mostra"); return false; }
    std::vector<std::string> names;
    const auto r = clima_secao::patch(page, menu_sections(), &names);
    const int titles = clima_secao::upper_titles(page);
    if (r == clima_secao::Result::unexpected) say("menu: a página do menu não está no formato esperado; as opções ficam todas à mostra");
    if (r != clima_secao::Result::patched && !titles) return r == clima_secao::Result::already;
    const std::wstring tmp = path + L".devmenu.tmp";
    HANDLE w = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (w == INVALID_HANDLE_VALUE) { say("menu: não consegui gravar a página do menu (erro %lu)", GetLastError()); return false; }
    ok = WriteFile(w, page.data(), DWORD(page.size()), &got, nullptr) && got == page.size();
    CloseHandle(w);
    if (ok) ok = MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
    if (!ok) { say("menu: não consegui trocar a página do menu (erro %lu)", GetLastError()); DeleteFileW(tmp.c_str()); return false; }
    for (size_t i = 0; i < names.size(); ++i) g_sections[i].name = names[i];
    if (r == clima_secao::Result::patched) say("menu: %d seções prontas para abrir e fechar (%zu bytes)", g_section_count, page.size());
    if (titles) say("menu: %d letras acentuadas passadas para maiúsculas nos títulos", titles);
    return true;
}

// O nome da página que vai abrir ("Anthem\A_ModPage_01"), do registro da cena; o mesmo campo que o platform escreve.
int section_page_of(const uint8_t* rec) {
    __try {
        const uint64_t size = *reinterpret_cast<const uint64_t*>(rec + 0x38), cap = *reinterpret_cast<const uint64_t*>(rec + 0x40);
        if (size != 19 || cap < 19) return 0;
        const wchar_t* p = *reinterpret_cast<const wchar_t* const*>(rec + 0x28);
        if (std::wcsncmp(p, L"Anthem\\A_ModPage_01", 19) == 0) return 1;
        if (std::wcsncmp(p, L"Anthem\\A_ModOptions", 19) == 0) return 2;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return 0;
}
uint8_t* section_record_detour(uint8_t* out) {
    uint8_t* const r = g_sec_record(out);   // o platform já escreveu a página e o nome dela; o jogo lê o arquivo depois
    const int which = r ? section_page_of(r) : 0;
    g_sec_here = which != 0;
    if (which)
        section_patch_file(g_mount + L"\\mediaoverride\\UI\\Scenes\\Anthem\\" + (which == 1 ? L"A_ModPage_01.xaml" : L"A_ModOptions.xaml"));
    return r;
}

// Com o foco num cabeçalho, avança (abre) ou volta (fecha) o seletor dele, como a seta faria. true: era o cabeçalho.
bool section_toggle(void* page) {
    __try {
        uint8_t* const input = reinterpret_cast<uint8_t* (*)()>(g_sec_game + kSecInputRva)();
        uint8_t* const keyboard = input ? *reinterpret_cast<uint8_t**>(input + 0x98) : nullptr;
        void* const focus = keyboard ? *reinterpret_cast<void**>(keyboard + 0x40) : nullptr;
        if (!focus) return false;
        // da última para a primeira: só a primeira pode se chamar FirstItem, nome que existe em outras páginas do jogo
        for (int i = g_section_count - 1; i >= 0; --i) {
            if (g_sections[i].name.empty()) return false;
            alignas(16) uint8_t name[0x80] = {};
            void* scratch[2] = {};
            reinterpret_cast<void (*)(void*, const char*, int)>(g_sec_game + kSecStrRva)(name, g_sections[i].name.c_str(), -1);
            void* const head = reinterpret_cast<void* (*)(void*, void*, void*)>(g_sec_game + kSecFindRva)(page, name, scratch);
            reinterpret_cast<void (*)(void*)>(g_sec_game + kSecStrFreeRva)(name);
            if (!head) return false;                               // outra página: não tem os cabeçalhos
            if (head != focus) continue;
            if (GetTickCount() - g_sections[i].changed_at < 250) return true;   // um clique que também chega como A não abre e fecha
            reinterpret_cast<void (*)(void*, int, bool)>(g_sec_game + kSecChangeRva)(head, g_sections[i].open ? -1 : 1, true);
            return true;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_sec_a_ok = false;
        say("menu: erro 0x%08lX ao abrir a seção pelo botão A; use as setas ou o mouse", (unsigned long)GetExceptionCode());
    }
    return false;
}
bool section_button_detour(void* page, int button, bool pressed) {
    if (button == kSecAccept && pressed && page && g_sec_a_ok && section_toggle(page)) return true;
    return g_sec_button(page, button, pressed);
}

// ---- rolagem (1.22.2) ----
// Ao mover o foco para cima ou para baixo, a lista do jogo (FZScrollViewer, game+0x11D23C0) rola UMA posição quando a
// próxima linha não cabe. A rolagem conta também as linhas recolhidas: passar por uma delas não move nada na tela, e o
// foco sai da lista. Aqui, depois do jogo, a mesma rolagem é repetida até a linha com o foco caber: é o que o próprio jogo
// faz, nessa mesma função, para Page Up e Page Down.
constexpr uint32_t kScrKeyRva = 0x11D23C0, kScrLineRva = 0x209FE30, kScrLayoutRva = 0x2001ED0, kScrRectRva = 0x11CD420;
constexpr uint32_t kScrInsideRva = 0x1FD7E00, kScrBottomRva = 0x11DF420, kScrTopRva = 0x11E1210;
constexpr int kScrKeyUp = 0x18, kScrKeyDown = 0x1A, kScrLineUp = 1, kScrLineDown = 2;
constexpr uint32_t kScrArgsKey = 0x64, kScrArgsHandled = 0x32, kScrOffset = 0x1A8;
const CodeGuard kScrGuards[] = {
    {kScrKeyRva, 15, {0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x40, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41}},
    {kScrLineRva, 15, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0xC7, 0x44, 0x24, 0x20, 0xFE, 0xFF, 0xFF, 0xFF}},
    {kScrLayoutRva, 15, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x67, 0x39, 0xF1, 0xFF, 0x48, 0x8B, 0xC8, 0xE8, 0xCF, 0xB3}},
    {kScrRectRva, 15, {0x40, 0x55, 0x56, 0x57, 0x48, 0x8B, 0xEC, 0x48, 0x83, 0xEC, 0x70, 0x48, 0xC7, 0x45, 0xC0}},
    {kScrInsideRva, 15, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20}},
    {kScrBottomRva, 16, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0xC7, 0x44, 0x24, 0x20, 0xFE, 0xFF, 0xFF, 0xFF, 0xC5}},
    {kScrTopRva, 16, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0xC7, 0x44, 0x24, 0x20, 0xFE, 0xFF, 0xFF, 0xFF, 0xC5}},
};
void (*g_scr_key)(void*, void*, void*) = nullptr;
bool g_scr_ok = true;

void scroll_until_visible(uint8_t* viewer, int line) {
    struct Rect { float x, y, w, h; };
    char* const g = g_sec_game;
    const auto rect = [&](void* el) {
        Rect r{};
        reinterpret_cast<Rect* (*)(void*, Rect*, void*)>(g + kScrRectRva)(viewer, &r, el);
        return r;
    };
    const auto layout = [&] { reinterpret_cast<void (*)(void*)>(g + kScrLayoutRva)(viewer); };
    uint8_t* const input = reinterpret_cast<uint8_t* (*)()>(g + kSecInputRva)();
    uint8_t* const keyboard = input ? *reinterpret_cast<uint8_t**>(input + 0x98) : nullptr;
    const float margin = reinterpret_cast<float (*)(void*)>(g + (line == kScrLineDown ? kScrBottomRva : kScrTopRva))(viewer);
    layout();
    for (int i = 0; i < 64; ++i) {                                 // a página tem menos linhas do que isso
        void* const focus = keyboard ? *reinterpret_cast<void**>(keyboard + 0x40) : nullptr;
        if (!focus || !reinterpret_cast<bool (*)(void*, void*)>(g + kScrInsideRva)(viewer, focus)) return;
        const Rect row = rect(focus), box = rect(viewer);
        const bool fits = line == kScrLineDown ? row.y + row.h + margin <= box.y + box.h : row.y - margin >= box.y;
        if (fits) return;
        const float before = *reinterpret_cast<float*>(viewer + kScrOffset);
        reinterpret_cast<void (*)(void*, int, float, void*)>(g + kScrLineRva)(viewer, line, 0.0f, nullptr);
        layout();
        if (*reinterpret_cast<float*>(viewer + kScrOffset) == before) return;   // começo ou fim da lista
    }
}
void scroll_key_detour(void* viewer, void* sender, void* args) {
    int key = 0;
    if (g_sec_here && g_scr_ok && viewer && args) key = *reinterpret_cast<int*>(static_cast<uint8_t*>(args) + kScrArgsKey);
    g_scr_key(viewer, sender, args);
    if (key != kScrKeyUp && key != kScrKeyDown) return;
    __try {
        if (static_cast<uint8_t*>(args)[kScrArgsHandled]) scroll_until_visible(static_cast<uint8_t*>(viewer), key == kScrKeyDown ? kScrLineDown : kScrLineUp);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_scr_ok = false;
        say("menu: erro 0x%08lX ao acompanhar a rolagem; a lista volta a rolar como o jogo faz", (unsigned long)GetExceptionCode());
    }
}
void scroll_install(char* game) {
    for (const CodeGuard& g : kScrGuards)
        if (std::memcmp(game + g.rva, g.b, g.n) != 0) {
            say("menu: game+0x%X não é o código esperado; a rolagem da lista fica como o jogo faz", g.rva);
            return;
        }
    FH3Hook* const h = g_api->hook_function(g_mod, "página do menu: rolagem com linhas recolhidas", game + kScrKeyRva,
                                            reinterpret_cast<void*>(&scroll_key_detour), reinterpret_cast<void**>(&g_scr_key));
    say("menu: rolagem da lista %s", h && g_api->enable_hooks(g_mod, h) ? "corrigida para linhas recolhidas" : "não pôde ser corrigida");
}

// O platform confere a vtable da página ANTES de pôr os hooks dele e desiste da aba MODS se já houver outro ali. Por isso
// este só entra depois que os dois lugares da vtable já não apontam para o código do jogo. true: não precisa tentar mais.
bool section_try_install() {
    char* const game = g_menu_game;
    if (!game || g_mount.empty()) return false;
    void** const vt = reinterpret_cast<void**>(game + kSecPageVtRva);
    if (vt[148] == game + kSecShownRva || vt[179] == game + kSecButtonRva) return false;
    static int settle = 0;
    if (++settle < 20) return false;                               // mais um segundo, para o platform terminar
    g_sec_game = game;
    FH3Hook* const rec = g_api->hook_function(g_mod, "página do menu: seções", game + kSecRecordRva,
                                              reinterpret_cast<void*>(&section_record_detour), reinterpret_cast<void**>(&g_sec_record));
    if (!rec || !g_api->enable_hooks(g_mod, rec)) {
        say("menu: não consegui preparar o abrir/fechar das seções; as opções ficam todas à mostra");
        return true;
    }
    for (const CodeGuard& g : kSecGuards)
        if (std::memcmp(game + g.rva, g.b, g.n) != 0) {
            say("menu: game+0x%X não é o código esperado; as seções abrem pelas setas ou pelo mouse, não pelo botão A", g.rva);
            return true;
        }
    scroll_install(game);
    FH3Hook* const but = g_api->hook_pointer(g_mod, "página do menu: botão A nas seções", &vt[179],
                                             reinterpret_cast<void*>(&section_button_detour), reinterpret_cast<void**>(&g_sec_button));
    const bool a = but && g_api->enable_hooks(g_mod, but);
    say("menu: abrir/fechar das seções instalado (botão A: %s)", a ? "sim" : "não");
    return true;
}
