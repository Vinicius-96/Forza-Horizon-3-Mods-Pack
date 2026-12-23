// texto_menu.h - acentos nas telas da aba MODS.
// O platform (1.4.2) copia os textos UTF-8 para o XAML das páginas, sem BOM, e o leitor de XAML do FH3 trata cada byte
// como uma letra ("ç" = C3 A7 aparecia como duas). Aqui os textos vão em Latin-1: um byte por letra, o mesmo valor do
// Unicode até U+00FF. Só para nome/descrição do mod, linhas, listas e atalhos; log, SQL e textos wchar_t não passam aqui.
#pragma once
#include "fh3mod.h"
#include <cstdint>
#include <string>
#include <vector>

namespace texto_menu {

inline std::string latin1(const char* s, bool upper = false) {
    std::string o;
    if (!s) return o;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s); *p;) {
        uint32_t c = *p++;
        int more = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        if (more < 0) { o += '?'; continue; }
        if (more) c &= 0x3Fu >> more;
        for (; more > 0 && (*p & 0xC0) == 0x80; --more) c = (c << 6) | (*p++ & 0x3F);
        if (more || c > 0xFF) c = '?';
        // as listas aparecem em maiúsculas e o platform só passa a-z
        if (upper && ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))) c -= 0x20;
        o += static_cast<char>(static_cast<unsigned char>(c));
    }
    return o;
}

inline FH3Mod* register_mod(const FH3ModApi* api, FH3ModInfo info) {
    const std::string name = latin1(info.name), desc = latin1(info.description);   // o platform copia
    info.name = name.c_str();
    if (info.description) info.description = desc.c_str();
    return api->register_mod(&info);
}

inline auto add_setting(const FH3ModApi* api, FH3Mod* mod, FH3Setting s) {
    const std::string label = latin1(s.label), desc = latin1(s.description);
    std::vector<std::string> names;
    std::vector<const char*> ptrs;
    s.label = label.c_str();
    if (s.description) s.description = desc.c_str();
    if (s.kind == FH3_SETTING_CHOICE && s.choices) {
        for (uint32_t i = 0; i < s.choice_count; ++i) names.push_back(latin1(s.choices[i], true));
        for (const std::string& n : names) ptrs.push_back(n.c_str());
        s.choices = ptrs.data();
    }
    return api->add_setting(mod, &s);
}

inline auto add_hotkey(const FH3ModApi* api, FH3Mod* mod, FH3Hotkey h) {
    const std::string label = latin1(h.label);
    h.label = label.c_str();
    return api->add_hotkey(mod, &h);
}

}  // namespace texto_menu
