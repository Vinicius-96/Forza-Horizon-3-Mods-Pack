# Changelog

## 0.12.2 (25/12/2026), torque na hora

- Desligar ou ligar o mod (F7, página MODS ou lista de mods instalados) troca o torque do motor e a tração no mesmo instante,
  como já acontecia com a aderência e a aerodinâmica. O mod escreve direto nos valores que a física lê a cada tick. Antes
  procurava cópias na memória do jogo, demorava cerca de 20 s e podia não achar nenhuma: o torque continuava ligado.
- Trocar a peça de torque ou de pneu do carro que está na pista também vale na hora.
- Velocidade final na oficina: na 0.12.1 o mod marcava a tela errada, e parado no Torque 1,5x ou 2x ainda valia a peça
  instalada. Agora marca a lista de peças da oficina.
- A força da aderência, da aerodinâmica e do torque não mudou.

## 0.12.1 (25/12/2026), correções da revisão do código

Velocidade final na oficina:

- Parado numa peça da lista (Torque 1,5x ou 2x, Pneu Horizon), a velocidade final e a aceleração são as daquela peça. Antes
  saíam com a peça antiga: o jogo faz o teste 1 s depois de o cursor parar, e a plataforma só informava a peça em destaque
  nos primeiros 300 ms.

Correções:

1. A busca na memória do jogo exige os três valores do carro (torque e as duas trações), sempre com a marca do mod, e confere
   de novo antes de escrever. Antes bastavam as duas trações, que podiam ser 2,0 e 2,0 exatos.
2. Ao trocar de carro, os valores vêm das peças daquele carro, e não do último aviso recebido.
3. A busca para quando o jogo monta o carro de novo.
4. Com o sinal das rodas conferido, a detecção antiga não corta mais a aderência extra com as rodas no chão.
5. O sinal das rodas é conferido por contatos por segundo, e não por tick: deve valer em cerca de 1 s, em vez de 30 a 80 s.
6. Sem o Sistema Nitro, a aderência e a aerodinâmica seguem no último carro quando o velocímetro some da tela.
7. Se o torque não puder ser instalado na pista, a tela de tunagem também não o mostra.
8. Sem mudança de valores, a memória não é lida (eram 6,6 GB e 22 s por vez).
9. As contas de diagnóstico só rodam com o registro ligado.
10. O `.ini` só grava o que mudou, e a lista de mods só é lida quando o arquivo muda.

A força da aderência, da aerodinâmica e do torque não mudou.

## 0.12.0 (22/12/2026), independente do Sistema Nitro

- A aderência extra e a Aerodinâmica Ativa funcionam sem o Sistema Nitro: o mod tem o próprio gancho no fim do tick do carro e
  sabe qual é o carro do jogador pelo velocímetro.
- O eixo vertical e o contato com o chão são aprendidos pelo próprio mod.
- Se os ganchos próprios não instalarem, o mod volta a usar o nitro, como na 0.11.x.

## 0.11.5 (22/12/2026), memória do jogo

- A memória do jogo é lida e escrita pelo sistema (`ReadProcessMemory` e `WriteProcessMemory`): um endereço que o jogo já
  liberou não fecha mais o jogo.

## 0.11.4 (21/12/2026)

- Nomes das peças: Torque nível 1 e 2; Pneu Horizon nível 1 a 4. Os multiplicadores ficam na descrição.

## 0.11.3 (21/12/2026)

- Corrige os acentos na aba MODS (`src/texto_menu.h`).

## 0.11.2 (21/12/2026)

- O mod passa a se chamar **Aprimoramento Avançado** na tela. Arquivo, ini e ids das peças continuam os mesmos.
- Textos revisados.

## 0.11.1 (21/12/2026)

- Ícone da peça Aerodinâmica Ativa: carroceria no lugar do aerofólio.

## 0.11.0 (21/12/2026), aerodinâmica na oficina

- A cola na pista saiu da tunagem e virou a peça **Aerodinâmica Ativa** na oficina (Aerodinâmica), por carro: níveis 1, 2 e 3.
- A física da cola não mudou. A aba de tunagem não tem mais linhas do mod.

## 0.10.0 (21/12/2026), torque na oficina

