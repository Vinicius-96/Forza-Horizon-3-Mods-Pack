// Testes da matemática do Enhanced Tuning (et_calc.h). Roda fora do jogo: test_calc.exe
#include "et_calc.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FALHOU linha %d: %s\n", __LINE__, #c); ++g_fail; } } while (0)
static bool near(float a, float b, float tol = 1e-5f) { return std::fabs(a - b) < tol * (1.0f + std::fabs(b)); }

static et::Spec car() { return et::Spec{0.95f, 0.99f, 0.995f}; }

// Carro reto no plano, eixo vertical do mundo = Y (1): lado = X (linha 0), cima = Y (linha 1), nariz = Z (linha 2).
static const float R0[3] = {1, 0, 0}, R1[3] = {0, 1, 0}, F[3] = {0, 0, 1};
static const int LAYOUT = 1;   // linha 0 = lado, linha 1 aponta para +vertical

int main() {
    // 1) 1x e 1x = idêntico ao de fábrica.
    {
        et::Spec s = car();
        const et::Spec before = s;
        CHECK(!et::apply(s, 1.0f, 1.0f));
        CHECK(std::memcmp(&s, &before, sizeof s) == 0);
    }
    // 2) Todas as opções: torque inteiro, longitudinal até 2x.
    for (float t : et::kTorqueChoices)
        for (float g : et::kGripChoices) {
            et::Spec s = car();
            const et::Spec st = s;
            CHECK(!et::apply(s, t, g));
            CHECK(near(s.torque, st.torque * t));
            const float l = g < 2.0f ? g : 2.0f;
            CHECK(near(s.front_long, st.front_long * l) && near(s.rear_long, st.rear_long * l));
        }
    // 2b) Estágio da peça -> torque (0.10.0: 1x, 1,5x, 2x) e grip; estágio desconhecido = de fábrica.
    CHECK(et::kTorqueChoices[et::torque_stage(1)] == 1.5f && et::kTorqueChoices[et::torque_stage(2)] == 2.0f);
    CHECK(et::torque_stage(-1) == 0 && et::torque_stage(3) == 0 && et::kTorqueChoices[0] == 1.0f);
    CHECK(et::kGripChoices[et::grip_stage(4)] == 3.0f && et::kGripChoices[et::grip_stage(1)] == 1.5f);
    CHECK(et::grip_stage(-1) == 0 && et::grip_stage(5) == 0 && et::kGripChoices[0] == 1.0f);
    // 3) Fora da faixa: nada muda.
    {
        et::Spec s = car();
        s.rear_long = 999.0f;
        const et::Spec before = s;
        const char* bad = et::apply(s, 2.0f, 2.0f);
        CHECK(bad && !std::strcmp(bad, "RearLongFrictionScale"));
        CHECK(std::memcmp(&s, &before, sizeof s) == 0);
    }
    // 4) Grip 1x: a velocidade não é tocada.
    {
        float v[3] = {5, 0, 30};
        CHECK(et::grip_assist(v, R0, R1, F, 1, LAYOUT, 1.0f / 360, 1.0f).skip == et::Skip::Off);
        CHECK(v[0] == 5 && v[2] == 30);
    }
    // 5) Grip 3x: tira no máximo 2 g x dt da velocidade de lado; a de frente e a vertical ficam.
    {
        float v[3] = {5, -1, 30};
        const float dt = 1.0f / 360;
        const et::AssistOut o = et::grip_assist(v, R0, R1, F, 1, LAYOUT, dt, 3.0f);
        CHECK(o.skip == et::Skip::None && near(o.lateral, 5.0f));
        CHECK(near(v[0], 5.0f - et::assist_accel(3.0f, std::sqrt(5.0f * 5 + 1 + 30 * 30)) * dt) && v[1] == -1 && v[2] == 30);
    }
    // 6) Deriva pequena: zerada no tick, nunca invertida (0.6.0: volta da 0.5.8; a suavização da 0.5.9 piorou o carro).
    {
        float v[3] = {0.01f, 0, 30};
        et::grip_assist(v, R0, R1, F, 1, LAYOUT, 1.0f / 360, 3.0f);
        CHECK(v[0] == 0.0f);
    }
    // 7) Linhas 0 e 1 trocadas (o "cima" na linha 0): o lado é achado pelo eixo vertical.
    {
        float v[3] = {5, 0, 30};
        const float up0[3] = {0, 1, 0}, side1[3] = {1, 0, 0};
        CHECK(et::grip_assist(v, up0, side1, F, 1, 2, 1.0f / 360, 2.0f).skip == et::Skip::None && v[0] < 5);
    }
    // 8) Sem eixo vertical, carro tombado, linhas inválidas ou parado: nada.
    {
        float v[3] = {5, 0, 30};
        CHECK(et::grip_assist(v, R0, R1, F, -1, LAYOUT, 0.003f, 3.0f).skip == et::Skip::NoAxis);
        const float c = 0.5f, s = 0.8660254f;   // 60° de rolagem
        const float t0[3] = {c, s, 0}, t1[3] = {-s, c, 0};
        CHECK(et::grip_assist(v, t0, t1, F, 1, LAYOUT, 0.003f, 3.0f).skip == et::Skip::Tilted);
        const float junk[3] = {3, 0, 0};
        CHECK(et::grip_assist(v, junk, R1, F, 1, LAYOUT, 0.003f, 3.0f).skip == et::Skip::BadRows);
        float slow[3] = {1, 0, 1};
        CHECK(et::grip_assist(slow, R0, R1, F, 1, LAYOUT, 0.003f, 3.0f).skip == et::Skip::Slow);
        CHECK(v[0] == 5 && slow[0] == 1);
    }
    // 8b) Voto do layout, e de cabeça para baixo = fora.
    {
        CHECK(et::side_row_vote(R0, R1, 1) == 1);
        const float up0[3] = {0, -1, 0}, side1[3] = {1, 0, 0};
        CHECK(et::side_row_vote(up0, side1, 1) == -2);
        const float c = 0.5f, s = 0.8660254f;
        const float t0[3] = {c, s, 0}, t1[3] = {-s, c, 0};
        CHECK(et::side_row_vote(t0, t1, 1) == 0);
        float v[3] = {5, 0, 30};
        const float down[3] = {0, -1, 0};
        CHECK(et::grip_assist(v, R0, down, F, 1, LAYOUT, 0.003f, 3.0f).skip == et::Skip::Tilted);
        CHECK(et::grip_assist(v, R0, R1, F, 1, 0, 0.003f, 3.0f).skip == et::Skip::NoAxis);
        CHECK(v[0] == 5);
    }
    // 9) Curva de 1 s a 3x: a deriva some como 2 g ao longo do tempo.
    {
        float v[3] = {10, 0, 30};
        for (int i = 0; i < 360; ++i) et::grip_assist(v, R0, R1, F, 1, LAYOUT, 1.0f / 360, 3.0f);
        CHECK(near(v[0], 0.0f, 1e-3f));
        std::printf("deriva de 10 m/s a 3x e 110 km/h: zerada em %.2f s\n", 10.0f / et::assist_accel(3.0f, 30.0f));
    }
    // 10) Salto e pouso, com a física a 60, 120 e 360 passos por segundo (cada passo lido 2 vezes).
    for (float hz : {60.0f, 120.0f, 360.0f}) {
        et::AirDetector a;
        double t = 0.0;
        const double step = 1.0 / hz;
        float vy = 0.0f, f = 1.0f;
        bool dip = false;
        for (int i = 0; i < int(hz * 2); ++i) {   // 2 s no chão com suspensão
            f = a.update(vy, t); a.update(vy, t + step / 2); t += step;
            vy = (i % 4 < 2) ? 0.05f : -0.05f;
            if (i > hz && f < 1.0f) dip = true;
        }
        CHECK(!dip);
        bool air = false;
        for (int i = 0; i < int(hz * 0.6); ++i) {   // 0,6 s de queda livre
            f = a.update(vy, t); a.update(vy, t + step / 2); t += step;
            vy -= 9.81f * float(step);
            if (f == 0.0f) air = true;
        }
        CHECK(air);
        f = a.update(0.0f, t); t += step;            // pouso: -5,9 m/s para 0 num passo
        CHECK(f == 0.0f);
        float at_04 = -1.0f, at_08 = -1.0f;
        for (int i = 0; i < int(hz * 0.9); ++i) {
            f = a.update((i % 2) ? 0.03f : -0.03f, t); t += step;
            if (at_04 < 0 && t - a.land_t >= 0.4) at_04 = f;
            if (at_08 < 0 && t - a.land_t >= 0.8) at_08 = f;
        }
        CHECK(at_04 > 0.3f && at_04 < 0.7f);
        CHECK(at_08 == 1.0f);
        std::printf("salto a %.0f Hz: no ar detectado, grip 0 no pouso, %.0f%% aos 0,4 s, 100%% aos 0,7 s\n", hz, at_04 * 100.0f);
    }
    // 10b) Física em rajadas como no jogo (6 passos de 1/360 s colados, depois 16,7 ms parado) e o grip mexendo na
    //      velocidade entre as leituras: a média de 30 ms ainda vê o salto.
    {
        et::AirDetector a;
        double wall = 0.0;
        float vy = 0.0f, f = 1.0f;
        int n = 0;
        auto step = [&](float accel) {
            vy += accel / 360.0f;
            const float noise = (n % 2) ? 0.02f : -0.02f;   // o grip e o nitro mexendo
            f = a.update(vy + noise, wall);
            if (++n % 6 == 0) wall += 1.0 / 60.0; else wall += 0.0002;
        };
        for (int i = 0; i < 720; ++i) step((i % 20 < 10) ? 3.0f : -3.0f);   // 2 s no chão balançando
        CHECK(f == 1.0f);
        bool air = false;
        for (int i = 0; i < 216; ++i) { step(-9.81f); if (f == 0.0f) air = true; }   // 0,6 s no ar
        CHECK(air);
        std::printf("física em rajadas: salto detectado\n");
    }
    // 12) O caso do jogo em 0.5.4: chão ondulado / areia (carroceria subindo e descendo a ±15 m/s², 8 Hz) e solavancos
    //     de +3 m/s, com a física em rajadas: o grip nunca pode cair.
    {
        et::AirDetector a;
        double wall = 0.0;
        float vy = 0.0f, worst = 1.0f;
        for (int n = 0; n < 3600; ++n) {   // 10 s
            const float accel = 15.0f * std::sin(2.0f * 3.14159f * 8.0f * float(n) / 360.0f);
            vy += accel / 360.0f;
            if (n % 500 == 250) vy += 3.0f;   // solavanco
            if (n % 500 == 260) vy -= 3.0f;
            const float f = a.update(vy, wall);
            if (n > 10 && f < worst) worst = f;
            wall += (n % 6 == 5) ? 1.0 / 60.0 : 0.0002;
        }
        CHECK(worst == 1.0f);
        std::printf("chão ondulado e solavancos por 10 s: grip sempre inteiro (%.0f%%)\n", worst * 100.0f);
    }
    // 13) 0.5.9, carga: pulinho curto (queda livre por 0,1 s, menos que kAirMinTime). O detector de "no ar" não
    //     dispara, mas a carga cai e o grip extra diminui; 0,6 s depois volta inteiro.
    {
        et::AirDetector a;
        double t = 0.0;
        float vy = 0.0f;
        for (int i = 0; i < 360; ++i) { a.update(vy, t); t += 1.0 / 360.0; }
        CHECK(a.load > 0.99f);
        float lowest = 1.0f;
        for (int i = 0; i < 36; ++i) { vy -= 9.81f / 360.0f; a.update(vy, t); t += 1.0 / 360.0; if (a.load < lowest) lowest = a.load; }
        vy = 0.5f;   // tranco
        for (int i = 0; i < 216; ++i) { a.update(vy, t); t += 1.0 / 360.0; vy *= 0.95f; }
        CHECK(!a.air);
        CHECK(lowest > 0.9f);   // 0.5.9: até 0,06 s de queda o grip extra não cai (antes: 65%)
        CHECK(a.load > 0.95f);
        std::printf("pulinho curto: carga caiu a %.0f%%, grip extra voltou inteiro (%.0f%%)\n", lowest * 100.0f, a.load * 100.0f);
    }
    // 14) Carga em ondulação forte com a física em rajadas: o grip extra varia mas não some (média) e nunca vira "no ar".
    {
        et::AirDetector a;
        double wall = 0.0;
        float vy = 0.0f; double sum = 0.0; int n_ = 0; bool air = false;
        for (int n = 0; n < 3600; ++n) {
            const float accel = 6.0f * std::sin(2.0f * 3.14159f * 4.0f * float(n) / 360.0f);
            vy += accel / 360.0f;
            const float f = a.update(vy, wall);
            if (f < 1.0f) air = true;
            if (n > 360) { sum += a.load; ++n_; }
            wall += (n % 6 == 5) ? 1.0 / 60.0 : 0.0002;
        }
        CHECK(!air);
        CHECK(sum / n_ > 0.98);
        std::printf("ondulação de +-6 m/s²: carga média %.0f%%\n", 100.0 * sum / n_);
    }
    // 15) Suspensão trabalhando forte (+-12 m/s² a 4 Hz e ruído de +-8 m/s² passo a passo), como numa curva com asfalto
    //     irregular (o caso da 0.5.6, que não virava): o grip extra praticamente não cai.
    {
        et::AirDetector a;
        double wall = 0.0;
        float vy = 0.0f; double sum = 0.0; int n_ = 0; unsigned r = 12345;
        for (int n = 0; n < 3600; ++n) {
            r = r * 1103515245u + 12345u;
            const float noise = (float((r >> 16) & 0x7fff) / 32767.0f * 2.0f - 1.0f) * 8.0f;
            const float accel = 12.0f * std::sin(2.0f * 3.14159f * 4.0f * float(n) / 360.0f) + noise;
            vy += accel / 360.0f;
            a.update(vy, wall);
            if (n > 360) { sum += a.load; ++n_; }
            wall += (n % 6 == 5) ? 1.0 / 60.0 : 0.0002;
        }
        CHECK(sum / n_ > 0.7);
        std::printf("suspensão forte + ruído: carga média %.0f%%\n", 100.0 * sum / n_);
    }
    // 16) 0.5.8: carro inclinado 8° na curva (rolagem), derivando 5 m/s: o grip extra tira a deriva só no plano
    //     horizontal e NUNCA mexe na velocidade vertical (até a 0.5.7 empurrava o carro para cima a cada tick).
    for (float roll_deg : {8.0f, -8.0f, 20.0f}) {
        const float a = roll_deg * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
        const float side[3] = {c, -s, 0}, upv[3] = {s, c, 0};
        float v[3] = {5, -0.4f, 30};
        float vy_before = v[1];
        for (int i = 0; i < 360; ++i) {
            const et::AssistOut o = et::grip_assist(v, side, upv, F, 1, LAYOUT, 1.0f / 360, 3.0f);
            CHECK(o.skip == et::Skip::None);
            CHECK(v[1] == vy_before);
        }
        CHECK(near(v[0], 0.0f, 1e-3f) && v[2] == 30);
        std::printf("rolagem %.0f°: velocidade vertical intacta, deriva horizontal zerada\n", roll_deg);
    }
    // 17) 0.5.8: micro-pulo (0,16 s no ar) no asfalto irregular: o grip extra volta sem tempo em 0 e inteiro em
    //     menos de 0,3 s depois de pousar (até a 0.5.7: 0,1 s em 0 e 0,7 s de rampa).
    {
        et::AirDetector a;
        double t = 0.0;
        float vy = 0.0f;
        for (int i = 0; i < 360; ++i) { a.update(vy, t); t += 1.0 / 360.0; }
        bool air = false;
        for (int i = 0; i < int(0.16 * 360); ++i) { vy -= 9.81f / 360.0f; a.update(vy, t); t += 1.0 / 360.0; air |= a.air; }
        CHECK(air);
        // pouso suave (1,6 m/s, menos que kImpactDv): reconhecido quando a janela de 30 ms sai da faixa de queda
        const double touch = t;
        float f = 0.0f, first = -1.0f, at_03 = -1.0f;
        for (int i = 0; i < 180; ++i) {
            f = a.update((i % 2) ? 0.03f : -0.03f, t); t += 1.0 / 360.0;
            if (first < 0 && t - touch >= 0.05) first = f;   // 50 ms depois de tocar o chão
            if (at_03 < 0 && t - touch >= 0.3) at_03 = f;
        }
        CHECK(!a.air && a.hold == 0.0);
        CHECK(first > 0.0f);
        CHECK(at_03 == 1.0f);
        std::printf("micro-pulo de 0,16 s: rampa de %.2f s, grip extra %.0f%% logo após o pouso, 100%% aos 0,3 s\n", a.ramp,
                    first * 100.0f);
    }
    // 11) Descida forte acelerando (1 m/s² vertical) não é salto.
    {
        et::AirDetector a;
        double t = 0.0;
        float vy = 0.0f, worst = 1.0f;
        for (int i = 0; i < 1200; ++i) { const float f = a.update(vy, t); if (i > 400 && f < worst) worst = f; vy -= 1.0f / 360.0f; t += 1.0 / 360.0; }
        CHECK(worst == 1.0f);
    }
    // 18-22) 0.6.1, rodas no chão (ContactTracker) com as rajadas vistas no jogo: 4 rodas x 7 ticks = 28 contatos em
    //        1 tick, depois 6 ticks sem nada (log de 20/12 09:04).
    {
        const float dt = 1.0f / 410;
        int phase = 0;   // continua entre as chamadas: rajada a cada 7 ticks
        auto feed = [&](et::ContactTracker& c, int wheels, int ticks) {
            float f = 0.0f;
            for (int i = 0; i < ticks; ++i) f = c.update((++phase % 7 == 0) ? uint32_t(wheels * 7) : 0u, dt);
            return f;
        };
        // 18) Sinal conferido em 1 s; 4 rodas no chão: o grip extra nunca cai entre rajadas.
        et::ContactTracker c;
        feed(c, 4, 357);
        CHECK(!c.valid);
        float lowest = 1.0f;
        for (int i = 0; i < 2000; ++i) { const float f = feed(c, 4, 1); if (c.valid && f < lowest) lowest = f; }
        CHECK(c.valid && near(c.last_rate, 1640.0f, 40.0f) && near(c.period, 7.0f, 0.02f) && c.last_max_gap == 6);
        CHECK(lowest == 1.0f && c.diag_air == 0 && !c.air);
        std::printf("rodas: rajada a cada %.1f ticks, no ar depois de %d ticks sem rajada\n", c.period, c.air_after());
        auto align = [&] { while (phase % 7) feed(c, 4, 1); };   // começa logo depois de uma rajada
        // 19) Quadro atrasado (rajada a cada 14 ticks uma vez): não é salto.
        align();
        for (int i = 0; i < 13; ++i) c.update(0, dt);
        c.update(56, dt); phase = 0;
        CHECK(!c.air && c.diag_air == 0);
        // 20) 0.6.2: 1 roda só (solavanco): grip inteiro o tempo todo (0.6.1 dava metade).
        float f = 1.0f, low = 1.0f;
        for (int i = 0; i < 42; ++i) { f = feed(c, 1, 1); low = std::fmin(low, f); }
        CHECK(low == 1.0f);
        // 21) 0.6.2: pulinho de 0,1 s no solavanco: grip inteiro o tempo todo (sem corte, sem rampa no pouso).
        align();
        low = 1.0f;
        bool was_hop = false;
        for (int i = 0; i < 41; ++i) { low = std::fmin(low, c.update(0, dt)); was_hop |= c.hop; }
        CHECK(was_hop && !c.air && c.diag_air == 0 && c.diag_hops == 1 && low == 1.0f);
        f = c.update(28, dt); phase = 0;
        CHECK(!c.hop && !c.air && c.diag_landings == 0 && f == 1.0f);
        // 22) Salto de verdade (0,8 s): grip 0 no ar depois de 0,12 s sem roda; pouso com rampa de 0,15 s.
        align();
        bool air_at_013 = false;
        for (int i = 0; i < 328; ++i) { c.update(0, dt); if (i == int(0.13f * 410)) air_at_013 = c.air; }
        CHECK(air_at_013 && c.diag_air == 1);
        f = c.update(28, dt); phase = 0;
        CHECK(near(float(c.ramp), et::kLongLandRamp) && f < 0.1f && c.diag_landings == 1);
        f = feed(c, 4, 63);
        CHECK(f > 0.98f);
    }
    // 22b) 0.6.2: com o lado fixo (pulinho), virar o nariz no ar não muda a trajetória.
    {
        const float yaw = 0.3f;   // nariz girou ~17° no ar
        const float r0y[3] = {std::cos(yaw), 0, -std::sin(yaw)}, fy[3] = {std::sin(yaw), 0, std::cos(yaw)};
        const float ref[3] = {1, 0, 0};   // lado de antes do pulo
        float v[3] = {0, 0, 60};
        const et::AssistOut o = et::grip_assist(v, r0y, R1, fy, 1, LAYOUT, 1.0f / 360, 3.0f, ref);
        CHECK(o.skip == et::Skip::None && v[0] == 0.0f && v[2] == 60.0f);
        float w[3] = {0, 0, 60};
        et::grip_assist(w, r0y, R1, fy, 1, LAYOUT, 1.0f / 360, 3.0f);
        CHECK(w[0] != 0.0f);   // sem o lado fixo a trajetória seria puxada para o nariz
    }
    // 23) Sinal estranho (só 1 contato por tick, ou buracos grandes): nunca validado, fica a detecção antiga.
    {
        et::ContactTracker c;
        for (int i = 0; i < 1080; ++i) c.update(1, 1.0f / 360);
        CHECK(!c.valid);
        et::ContactTracker z;
        for (int i = 0; i < 1080; ++i) z.update((i % 60) < 30 ? 8u : 0u, 1.0f / 360);
        CHECK(!z.valid);
    }
    // 24) Jogo que chama a rotina a cada tick (4 por tick): também vale; sem roda por 3 ticks = pulinho, 0,12 s = no ar.
    {
        et::ContactTracker c;
        for (int i = 0; i < 360; ++i) c.update(4, 1.0f / 360);
        CHECK(c.valid && c.air_after() == 3);
        for (int i = 0; i < 3; ++i) c.update(0, 1.0f / 360);
        CHECK(c.hop && !c.air);
        for (int i = 0; i < 44; ++i) c.update(0, 1.0f / 360);
        CHECK(c.air);
    }
    // 24b) 0.12.1: sinal conferido por segundo. No jogo (log de 25/12 20:22) o fim do tick roda ~260 vezes por segundo, com
    //      ~30 contatos a cada 5 ticks (6 por tick, ~1.560 por segundo): a conta por tick recusava; agora vale em 1 s.
    for (int hz : {210, 260, 360, 420}) {
        et::ContactTracker c;
        const float dt = 1.0f / hz;
        const int per = hz / 60 > 0 ? hz / 60 : 1;                 // uma rajada por quadro, a 60 fps
        const uint32_t burst = uint32_t(1560.0f * per / hz + 0.5f);
        int n = 0;
        while (!c.valid && n < hz * 5) { ++n; c.update(n % per == 0 ? burst : 0u, dt); }
        CHECK(c.valid && n <= hz + 1);
        for (int i = 0; i < hz * 3; ++i) { ++n; c.update(n % per == 0 ? burst : 0u, dt); }
        CHECK(!c.air && !c.hop && c.diag_hops == 0 && c.wheels > 3.5f && c.wheels < 5.0f);
        std::printf("rodas a %d ticks/s: sinal conferido, %.0f contatos/s\n", hz, c.last_rate);
    }
    // 24c) 0.12.1: 2 rodas no chão ou sinal em dobro continuam recusados em qualquer ritmo de ticks
    for (int hz : {210, 260, 420})
        for (float rate : {720.0f, 2880.0f}) {
            et::ContactTracker c;
            const int per = hz / 60;
            for (int i = 1; i < hz * 5; ++i) c.update(i % per == 0 ? uint32_t(rate * per / hz + 0.5f) : 0u, 1.0f / hz);
            CHECK(!c.valid);
        }
    // 24d) 0.12.1: a marca do carro do jogador entra em todo valor, também nos multiplicados (2,0 exato não é assinatura)
    for (float torque : et::kTorqueChoices)
        for (float grip : et::kGripChoices) {
            const et::Spec stock{1.0f, 1.0f, 1.0f};
            et::Spec s = stock;
            CHECK(!et::apply(s, torque, grip));
            const et::Spec plain = s;
            et::mark(s);
            CHECK(s.torque > plain.torque && s.front_long > plain.front_long && s.rear_long > plain.rear_long);
            CHECK(near(s.torque, plain.torque, 1e-6f) && near(s.front_long, plain.front_long, 1e-6f));
            CHECK(et::same(s, s) && !et::same(s, plain));
        }
    // 25) 0.7.0, cola na pista: nunca empurra para cima; nível 0 não faz nada.
    {
        const float dt = 1.0f / 360;
        CHECK(et::glue_dv(0, 80.0f, true, 5.0f, dt) == 0.0f);
        for (int l = 1; l < et::kGlueLevels; ++l)
            for (float vu : {-10.0f, -1.0f, 0.0f, 1.0f, 10.0f})
                for (bool off : {false, true}) CHECK(et::glue_dv(l, 80.0f, off, vu, dt) >= 0.0f);
        // no chão a 200 km/h+: 0,5 g por nível; devagar quase nada
        CHECK(near(et::glue_dv(2, 80.0f, false, 0.0f, dt), 1.0f * et::kG * dt));
        CHECK(et::glue_dv(2, 10.0f, false, 0.0f, dt) < 0.05f * et::kG * dt);
        // lombada/rampa: carro sai do chão subindo a 5 m/s; nível 3 corta a subida em ~0,11 s (gravidade à parte)
        float vu = 5.0f, t = 0.0f;
        while (vu > 0.0f && t < 1.0f) { vu -= et::glue_dv(3, 60.0f, true, vu, dt); t += dt; }
        CHECK(vu == 0.0f && t > 0.09f && t < 0.13f);
        std::printf("cola nível 3: subida de 5 m/s cortada em %.2f s\n", t);
    }
    // 26) 0.12.0: eixo vertical aprendido sem o Nitro. Carro andando em X e Z (eixo 1 = vertical, quase plano).
    {
        et::UpAxisLearner u;
        uint64_t t = 1000;
        bool learned = false;
        for (int i = 0; i < 360 * 6 && !learned; ++i, t += 3) {
            const float s = i * (1.0f / 360) * 100.0f;   // 100 m/s (o Nitro só vota com mais de 40 m por segundo no eixo menor)
            const float pos[3] = {s * 0.8f, 2.0f * std::sin(s * 0.01f), s * 0.6f};
            learned = u.update(pos, t);
        }
        CHECK(learned && u.axis == 1);
        // parado: nunca vota
        et::UpAxisLearner p;
        const float still[3] = {10, 5, 10};
        for (uint64_t ms = 1000; ms < 20000; ms += 3) p.update(still, ms);
        CHECK(p.axis == -1);
        // vertical em Z
        et::UpAxisLearner z;
        t = 1000;
        for (int i = 0; i < 360 * 6; ++i, t += 3) {
            const float s = i * (1.0f / 360) * 100.0f;
            const float pos[3] = {s * 0.6f, s * 0.8f, 1.0f};
            z.update(pos, t);
        }
        CHECK(z.axis == 2);
    }
    // 26b) 0.12.0: eixo vertical pela rotação: 1 s nivelado; inclinado ou trocando de eixo recomeça
    {
        et::RowUpLearner r;
        const float level[3] = {0.02f, 0.999f, -0.03f}, tilted[3] = {0.4f, 0.9f, 0.1f};
        bool got = false;
        for (int i = 0; i < 359; ++i) got |= r.update(level);
        CHECK(!got && r.axis == -1);
        r.update(tilted);
        for (int i = 0; i < 359; ++i) got |= r.update(level);
        CHECK(!got);
        for (int i = 0; i < 5; ++i) got |= r.update(level);
        CHECK(got && r.axis == 1);
        et::RowUpLearner d;   // de cabeça para baixo (-1): nunca
        const float down[3] = {0, -1, 0};
        for (int i = 0; i < 1000; ++i) d.update(down);
        CHECK(d.axis == -1);
    }
    // 27) 0.12.0: no chão / no ar como o Nitro (aceleração vertical < -6 m/s² em 2 ticks seguidos)
    {
        et::FallGrounded g;
        const float dt = 1.0f / 360;
        int car = 0;
        float v[3] = {30, 0, 0};
        uint64_t ms = 1000;
        bool ground = true;
        for (int i = 0; i < 100; ++i, ms += 3) ground = g.update(&car, v, 1, dt, ms);
        CHECK(ground);
        for (int i = 0; i < 20; ++i, ms += 3) { v[1] -= 9.81f * dt; ground = g.update(&car, v, 1, dt, ms); }
        CHECK(!ground);
        v[1] = 0;   // pouso
        for (int i = 0; i < 5; ++i, ms += 3) ground = g.update(&car, v, 1, dt, ms);
        CHECK(!ground);   // ainda na folga de 6 ticks
        for (int i = 0; i < 5; ++i, ms += 3) ground = g.update(&car, v, 1, dt, ms);
        CHECK(ground);
        CHECK(g.update(&car, v, -1, dt, ms));   // sem eixo: no chão
    }
    // 28) 0.12.2: reconhecer o carro do jogador na pista pelos valores que o mod escreveu na montagem
    {
        et::BuiltCars t;
        const et::Spec stock{0.9f, 0.995f, 0.998f};
        auto built = [&](int32_t garage, float torque, float grip) {
            et::BuiltCar b{2616, garage, stock, stock};
            et::apply(b.written, torque, grip);
            et::mark(b.written);
            return b;
        };
        CHECK(et::car_model(2616010) == 2616 && et::car_model(2616) == 2616 && et::car_model(567) == 567);
        t.add(built(2, 1.5f, 3.0f));
        t.add(built(9, 1.0f, 1.0f));
        const et::BuiltCar* b = t.find(2616, built(2, 1.5f, 3.0f).written, true);
        CHECK(b && b->garage == 2 && et::same(b->stock, stock));
        CHECK(!t.find(2616, stock, true) && !t.find(2616, stock, false));   // emprestado ou IA do mesmo modelo: fábrica exata
        CHECK(!t.find(2101, built(2, 1.5f, 3.0f).written, true));
        et::Spec boosted = built(2, 1.5f, 3.0f).written;                      // nitro aceso: o torque da dinâmica não bate
        boosted.torque *= 2.2f;
        CHECK(!t.find(2616, boosted, true) && t.find(2616, boosted, false));
        // o jogo recopiou os valores da montagem com o mod desligado: põe os de fábrica de novo; no resto do tempo, nada a fazer
        const et::Spec was = built(2, 1.5f, 3.0f).written;
        et::Spec off = stock;
        et::mark(off);
        CHECK(et::built_again(was, was, off) && !et::built_again(off, was, off) && !et::built_again(was, was, was));
        CHECK(et::built_again(boosted, was, off));   // nitro aceso: a tração denuncia
        // repetir não enche a tabela, e o repetido passa a ser o mais novo
        t.add(built(9, 1.5f, 3.0f));
        CHECK(t.count == 3 && t.find(2616, built(2, 1.5f, 3.0f).written, true)->garage == 9);
        t.add(built(2, 1.5f, 3.0f));
        CHECK(t.count == 3 && t.find(2616, built(2, 1.5f, 3.0f).written, true)->garage == 2);
        for (int i = 0; i < 200; ++i) { et::BuiltCar o = built(100 + i, 2.0f, 1.0f); o.model = 3000 + i; t.add(o); }
        CHECK(t.count == et::BuiltCars::kMax && !t.find(2616, built(2, 1.5f, 3.0f).written, true) &&
              t.find(3199, built(299, 2.0f, 1.0f).written, true)->garage == 299);
    }
    // 29) 0.12.2: torque trocado na hora junto com o nitro (a mesma lógica de update_torque do NitroSystem II)
    {
        struct Nitro {
            bool on = false, scaling = false; float base = 0, value = 0;
            void tick(float& f) {
                if (scaling) { if (f != value) base = f; if (!on) { f = base; scaling = false; return; } }
                else { if (!on) return; scaling = true; base = f; }
                value = base * 2.2f; f = value;
            }
        } n;
        const float factory = 0.9f, mod = 1.35f;
        float f = mod;
        auto tick = [&](bool change, float want) { n.tick(f); if (change) CHECK(et::set_live(f, want)); };
        tick(true, factory); CHECK(f == factory);                               // F7 com o nitro apagado: no mesmo tick
        n.on = true; tick(false, 0); CHECK(near(f, factory * 2.2f));
        tick(true, mod); tick(false, 0); CHECK(near(f, mod * 2.2f));            // F7 com o nitro aceso: um tick depois
        tick(true, factory); n.on = false; tick(false, 0); CHECK(f == factory); // apagou logo depois: sobra só a fábrica
        float bad = 0.0f, nan = std::nanf("");
        CHECK(!et::set_live(bad, 1.0f) && bad == 0.0f && !et::set_live(nan, 1.0f) && !et::set_live(f, 1e9f) && f == factory);
    }
    for (float g : et::kGripChoices)
        std::printf("grip %.1fx: +%.1f g (devagar) a +%.1f g (200 km/h+) no CG, tração/frenagem %.1fx\n", g,
                    et::assist_accel(g, 0) / et::kG, et::assist_accel(g, 60) / et::kG, et::long_scale(g));
    std::printf(g_fail ? "%d FALHA(S)\n" : "OK: todos os testes passaram\n", g_fail);
    return g_fail ? 1 : 0;
}
