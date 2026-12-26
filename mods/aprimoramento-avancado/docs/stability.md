# Estabilidade: por que o carro não capota com a aderência extra

Como a 0.12.2 funciona. O código está em `src/et_calc.h` e os testes em `tests/test_calc.cpp`.

## O problema

Num carro em curva, a força lateral nasce no contato do pneu com o chão, abaixo do centro de gravidade, e tenta tombar o
carro. Ele escorrega antes de capotar enquanto a aderência for menor que o limite de capotamento:

    limite de capotamento ≈ (metade da bitola ÷ altura do centro de gravidade) · g

No banco do FH3, um esportivo típico fica perto de 1,8 g, e um Jeep Wagoneer, em 1,11 g. As versões 0.2 e 0.3 multiplicavam
o atrito dos pneus por 2,5: quase todo carro passava do limite e capotava, e a direção ficava sensível demais. A proteção
contra capotamento daquelas versões (abaixar o centro de gravidade, mudar o downforce) **não existe mais**.

## O que o mod faz

| Força | Onde é aplicada | Efeito na estabilidade |
|---|---|---|
| Aderência lateral extra | na velocidade do centro do carro, a cada tick, só no plano horizontal | não gira nem tomba o carro, e não passa pelo pneu: o esterço responde como de fábrica |
| Tração e frenagem, até 2x | atrito longitudinal dos pneus | não tomba o carro de lado |
| Aerodinâmica Ativa | na velocidade vertical do centro do carro, sempre para baixo | reduz saltos; nunca empurra para cima |

Atrito lateral dos pneus, downforce, bitola, centro de gravidade e esterço ficam de fábrica.

- **Aderência lateral:** a deriva do carro é reduzida com até `(aderência - 1) × 1,5 g`, mais até 50% a partir de 200 km/h. Nada
  abaixo de 2 m/s, nem com o carro inclinado mais de cerca de 37°.
- **Aerodinâmica Ativa:** 0,5 g por nível no chão (inteira a partir de 200 km/h); sem roda no chão e subindo, até 1,5 g por nível.

## Saltos e solavancos

A rotina de atrito do pneu roda uma vez por roda em contato: com as 4 rodas no chão, cerca de 1.440 vezes por segundo.

- O sinal só vale depois de cerca de 1 s com 1.080 a 1.800 contatos por segundo. Até lá, vale a detecção antiga, pela aceleração
  vertical. Até a 0.12.0 a conta era por tick, que varia com o fps, e o sinal bom demorava 30 a 80 s.
- Qualquer roda no chão: aderência extra inteira.
- Pulinho (menos de 0,12 s sem roda): aderência inteira, segurando a trajetória de antes do pulo.
- Salto (mais que isso): aderência extra zero no ar; no pouso ela volta em 0,05 s ou 0,15 s.

## Com o Sistema Nitro

O nitro multiplica o torque ao vivo, por cima do torque da peça. Ele não aumenta a força lateral.
