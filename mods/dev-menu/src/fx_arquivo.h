// fx_arquivo.h - limites da chuva do clima na biblioteca de efeitos do jogo. Incluído dentro do namespace
// anônimo do mod.
//
// 1.25.0: na memória, ao vivo, sem reiniciar e sem substituir arquivo. O jogo guarda a ParticlesLibrary.fxb inteira na
// memória, com os bytes do arquivo, e game+0x24A3040 monta cada efeito que o jogo cria a partir dela (o objeto do efeito
// tem +0x30 a biblioteca, com +0x18 o começo dos bytes, e +0x38 o efeito). O mod pega esse endereço num hook dessa
// função, confere que os bytes são exatamente os do arquivo original e troca só os valores que fx_biblioteca.h muda
// (nunca a estrutura: ver o crash da 1.24.0 em fx_biblioteca.h). Vale para cada chuva criada dali em diante.
// Até a 1.24.3 o mod entregava um arquivo alterado (set_file). 1.25.1: a fumaça dos pneus (1.24.0-1.25.0) foi removida a
// pedido do usuário; só a chuva do clima continua aqui.
#include "fx_biblioteca.h"

constexpr const char* kFxLib = "fxparticles/xboxone/ParticlesLibrary.fxb";
constexpr uint32_t kRainDropsCap = 40000, kRainMistCap = 2000;   // jogo: 10.000 gotas por emissor e 500 de névoa
constexpr uint32_t kFxBuildRva = 0x24A3040;                      // monta um efeito a partir da biblioteca
constexpr uint8_t kFxBuildCode[] = {0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57, 0x48, 0x8D, 0x6C, 0x24,
                                    0x90, 0x48, 0x81, 0xEC, 0x70, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x41, 0x38};

std::atomic<bool> g_fx_rain{false};    // 1.25.2: atômico (escrito na thread dos efeitos, lido na do clima); a chuva da biblioteca na memória tem os limites maiores

fxlib::Bytes g_fx_orig;                // a biblioteca original, lida do arquivo do jogo
std::vector<uint8_t> g_fx_touched;     // palavras (de 4 bytes) que o mod já escreveu na memória
std::atomic<uint8_t*> g_fx_mem{nullptr};
std::atomic<const void*> g_fx_seen{nullptr};   // última biblioteca recusada (para não conferir de novo a cada efeito)
std::mutex g_fx_mx;
uint64_t (*g_fx_build)(void*, void*, void*, void*) = nullptr;

