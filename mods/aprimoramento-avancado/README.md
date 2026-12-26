# Aprimoramento Avançado para Forza Horizon 3

Port do [FH2-EnhancedTuning](https://github.com/Pantsedit/FH2-EnhancedTuning) (de **Pantsedit**) para o
**Forza Horizon 3** (versão de Xbox One 1.0.125.0, no PC pelo **Azimuth**), como mod do
[FH3 Mod Platform](https://github.com/Levilente/FH3_ModPlatform). Na tela aparece como **Aprimoramento Avançado**.
O arquivo continua `EnhancedTuning.dll`.

- **Versão:** 0.12.2
- **Licença:** GPL-3.0, como o original (trabalho derivado). Os cabeçalhos `include/fh3mod.h` e `include/fh3game.h` são do
  FH3 Mod Platform, sob MIT (`include/LICENSE-FH3ModPlatform-MIT.txt`).
- **Linguagem:** C++20, compilado com llvm-mingw e CMake. Scripts de pesquisa em Perl (`tools/`).
- **Feito com IA:** o port foi escrito com o **Claude Code** (Anthropic).

Tudo acontece na memória: nenhum arquivo do jogo é alterado, e PI, classe e estatísticas gravadas no save ficam de
fábrica.

## O que faz

Três peças novas na **Oficina de Aprimoramentos**. Cada peça vale **só para o carro em que foi instalada**, e cada nível
custa 10.000 CR.

| Peça | Categoria | Níveis |
|---|---|---|
| **Torque do motor** | Motor | de fábrica; nível 1 = 1,5x; nível 2 = 2x o torque, com qualquer motor |
| **Aderência dos pneus** | Pneus e aros | de fábrica; Pneu Horizon nível 1 = 1,5x; nível 2 = 2x; nível 3 = 2,5x nas curvas e 2x na tração e na frenagem; nível 4 = 3x nas curvas e 2x na tração e na frenagem. Vale com qualquer composto |
| **Aerodinâmica Ativa** | Aerodinâmica e aparência | de fábrica; de Rua = 0,5 g; Esportiva = 1,0 g; de Corrida = 1,5 g de força extra para baixo no chão (inteira a partir de ~200 km/h). No ar, subindo, segura a subida com até 1,5 g, 3,0 g e 4,5 g; descendo, vale a força do chão. Não muda o visual |

- Só o carro do jogador muda. A IA (mesmo do mesmo modelo) e os carros emprestados ou de exibição ficam de fábrica.
- Os valores nunca se acumulam: o jogo relê o carro a cada montagem, e o mod multiplica por cima do valor de fábrica.
- A tela de tunagem mostra a velocidade final, a aceleração e a frenagem já com as peças. Na lista de peças da oficina, os
  números são os da peça em destaque: pare 1 segundo no Torque nível 1 ou 2 para ver a velocidade final com ele. PI, classe
  e as barras de desempenho continuam de fábrica. Se o carro já chega ao limite de giro na última marcha, mais torque não
  aumenta a velocidade final: alongue a relação final na tunagem.
- **Funciona sozinho.** Desde a 0.12.0 não precisa do Sistema Nitro; com ele instalado, os dois convivem.

## Como usar

1. Na **Oficina de Aprimoramentos**, compre a peça para o carro.
2. A peça passa a valer quando o carro é montado: troque de carro, entre na garagem ou comece um evento.
3. Em **Início > MODS > Aprimoramento Avançado**:
   - **Ativado:** liga e desliga o mod na hora, com o carro na pista;
   - **Registro de diagnóstico:** escreve no `platform.log` os valores aplicados;
   - atalho para ligar e desligar (padrão **F7**; dá para trocar a tecla ou usar um botão do controle).

## Instalação

1. Feche o jogo.
2. Instale o **FH3 Mod Platform** (`DINPUT8.dll` ao lado do `azimuth.exe`).
3. Copie `EnhancedTuning.dll` para a pasta `fh3-mods`, ao lado do `azimuth.exe`.
4. Abra o jogo. No `fh3-mods\platform.log` deve aparecer `Aprimoramento Avançado 0.12.2: torque, aderência e aerodinâmica
   pela oficina, ATIVADO`.

**Desinstalação:** feche o jogo e apague `fh3-mods\EnhancedTuning.dll` e `fh3-mods\EnhancedTuning.ini`. As peças
compradas deixam de ter efeito, e o carro volta a ser de fábrica. **Faça backup do save antes de usar qualquer mod.**

## Compatibilidade

| Mod | Situação |
|---|---|
| **Sistema Nitro (NitroSystem II)** | Compatível. O nitro multiplica o torque por cima do torque deste mod. |
| **Universal Wheel Spacers** | Compatível. |
| **Extra Options** | Compatível. O mod espera o Extra Options terminar os patches dele. |

## Compilar

Precisa de llvm-mingw e CMake.

```
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_C_COMPILER=x86_64-w64-mingw32-clang -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++
cmake --build build
build\test_calc.exe
```

## Documentação

- `docs/port-map.md`: como cada recurso do FH2 foi achado no FH3 (endereços e método). A pasta `research/` citada lá tinha
  cópias do executável e do banco do jogo, usadas na análise, e **não** faz parte deste repositório.
- `docs/stability.md`: por que o carro não capota com a aderência extra.
- `CHANGELOG.md`: histórico das versões.

## Atualização futura

Está prevista uma atualização para a **Aderência dos pneus** e a **Aerodinâmica Ativa**. Ainda não há data.

## Créditos e licença

**GPL-3.0**, trabalho derivado do FH2-EnhancedTuning, de **Pantsedit**. Base: **FH3 Mod Platform**, de **Levilente**
(fork do FH2 Mod Platform de **Trinculo54**). Veja `CREDITS.md`.

Projeto de fãs, sem afiliação com a Playground Games, Turn 10, Microsoft ou Almost There Games. Não contém arquivos do
jogo.