- O torque saiu da tunagem e virou a peça **Torque do motor** na oficina (Motor), por carro: 1,5x ou 2x (o 2x voltou).
- A tela de tunagem calcula velocidade final, aceleração e frenagem com as peças do mod. PI e classe ficam de fábrica.

## 0.9.0 (21/12/2026), aderência na oficina

- Torque: 1x ou 1,5x (2x removido).
- O grip saiu da tunagem e virou a peça **Aderência dos pneus** na oficina (Pneus e rodas), por carro: 1,5x, 2x, 2,5x ou 3x.

## 0.8.0 a 0.8.2 (20/12/2026), ligar e desligar na hora

- 0.8.0: "Ativado" passa para a página MODS, e o mod guarda os valores do carro montado para trocá-los na hora.
- 0.8.1: o jogo usa uma cópia desses valores, então o mod procura a cópia na memória e a troca também.
- 0.8.2: desligar o mod na lista "Mods instalados" vale na hora, sem reiniciar o jogo.

## 0.7.0 (20/12/2026), cola na pista

- Opção nova na aba de tunagem: **Cola na pista (0-3)**, padrão 2, vale na hora. Só mexe na velocidade vertical do
  centro do carro, sempre para baixo: no chão, força extra como downforce (0,5 g por nível, inteira a partir de
  ~200 km/h); sem roda no chão e subindo (lombada, rampa), corta a subida com até 1,5 g por nível (nível 3: 5 m/s em
  0,11 s); sem roda e descendo, a mesma força do chão.
- Log "cola (10 s)" e, desde a 0.6.3, "carro (10 s)" (rodas por rajada, nariz acima da trajetória).

## 0.6.3 (20/12/2026), só diagnóstico

- Mesmo comportamento da 0.6.2. Log novo "carro (10 s)": quantas rajadas tiveram 4, 3, 2 ou 1 roda no chão e quanto o
  nariz subiu acima da trajetória (para investigar a frente levantando em curvas e a perda de controle da direção).

## 0.6.2 (20/12/2026), pneus grudados nos solavancos

- Teste da 0.6.1: sinal das rodas VÁLIDO e sem saltos falsos, mas pior nos solavancos (1 roda = metade do grip, e
  pulinho de mais de ~45 ms cortava o grip) e, depois de rampas, mexer na direção no ar tirava o carro da pista.
- Qualquer roda no chão = grip inteiro.
- Pulinho (sem roda por menos de 0,12 s): grip inteiro, segurando a trajetória de ANTES do pulo (lado horizontal fixo),
  então girar o nariz no ar não puxa o carro para fora. Só depois de 0,12 s sem roda é salto: grip extra 0 no ar,
  pouso com rampa de 0,05 s (até 0,35 s no ar) ou 0,15 s.
- Log "rodas (10 s)": pulinhos, ticks com grip mantido e o maior ângulo entre o nariz e a trajetória no pouso.

## 0.6.1 (20/12/2026), rodas no chão contadas por rajada

- No teste da 0.6.0 o sinal das rodas nunca foi aceito (o mod ficou na detecção antiga, como previsto): as chamadas da
  rotina do pneu chegam em rajadas, ~28 de uma vez a cada ~7 ticks (uma por quadro, ~58/s), e 86% dos ticks não têm
  nenhuma. Agora: rodas = contatos da rajada / ticks desde a anterior; no ar = sem rajada por 2,5x o intervalo normal
  (aprendido, ~18 ticks = ~45 ms a 60 fps). Validação: 3 a 5 contatos por tick, rajada a cada 20 ticks ou menos, nenhum
  buraco maior que 3x o intervalo.
- Log "rodas (10 s)" mostra o intervalo entre rajadas e o maior buraco.

## 0.6.0 (20/12/2026), salto e pouso pelas rodas no chão

- **Desfeita a suavização da 0.5.9** (constante de tempo de 0,05 s): no teste o carro ficou pior (descontrolado em umas
  curvas, sem virar em outras, perdendo aderência nos solavancos). A deriva volta a ser zerada a cada tick, como na 0.5.8.
- **Rodas no chão:** o mod conta quantas vezes a rotina de atrito do pneu (`game+0x1D23DD3`, só leitura de RSI) roda para
  o carro do jogador em cada tick da física. 3 ticks seguidos sem nenhuma roda = no ar (grip extra 0); 1 roda = metade;
  2 ou mais = inteiro. Lombada e crista em velocidade não parecem mais "queda livre".