// Copia para a memória as palavras que o mod muda (ou já mudou). -1 se a memória deixou de ser acessível.
int fx_write(uint8_t* mem, const uint8_t* want, const uint8_t* orig, uint8_t* touched, size_t n) {
    int wrote = 0;
    __try {
        for (size_t w = 0; w + 4 <= n; w += 4) {
            if (std::memcmp(want + w, orig + w, 4) == 0 && !touched[w / 4]) continue;
            if (std::memcmp(mem + w, want + w, 4) != 0) {
                std::memcpy(mem + w, want + w, 4);   // alinhado: o jogo lê o valor antigo ou o novo, nunca metade
                ++wrote;
            }
            touched[w / 4] = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    return wrote;
}

// Escreve na biblioteca da memória o nível atual. Chamar com g_fx_mx travado.
void fx_apply_locked() {
    uint8_t* const mem = g_fx_mem;
    if (!mem || g_fx_orig.empty()) return;
    fxlib::Bytes want = g_fx_orig;
    const fxlib::Report c = fxlib::rain_caps(want, kRainDropsCap, kRainMistCap);
    if (!c.error.empty()) { say("efeitos: chuva: %s; limites do jogo", c.error.c_str()); return; }
    if (!fxlib::same_layout(g_fx_orig, want)) { say("efeitos: a mudança alteraria a estrutura da biblioteca; nada foi escrito"); return; }
    const int wrote = fx_write(mem, want.data(), g_fx_orig.data(), g_fx_touched.data(), want.size());
    if (wrote < 0) {
        g_fx_mem = nullptr;
        say("efeitos: a biblioteca na memória deixou de ser acessível; a chuva volta a ser a do jogo");
        return;
    }
    g_fx_rain = true;
    say("efeitos: chuva com até 40.000 gotas por emissor (%d limites, %d valores escritos)", c.caps, wrote);
}

// A biblioteca do objeto do efeito, se for a ParticlesLibrary original.
uint8_t* fx_library_of(void* inst) {
    __try {
        const uint8_t* const lib = *reinterpret_cast<uint8_t* const*>(static_cast<uint8_t*>(inst) + 0x30);
        if (!lib) return nullptr;
        uint8_t* const base = *reinterpret_cast<uint8_t* const*>(lib + 0x18);
        if (!base || base == g_fx_mem.load()) return base;
        if (base == g_fx_seen.load()) return nullptr;
        if (std::memcmp(base, g_fx_orig.data(), 0x60) != 0) { g_fx_seen = base; return nullptr; }   // outra biblioteca
        return base;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

bool fx_same_as_orig(const uint8_t* base) {
    __try {
        return std::memcmp(base, g_fx_orig.data(), g_fx_orig.size()) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uint64_t fx_build_detour(void* inst, void* a, void* b, void* c) {
    if (inst) {
        uint8_t* const base = fx_library_of(inst);
        if (base && base != g_fx_mem.load()) {
            std::lock_guard<std::mutex> lk(g_fx_mx);
            if (base != g_fx_mem.load()) {
                if (fx_same_as_orig(base)) {
                    std::fill(g_fx_touched.begin(), g_fx_touched.end(), 0);
                    g_fx_mem = base;
                    say("efeitos: biblioteca de efeitos encontrada na memória");
                    fx_apply_locked();   // antes deste efeito ser montado
                } else {
                    g_fx_seen = base;
                    say("efeitos: a biblioteca na memória não é igual ao arquivo original; a chuva fica a do jogo");
                }
            }
        }
    }
    return g_fx_build(inst, a, b, c);
}

// fh3mod_init: lê a biblioteca original e tira o arquivo que as versões até a 1.24.3 entregavam.
void fx_load_original() {
    g_api->clear_file(g_mod, kFxLib);
    DeleteFileW((std::wstring(g_api->azimuth_dir) + L"\\fh3-mods\\DevMenu\\efeitos.iniciando").c_str());
    const std::wstring path = std::wstring(g_api->game_dir) + L"\\media\\fxparticles\\xboxone\\ParticlesLibrary.fxb";
    fxlib::Bytes d(fxlib::kOrigSize + 1);
    DWORD got = 0;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) { if (!ReadFile(f, d.data(), DWORD(d.size()), &got, nullptr)) got = 0; CloseHandle(f); }
    d.resize(got);
    if (const std::string e = fxlib::check(d); !e.empty()) {
        say("efeitos: a biblioteca do jogo não é a esperada (%s); a chuva fica a do jogo", e.c_str());
        return;
    }
    g_fx_orig = std::move(d);
    g_fx_touched.assign(g_fx_orig.size() / 4 + 1, 0);
}

// Thread de instalação (depois de wait_for_code).
void install_fx(char* game) {
    if (g_fx_orig.empty()) return;
    if (std::memcmp(game + kFxBuildRva, kFxBuildCode, sizeof kFxBuildCode) != 0) {
        say("efeitos: game+0x%X não é o código esperado; a chuva fica a do jogo", kFxBuildRva);
        return;
    }
    FH3Hook* h = g_api->hook_function(g_mod, "efeitos: montagem de um efeito", game + kFxBuildRva,
                                      reinterpret_cast<void*>(&fx_build_detour), reinterpret_cast<void**>(&g_fx_build));
    if (!h || !g_api->enable_hooks(g_mod, h)) { say("efeitos: não consegui instalar (veja o platform acima)"); return; }
    say("efeitos: pronto (limites da chuva do clima, na memória)");
}

// Chamado da thread do jogo, no mundo aberto (atualização do clima). Nada a fazer desde a 1.25.0.
void fx_world_running() {}
