// clima_tempo.h - seção "Clima e Horário" do Dev Menu (1.21.0). Incluído dentro do namespace anônimo do mod.
//
// Tudo é feito em um ponto, dentro da atualização do clima do jogo (game+0x24D0A10, na thread do jogo, a cada quadro):
//   game+0x24D0BAF  rbx = gerente do clima (wm), rdi = saída do clima (W), rsi = saída do céu (S), xmm7 = tempo do quadro
// Nesse ponto o jogo já calculou o quadro e ainda não o mandou para o desenho. W e S são refeitos a cada quadro: parar de
// mexer neles já devolve o normal. O que persiste (travas do wm, céu, relógio) é guardado e devolvido em wx_release_*().

constexpr uint32_t kWxHookRva = 0x24D0BAF, kWxSetRva = 0x24CD4B0, kWxClearRva = 0x24CD920, kWxRainRva = 0x24D1880;
constexpr uint32_t kSkyGlobalRva = 0x4E5BB48, kSkyCtxRva = 0x1724F70, kSkyGetRva = 0x324040, kStrAssignRva = 0x2451A0;
constexpr uint32_t kSkySetRva = 0x24C64A0, kSkySetHookRva = 0x24C64C9;
struct CodeGuard { uint32_t rva; uint8_t n; uint8_t b[16]; };
const CodeGuard kWxGuards[] = {
    {0x24D0A10, 15, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x70}},
    {kWxHookRva, 13, {0xC5, 0xF8, 0x10, 0x87, 0xE0, 0, 0, 0, 0xC5, 0xFA, 0x10, 0x5B, 0x5C}},
    {kWxSetRva, 16, {0x40, 0x53, 0x48, 0x81, 0xEC, 0xA0, 0, 0, 0, 0xC5, 0xFC, 0x10, 0x81, 0xF0, 0, 0}},
    {kWxClearRva, 15, {0x48, 0x8B, 0xC4, 0x48, 0x83, 0xEC, 0x68, 0xC5, 0xFA, 0x10, 0x05, 0xCD, 0x43, 0x09, 0x01}},
    {kWxRainRva, 11, {0x48, 0x8B, 0xC4, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x03, 0, 0}},
    {kSkyCtxRva, 9, {0x48, 0x8B, 0x49, 0x50, 0x48, 0x85, 0xC9, 0x0F, 0x85}},
    {kSkyGetRva, 8, {0x48, 0x8B, 0x81, 0xB0, 0x02, 0, 0, 0xC3}},
    {kStrAssignRva, 15, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20}},
    {kSkySetRva, 15, {0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x53, 0x10, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x60}},
    {kSkySetHookRva, 7, {0x48, 0x8B, 0x99, 0x30, 0x04, 0, 0}},
};

// ---- opções (a thread do menu escreve, a do jogo lê) ----------------------------------------------------------------
struct WxOptions {
    std::atomic<bool> master{false}, lock{true}, time_on{false}, freeze{false}, cycle{true}, sky_on{false};
    std::atomic<int> weather{0}, sky{0}, period{0}, hour{12}, minute{0};
    std::atomic<float> fade{10.0f}, cycle_speed{1.0f};
    std::atomic<bool> on[clima::kParams] = {};
    std::atomic<float> val[clima::kParams] = {};
};
WxOptions g_wx;
std::atomic<int> g_wx_gen{1}, g_wx_time_gen{1};
std::atomic<bool> g_wx_dirty{false}, g_wx_released{false}, g_wx_ok{false};

struct WxParamRow { const char *key_on, *key_val, *label_on, *label_val, *desc; float min, max, step, def, scale; int decimals; };
const WxParamRow kWxRows[clima::kParams] = {
    {"CtChuvaAj", "CtChuva", "Clima: ajustar chuva", "Clima: intensidade da chuva",
     "Quantidade de gotas em relação à chuva fraca: 1 é a fraca, 10 a forte e 200 a tempestade extrema. Acima de 105, o mod aumenta o limite de gotas do jogo na hora.", 0, 200, 1, 1, 1, 0},
    {"CtVentoAj", "CtVento", "Clima: ajustar vento", "Clima: intensidade do vento",
     "Força do vento em relação à chuva fraca: 10 é a chuva forte e 50 a tempestade extrema. O vento mais forte do próprio jogo equivale a 25.", 0, 50, 1, 1, 1, 0},
    {"CtRajadaAj", "CtRajada", "Clima: ajustar velocidade do vento", "Clima: velocidade das rajadas",
     "Rapidez com que o vento aumenta e diminui. A força média não muda.", 0, 10, 0.5f, 1, 1, 1},
    {"CtSolAj", "CtSol", "Clima: ajustar luz do sol", "Clima: luz do sol (%)",
     "Força da luz do sol (à noite, da lua) em relação à do céu atual. 100 é o normal.", 0, 3, 0.05f, 1, 100, 0},
    {"CtNeblinaAj", "CtNeblina", "Clima: ajustar neblina", "Clima: densidade da neblina",
     "Multiplica a neblina do céu atual e traz o começo dela para perto do carro. 0 tira a neblina, 1 é a normal, 16 é a condição Neblina e 40 deixa a visibilidade quase nula.", 0, 40, 0.5f, 1, 1, 1},
    {"CtRaiosAj", "CtRaios", "Clima: ajustar raios", "Clima: raios por minuto",
     "Quantidade média de raios por minuto. O mod cria só o clarão na luz, sem som de trovão. Contém luzes piscantes.", 0, 30, 1, 10, 1, 0},
    {"CtAguaAj", "CtAgua", "Clima: ajustar água na pista", "Clima: água na pista (%)",
     "Reflexo molhado, poças e respingos em relação ao clima atual. 0 deixa a pista com aparência seca e 100 é o normal.", 0, 3, 0.05f, 1, 100, 0},
    {"CtGotasAj", "CtGotas", "Clima: ajustar gotas na câmera", "Clima: gotas na câmera (%)",
     "Gotas de chuva na câmera e no para-brisa. 0 tira as gotas e 100 é o normal.", 0, 3, 0.05f, 1, 100, 0},
};
const char* const kWxNames[] = {"Do jogo", "Limpo", "Ensolarado", "Nublado", "Chuva fraca", "Chuva forte", "Tempestade extrema", "Neblina"};
const char* const kWxSkyNames[] = {"Poucas nuvens", "Nublado", "Fechado"};
const char* const kWxPeriods[] = {"Manual", "Amanhecer", "Manhã", "Meio-dia", "Tarde", "Pôr do sol", "Noite", "Madrugada"};

