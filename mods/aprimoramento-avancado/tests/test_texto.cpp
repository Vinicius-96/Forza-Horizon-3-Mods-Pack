#include "../src/texto_menu.h"
#include <cstdio>
#include <cstring>
static std::string got_l, got_d, got_c, got_n;
static int bad = 0;
static void eq(const std::string& a, const char* b) { if (a != b) { ++bad; std::printf("FALHOU: %s\n", b); } }
int main() {
    using texto_menu::latin1;
    eq(latin1("Vibração à força, Método, PÊ"), "Vibra\xE7\xE3o \xE0 for\xE7" "a, M\xE9todo, P\xCA");
    eq(latin1("Potência do motor", true), "POT\xCANCIA DO MOTOR");
    eq(latin1("a\xE2\x82\xAC" "b\xC3"), "a?b?"); eq(latin1(nullptr), "");
    FH3ModApi api{};
    api.register_mod = [](const FH3ModInfo* i) -> FH3Mod* { got_n = i->name; got_d = i->description; return nullptr; };
    using S = decltype(api.add_setting);
    api.add_setting = static_cast<S>([](FH3Mod*, const FH3Setting* s) { got_l = s->label; got_c = s->choices ? s->choices[1] : ""; return decltype(api.add_setting(nullptr, nullptr))(); });
    FH3ModInfo i{}; i.name = "Aprimoramento Avançado"; i.description = "Peças"; texto_menu::register_mod(&api, i);
    eq(got_n, "Aprimoramento Avan\xE7" "ado"); eq(got_d, "Pe\xE7" "as");
    const char* ch[] = {"a", "Potência"}; FH3Setting s{}; s.label = "Botão"; s.kind = FH3_SETTING_CHOICE; s.choices = ch; s.choice_count = 2;
    texto_menu::add_setting(&api, nullptr, s); eq(got_l, "Bot\xE3o"); eq(got_c, "POT\xCANCIA");
    std::puts(bad ? "ERRO" : "OK: textos"); return bad;
}
