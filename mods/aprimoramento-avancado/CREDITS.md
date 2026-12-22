# Créditos

## Projeto original

- **Enhanced Tuning** para Forza Horizon 2, de **Pantsedit**:
  [github.com/Pantsedit/FH2-EnhancedTuning](https://github.com/Pantsedit/FH2-EnhancedTuning) (GPL-3.0).
- Este port para o Forza Horizon 3 é um **trabalho derivado** e segue sob a **GPL-3.0**. Dele vêm:
  - a ideia e os sliders;
  - a regra "multiplicador sobre o valor de fábrica, x1,00 = de fábrica, nada acumula";
  - a conferência de bytes antes de qualquer mudança, com fallback para o carro de fábrica;
  - o piso para downforce negativo e o grip traseiro levemente acima do dianteiro (do estudo "MW Handling",
    `docs/mw_handling.md` do original).

## Base

- **FH3 Mod Platform**, de **Levilente** (fork do FH2 Mod Platform de **Trinculo54**):
  [github.com/Levilente/FH3_ModPlatform](https://github.com/Levilente/FH3_ModPlatform) (MIT).
  - Usados aqui: carregador de mods, API (`include/fh3mod.h`, `include/fh3game.h`), hooks via MinHook, página MODS,
    hotkeys, linhas de Tuning e a decisão de qual carro é do jogador.
  - As notas do jogo (`docs/fh3-game-notes.md`) indicaram o carregador central do carro (`game+0x19E6A80`) e o spec em
    `Car+0x140`.
- **MinHook**, de Tsuda Kageyu (BSD 2-Clause), embutido no platform.
- **Universal Wheel Spacers** (FH3), de **Levilente**: mostrou que o spec deve ser mudado durante a construção do carro.
- **Extra Options**, de **Arthur (RokkuDayo)**: base do original no FH2.
- **NitroSystem II** ([qiangqiang101/NitroSystem-II-FH3](https://github.com/qiangqiang101/NitroSystem-II-FH3)): compatível; não faz parte deste repositório.
- **Azimuth**, de **Almost There Games**: roda o Forza Horizon 3 no Windows. Nada do Azimuth está incluído.
- **llvm-mingw** (Martin Storsjö) e **CMake**: compilação.
- **Claude Code** (Anthropic): o port foi escrito com essa IA.

## Forza Horizon 3

**Forza Horizon 3** é desenvolvido pela **Playground Games** com a **Turn 10 Studios** e publicado pela **Microsoft**
(Xbox Game Studios). Forza, Forza Horizon e Xbox são marcas da Microsoft Corporation.

**Este projeto não é afiliado nem endossado pela Playground Games, Turn 10 Studios, Microsoft, Electronic Arts,
Almost There Games ou pelos autores do Extra Options e do FH3 Mod Platform.** Ele **não contém arquivos do jogo**.
Endereços (RVAs), offsets e nomes de colunas do banco aparecem no código e na documentação só para identificar o que o
mod altera. As cópias do executável e do banco usadas na análise (`research/`) **não** devem ser distribuídas.
