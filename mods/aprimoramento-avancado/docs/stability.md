# Estabilidade e anti-capotamento

Como o Enhanced Tuning (FH3) evita que o carro capote ou perca a traseira com grip e torque muito acima do de fábrica.
O código está em `src/et_calc.h` e os testes em `tests/test_calc.cpp`.

## 1. Por que capota

Num carro em curva, sem contar suspensão e pneus, a força lateral nos pneus cria um momento que tenta tombar o carro em
torno das rodas de fora. O carro **escorrega antes de capotar** quando:

    aceleração lateral máxima pelo grip   a_grip ≈ μ · g
    limite de capotamento                 a_cap  ≈ (t/2 ÷ h) · g
    estável se a_grip < a_cap

- `t` = bitola (distância entre as rodas de um eixo).
- `h` = altura do centro de gravidade (CG).
- `μ` = coeficiente de atrito efetivo dos pneus.

O downforce soma carga vertical aplicada perto do centro do carro e aumenta `a_grip` e `a_cap` na mesma proporção, por
isso **não muda a razão**. Ajuda na aderência em velocidade, mas não resolve o capotamento sozinho.

## 2. Números do FH3 (banco `gamedbRC.slt`)

| Carro | t (m) | h (m) | t/2h | Grip de fábrica | Grip ×2,5 |
|---|---|---|---|---|---|
| Esportivo típico | ~1,60 | ~0,45 | ~1,8 g | ~1,0 g | ~2,5 g → **capota** |
| Jeep Wagoneer '91 | 1,744 | 0,783 | 1,11 g | ~0,7 g | ~1,8 g → **capota** |
| Toyota FJ40 '75 | 1,67 | 0,754 | 1,11 g | | **capota** |

Com grip 2,5x, praticamente todo carro passa do limite. O anti-capotamento é obrigatório, não um extra.

## 3. A regra do mod (a cada construção do carro do jogador)

    μ_alvo = GripBaseG × max(escala_lat_frente, escala_lat_traseira) × 1,15
    t      = min(bitola_frente, bitola_traseira) × 0,92
    h_novo = min(h, (t/2) ÷ μ_alvo)
    h_novo = max(h_novo, 0,30 × h)

| Termo | Origem |
|---|---|
| `GripBaseG` (padrão 1,3 g) | Suposição **conservadora** do grip lateral de fábrica. O banco vai de ~0,6 g a ~1,45 g. Ajustável no `.ini`. |
| `× 1,15` | Folga para nitro, zebras, transferência de carga e pista irregular. |
| bitola | Spec +0xF4/+0xF8, borda externa a borda externa, **já com o Universal Wheel Spacers somado**. O `× 0,92` aproxima a bitola de centro de pneu. |
| CG | Spec +0x168 (`CMHeight`). O mod **só abaixa, nunca sobe**. |
| piso de 30% | Sanidade. Se for atingido, o log diz o limite resultante. |

**Downforce:** com o anti-capotamento ligado, é multiplicado por `1 + 0,5 × (grip_lat − 1)`, ou seja, 1,75x com grip
2,5x. Isso dá mais carga em velocidade, proporcional ao grip.

**Bitola implausível:** se a bitola estiver fora de 0,8 a 3,5 m (o furgão REL Supervan III tem 0,146 m no banco), o
anti-capotamento é pulado nesse carro e o log avisa.

**x1,00 de grip:** nada muda. O anti-capotamento só age quando o grip lateral é aumentado.

### Exemplos (de `test_calc.exe`)

| Carro | CG | Limite | Grip-alvo |
|---|---|---|---|
| Esportivo | 0,450 → 0,189 m | 3,89 g | 3,89 g |
| SUV (Wagoneer) | 0,783 → 0,235 m (piso) | 3,42 g | 3,89 g, com grip real ~0,7 × 2,6 ≈ 1,8 g, bem abaixo do limite |

## 4. Direção estável

- O **ângulo de esterço não é alterado**.
- Grip lateral traseiro = `max(traseiro, dianteiro × 1,04)`. A traseira fica levemente acima da frente, o que dá
  tendência leve a subesterço e nunca sobre-esterço violento.
- Grip longitudinal traseiro = `max(traseiro, dianteiro × (1 + 0,2 × (torque − 1)))`, ou seja, 2,4x com torque 2x.
  Assim o carro não destraciona.
- A **sustentação aerodinâmica** (downforce negativo, que existe em 3 carros do FH3) é zerada quando o grip é aumentado.
  Ela nunca é multiplicada, porque isso pioraria a sustentação.
- Do "MW Handling" original, **não** foram portados o contra-esterço 1000 e o esterço mais rápido: os dois deixam a
  direção mais nervosa (decisão do usuário).
- Se ainda ficar sensível, o próximo passo é o `FixListingRearFricScale` (estabilidade traseira nativa do jogo) e a
  redução de esterço por velocidade. Os dois dependem de fechar o offset no spec (`port-map.md` §2.1).

## 5. Com o NitroSystem II

O nitro multiplica ao vivo o torque do motor (`CarDynamics+0x1198`) sobre o valor que o jogo gravou, e esse valor já vem
com o torque do Enhanced Tuning:

    torque efetivo = fábrica × torque_ET × (1 + (boost − 1) × PowerScale)
    estágio 3, PowerScale 2: × (1 + 0,6 × 2) = × 2,2   →  2 × 2,2 = 4,4x o de fábrica

- **Longitudinal:** o grip traseiro de 2,4x pode destracionar no pico do nitro em marchas baixas. Se isso acontecer,
  suba o "Grip longitudinal" ou o ajuste do carro na aba ENGINE.
- **Lateral:** o nitro não aumenta a aceleração lateral, então o anti-capotamento não precisa de mais folga. O nitro em
  curva só soma força longitudinal, que divide o atrito disponível.

## 6. O que só o jogo confirma (Fase 3)

1. O CG mais baixo (spec +0x168) reduz mesmo a rolagem? Se o jogo recalcula o CG depois, o próximo passo é endurecer as
   estabilizadoras.
2. Os tetos `Lat*ScalarMax/Clamp` do `Data_Car` não cortam o grip acima de ~1,15x?
3. Torque acima de 1,5 no spec+0x15C dá mesmo mais força?
