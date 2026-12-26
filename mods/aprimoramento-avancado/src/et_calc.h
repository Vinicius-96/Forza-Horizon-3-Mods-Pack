// Enhanced Tuning (FH3) — a matemática, sem nenhuma chamada ao Windows nem ao jogo.
//
// 0.4.0: torque (1x, 1,5x, 2x) e grip "estilo FH6" que gruda o carro sem capotar e sem deixar a direção nervosa.
//
// Por que não multiplicar o atrito dos pneus (0.2.0 / 0.3.0): o FH6 faz Traction_Road x3 (refs/FH6-AllInOne-Trainer,
// Cheats/Sql/SqlFeatures.cs). O FH3 não tem essa coluna; o equivalente (ChassisStiffness.*LatFrictionScale) multiplica
// a força do pneu desde o primeiro grau de esterço, então a direção fica muito mais sensível, e essa força nasce no
// chão, abaixo do CG: quanto mais força lateral no pneu, mais torque de capotamento. Teste do usuário: capota.
//
// O que o 0.4.0 faz em vez disso:
//   - atrito lateral dos pneus, downforce e CG: de fábrica (nunca escritos);
//   - grip = aderência lateral EXTRA aplicada no centro de massa, a cada tick da física (360 Hz): a velocidade de
//     lado do carro (deriva) é reduzida, até (grip - 1) x 1 g. Força no CG não gira o carro (sem torque de
//     capotamento) e não passa pelo pneu (o esterço responde como de fábrica). O carro segue o nariz: "gruda".
//   - tração e frenagem: o atrito longitudinal com o grip, até 2x (para o torque 1,5x / 2x não virar só patinação).
//     Força longitudinal não tomba o carro de lado.
#pragma once
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace et {

enum : uint32_t {
    OFF_TORQUE      = 0x15C,  // GameTorqueScale (o jogo prende em [0,5; 1,5] antes de gravar; o mod escreve depois)
    OFF_FRONT_LONG  = 0x5C0,  // ChassisStiffness.FrontLongFrictionScale
    OFF_REAR_LONG   = 0x5C8,  // ChassisStiffness.RearLongFrictionScale
};

struct Spec { float torque, front_long, rear_long; };

// Estágio da peça da oficina = índice (0 = de fábrica). 0.10.0: o torque também é peça e o 2x voltou, a pedido.
constexpr float kTorqueChoices[] = {1.0f, 1.5f, 2.0f};
constexpr float kGripChoices[]   = {1.0f, 1.5f, 2.0f, 2.5f, 3.0f};
inline int torque_stage(int stage) { return stage > 0 && stage < int(sizeof kTorqueChoices / sizeof *kTorqueChoices) ? stage : 0; }
inline int grip_stage(int stage) { return stage > 0 && stage < int(sizeof kGripChoices / sizeof *kGripChoices) ? stage : 0; }

constexpr float kLongCap   = 2.0f;   // tração/frenagem no máximo 2x
constexpr float kAssistG   = 1.5f;   // aderência lateral extra por "1x" de grip, em g (0.5.1: era 1,0)
constexpr float kAeroBonus = 0.5f;   // em alta velocidade, até +50% (como downforce: gruda mais quanto mais rápido)
constexpr float kAeroSpeed = 55.0f;  // m/s (~200 km/h): bônus cheio a partir daqui, crescendo com o quadrado da velocidade
constexpr float kG         = 9.81f;
constexpr float kMinSpeed  = 2.0f;   // m/s: abaixo disso nada (manobras, parado)
constexpr float kFullSpeed = 6.0f;   // m/s: efeito cheio a partir daqui
constexpr float kMaxTiltUp = 0.8f;   // eixo "para cima" do carro x vertical do mundo: abaixo disso (~37°) nada
// 0.6.0: a suavização da 0.5.9 (deriva tirada com constante de tempo de 0,05 s) foi desfeita: ela deixava sobrar deriva
// e o carro "não virava" / perdia aderência (log de 20/12 08:18: deriva corrigida caiu de 100-200 para 40-140 m/s em 10 s).

inline bool finite_in(float v, float lo, float hi) { return std::isfinite(v) && v >= lo && v <= hi; }

inline const char* check_stock(const Spec& s) {
    if (!finite_in(s.torque, 0.45f, 1.55f))   return "GameTorqueScale";
    if (!finite_in(s.front_long, 0.3f, 3.0f)) return "FrontLongFrictionScale";
    if (!finite_in(s.rear_long, 0.3f, 3.0f))  return "RearLongFrictionScale";
    return nullptr;
}

// Aderência lateral extra (m/s²) para o grip e a velocidade: (grip - 1) x 1,5 g, mais até 50% em alta velocidade.
inline float assist_accel(float grip, float speed) {
    if (!(grip > 1.0f)) return 0.0f;
    const float r = std::fmin(1.0f, speed / kAeroSpeed);
    return (grip - 1.0f) * kAssistG * kG * (1.0f + kAeroBonus * r * r);
}

inline float long_scale(float grip) { return std::fmin(grip, kLongCap); }

// Torque e tração aos valores de fábrica `s` (no lugar). Devolve o primeiro valor fora da faixa (nada alterado) ou nullptr.
inline const char* apply(Spec& s, float torque, float grip) {
    if (const char* bad = check_stock(s)) return bad;
    s.torque *= torque;
    s.front_long *= long_scale(grip);
    s.rear_long *= long_scale(grip);
    return nullptr;
}

// Marca do carro do jogador (0.8.1): sobe 1 ulp (1 em 10 milhões) cada valor, para as cópias dele na memória não se
// confundirem com um carro da IA do mesmo modelo nem com outros números do jogo. 0.12.1: marca sempre; até a 0.12.0 só
// marcava o valor igual ao de fábrica, e com grip de 2x ou mais a tração ficava em 2,0 / 2,0 exatos.
inline void mark(Spec& s) {
    for (float* v : {&s.torque, &s.front_long, &s.rear_long}) *v = std::nextafter(*v, 1e30f);
}
inline bool same(const Spec& a, const Spec& b) { return a.torque == b.torque && a.front_long == b.front_long && a.rear_long == b.rear_long; }

// ---- 0.12.2: torque e tração no carro que já está na pista ------------------------------------------------------
// A dinâmica do carro (CCarDynamics) guarda uma cópia direta desses valores, feita quando o carro é montado, e a física lê
// essa cópia a cada tick. Trocar a cópia vale no tick seguinte, igual a ter montado o carro com o outro valor:
//   - torque: spec+0x15C -> dinâmica+0x1198 (game+0x1D66311; lido em game+0x1D27B0C, a saída do motor);
//   - tração: spec+0x5C0 (frente) e +0x5C8 (trás) -> +0xC4 de cada roda (game+0x1D6A5EF; lido em game+0x1D7BAF3). As rodas
//     ficam a cada 0x1490 bytes a partir de dinâmica+0x2010: 0 e 1 na frente, 2 e 3 atrás.
constexpr int kDynTorque = 0x1198;
constexpr int kDynLong[4] = {0x20D4, 0x3564, 0x49F4, 0x5E84};
static_assert(kDynLong[3] == 0x2010 + 3 * 0x1490 + 0xC4);

// Id do Data_Car (modelo * 1000 + variante) ou só o modelo -> modelo (a mesma conta da plataforma).
inline int car_model(int id) { return id >= 100000 ? id / 1000 : id; }

// Carros do jogador montados nesta sessão, com os valores de fábrica e os que o mod escreveu. A marca (et::mark) separa o
// carro do jogador de um emprestado ou da IA do mesmo modelo, que tem a fábrica exata.
struct BuiltCar { int model = 0; int32_t garage = 0; Spec stock{}, written{}; };
struct BuiltCars {
    static constexpr int kMax = 64;
    BuiltCar car[kMax];
    int count = 0, next = 0;   // anel: o mais novo é o anterior a next

    void add(const BuiltCar& b) {
        for (int i = 0; i < count; ++i)
            if (car[i].model == b.model && car[i].garage == b.garage && same(car[i].written, b.written) && same(car[i].stock, b.stock)) {
                const BuiltCar keep = car[i];   // já está: passa a ser o mais novo (troca de lugar com o mais novo de agora)
                const int newest = (next + kMax - 1) % kMax;
                car[i] = car[newest]; car[newest] = keep;
                return;
            }
        car[next] = b;
        next = (next + 1) % kMax;
        if (count < kMax) ++count;
    }
    // Do mais novo para o mais antigo. torque = false: só a tração (o torque da dinâmica pode estar multiplicado pelo nitro).
    const BuiltCar* find(int model, const Spec& live, bool torque) const {
        for (int k = 1; k <= count; ++k) {
            const BuiltCar& b = car[(next + kMax - k) % kMax];
            if (b.model == model && b.written.front_long == live.front_long && b.written.rear_long == live.rear_long &&
                (!torque || b.written.torque == live.torque)) return &b;
        }
        return nullptr;
    }
};

// O jogo copiou de novo os valores da montagem por cima dos do momento? (mod desligado e o torque da montagem voltou)
inline bool built_again(const Spec& live, const Spec& built, const Spec& want) {
    return (live.torque == built.torque && built.torque != want.torque) ||
           (live.front_long == built.front_long && built.front_long != want.front_long) ||
           (live.rear_long == built.rear_long && built.rear_long != want.rear_long);
}

// Troca um valor da dinâmica. Escreve o valor sem o nitro: o NitroSystem II, quando está aceso, vê que o valor mudou, passa a
// usar este como base e multiplica de novo no tick seguinte. false = o que está lá não parece uma escala: não mexe.
inline bool set_live(float& field, float want) {
    if (!finite_in(field, 0.05f, 30.0f) || !finite_in(want, 0.05f, 30.0f)) return false;
    if (field != want) field = want;
    return true;
}

// ---- grip na física --------------------------------------------------------------------------------------------
inline float dot3(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

enum class Skip { None, Off, NoAxis, Tilted, BadRows, Slow };

struct AssistOut {
    Skip skip = Skip::Off;
    float lateral = 0.0f;   // velocidade de lado antes (m/s)
    float removed = 0.0f;   // quanto foi tirado neste tick (m/s)
    float side_h[3] = {0, 0, 0};   // 0.6.2: lado horizontal (unitário) do carro neste tick
};

// Qual das duas primeiras linhas da rotação é o lado do carro (a outra é o "para cima")? Só responde com o carro
// claramente reto: +1/-1 = linha 0 é o lado e a linha 1 aponta para +/- vertical; +2/-2 = linha 1 é o lado; 0 = não sei.
// O mod soma muitos votos iguais antes de confiar (o lado de um carro reto é horizontal, o "para cima" é vertical).
inline int side_row_vote(const float* r0, const float* r1, int up) {
    if (up < 0 || up > 2) return 0;
    const float a = r0[up], b = r1[up];
    if (!std::isfinite(a) || !std::isfinite(b)) return 0;
    if (std::fabs(b) > 0.97f && std::fabs(a) < 0.25f) return b > 0 ? 1 : -1;
    if (std::fabs(a) > 0.97f && std::fabs(b) < 0.25f) return a > 0 ? 2 : -2;
    return 0;
}

// ---- salto e pouso (0.5.5) -------------------------------------------------------------------------------------
// Histórico: 0.5.2 / 0.5.3 olhavam a queda passo a passo e quase nunca viam o carro no ar (a física chega em rajadas e o
// grip e o nitro também mexem na velocidade). 0.5.4 usava a média de 30 ms com 60 ms de queda: no jogo disparou 8 a 26
// vezes a cada 10 s com o carro no chão (ombros de terreno, ondulações, areia), o grip ficava desligado 15% a 60% do
// tempo e numa curva o carro foi reto (log de 19/12 21:26). E qualquer solavanco contava como pouso e cortava o grip
// (o liga-desliga puxava o carro para os lados na areia).
// 0.5.5:
//   - no ar = a média da aceleração vertical (janelas de kAccelWindow) fica perto da gravidade, entre kFallAccelLo e
//     kFallAccelHi, por kAirMinTime seguidos. Um solavanco não dura isso;
//   - o pouso só existe depois de "no ar": subida brusca da velocidade vertical (+kImpactDv) ou a média sair da faixa.
//     Solavanco com o carro no chão não mexe no grip;
//   - depois do pouso o grip fica em 0 por kLandHold s e volta em rampa até kLandRamp s.
constexpr double kAccelWindow  = 0.03;    // s por janela de média
constexpr float  kFallAccelLo  = -16.0f;  // m/s²: faixa da queda livre
constexpr float  kFallAccelHi  = -6.5f;
constexpr double kAirMinTime   = 0.12;    // s de queda seguida = no ar
constexpr float  kImpactDv     = 2.5f;    // m/s para cima de uma vez (só vale para pousar)
constexpr double kImpactWindow = 0.08;    // s
constexpr double kLandHold     = 0.10;    // s com o grip em 0 depois do pouso
constexpr double kLandRamp     = 0.70;    // s até o grip voltar inteiro (contando do pouso)

// 0.5.6: carga dos pneus. Nos solavancos e lombadas curtas (menos de kAirMinTime) o carro fica leve ou sai do chão um
// instante e o detector de "no ar" não vê. A ajuda continuava inteira e, com a direção tocada, puxava o carro para fora
// (log de 19/12 21:32: médias de 30 ms de -26 a -97 m/s² com o carro no chão). A carga é g + aceleração vertical da
// carroceria: com -g ou menos os pneus não apertam o chão. O grip extra é multiplicado por ela: some rápido quando o carro
// alivia e volta mais devagar, para não liga-desliga nas ondulações.
// 0.5.7: na 0.5.6 a carga era 1 + a/g direto: a suspensão balançando já derrubava o grip e a carga média ficou em 36% a
// 60% nas corridas (log de 19/12 22:00), o carro não virava. Agora conta o tempo seguido em queda (a
// mesma faixa do detector de "no ar", kFallAccelLo..kFallAccelHi): o grip extra fica inteiro por kLightGrace e cai em linha até 0
// em kAirMinTime (aí o carro já está "no ar"). Balanço de suspensão e picos fora da faixa não mexem; ao sair da queda o
// grip volta em kLoadRise.
// 0.5.9: kLightGrace 0,03 -> 0,06 s. Com o empurrão vertical corrigido na 0.5.8, o corte por "carro leve" disparava
// com o balanço da suspensão no asfalto: o grip extra ficou reduzido em 50% a 65% dos ticks mesmo sem nenhum pouso
// (log de 20/12 08:03), e o carro perdia aderência nas curvas.
constexpr double kLightGrace = 0.06;   // s em queda sem mexer no grip (balanço de suspensão, ruído)
constexpr double kLoadRise   = 0.08;    // s: volta do grip depois de ficar leve

// 0.5.8: volta do grip proporcional ao tempo no ar. Até a 0.5.7 QUALQUER pouso zerava o grip extra por 0,1 s e só o
// devolvia inteiro em 0,7 s: num micro-pulo de 0,15 s no meio da curva o carro passava de ~1x para 3x de grip com a
// direção esterçada, e a direção ficava "doida" depois de pousar. Agora:
//   - no ar menos de kShortAir: sem tempo em 0; a rampa dura kRampBase + o tempo no ar (pulinho de 0,15 s: ~0,23 s);
//   - salto de verdade: como antes (kLandHold em 0 e rampa até kLandRamp).
constexpr double kShortAir = 0.35;   // s
constexpr double kRampBase = 0.08;   // s
constexpr double kRampMin  = 0.12;   // s

struct AirDetector {
    bool have = false, air = false;
    double last_t = 0.0, land_t = -1e9;
    double air_start = 0.0, hold = kLandHold, ramp = kLandRamp;   // 0.5.8: rampa do último pouso
    double win_t = 0.0; float win_vy = 0.0f; double fall_since = -1.0;
    float low = 0.0f; double low_t = 0.0;
    // diagnóstico (zerado por quem lê)
    float diag_min_a = 0.0f, diag_max_jump = 0.0f; int diag_landings = 0, diag_air = 0;
    float load = 1.0f;   // 0..1: carga dos pneus (0.5.6)

    void reset() { *this = AirDetector{}; }

    float factor(double now) const {
        if (air) return 0.0f;
        const double since = now - land_t;
        if (since < hold) return 0.0f;
        if (since >= ramp) return 1.0f;
        return static_cast<float>((since - hold) / (ramp - hold));
    }

    void land(double now) {
        const double dur = air ? now - air_start : 0.0;
        if (dur < kShortAir) {
            hold = 0.0;
            ramp = std::fmax(kRampMin, std::fmin(kLandRamp, kRampBase + dur));
        } else {
            hold = kLandHold;
            ramp = std::fmax(kLandHold + kRampMin, std::fmin(kLandRamp, kRampBase + dur));
        }
        air = false; land_t = now; fall_since = -1.0; ++diag_landings;
    }

    // vy: velocidade vertical (positivo = para cima); now: segundos. Devolve o fator do grip (0..1).
    float update(float vy, double now) {
        if (!std::isfinite(vy)) return factor(now);
        if (!have || now - last_t > 0.25) {   // começo, pausa, menu: recomeça
            have = true; last_t = now; win_t = now; win_vy = vy; low = vy; low_t = now; fall_since = -1.0;
            air = false; load = 1.0f;
            return factor(now);
        }
        last_t = now;

        if (vy < low || now - low_t > kImpactWindow) { low = vy; low_t = now; }
        const float jump = vy - low;
        if (jump > diag_max_jump) diag_max_jump = jump;
        if (air && jump >= kImpactDv) {   // pouso com tranco
            land(now);
            low = vy; low_t = now; win_t = now; win_vy = vy;
            return factor(now);
        }

        if (now - win_t >= kAccelWindow) {
            const float a = static_cast<float>((vy - win_vy) / (now - win_t));
            if (a < diag_min_a) diag_min_a = a;
            const double dtw = now - win_t;
            if (a >= kFallAccelLo && a <= kFallAccelHi) {
                if (fall_since < 0.0) fall_since = win_t;
                const float target = std::fmax(0.0f, std::fmin(1.0f, 1.0f - static_cast<float>((now - fall_since - kLightGrace) / (kAirMinTime - kLightGrace))));
                if (target < load) load = target;
                if (!air && now - fall_since >= kAirMinTime) { air = true; air_start = fall_since; ++diag_air; }
            } else {
                fall_since = -1.0;
                load += (1.0f - load) * static_cast<float>(1.0 - std::exp(-dtw / kLoadRise));
                if (air) land(now);   // pousou sem tranco grande
            }
            win_t = now; win_vy = vy;
        }
        return factor(now);
    }
};


// ---- contato dos pneus (0.6.0) ---------------------------------------------------------------------------------
// O detector acima adivinha "no ar" pela aceleração vertical do CG. Em alta velocidade, passar por uma lombada faz o
// carro "cair" junto com o terreno com os pneus no chão: no log de 20/12 08:18 eram até 1-2 s "no ar" e 4-7 "pousos" a
// cada 10 s, cada um cortando e devolvendo o grip extra (carro saía de controle). A 0.6.0 conta as rodas no chão: a
// rotina de atrito do pneu (game+0x1D23DD3, RSI = CCarDynamics do carro) roda uma vez por roda em contato a cada passo
// da física (FH3 Enhanced Physics, 18/12: ~1.440/s com 4 rodas, caindo quando as rodas saíam do chão).
// 0.6.1: no jogo (log de 20/12 09:04) as chamadas chegam em RAJADAS: ~26 de uma vez em 1 tick a cada ~7 ticks do
// callback (~58 vezes/s, uma por quadro), com 86% dos ticks sem nenhuma. Por isso conta por rajada:
//   - rodas = contatos da rajada / tempo desde a rajada anterior (4 rodas = ~1.440 por segundo);
//   - sem roda = nenhuma rajada por kAirGap x o intervalo normal (aprendido; mínimo kAirTicks ticks);
//   - 0.6.2: sem roda por menos de kHopKeep (pulinho): grip inteiro, segurando a trajetória de antes; mais: no ar, 0;
//   - qualquer roda no chão: grip inteiro (0.6.1 dava metade com 1 roda: instável nos solavancos);
//   - pouso: volta em kShortLandRamp (pulo curto) ou kLongLandRamp (salto), sem tempo em 0.
// O sinal só é usado depois de validado numa janela de kValidTime s: de kRateLo a kRateHi contatos por segundo, rajadas a
// cada kMaxPeriod ticks ou menos e nenhum buraco maior que 3x o intervalo médio. Senão continua o AirDetector.
// 0.12.1: a conta era por tick (3 a 5). O fim do tick do hook próprio roda 210 a 420 vezes por segundo, conforme o fps, e não
// 360: com as 4 rodas no chão davam 5,3 a 6,8 contatos por tick e o sinal bom era recusado por 30 a 80 s (log de 25/12
// 20:22). Por segundo não depende do fps: 1.430 a 1.610 nos logs dirigindo.
constexpr int    kAirTicks      = 3;
constexpr double kValidTime     = 0.99;   // s
constexpr double kWheelRate     = 360.0;  // contatos por segundo de uma roda no chão
constexpr double kRateLo        = 3.0 * kWheelRate, kRateHi = 5.0 * kWheelRate;
constexpr float  kAirGap        = 2.5f;
constexpr float  kMaxPeriod     = 20.0f;  // ticks entre rajadas (~50 ms)
constexpr double kShortLandRamp = 0.05;   // s
constexpr double kLongLandRamp  = 0.15;   // s
// 0.6.2: pulinho (rodas fora do chão por menos que isto) não corta o grip: o usuário quer os pneus grudados mesmo nos
// solavancos. Só um salto de verdade (mais que isto sem roda) desliga o grip extra no ar.
constexpr double kHopKeep       = 0.12;   // s

struct ContactTracker {
    bool valid = false, air = false, hop = false;   // hop: sem roda há pouco (grip inteiro, lado fixo)
    int zero_run = 0, since_burst = 0;   // ticks sem contato seguidos; ticks desde a rajada anterior
    float period = 0.0f;                 // intervalo normal entre rajadas (ticks), média móvel
    float wheels = 4.0f;                 // rodas no chão na última rajada
    double t = 0.0, contact_t = 0.0, land_t = -1e9, ramp = kShortLandRamp;   // t = tempo da física (soma dos dt)
    int win_ticks = 0, win_bursts = 0, win_max_gap = 0; uint32_t win_events = 0; double win_time = 0.0;
    float last_rate = 0.0f, last_period = 0.0f;   // última janela de validação (para o log)
    int last_max_gap = 0;
    int diag_landings = 0, diag_air = 0, diag_hops = 0;

    void reset() { *this = ContactTracker{}; }

    int air_after() const {
        const int g = static_cast<int>(std::ceil(kAirGap * (period > 1.0f ? period : 1.0f)));
        return g > kAirTicks ? g : kAirTicks;
    }

    float factor() const {
        if (air) return 0.0f;
        const double since = t - land_t;
        return since >= ramp ? 1.0f : static_cast<float>(since / ramp);
    }

    // n: quantas vezes a rotina de atrito rodou para este carro desde o tick anterior; dt: passo da física (s).
    float update(uint32_t n, float dt) {
        if (!(dt > 0.0f) || !std::isfinite(dt)) dt = 1.0f / 360.0f;
        if (dt > 0.05f) dt = 0.05f;
        t += dt;
        ++since_burst;
        if (!valid) {
            ++win_ticks; win_events += n; win_time += dt;
            if (n) ++win_bursts; else if (zero_run + 1 > win_max_gap) win_max_gap = zero_run + 1;
            if (win_time >= kValidTime) {
                last_rate = float(win_events / win_time);
                last_period = win_bursts ? float(win_ticks) / float(win_bursts) : 1e9f;
                last_max_gap = win_max_gap;
                valid = last_rate >= kRateLo && last_rate <= kRateHi && last_period <= kMaxPeriod &&
                        float(win_max_gap) <= 3.0f * last_period;
                if (valid) period = last_period;
                win_ticks = win_bursts = win_max_gap = 0; win_events = 0; win_time = 0.0;
            }
        }
        if (n == 0) {
            ++zero_run;
            if (valid && !air && !hop && zero_run >= air_after()) { hop = true; ++diag_hops; }
            if (hop && t - contact_t >= kHopKeep) { hop = false; air = true; ++diag_air; }
        } else {
            const float gap = float(since_burst);
            hop = false;
            if (air) {
                ramp = (t - contact_t) < kShortAir ? kShortLandRamp : kLongLandRamp;
                land_t = t; air = false; ++diag_landings;   // a rajada do pouso não cobre o quadro todo: não conta rodas
            } else {
                if (valid && gap <= 3.0f * period) period += (gap - period) * 0.05f;   // acompanha o fps; buracos (saltos) não entram
                wheels = float(n / ((t - contact_t) * kWheelRate));
            }
            since_burst = 0; zero_run = 0; contact_t = t;
        }
        return factor();   // 0.6.2: 1 roda no chão já vale o grip inteiro (na 0.6.1 era metade: instável nos solavancos)
    }
};

// vel: velocidade do carro no mundo (alterada no lugar). r0, r1: as duas primeiras linhas da rotação; fwd: a terceira
// (o nariz). up: eixo vertical do mundo. layout: o resultado aprendido de side_row_vote (0 = ainda não aprendido).
// side_ref (0.6.2): lado horizontal fixo (o do momento em que as rodas saíram do chão) para pulinhos: a direção no ar
// gira o nariz, mas o grip continua segurando a trajetória de antes do pulo.
inline AssistOut grip_assist(float* vel, const float* r0, const float* r1, const float* fwd, int up, int layout, float dt, float grip,
                             const float* side_ref = nullptr) {
    AssistOut o;
    if (!(grip > 1.0f)) return o;
    if (up < 0 || up > 2 || layout == 0 || layout < -2 || layout > 2) { o.skip = Skip::NoAxis; return o; }
    if (!(dt > 0.0f) || !std::isfinite(dt)) dt = 1.0f / 360.0f;
    if (dt > 0.05f) dt = 0.05f;

    const bool side_is_r0 = layout == 1 || layout == -1;
    const float up_sign = layout > 0 ? 1.0f : -1.0f;
    const float* side   = side_is_r0 ? r0 : r1;
    const float* car_up = side_is_r0 ? r1 : r0;
    // de cabeça para baixo dá negativo: também fora
    if (!(car_up[up] * up_sign >= kMaxTiltUp)) { o.skip = Skip::Tilted; return o; }

    const float ls = dot3(side, side), lf = dot3(fwd, fwd);
    if (!finite_in(ls, 0.8f, 1.2f) || !finite_in(lf, 0.8f, 1.2f) || !(std::fabs(dot3(side, fwd)) < 0.1f)) {
        o.skip = Skip::BadRows;
        return o;
    }
    const float speed = std::sqrt(dot3(vel, vel));
    if (!std::isfinite(speed) || speed < kMinSpeed) { o.skip = Skip::Slow; return o; }
    const float fade = std::fmin(1.0f, (speed - kMinSpeed) / (kFullSpeed - kMinSpeed));

    // 0.5.8: o lado do carro projetado no plano horizontal. Até a 0.5.7 a deriva era tirada ao longo do eixo lateral
    // da CARROCERIA: na curva a carroceria inclina, esse eixo aponta um pouco para baixo do lado de fora e, ao tirar a
    // deriva, o mod empurrava o carro PARA CIMA a cada tick (3x: vários m/s² com 5-8° de rolagem). O carro ficava leve,
    // dava micro-pulos nas ondulações e o detector de salto via quedas falsas. Agora a velocidade vertical nunca muda.
    float sh[3] = {side[0], side[1], side[2]};
    sh[up] = 0.0f;
    const float lh = dot3(sh, sh);
    if (!(lh > 0.25f)) { o.skip = Skip::Tilted; return o; }
    const float inv = 1.0f / std::sqrt(lh);
    sh[0] *= inv; sh[1] *= inv; sh[2] *= inv;
    o.side_h[0] = sh[0]; o.side_h[1] = sh[1]; o.side_h[2] = sh[2];
    if (side_ref && std::fabs(dot3(side_ref, side_ref) - 1.0f) < 0.01f && side_ref[up] == 0.0f) {
        sh[0] = side_ref[0]; sh[1] = side_ref[1]; sh[2] = side_ref[2];
    }

    const float lat = dot3(vel, sh);
    const float max_dv = assist_accel(grip, speed) * dt * fade;
    const float dv = std::fmax(-max_dv, std::fmin(max_dv, lat));
    vel[0] -= dv * sh[0];
    vel[1] -= dv * sh[1];
    vel[2] -= dv * sh[2];   // sh[up] == 0: o eixo vertical não é tocado
    o.skip = Skip::None;
    o.lateral = lat;
    o.removed = dv;
    return o;
}

// ---- cola na pista (0.7.0) -------------------------------------------------------------------------------------
// Pedido do usuário: "os pneus têm que grudar na pista como se tivessem cola", estável nos solavancos e sem o carro
// decolar nas rampas. Só muda a velocidade VERTICAL do centro do carro, sempre para baixo:
//   - no chão: força extra para baixo, como downforce: kGlueDown x nível, crescendo com a velocidade até 200 km/h
//     (mais carga nos pneus = o próprio jogo dá mais aderência);
//   - sem roda no chão e subindo (lombada, rampa): tira a velocidade para cima com até kGlueUp x nível;
//   - sem roda no chão e descendo: a mesma força do chão (volta mais rápido à pista).
// Nível 0 = desligado. Nunca empurra para cima.
constexpr int   kGlueLevels = 4;            // 0, 1, 2, 3
constexpr float kGlueDown   = 0.5f * kG;    // m/s² por nível
constexpr float kGlueUp     = 1.5f * kG;    // m/s² por nível
constexpr float kGlueFullV  = 55.0f;        // m/s (~200 km/h): downforce inteira

// v_up: velocidade vertical (positiva = subindo). Devolve quanto tirar dela neste tick (>= 0).
inline float glue_dv(int level, float speed, bool off_ground, float v_up, float dt) {
    if (level <= 0 || !(speed >= kMinSpeed) || !std::isfinite(v_up)) return 0.0f;
    if (level >= kGlueLevels) level = kGlueLevels - 1;
    if (!(dt > 0.0f) || !std::isfinite(dt)) dt = 1.0f / 360.0f;
    if (dt > 0.05f) dt = 0.05f;
    if (off_ground && v_up > 0.0f) return std::fmin(v_up, kGlueUp * float(level) * dt);
    const float s = std::fmin(1.0f, speed / kGlueFullV);
    return kGlueDown * float(level) * s * s * dt;
}

// ---- 0.12.0: sem depender do Sistema Nitro ----
// Até a 0.11.x o eixo vertical do mundo e o "no chão" vinham do NitroSystem II (FnFNitro_SetPlayerTickCallback). Agora o
// mod calcula os dois do mesmo jeito que o Nitro (learn_up_axis e update_grounded de nitro_mod.cpp).

// Eixo vertical do mundo: o eixo em que a posição do carro menos anda (estradas são mais planas do que longas). Uma
// janela por segundo; vota quando o carro andou mais de 40 m no eixo horizontal menor e menos da metade disso no
// mais plano; decide com 3 votos e 2/3 deles iguais.
struct UpAxisLearner {
    int axis = -1;                         // 0..2 depois de aprendido
    uint64_t win_start = 0;
    float lo[3] = {}, hi[3] = {};
    int votes[3] = {0, 0, 0};
    // pos = posição do carro no mundo; now_ms = relógio em milissegundos. Devolve true quando acabou de aprender.
    bool update(const float* pos, uint64_t now_ms) {
        if (axis >= 0) return false;
        if (!std::isfinite(pos[0]) || !std::isfinite(pos[1]) || !std::isfinite(pos[2])) return false;
        if (win_start == 0 || now_ms - win_start > 1000) {
            bool learned = false;
            if (win_start != 0) {
                const float r[3] = {hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]};
                int flattest = 0;
                for (int i = 1; i < 3; ++i) if (r[i] < r[flattest]) flattest = i;
                float mid = 0.0f;   // a menor das duas faixas horizontais
                for (int i = 0; i < 3; ++i) {
                    if (i == flattest) continue;
                    if (mid == 0.0f || r[i] < mid) mid = r[i];
                }
                if (mid > 40.0f && r[flattest] < 0.5f * mid) ++votes[flattest];
                const int total = votes[0] + votes[1] + votes[2];
                if (total >= 3) {
                    int best = 0;
                    for (int i = 1; i < 3; ++i) if (votes[i] > votes[best]) best = i;
                    if (votes[best] * 3 >= total * 2) { axis = best; learned = true; }
                }
            }
            win_start = now_ms == 0 ? 1 : now_ms;
            for (int i = 0; i < 3; ++i) lo[i] = hi[i] = pos[i];
            return learned;
        }
        for (int i = 0; i < 3; ++i) {
            if (pos[i] < lo[i]) lo[i] = pos[i];
            if (pos[i] > hi[i]) hi[i] = pos[i];
        }
        return false;
    }
};

// Segundo jeito, mais rápido (0.12.0): a linha +0x80 da rotação é o "para cima" do carro (todos os logs: "lado = linha
// +0x70, para cima +"). Com o carro nivelado ela é quase um eixo do mundo: um componente > 0,97 positivo e os outros
// < 0,25. O mesmo índice por 360 ticks seguidos (1 s) = eixo vertical.
struct RowUpLearner {
    int axis = -1, last = -1, count = 0;
    bool update(const float* up_row) {
        if (axis >= 0) return false;
        int idx = -1;
        for (int i = 0; i < 3; ++i) {
            if (!std::isfinite(up_row[i])) return false;
            if (up_row[i] > 0.97f) idx = i;
        }
        if (idx >= 0)
            for (int i = 0; i < 3; ++i)
                if (i != idx && !(std::fabs(up_row[i]) < 0.25f)) idx = -1;
        if (idx < 0 || idx != last) { last = idx; count = 0; return false; }
        if (++count < 360) return false;
        axis = idx;
        return true;
    }
};

// No chão: aceleração vertical abaixo de -6 m/s² em 2 ticks seguidos = no ar; volta 6 ticks depois de parar de cair.
// Sem eixo vertical ainda: no chão (como o Nitro).
struct FallGrounded {
    const void* tracked = nullptr;
    float prev_vy = 0.0f;
    uint64_t prev_ms = 0;
    int fall_ticks = 0, grace = 0;
    bool update(const void* car, const float* vel, int up, float dt, uint64_t now_ms) {
        if (up < 0 || up > 2) return true;
        const float vy = vel[up];
        const float dt_use = (dt > 0.001f && dt < 0.1f) ? dt : 0.01667f;
        if (car != tracked || now_ms - prev_ms > 100) {
            tracked = car;
            fall_ticks = 0;
            grace = 0;
        } else {
            const float ay = (vy - prev_vy) / dt_use;
            fall_ticks = (ay < -6.0f) ? fall_ticks + 1 : 0;
        }
        prev_vy = vy;
        prev_ms = now_ms;
        if (fall_ticks >= 2) grace = 6;
        else if (grace > 0) --grace;
        return fall_ticks < 2 && grace == 0;
    }
};

}  // namespace et
