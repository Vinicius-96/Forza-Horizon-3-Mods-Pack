# Sistema Nitro: versão modificada do NitroSystem II

Esta pasta é o **NitroSystem II para Forza Horizon 3**, versão **1.1.0-rc2**, com mudanças. No jogo ele aparece como
**Sistema Nitro**. O arquivo continua se chamando `NitroSystemII.dll`.

- **Projeto original:** [github.com/qiangqiang101/NitroSystem-II-FH3](https://github.com/qiangqiang101/NitroSystem-II-FH3).
- **Licença:** MIT (`LICENSE`), mantida com os direitos autorais originais. As mudanças desta versão também são MIT.
- **Mudanças feitas com** o **Claude Code** (Anthropic).
- O resto desta pasta (README.md, CHANGELOG.md, CREDITS.md, docs/) está em inglês, como no original. O CHANGELOG.md é o
  do projeto original e não inclui as mudanças abaixo.

## Créditos

Todo o mérito do mod é dos autores originais:

| Autor | O que fez | Licença |
|---|---|---|
| **[qiangqiang101](https://github.com/qiangqiang101)** | [NitroSystem](https://github.com/qiangqiang101/NitroSystem), o mod de nitro original do Forza Horizon 2: física do impulso, tanque, chamas, medidor, sons e página de opções | MIT |
| **Bartholomew Ho** | Titular dos direitos autorais no `LICENSE` do NitroSystem original | MIT |
| **Levilente** | NitroSystem II e a versão para o Forza Horizon 3: Kit de Nitro na oficina com três estágios, medidores no velocímetro, efeitos de câmera, ícones e documentação. Também o [FH3 Mod Platform](https://github.com/Levilente/FH3_ModPlatform) | MIT |
| **[Trinculo54](https://github.com/Trinculo54)** | [FH2 Mod Platform](https://github.com/Trinculo54/fh2-mod-platform), a base do carregador e da API (`include/fh3mod.h`) | MIT (`LICENSE-fh2mod-MIT.txt`) |

Os detalhes estão em `CREDITS.md`, do projeto original.

## Mudanças desta versão

### Idioma e textos
- Tudo em português: página MODS, descrições das opções e textos do Kit de Nitro na oficina ("Kit de Nitro de Série",
  "de Rua", "Esportivo", "de Corrida"). Os scripts da tradução estão em `ptbr/`.
- Os textos agora são lidos como UTF-8 de verdade. O original convertia byte a byte, e os acentos saíam errados.
- Nome na tela: **Sistema Nitro**. O método de impulso do FH2 se chama **Nitro FH2**.
- Letras acentuadas nos títulos da página MODS (`src/texto_menu.h`).

### Funcionamento
- **Ligar e desligar com um toque:** um toque no botão do nitro liga, outro desliga. O nitro também desliga quando o
  tanque esvazia e quando você sai da direção (menu, garagem, carregamento).
- **Tempo para encher o tanque:** nova opção (`RechargeTime` no ini, 5 s por padrão). O tanque vazio enche por completo
  nesse tempo, qualquer que seja o tamanho dele.
- **Sem nitro com o carro no ar:** no ar, o nitro não aumenta a força do motor. As rodas soltas só ganhariam giro, e o
  carro dava um tranco ao pousar. Usa a detecção de "carro no ar" do Aprimoramento Avançado, que também está neste
  repositório. Sem ele, o comportamento é o do original.
- **"Ocultar o medidor sem o kit" vale na hora**, sem reiniciar o jogo.
- O Aprimoramento Avançado recebe o carro do jogador a cada passo da física (`FnFNitro_SetPlayerTickCallback`).

### Visual
- **Tanque no formato do Forza Horizon 2** no velocímetro analógico: um arco em 4 segmentos, em ciano, que escurece em
  baixo e clareia na ponta enquanto o nitro queima. Gerado por `scripts/gen_tanque_fh2.pl`.
- Correção do **resto de cor** que aparecia no fim de cada segmento vazio do tanque.
- **Vinheta do nitro em ciano** (#00FEEB, a mesma cor da marcha do velocímetro do FH3), no lugar do azul.
- **Linhas de velocidade em ciano** (`scripts/gen_speedlines.py`).

### Estabilidade
- Ao trocar de carro, o torque do carro antigo só é devolvido se a memória dele ainda existir e ainda tiver o valor
  que o mod colocou.
- Ao fechar o jogo ou recarregar o mod (`fh3mod_shutdown`), o mod para as próprias threads, devolve o torque do carro
  com nitro aceso e desfaz as duas trocas que fez na física do carro.
- Antes de instalar qualquer coisa, o mod confere o código do jogo em cada função que intercepta (versão 1.0.125.0).
  Se algo estiver diferente, nada é instalado e o motivo vai para o log. Uma função já interceptada por outro mod é
  aceita (o carregador encadeia).

## Arquivos do jogo dentro do mod

Como no projeto original, a DLL leva versões **modificadas** de arquivos do Forza Horizon:

- `hud/`: o velocímetro (`HUDSpeedometerControl.xaml`) e texturas do painel, com o medidor de nitro;
- `particles/Backfire.xml`: o efeito de estouro no escapamento;
- `sounds/*.wav`: os sons do nitro, com origem documentada no projeto original.

Esses arquivos pertencem à **Microsoft / Playground Games** e aos seus licenciadores. Estão aqui só para o mod
funcionar com o jogo e **não** fazem parte da licença MIT. Se você é dono desses direitos e quer que algum seja
removido, abra uma issue.

## Compilar

Veja "Building" no `README.md` (Zig, com `BUILD_WINDOWS.cmd`). Os arquivos do painel, o efeito, os sons e os ícones são
compilados para dentro da DLL a partir de `src/hud_data.h` e `src/icon_data.h`.