// ---- acesso ao jogo -------------------------------------------------------------------------------------------------
struct GameStr { union { char buf[16]; char* ptr; }; size_t size, cap; };   // std::string do MSVC x64
struct WxFns {
    char* game;
    void (*set)(void*, const void*);
    void (*clear)(void*);
    void (*rain)(void*, float emission, float opacity, float length, float width, float mist);
    void* (*sky_ctx)(void*, int);
    void* (*sky_get)(void*);
    void* (*assign)(void*, const char*, size_t);
    void (*sky_set)(void*, void*, uint8_t transition, int, void*);
};
WxFns g_wxf{};
template <class T> T& at(void* p, int off) { return *reinterpret_cast<T*>(static_cast<char*>(p) + off); }

// ---- estado (só na thread do jogo) ----------------------------------------------------------------------------------
struct WxState {
    int gen = 0, time_gen = 0;
    bool active = false;
    void* wm = nullptr;              // gerente que tem as nossas travas
    clima::Values cur{}, from{}, to{};
    float t = 1, phase = 0, unlocked = 0;
    float next_bolt = 2, flash_t = 9, sun_ref = 0;
    float clouds = -1;               // 1.24.0: cobertura de nuvens que o mod está mandando (-1 = nenhuma)
    bool emission_capped_logged = false;
    // céu e relógio
    void* sky = nullptr;
    char applied[48] = {};           // nosso céu atual ("" = o do jogo)
    char game_name[48] = {};         // último céu que o jogo pediu
    bool own_call = false, game_changed = false, holding = false;
    float shadow = -1;               // hora que o jogo teria sem o mod
    float last_clock = -1;
    uint8_t stop_orig = 0, stop_last = 0, keep_orig = 0;
    float scale_orig = 0, scale_last = 0;
    int settle = 0;                  // quadros segurando a hora depois de devolver o céu
    float settle_clock = 0;
    int logs = 40;
    // 1.26.2: diagnóstico do céu preto (um registro por segundo com o clima ligado e 30 s depois de desligar)
    float diag_t = 0, diag_after = 0;
    int diag_lines = 0, bad_logged = 0;
};
WxState g_ws;

// 1.26.2: quantos floats não finitos (NaN/infinito) há em n bytes a partir de p
int wx_bad_floats(const void* p, int n) {
    int bad = 0;
    for (int off = 0; off + 4 <= n; off += 4) {
        uint32_t u;
        std::memcpy(&u, static_cast<const char*>(p) + off, 4);
        if ((u & 0x7F800000u) == 0x7F800000u) ++bad;
    }
    return bad;
}
int wx_first_bad(const void* p, int n) {
    for (int off = 0; off + 4 <= n; off += 4) {
        uint32_t u;
        std::memcpy(&u, static_cast<const char*>(p) + off, 4);
        if ((u & 0x7F800000u) == 0x7F800000u) return off;
    }
    return -1;
}
void* wx_sky();
// Uma linha com o estado do céu: o que o jogo vai desenhar neste quadro (depois das mudanças do mod).
void wx_diag(const char* why, void* wm, void* W, void* S) {
    WxState& w = g_ws;
    if (w.diag_lines >= 1500) return;
    ++w.diag_lines;
    void* const sky = wx_sky();
    const int bs = wx_bad_floats(S, 0xA00), bw = wx_bad_floats(W, 0x200), bm = wx_bad_floats(wm, 0x240);
    say("céu diag (%s): céu \"%s\" hora %.0f | sol %.4g/%.4g/%.4g neblina início %.4g fim %.4g dens %.4g/%.4g exposição %.4g "
        "| nuvens %.3g presets %d/%d/%d/%d | inválidos céu %d clima %d gerente %d",
        why, w.applied[0] ? w.applied : "do jogo", sky ? double(at<float>(sky, 0x44)) : -1.0,
        at<float>(S, 0x0C), at<float>(S, 0x10), at<float>(S, 0x14), at<float>(S, 0x270), at<float>(S, 0x280),
        at<float>(S, 0x274), at<float>(S, 0x288), at<float>(S, 0x3F8), at<float>(wm, 0x08),
        at<int>(wm, 0xA8), at<int>(wm, 0xAC), at<int>(wm, 0xB0), at<int>(wm, 0xB4), bs, bw, bm);
    if ((bs || bw || bm) && w.bad_logged < 20) {
        ++w.bad_logged;
        say("céu diag: primeiro inválido em céu+0x%X, clima+0x%X, gerente+0x%X", wx_first_bad(S, 0xA00), wx_first_bad(W, 0x200),
            wx_first_bad(wm, 0x240));
    }
}


void* wx_sky() {
    void* const global = *reinterpret_cast<void**>(g_wxf.game + kSkyGlobalRva);
    void* const ctx = global ? g_wxf.sky_ctx(global, 0) : nullptr;
    return ctx ? g_wxf.sky_get(ctx) : nullptr;
}