- **Pouso:** rampa de 0,05 s depois de pulinho (< 0,35 s no ar) e 0,15 s depois de salto de verdade, sem tempo parado em 0.
- O sinal é conferido no primeiro segundo (média de 3 a 5 rodas por tick e menos de 5% de ticks sem roda). Se não passar,
  ou se o código do jogo não for o esperado, fica a detecção antiga (aceleração vertical, 0.5.9).
- Log: linha nova "rodas (10 s)".

## 0.5.9 (20/12/2026), grip estável nas curvas e em alta velocidade

- Corte por "carro leve" só depois de 0,06 s de queda contínua (era 0,03 s). Na 0.5.8 ele disparava com o balanço da
  suspensão no asfalto: o grip extra ficava reduzido em 50% a 65% dos ticks mesmo sem pousos (perda de aderência nas curvas).
- A deriva é tirada aos poucos (constante de tempo 0,05 s) em vez de zerada de uma vez a cada tick. Acaba o tranco em
  alta velocidade (430 km/h) e no pouso; numa curva normal o grip é o mesmo.

## 0.5.8 (20/12/2026), grip: sem empurrar o carro para cima e pouso suave

- **Erro corrigido:** o grip extra tirava a deriva ao longo do eixo lateral da carroceria. Na curva a carroceria inclina e
  esse eixo aponta para baixo do lado de fora, então o mod empurrava o carro para cima a cada tick (em 3x, vários m/s²
  com 5° a 8° de rolagem). O carro ficava leve e dava micro-pulos no asfalto irregular, e o detector de salto via quedas
  falsas e cortava/devolvia o grip. Agora a deriva é tirada só no plano horizontal e a velocidade vertical nunca muda.
- **Pouso:** a volta do grip extra passa a ser proporcional ao tempo no ar. Um pulinho de menos de 0,35 s não zera mais o
  grip, e a rampa dura 0,08 s + o tempo no ar (pulinho de 0,16 s: 0,23 s). Salto de verdade continua como antes (0,1 s em
  0, rampa até 0,7 s).
- Log: "grip reduzido" só conta reduções de verdade (menos de 99%).
- Testes novos: carro inclinado (8°, -8°, 20°) sem nenhuma mudança vertical e micro-pulo de 0,16 s.

## 0.1.0 (19/12/2026), primeira build de teste

- Port do FH2-EnhancedTuning 1.0.0 para o FH3 (build 1.0.125.0) como mod do FH3 Mod Platform (API 14 ou mais; feito
  com a 1.4.2 / API 17).
- **Como funciona:** o mod intercepta a chamada do carregador central do carro feita pela construção em jogo
  (`game+0x189BB4F`) e multiplica os valores de fábrica que acabaram de ser gravados no spec. Isso acontece só no carro
  do jogador; IA, carros emprestados e de exibição ficam de fábrica.
- **Página MODS (pt-BR):**
  - liga/desliga (atalho F7);
  - sliders de Torque, Grip lateral, Grip longitudinal, Freio, Downforce, Massa, Arrasto e Velocidade final;
  - toggles de Anti-capotamento e Estabilidade de direção;
  - Restaurar padrões e Log de diagnóstico.
- **Ajuste por carro** na aba ENGINE do Tuning (torque e grip), salvo em `tunes.ini`.
- **Anti-capotamento (novo):** CG reduzido por carro até o limite de capotamento ficar acima do grip, mais downforce
  proporcional ao grip (`docs/stability.md`).
- **Estabilidade (nova):** grip traseiro ≥ dianteiro, tração traseira crescendo com o torque e sustentação zerada. O
  esterço não é alterado.
- **Segurança:**
  - 20 conferências de bytes antes do hook;
  - os valores de fábrica são conferidos contra as faixas do banco antes de qualquer escrita;
  - nenhuma mudança em arquivo do jogo e nenhum `add_sql`.
- **Ainda não portado:**
  - curva de torque baixa/alta, boost e redline (próxima etapa);
  - HP nas telas de estatística;
  - rebuild instantâneo do carro (os ajustes valem na próxima construção do carro).
