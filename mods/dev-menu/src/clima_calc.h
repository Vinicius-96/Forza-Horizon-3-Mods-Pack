// clima_calc.h - contas da seção "Clima e Horário" (1.21.0). Sem acesso ao jogo: testado em tests/clima_teste.cpp.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace clima {

// Parâmetros. Chuva e vento em "vezes a chuva fraca" (1 = chuva fraca, 10 = forte, 100/50 = tempestade extrema).
enum Param { kRain, kWind, kGust, kSun, kFog, kBolt, kWater, kLens, kParams };
struct Values { float v[kParams]; };

enum Weather { kNative, kClear, kSunny, kCloudy, kLight, kHeavy, kExtreme, kFoggy, kWeathers };   // 1.24.1: kFoggy no fim (índice do ini)
//   chuva  vento  rajada  sol  neblina  raios/min  água  gotas
constexpr Values kTargets[kWeathers] = {
    {{0, 0, 1, 1, 1, 0, 1, 1}},                      // do jogo (os multiplicadores 1 não mudam nada)
    {{0, 1, 1, 1.0f, 0.3f, 0, 1, 1}},                // limpo
    {{0, 1, 1, 1.4f, 0.3f, 0, 1, 1}},                // ensolarado
    {{0, 3, 1, 0.7f, 1.0f, 0, 1, 1}},                // nublado
    {{1, 1, 1, 0.85f, 1.6f, 0, 1, 1}},               // chuva fraca: 1x / 1x (1.24.1: neblina 1,3 -> 1,6)
    {{10, 10, 2, 0.65f, 4.0f, 0, 1.3f, 1.3f}},       // chuva forte: 10x / 10x (1.24.1: neblina 2,5 -> 4)
    {{200, 50, 4, 0.45f, 9.0f, 0, 2.0f, 1.5f}},      // tempestade: 200x / 50x (1.24.0: era 100x; 1.24.1: neblina 6 -> 9)
    {{0, 0.3f, 0.5f, 0.6f, 16.0f, 0, 1, 1}},         // 1.24.1 neblina densa: sem chuva, quase sem vento, sol fraco
};
// Céu: 0 = Clear_, 1 = Cloudy_, 2 = Rain_
constexpr int kWeatherSky[kWeathers] = {-1, 0, 0, 1, 1, 2, 2, 1};
constexpr const char* kSkyPrefix[3] = {"Clear_", "Cloudy_", "Rain_"};

// 1.24.0: cobertura de nuvens (gerente+0x10, o "atmos" da configuração). O jogo compara esse valor com os limites das
// quatro gravidades (game+0x24CB2F0: limpo 0, nublado 1/3, ameaçador 2/3, tempestade 1) para escolher as camadas de
// nuvens de CloudDefinitions.xml (Cirrus/Summer, Threatening, Stormy com StormCloud) e a luz do preset (Storm3).
// Até a 1.23.5 o mod mandava no máximo 0,3: a tempestade nunca passava de "nublado".
constexpr float kWeatherClouds[kWeathers] = {-1, 0.0f, 0.0f, 0.45f, 0.55f, 0.8f, 1.0f, 0.5f};   // -1 = do jogo
constexpr float kSkyClouds[3] = {0.2f, 0.5f, 1.0f};                                       // poucas, nublado, fechado

inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
inline float log_curve(float r, float at1, float at100) {   // 0 -> 0, 1 -> at1, 100 -> at100
    if (!(r > 0)) return 0;
    if (r < 1) return at1 * r;
    return clampf(at1 + (at100 - at1) * 0.5f * std::log10(r), 0, at100);
}
// Valores que o jogo entende (as curvas dele param em 1,0): som, pista molhada, umidade.
inline float precip(float rain)   { return log_curve(rain, 0.25f, 1.0f); }
inline float road_wet(float rain) { return log_curve(rain, 0.5f, 1.0f); }
inline float atmos(float rain)    { return log_curve(rain, 0.05f, 0.3f); }
inline float rain_from_precip(float p) {
    if (!(p > 0)) return 0;
    if (p <= 0.25f) return p / 0.25f;
    return clampf(std::pow(10.0f, (p - 0.25f) / 0.375f), 1, 100);
}
// Nuvens para uma chuva escolhida sem clima (só a linha "ajustar chuva"): fraca 0,55, forte ~0,78, tempestade 1.
inline float clouds_for_rain(float rain) { return rain > 0 ? log_curve(rain, 0.55f, 1.0f) : 0.0f; }
// Multiplicador do efeito de chuva do jogo: emissores de 750/1500/750 gotas/s x valor, 0,7 s de vida.
// Limite de gotas vivas por emissor: 10.000 no jogo, 40.000 com a biblioteca do mod (fx_arquivo.h).
constexpr float kEmissionPerRain = 0.18f;
constexpr float kEmissionMaxGame = 19.0f;    // 1500 x 19 x 0,7 = 19.950: o emissor maior já passa do limite do jogo
constexpr float kEmissionMaxMod = 36.0f;     // 1500 x 36 x 0,7 = 37.800, abaixo dos 40.000
inline float emission(float rain, bool big_caps = false) {
    return clampf(rain * kEmissionPerRain, 0, big_caps ? kEmissionMaxMod : kEmissionMaxGame);
}
// Aparência das gotas em relação à do jogo, pela intensidade (1 fraca, 10 forte, 100+ tempestade):
// a fraca é fina e clara, quase sem névoa; a forte tem riscos mais longos e névoa; a tempestade, riscos longos (vento) e
// uma cortina de névoa.
struct RainLook { float opacity, length, width, mist; };
inline RainLook rain_look(float rain) {
    const float b = clampf(std::log10(std::fmax(1.0f, rain)), 0, 2.3f);   // 0 fraca, 1 forte, 2 tempestade (100x)
    const auto lerp3 = [&](float a0, float a1, float a2) { return b <= 1 ? a0 + (a1 - a0) * b : a1 + (a2 - a1) * (b - 1); };
    return {lerp3(0.75f, 1.0f, 1.15f), lerp3(0.85f, 1.25f, 1.6f), lerp3(0.8f, 1.0f, 1.1f), lerp3(0.6f, 2.0f, 3.5f)};
}
// Neblina (saída do céu, game+0x239FEB0 a partir do preset de horário): +0x270 distância onde começa, +0x280 distância
// onde chega na densidade de longe, +0x274/+0x288 densidade perto/longe. O céu do jogo começa a neblina a ~490 m: só
// multiplicar a densidade deixava os primeiros centenas de metros limpos mesmo no 20x. 1.24.1: acima de 1x o começo
// vem para perto na mesma proporção (6x: ~80 m, 16x: ~30 m) e o trecho até a densidade de longe encurta pela raiz.
struct FogDist { float start, full; };
inline FogDist fog_distances(float start, float full, float m) {
    if (!(m > 1)) return {start, full};
    const float s = start > 0 ? start / m : start;
    float f = full > 0 ? s + std::fmax(0.0f, full - start) / std::sqrt(m) : full;
    if (full > 0 && f < s) f = s;
    return {s, f};
}
constexpr float kWindPerX = 0.04f;   // 1x = 0,04; 10x = 0,4; 50x = 2,0 (o máximo natural do jogo é 1,0)
inline float wind(float x, float phase) {
    const float n = 0.6f * std::sin(phase) + 0.4f * std::sin(phase * 2.0f + 1.3f);   // média zero
    return x * kWindPerX * (1.0f + 0.25f * n);
}

inline float smooth(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
// Transição: chuva e vento andam na raiz cúbica, para 1 -> 100 não pular tudo no fim.
inline Values blend(const Values& a, const Values& b, float t) {
    const float s = smooth(t);
    if (s >= 1) return b;
    Values o{};
    for (int i = 0; i < kParams; ++i) {
        if (i == kRain || i == kWind) {
            const float x = std::cbrt(a.v[i]), y = std::cbrt(b.v[i]), z = x + (y - x) * s;
            o.v[i] = z * z * z;
        } else {
            o.v[i] = a.v[i] + (b.v[i] - a.v[i]) * s;
        }
    }
    return o;
}

// Clarão do raio: dois pulsos em 0,35 s; resultado de 0 a 1.
constexpr float kFlashLen = 0.35f;
inline float flash(float t) {
    if (t < 0 || t >= kFlashLen) return 0;
    if (t < 0.07f) return 1;
    if (t < 0.12f) return 0.2f;
    if (t < 0.17f) return 0.75f;
    return 0.75f * (1 - (t - 0.17f) / (kFlashLen - 0.17f));
}

// Faixa do dia do preset de céu (os limites são estimativa; os nomes existem nos três mapas).
inline const char* tod_name(float seconds) {
    const int m = int(seconds / 60.0f);
    if (m < 300)  return "LateNight";
    if (m < 360)  return "Dawn";
    if (m < 450)  return "Sunrise";
    if (m < 690)  return "Morning";
    if (m < 870)  return "EarlyAfternoon";
    if (m < 1050) return "LateAfternoon";
    if (m < 1110) return "Sunset";
    if (m < 1170) return "Evening";
    if (m < 1380) return "EarlyNight";
    return "LateNight";
}
// manual, amanhecer, manhã, meio-dia, tarde, pôr do sol, noite, madrugada
constexpr int kPeriodMinutes[] = {-1, 330, 540, 720, 930, 1080, 1260, 120};
inline float wrap_day(float s) { s = std::fmod(s, 86400.0f); return s < 0 ? s + 86400.0f : s; }

}  // namespace clima