void wx_set_sky(void* sky, const char* name, bool blend) {
    const float clock = at<float>(sky, 0x44);
    GameStr s{};
    s.cap = 15;
    g_wxf.assign(&s, name, std::strlen(name));
    g_ws.own_call = true;
    g_wxf.sky_set(sky, &s, blend ? 1 : 0, 0, nullptr);   // a função do jogo destrói a string
    g_ws.own_call = false;
    at<float>(sky, 0x44) = clock;
    if (g_ws.logs > 0) { --g_ws.logs; say("clima: céu %s às %d:%02d", name, int(clock) / 3600, int(clock) / 60 % 60); }
}

// Anota o céu que o próprio jogo pede (corrida, evento), para devolver depois e para saber que ele trocou o nosso.
void wx_sky_set_hook(FH3Context* c, void*) {
    if (g_ws.own_call) return;
    __try {
        const GameStr* s = reinterpret_cast<const GameStr*>(c->rdx);
        const char* p = s->cap >= 16 ? s->ptr : s->buf;
        if (s->size > 0 && s->size < sizeof g_ws.game_name) {
            std::memcpy(g_ws.game_name, p, s->size);
            g_ws.game_name[s->size] = 0;
            g_ws.game_changed = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

void wx_take_sky(void* sky) {        // começa a controlar: guarda o que é do jogo
    WxState& w = g_ws;
    if (w.settle > 0 && w.sky == sky) at<uint8_t>(sky, 0x5A) = w.keep_orig;
    w.settle = 0;
    w.sky = sky;
    w.holding = true;
    w.applied[0] = 0;
    w.shadow = w.last_clock = at<float>(sky, 0x44);
    w.stop_orig = w.stop_last = at<uint8_t>(sky, 0x58);
    w.keep_orig = at<uint8_t>(sky, 0x5A);
    w.scale_orig = w.scale_last = at<float>(sky, 0x4C);
}

void wx_release_sky(void* sky) {     // devolve céu, relógio, velocidade e congelamento
    WxState& w = g_ws;
    if (!w.holding) return;
    w.holding = false;
    if (sky != w.sky) { w.applied[0] = 0; return; }       // outro mapa: o objeto antigo não existe mais
    if (at<uint8_t>(sky, 0x58) == w.stop_last) at<uint8_t>(sky, 0x58) = w.stop_orig;
    if (at<float>(sky, 0x4C) == w.scale_last) at<float>(sky, 0x4C) = w.scale_orig;
    if (w.applied[0]) {
        at<uint8_t>(sky, 0x5A) = 1;
        wx_set_sky(sky, w.game_name[0] ? w.game_name : "DayCycle", false);
        w.settle = 120;
        w.applied[0] = 0;
    }
    at<float>(sky, 0x44) = w.shadow;
    w.settle_clock = w.shadow;
}

void wx_time_and_sky(float dt, bool on, int sky_kind) {
    WxState& w = g_ws;
    if (!on && !w.holding && w.settle == 0) return;       // desligado: não encosta em nada
    void* const sky = wx_sky();
    if (!sky) return;
    const bool time_on = on && g_wx.time_on;
    if (!time_on && sky_kind < 0) {
        if (w.holding) {
            wx_release_sky(sky);
        } else if (w.settle > 0) {
            if (sky != w.sky) { w.settle = 0; return; }
            // o jogo troca o céu alguns quadros depois do pedido; segura a hora até lá
            if (std::fabs(at<float>(sky, 0x44) - w.settle_clock) > 900.0f) at<float>(sky, 0x44) = w.settle_clock;
            w.settle_clock = at<float>(sky, 0x44);
            if (--w.settle == 0) at<uint8_t>(sky, 0x5A) = w.keep_orig;
        }
        return;
    }
    const bool fresh = !w.holding || w.sky != sky;
    if (fresh) { wx_take_sky(sky); w.time_gen = 0; }
    float& clock = at<float>(sky, 0x44);
    uint8_t& stop = at<uint8_t>(sky, 0x58);
    float& scale = at<float>(sky, 0x4C);
    // o jogo mexeu? então esse passa a ser o valor a devolver
    if (stop != w.stop_last) w.stop_orig = stop;
    if (scale != w.scale_last) w.scale_orig = scale;
    const float drift = std::fabs(clock - w.last_clock);
    if (!fresh && drift > 900.0f && drift < 85500.0f) w.shadow = clock;
    else if (!w.stop_orig) w.shadow = clima::wrap_day(w.shadow + dt * w.scale_orig);

    const bool fixed_sky = at<uint8_t>(sky, 0x59) != 0;   // céu de hora fixa: o jogo não anda o relógio
    if (time_on) {
        const int tg = g_wx_time_gen.load();
        const bool freeze = g_wx.freeze, run = !freeze && g_wx.cycle;
        if (freeze || tg != w.time_gen) clock = float((g_wx.hour * 60 + g_wx.minute) * 60);
        w.time_gen = tg;
        stop = run ? 0 : 1;
        scale = w.scale_orig * (run ? g_wx.cycle_speed.load() : 1.0f);
        if (run && fixed_sky) clock = clima::wrap_day(clock + dt * scale);
    } else {
        stop = w.stop_orig;
        scale = w.scale_orig;
        if (w.time_gen != -1) { clock = w.shadow; w.time_gen = -1; }
        else if (fixed_sky && !stop) clock = clima::wrap_day(clock + dt * scale);
    }

    char want[48] = {};
    if (sky_kind >= 0) std::snprintf(want, sizeof want, "%s%s01", clima::kSkyPrefix[sky_kind], clima::tod_name(clock));
    else if (w.applied[0] || fixed_sky) std::snprintf(want, sizeof want, "DayCycle");   // só horário: o céu tem que seguir o relógio
    if (w.game_changed) {
        w.game_changed = false;
        if (w.applied[0]) std::snprintf(w.applied, sizeof w.applied, "?");              // o jogo trocou o nosso: põe de volta
    }
    if (want[0]) {
        at<uint8_t>(sky, 0x5A) = 1;      // o preset não muda a hora
        if (std::strcmp(want, w.applied) != 0) {
            wx_set_sky(sky, want, g_wx.fade > 0);
            std::snprintf(w.applied, sizeof w.applied, "%s", want);
        }
    }
    w.last_clock = clock;
    w.stop_last = stop;
    w.scale_last = scale;
}

void wx_release_weather(void* wm) {
    if (wm && g_ws.wm == wm) g_wxf.clear(wm);
    g_ws.wm = nullptr;
}

void wx_tick(FH3Context* c) {
    using namespace clima;
    WxState& w = g_ws;
    void* const wm = reinterpret_cast<void*>(c->rbx);
    void* const W = reinterpret_cast<void*>(c->rdi);
    void* const S = reinterpret_cast<void*>(c->rsi);
    if (!wm || !W || !S) return;
    float dt = c->xmm[7].f[0];
    dt = dt > 0 ? std::fmin(dt, 0.25f) : 0;

    const int gen = g_wx_gen.load();
    if (!g_wx.master) {
        if (w.active) {
            wx_release_weather(wm);
            w.active = false;
            w.clouds = -1;   // 1.25.2: ao religar, as nuvens partem das do jogo, não das de antes
            say("clima: desligado; clima, céu e horário devolvidos ao jogo");
            w.diag_after = 30;
            w.diag_t = 0;
        }
        wx_time_and_sky(dt, false, -1);
        if (w.diag_after > 0) {
            w.diag_after -= dt;
            if ((w.diag_t -= dt) <= 0) { w.diag_t = 1; wx_diag("desligado", wm, W, S); }
        }
        return;
    }

    int weather = g_wx.weather;
    if (gen != w.gen) w.unlocked = 0;
    // sem "travar": o clima escolhido dura 5 minutos de jogo, ou até o jogo pedir outro céu
    if (weather != kNative && !g_wx.lock) {
        w.unlocked += dt;
        if (w.unlocked > 300.0f || (w.game_changed && w.applied[0])) {
            weather = kNative;
            g_wx.weather = kNative;
            ++g_wx_gen;
            g_wx_released = true;         // a thread do mod grava e atualiza o menu
            say("clima: devolvido ao jogo (o clima não está travado)");
        }
    }

    Values to = kTargets[weather];
    for (int i = 0; i < kParams; ++i)
        if (g_wx.on[i]) to.v[i] = g_wx.val[i];
    const bool own_rain = weather != kNative || g_wx.on[kRain], own_wind = weather != kNative || g_wx.on[kWind];
    const int sky_kind = g_wx.sky_on ? g_wx.sky.load() : kWeatherSky[weather];
    const auto measure_native = [&] {
        if (!own_rain) w.cur.v[kRain] = rain_from_precip(at<float>(wm, 0x5C));
        if (!own_wind) w.cur.v[kWind] = std::fmax(0.0f, at<float>(wm, 0xDC)) / kWindPerX;
    };

    const bool first = !w.active;
    if (first) {
        w.active = true;
        w.cur = kTargets[kNative];
        w.cur.v[kRain] = rain_from_precip(at<float>(wm, 0x5C));
        w.cur.v[kWind] = std::fmax(0.0f, at<float>(wm, 0xDC)) / kWindPerX;
    }
    if (w.wm != wm) w.wm = nullptr;          // mapa novo
    if (gen != w.gen || first) {
        w.gen = gen;
        w.from = w.cur;
        w.to = to;
        w.t = 0;
        w.diag_t = 0;   // 1.26.2: logo depois de uma mudança, uma linha do diagnóstico do céu na hora
        if (w.logs > 0) {
            --w.logs;
            say("clima: %s; chuva %.1f, vento %.1f, sol %.2f, neblina %.1f, água %.2f, gotas %.2f", kWxNames[weather],
                to.v[kRain], to.v[kWind], to.v[kSun], to.v[kFog], to.v[kWater], to.v[kLens]);
            say("clima: valores do jogo: sol %.4g/%.4g, neblina início %.4g densidade %.4g escala %.4g, exposição %.3g, chuva %.3g, vento %.3g, "
                "pista %.3g/%.3g/%.3g, lente %.3g, nuvens %.3g (limites %.3g/%.3g/%.3g/%.3g)",
                at<float>(S, 0x0C), at<float>(S, 0x10), at<float>(S, 0x270), at<float>(S, 0x274), at<float>(S, 0x27C), at<float>(S, 0x3F8),
                at<float>(wm, 0x5C), at<float>(W, 0xF0), at<float>(W, 0x00), at<float>(W, 0x04), at<float>(W, 0x08), at<float>(S, 0x9E0),
                at<float>(wm, 0x08), at<float>(wm, 0x1D0), at<float>(wm, 0x1D4), at<float>(wm, 0x1D8), at<float>(wm, 0x1DC));
        }
    }
    const float fade = g_wx.fade;
    w.t = fade > 0.05f ? clampf(w.t + dt / fade, 0, 1) : 1;
    w.cur = blend(w.from, w.to, w.t);
    const Values v = w.cur;
    w.phase = std::fmod(w.phase + dt * v.v[kGust] * 0.9f, 6.2831853f);
    const float wind_now = wind(v.v[kWind], w.phase);

    // ---- cobertura de nuvens (1.24.0): escala do próprio jogo, 0 limpo .. 1 tempestade; anda junto com a transição ----
    float cloud_to = -1;
    if (g_wx.sky_on) cloud_to = kSkyClouds[std::clamp(g_wx.sky.load(), 0, 2)];
    else if (weather != kNative) cloud_to = kWeatherClouds[weather];
    else if (g_wx.on[kRain]) cloud_to = clouds_for_rain(v.v[kRain]);
    const bool own_clouds = cloud_to >= 0;
    if (own_clouds) {
        if (w.clouds < 0) w.clouds = clampf(at<float>(wm, 0x08), 0, 1);          // parte da cobertura atual do jogo
        const float step = fade > 0.05f ? dt / fade : 1.0f;
        w.clouds = w.clouds < cloud_to ? std::fmin(cloud_to, w.clouds + step) : std::fmax(cloud_to, w.clouds - step);
    } else {
        w.clouds = -1;
    }

    // ---- travas nativas do gerente (nuvens, chuva, pista, umidade, vento) ----
    if (own_rain || own_wind || own_clouds) {
        float p = precip(v.v[kRain]);
        void* const defs = at<void*>(wm, 0x160);
        const float threshold = defs ? at<float>(defs, 0x140) : 1.0f;
        if (!at<void*>(wm, 0x1F0) && threshold > 0 && p > threshold) p = threshold;   // sem efeito torrencial neste mapa
        const float a = w.clouds, e = road_wet(v.v[kRain]);
        if (w.wm != wm || (at<uint8_t>(wm, 0x100) != 0) != own_clouds || (at<uint8_t>(wm, 0x110) != 0) != own_rain ||
            (at<uint8_t>(wm, 0x118) != 0) != own_wind) {
            alignas(16) uint8_t cfg[0x40] = {};
            const auto put = [&](int off, float x) { cfg[off] = 1; std::memcpy(cfg + off + 4, &x, 4); };
            if (own_clouds) put(0x10, a);
            if (own_rain) { put(0x18, e); put(0x20, p); }
            if (own_wind) put(0x28, wind_now);
            cfg[0x32] = 1;                 // como os marcos do jogo: +0x32 = 1, +0x34 = 1,0
            const float one = 1;
            std::memcpy(cfg + 0x34, &one, 4);
            g_wxf.set(wm, cfg);
            w.wm = wm;
        }
        if (own_clouds) at<float>(wm, 0x104) = a;
        if (own_rain) { at<float>(wm, 0x10C) = e; at<float>(wm, 0x114) = p; }
        if (own_wind) {
            at<float>(wm, 0x11C) = wind_now;
            if (void* const obj = at<void*>(wm, 0x1A0)) { at<float>(obj, 8) = wind_now; at<float>(obj, 0) = wind_now; }
            at<float>(W, 0xF0) = wind_now;
        }
    } else if (w.wm) {
        wx_release_weather(wm);
    }
    if (!own_wind && g_wx.on[kGust]) at<float>(W, 0xF0) = wind(at<float>(W, 0xF0) / kWindPerX, w.phase);

    // ---- quantidade de gotas: a função do jogo que ajusta o efeito, com valores acima da curva dela ----
    // (o jogo acabou de chamá-la neste mesmo quadro, então wm+0x238.. têm os valores naturais)
    void* const preset = at<void*>(wm, 0x158);
    if (own_rain && v.v[kRain] > 0.01f && preset && at<void*>(preset, 0x58) && at<uint8_t>(wm, 0x231)) {
        // 1.24.0: aparência pela intensidade (fraca fina e clara, forte com névoa, tempestade com riscos longos e cortina
        // de névoa) e, com a biblioteca do mod (limite de 40.000 gotas), emissão até 36 em vez de 19.
        const RainLook look = rain_look(v.v[kRain]);
        const float em = emission(v.v[kRain], g_fx_rain);
        if (!g_fx_rain && v.v[kRain] * kEmissionPerRain > kEmissionMaxGame && !w.emission_capped_logged) {
            w.emission_capped_logged = true;
            say("clima: chuva %.0fx pedida, mas sem a biblioteca do mod o jogo só aguenta até %.0fx (limite de 10.000 gotas); "
                "a biblioteca de efeitos ainda não foi encontrada na memória", v.v[kRain], kEmissionMaxGame / kEmissionPerRain);
        }
        g_wxf.rain(wm, em, at<float>(wm, 0x238) * look.opacity, at<float>(wm, 0x240) * look.length,
                   at<float>(wm, 0x23C) * look.width, at<float>(wm, 0x244) * look.mist);
    }

    // ---- saída do clima: água na pista e gotas ----
    if (const float m = v.v[kWater]; m != 1.0f) {
        for (int off : {0x00, 0x04, 0x08, 0x0C}) {
            float& x = at<float>(W, off);
            if (x > 0) x = std::fmin(x * m, std::fmax(x, 1.0f));
        }
        for (int off : {0x104, 0x10C, 0x110}) at<float>(W, off) *= m;
    }
    if (const float m = v.v[kLens]; m != 1.0f) {
        for (int off : {0x1C, 0x2C}) at<float>(W, off) *= m;
        at<float>(S, 0x9E0) *= m;
    }

    // ---- saída do céu: sol e neblina ----
    if (const float m = v.v[kSun]; m != 1.0f)
        for (int off : {0x0C, 0x10, 0x14}) at<float>(S, off) *= m;
    if (const float m = v.v[kFog]; m != 1.0f) {
        for (int off : {0x274, 0x288}) at<float>(S, off) *= m;
        const FogDist d = fog_distances(at<float>(S, 0x270), at<float>(S, 0x280), m);
        at<float>(S, 0x270) = d.start;
        at<float>(S, 0x280) = d.full;
    }

    // 1.23.5 (pedido do usuário): sem raios. Trovão saiu na 1.23.4; clarão e as duas linhas de raios, na 1.23.5.
    // O parâmetro kBolt continua na tabela (ini e índices), sempre 0 e sem linha no menu.

    wx_time_and_sky(dt, true, sky_kind);
    measure_native();
    if ((w.diag_t -= dt) <= 0) { w.diag_t = 1; wx_diag(kWxNames[weather], wm, W, S); }
}

void wx_after_fault() {
    __try { if (g_ws.wm) g_wxf.clear(g_ws.wm); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    __try { if (void* const sky = wx_sky()) wx_release_sky(sky); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    g_ws.own_call = false;
}
void wx_hook(FH3Context* c, void*) {
    fx_world_running();
    if (!g_wx_ok) return;
    __try {
        wx_tick(c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_wx_ok = false;
        say("clima: erro 0x%08lX; a seção Clima e Horário ficou desligada nesta sessão", (unsigned long)GetExceptionCode());
        wx_after_fault();
    }
}

void install_weather(char* game) {
    if (g_api->api_version < 9) return;
    for (const CodeGuard& g : kWxGuards)
        if (std::memcmp(game + g.rva, g.b, g.n) != 0) {
            say("clima: game+0x%X não é o código esperado; a seção Clima e Horário não vai funcionar", g.rva);
            return;
        }
    g_wxf.game = game;
    g_wxf.set = reinterpret_cast<decltype(g_wxf.set)>(game + kWxSetRva);
    g_wxf.clear = reinterpret_cast<decltype(g_wxf.clear)>(game + kWxClearRva);
    g_wxf.rain = reinterpret_cast<decltype(g_wxf.rain)>(game + kWxRainRva);
    g_wxf.sky_ctx = reinterpret_cast<decltype(g_wxf.sky_ctx)>(game + kSkyCtxRva);
    g_wxf.sky_get = reinterpret_cast<decltype(g_wxf.sky_get)>(game + kSkyGetRva);
    g_wxf.assign = reinterpret_cast<decltype(g_wxf.assign)>(game + kStrAssignRva);
    g_wxf.sky_set = reinterpret_cast<decltype(g_wxf.sky_set)>(game + kSkySetRva);
    FH3Hook* a = g_api->hook_instruction(g_mod, "clima", game + kWxHookRva, &wx_hook, nullptr);
    FH3Hook* b = g_api->hook_instruction(g_mod, "céu pedido pelo jogo", game + kSkySetHookRva, &wx_sky_set_hook, nullptr);
    if (!a || !b || !g_api->enable_hooks(g_mod, a) || !g_api->enable_hooks(g_mod, b)) {
        for (FH3Hook* h : {a, b}) if (h) g_api->disable_hooks(g_mod, h);
        say("clima: não consegui instalar (veja as linhas do platform acima)");
        return;
    }
    g_wx_ok = true;
    say("clima: pronto (%s)", g_wx.master ? "ligado" : "desligado: o clima e o horário são os do jogo");
}

// ---- ini: seção [Clima] de DesbloqueioMenus.ini ---------------------------------------------------------------------
float wx_ini(const char* key, float def) {
    const std::wstring k(key, key + std::strlen(key));
    wchar_t buf[32] = {};
    GetPrivateProfileStringW(L"Clima", k.c_str(), L"", buf, 32, g_ini.c_str());
    wchar_t* end = buf;
    const float x = float(std::wcstod(buf, &end));
    return end != buf && std::isfinite(x) ? x : def;
}
void wx_put(const char* key, float v) {
    const std::wstring k(key, key + std::strlen(key));
    char s[32];
    std::snprintf(s, sizeof s, "%g", double(v));
    WritePrivateProfileStringW(L"Clima", k.c_str(), std::wstring(s, s + std::strlen(s)).c_str(), g_ini.c_str());
}
void wx_defaults() {     // tudo no padrão, menos o liga/desliga geral
    g_wx.lock = true; g_wx.time_on = false; g_wx.freeze = false; g_wx.cycle = true; g_wx.sky_on = false;
    g_wx.weather = 0; g_wx.sky = 0; g_wx.period = 0; g_wx.hour = 12; g_wx.minute = 0;
    g_wx.fade = 10.0f; g_wx.cycle_speed = 1.0f;
    for (int i = 0; i < clima::kParams; ++i) { g_wx.on[i] = false; g_wx.val[i] = kWxRows[i].def; }
}
void wx_save() {
    wx_put("CtLigado", g_wx.master); wx_put("CtClima", float(g_wx.weather)); wx_put("CtTravar", g_wx.lock);
    wx_put("CtTransicao", g_wx.fade); wx_put("CtHorario", g_wx.time_on); wx_put("CtPeriodo", float(g_wx.period));
    wx_put("CtHora", float(g_wx.hour)); wx_put("CtMinuto", float(g_wx.minute)); wx_put("CtCongelar", g_wx.freeze);
    wx_put("CtCiclo", g_wx.cycle); wx_put("CtCicloVel", g_wx.cycle_speed); wx_put("CtNuvensAj", g_wx.sky_on);
    wx_put("CtNuvens", float(g_wx.sky));
    for (int i = 0; i < clima::kParams; ++i) { wx_put(kWxRows[i].key_on, g_wx.on[i]); wx_put(kWxRows[i].key_val, g_wx.val[i]); }
}
void wx_load() {
    using clima::clampf;
    wx_defaults();
    g_wx.master = wx_ini("CtLigado", 0) != 0;
    // 1.22.4 (pedido do usuário): o clima escolhido vale só até fechar o jogo. Clima, nuvens e ajustes ligados não voltam do
    // ini (ficam nos padrões de wx_defaults: tudo do jogo); horário, valores e volume continuam guardados.
    g_wx.lock = wx_ini("CtTravar", 1) != 0;
    g_wx.fade = clampf(wx_ini("CtTransicao", 10), 0, 60);
    g_wx.time_on = wx_ini("CtHorario", 0) != 0;
    g_wx.period = int(clampf(wx_ini("CtPeriodo", 0), 0, 7));
    g_wx.hour = int(clampf(wx_ini("CtHora", 12), 0, 23));
    g_wx.minute = int(clampf(wx_ini("CtMinuto", 0), 0, 59));
    g_wx.freeze = wx_ini("CtCongelar", 0) != 0;
    g_wx.cycle = wx_ini("CtCiclo", 1) != 0;
    g_wx.cycle_speed = clampf(wx_ini("CtCicloVel", 1), 0.1f, 10);
    g_wx.sky = int(clampf(wx_ini("CtNuvens", 0), 0, 2));
    for (int i = 0; i < clima::kParams; ++i) {
        const WxParamRow& r = kWxRows[i];
        g_wx.val[i] = clampf(wx_ini(r.key_val, r.def), r.min, r.max);
    }
}

#include "clima_secao.h"

HANDLE g_wx_thread = nullptr;
DWORD WINAPI wx_worker(LPVOID) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    int quiet = 0;
    bool section_done = false;
    while (WaitForSingleObject(g_stop, 50) == WAIT_TIMEOUT) {
        if (!section_done) section_done = section_try_install();
        if (g_wx_released.exchange(false)) { g_api->set_setting(g_mod, "CtClima", g_wx.weather); g_wx_dirty = true; }
        if (g_wx_dirty.exchange(false)) quiet = 10;                 // grava meio segundo depois da última mudança
        else if (quiet > 0 && --quiet == 0) wx_save();
    }
    if (quiet > 0 || g_wx_dirty) wx_save();
    if (SUCCEEDED(com)) CoUninitialize();
    return 0;
}

// ---- menu (thread do menu: só guarda o valor) -------------------------------------------------------------------------
void wx_refresh_menu() {
    const auto set = [](const char* k, int v) { g_api->set_setting(g_mod, k, v); };
    set("CtClima", g_wx.weather); set("CtTravar", g_wx.lock); set("CtHorario", g_wx.time_on); set("CtPeriodo", g_wx.period);
    set("CtCongelar", g_wx.freeze); set("CtCiclo", g_wx.cycle); set("CtNuvensAj", g_wx.sky_on); set("CtNuvens", g_wx.sky);
    set("CtRestaurar", 0);
    g_api->set_slider(g_mod, "CtHora", float(g_wx.hour));
    g_api->set_slider(g_mod, "CtMinuto", float(g_wx.minute));
    g_api->set_slider(g_mod, "CtTransicao", g_wx.fade);
    g_api->set_slider(g_mod, "CtCicloVel", g_wx.cycle_speed);
    for (int i = 0; i < clima::kParams; ++i) {
        if (i == clima::kBolt) continue;
        set(kWxRows[i].key_on, g_wx.on[i]); g_api->set_slider(g_mod, kWxRows[i].key_val, g_wx.val[i]);
    }
}
void wx_on_change(void*, const char* key, int v) {
    const auto is = [&](const char* k) { return std::strcmp(key, k) == 0; };
    g_wx_dirty = true;
    if (is("CtTravar")) { g_wx.lock = v != 0; ++g_wx_gen; return; }
    if (is("CtCongelar")) { g_wx.freeze = v != 0; return; }       // soltar o relógio segue da hora em que ele está
    if (is("CtCiclo")) { g_wx.cycle = v != 0; return; }
    if (is("CtHorario")) { g_wx.time_on = v != 0; ++g_wx_time_gen; return; }
    if (is("CtPeriodo")) {
        g_wx.period = int(clima::clampf(float(v), 0, 7));
        const int m = clima::kPeriodMinutes[g_wx.period];
        if (m < 0) return;
        g_wx.hour = m / 60;
        g_wx.minute = m % 60;
        g_api->set_slider(g_mod, "CtHora", float(m / 60));
        g_api->set_slider(g_mod, "CtMinuto", float(m % 60));
        ++g_wx_time_gen;
        return;
    }
    if (is("CtRestaurar")) {
        if (!v) return;
        wx_defaults();
        wx_refresh_menu();
        ++g_wx_time_gen;
        say("clima: opções de volta ao padrão");
    } else if (is("CtLigado")) {
        g_wx.master = v != 0;
        ++g_wx_time_gen;
    } else if (is("CtClima")) {
        g_wx.weather = int(clima::clampf(float(v), 0, clima::kWeathers - 1));
    } else if (is("CtNuvensAj")) {
        g_wx.sky_on = v != 0;
    } else if (is("CtNuvens")) {
        g_wx.sky = int(clima::clampf(float(v), 0, 2));
    } else {
        for (int i = 0; i < clima::kParams; ++i)
            if (is(kWxRows[i].key_on)) g_wx.on[i] = v != 0 && i != clima::kBolt;
    }
    ++g_wx_gen;
}
void wx_on_slide(void*, const char* key, float v) {
    const auto is = [&](const char* k) { return std::strcmp(key, k) == 0; };
    g_wx_dirty = true;
    if (is("CtCicloVel")) { g_wx.cycle_speed = v; return; }
    if (is("CtTransicao")) { g_wx.fade = v; return; }
    if (is("CtHora") || is("CtMinuto")) {
        (is("CtHora") ? g_wx.hour : g_wx.minute) = int(v + 0.5f);
        if (g_wx.period != 0) { g_wx.period = 0; g_api->set_setting(g_mod, "CtPeriodo", 0); }
        ++g_wx_time_gen;
        return;
    }
    for (int i = 0; i < clima::kParams; ++i)
        if (is(kWxRows[i].key_val)) g_wx.val[i] = clima::clampf(v, kWxRows[i].min, kWxRows[i].max);
    ++g_wx_gen;
}

FH3Setting wx_setting(const char* key, const char* label, const char* desc) {
    menu_section_row(label);
    FH3Setting s{};
    s.size = sizeof s;
    s.key = key;
    s.label = label;
    s.description = desc;
    s.on_change = wx_on_change;
    s.on_slide = wx_on_slide;
    return s;
}
void wx_row(const char* key, const char* label, const char* desc, bool v) {
    FH3Setting s = wx_setting(key, label, desc);
    s.value = v;
    texto_menu::add_setting(g_api, g_mod, s);
}
void wx_choice(const char* key, const char* label, const char* desc, int v, const char* const* names, uint32_t n) {
    FH3Setting s = wx_setting(key, label, desc);
    s.kind = FH3_SETTING_CHOICE;
    s.value = v;
    s.choices = names;
    s.choice_count = n;
    texto_menu::add_setting(g_api, g_mod, s);
}
void wx_slider(const char* key, const char* label, const char* desc, float v, float lo, float hi, float step, float scale, int dec) {
    FH3Setting s = wx_setting(key, label, desc);
    s.kind = FH3_SETTING_SLIDER;
    s.min = lo;
    s.max = hi;
    s.step = step;
    s.slider_value = v;
    s.display_scale = scale;
    s.decimals = dec;
    texto_menu::add_setting(g_api, g_mod, s);
}
void wx_add_rows() {
    if (g_api->api_version < 9) { say("clima: este platform não tem listas no menu (API 9)"); return; }
    menu_section("CtSecao", "Clima e Horário",
                 "Abre e fecha as opções de clima e horário. Fechar só esconde as opções: o que estiver ligado continua valendo.");
    wx_row("CtLigado", "Clima e horário: ligar",
           "Liga ou desliga todo o controle de clima e horário. Desligado, o jogo volta a cuidar sozinho do clima e do horário. Tudo aqui vale na hora, sem reiniciar: a mudança aparece assim que você fecha o menu.", g_wx.master);
    wx_choice("CtClima", "Clima: condição",
              "Escolha o clima. Vale até fechar o jogo: ao abrir de novo, volta o clima do jogo. A chuva forte tem 10 vezes a chuva e o vento da fraca. A chuva fraca tem gotas finas e pouca névoa. A tempestade extrema tem 200 vezes a chuva e 50 vezes o vento da fraca, céu fechado com as nuvens de tempestade do jogo e pouca visibilidade. Neblina: sem chuva, neblina densa começando perto do carro.",
              g_wx.weather, kWxNames, uint32_t(std::size(kWxNames)));
    wx_row("CtTravar", "Clima: travar",
           "Impede que o jogo troque o clima escolhido. Desligado, o clima volta a ser o do jogo depois de 5 minutos ou quando o jogo pedir outro.", g_wx.lock);
    wx_slider("CtTransicao", "Clima: transição (segundos)", "Tempo que um clima leva para virar o outro. 0 troca na hora.", g_wx.fade, 0, 60, 1, 1, 0);
    wx_row("CtHorario", "Horário: controlar", "Usa o horário escolhido abaixo. Desligado, o relógio volta para a hora em que o jogo estaria.", g_wx.time_on);
    wx_choice("CtPeriodo", "Horário: período do dia", "Atalhos de horário. Escolher um período muda a hora e o minuto.", g_wx.period,
              kWxPeriods, uint32_t(std::size(kWxPeriods)));
    wx_slider("CtHora", "Horário: hora", "Hora do dia, de 0 a 23.", float(g_wx.hour), 0, 23, 1, 1, 0);
    wx_slider("CtMinuto", "Horário: minuto", "Minuto, de 0 a 59.", float(g_wx.minute), 0, 59, 1, 1, 0);
    wx_row("CtCongelar", "Horário: congelar", "Mantém o relógio parado no horário escolhido.", g_wx.freeze);
    wx_row("CtCiclo", "Horário: ciclo de dia e noite", "Ligado, o tempo passa a partir do horário escolhido. Desligado, o relógio para onde está.", g_wx.cycle);
    wx_slider("CtCicloVel", "Horário: velocidade do ciclo", "1 é a velocidade normal do jogo. O próprio jogo pode limitar as velocidades mais altas em alguns céus.",
              g_wx.cycle_speed, 0.1f, 10, 0.1f, 1, 1);
    for (int i = 0; i < clima::kParams; ++i) {
        if (i == clima::kBolt) continue;   // 1.23.5: linhas de raios removidas
        const WxParamRow& r = kWxRows[i];
        wx_row(r.key_on, r.label_on, "Ligado, usa o valor da linha seguinte. Desligado, usa o valor do clima escolhido.", g_wx.on[i]);
        wx_slider(r.key_val, r.label_val, r.desc, g_wx.val[i], r.min, r.max, r.step, r.scale, r.decimals);
        if (i == clima::kGust) {
            wx_row("CtNuvensAj", "Clima: ajustar nuvens", "Ligado, usa as nuvens da linha seguinte. Desligado, usa as do clima escolhido.", g_wx.sky_on);
            wx_choice("CtNuvens", "Clima: densidade das nuvens", "Quantidade de nuvens no céu: poucas, nublado ou fechado, com as camadas de nuvens do próprio jogo (no fechado, as nuvens de tempestade).",
                      g_wx.sky, kWxSkyNames, uint32_t(std::size(kWxSkyNames)));
        }
    }
    wx_row("CtRestaurar", "Clima e horário: restaurar padrão",
           "Coloque em Ligado para voltar todas as opções desta seção ao padrão. A opção volta sozinha para Desligado.", false);
    menu_section_end();
}
