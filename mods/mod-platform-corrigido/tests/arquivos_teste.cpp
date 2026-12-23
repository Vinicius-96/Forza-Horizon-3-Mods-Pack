// Testa o files.cpp de verdade (não uma cópia da lógica): sobras de mods ausentes e gravação com o arquivo em uso.
// Compilar com -DARQUIVO_FILES="..." apontando para o files.cpp; -DANTIGO para a versão sem remove_files_of.
#include <windows.h>
#include <atomic>
#include <cstdio>
#include <fstream>
#include <thread>
#include "../src/platform.hpp"
#include "../src/updates.hpp"
#include "../src/load_errors.hpp"
namespace fs = std::filesystem;
static fs::path g_root;
static std::vector<std::string> g_log;
namespace fh3platform {
void log_line(const std::string& w, const std::string& t) { g_log.push_back("[" + w + "] " + t); }
bool log_verbose() { return true; }
fs::path azimuth_dir() { return g_root; }
fs::path game_mount() { return g_root / "Mount"; }
}
#include ARQUIVO_FILES
using namespace fh3platform;
static int ok = 0, bad = 0;
static void t(bool c, const char* what) { (c ? ok : bad)++; if (!c) std::printf("FALHOU: %s\n", what); }
static fs::path ov(const char* p) { return g_root / "Mount" / "mediaoverride" / p; }
static bool logged(const char* s) { for (auto& l : g_log) if (l.find(s) != std::string::npos) return true; return false; }
static std::string body(const fs::path& p) { std::ifstream i(p, std::ios::binary); return {std::istreambuf_iterator<char>(i), {}}; }
int main() {
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    g_root = fs::path(tmp) / (L"mp_teste_" + std::to_wstring(GetCurrentProcessId()));
    fs::create_directories(g_root / "fh3-mods");
    FH3Mod dm, nitro, page; dm.name = "Dev Menu"; nitro.name = "Sistema Nitro"; page.name = "Mods page";
    // sessão anterior: todos rodaram
    t(set_file(&dm, "EntityModel/slots.xml", "vagas", 5), "grava 1");
    t(set_file(&dm, "ui/3-7-4.swatchbin", "tile", 4), "grava 2");
    t(set_file(&nitro, "UI/HUD.xaml", "hud", 3), "grava 3");
    t(set_file(&page, "UI/A_ModPage_01.xaml", "pagina", 6), "grava 4");
#ifndef ANTIGO
    // esta sessão: o Dev Menu foi barrado
    g_owner.clear();
    t(set_file(&nitro, "UI/HUD.xaml", "hud", 3), "nitro de novo");
    const auto absent = absent_mods({{L"desbloqueiomenus.dll", "Dev Menu"}, {L"nitrosystemii.dll", "Sistema Nitro"}, {L"x.dll", ""}}, {"Sistema Nitro"});
    t(absent == std::set<std::string>{"Dev Menu"}, "só o Dev Menu está ausente");
    remove_files_of(absent);
    t(!fs::exists(ov("EntityModel/slots.xml")) && !fs::exists(ov("ui/3-7-4.swatchbin")), "arquivos do Dev Menu saíram");
    t(body(ov("UI/HUD.xaml")) == "hud" && body(ov("UI/A_ModPage_01.xaml")) == "pagina", "os dos outros ficaram");
    auto m = read_files_manifest();
    t(m.size() == 2 && m[L"UI\\HUD.xaml"] == "Sistema Nitro", "lista com 2 arquivos");
    t(logged("removed 2 file override(s) of Dev Menu"), "log diz o que saiu");
    remove_files_of({}); t(read_files_manifest().size() == 2, "ninguém ausente: nada muda");
    // arquivo do ausente que outro mod assumiu nesta sessão: fica
    t(set_file(&dm, "a/b.xml", "x", 1), "dm grava"); g_owner.clear();
    auto man = read_files_manifest(); g_owner[L"a\\b.xml"] = &nitro; remove_files_of({"Dev Menu"});
    t(fs::exists(ov("a/b.xml")), "arquivo com dono em execução fica"); g_owner.clear();
    // sobra que não dá para apagar: continua na lista para tentar depois
    { HANDLE h = CreateFileW(ov("a/b.xml").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
      remove_files_of({"Dev Menu"}); t(read_files_manifest().count(L"a\\b.xml") == 1, "sobra presa continua na lista"); CloseHandle(h);
      remove_files_of({"Dev Menu"}); t(!fs::exists(ov("a/b.xml")) && !read_files_manifest().count(L"a\\b.xml"), "sai na segunda tentativa"); }
    t(load_error(4551).blocked && !load_error(126).blocked, "4551 é bloqueio, 126 não");
    t(load_error_player(4551).find("(erro 4551)") != std::string::npos, "texto traz o número");
#endif
    // antivírus/indexador com o arquivo aberto por 120 ms (o caso de 14:48:34)
    g_owner.clear();
    { HANDLE h = CreateFileW(ov("UI/A_ModPage_01.xaml").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
      std::thread s([h] { Sleep(120); CloseHandle(h); });
      const int r = set_file(&page, "UI/A_ModPage_01.xaml", "nova pagina", 11); s.join();
      t(r == 1 && body(ov("UI/A_ModPage_01.xaml")) == "nova pagina", "grava mesmo com o arquivo em uso por 120 ms"); }
    { HANDLE h = CreateFileW(ov("UI/A_ModPage_01.xaml").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
      const ULONGLONG t0 = GetTickCount64(); const int r = set_file(&page, "UI/A_ModPage_01.xaml", "outra", 5); const auto dt = GetTickCount64() - t0; CloseHandle(h);
      t(r == 0 && dt < 1500, "preso para sempre: desiste rápido"); t(logged("(error 5)") || logged("(error 32)"), "o log traz o erro verdadeiro");
      t(body(ov("UI/A_ModPage_01.xaml")).size() > 0 && !fs::exists(ov("UI/A_ModPage_01.xaml.platform-tmp")), "sem arquivo temporário sobrando"); }
    std::error_code ec; fs::remove_all(g_root, ec);
    std::printf("%d ok, %d falhas\n", ok, bad);
    return bad != 0;
}
