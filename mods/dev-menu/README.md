# Dev Menu para Forza Horizon 3

Mod para o **Forza Horizon 3** (versão de Xbox One 1.0.125.0, no PC pelo **Azimuth**), carregado pelo
**FH3 Mod Platform**. Na tela aparece como **Dev Menu**. O arquivo se chama `DesbloqueioMenus.dll` (o nome do projeto
começou como "Desbloqueio de Menus").

- **Versão:** 1.28.2
- **Licença:** GPL-3.0 (veja `LICENSE`). Os cabeçalhos `include/fh3mod.h` e `include/fh3game.h` são do FH3 Mod Platform,
  sob MIT (`include/LICENSE-FH3ModPlatform-MIT.txt`).
- **Linguagem:** C++20, compilado com llvm-mingw e CMake. Ferramentas de apoio em C++, Perl e PowerShell.
- **Feito com IA:** escrito com o **Claude Code** (Anthropic). O grid de largada da Golias (Asfalto) foi feito com o
  **Codex** (OpenAI).

Nenhum arquivo do jogo é modificado no disco, e o mod não traz nenhum arquivo do jogo. O que precisa de arquivos do
jogo alterados é montado a partir da cópia do jogo de quem instala (veja "Arquivos gerados").

## Instalação

1. Feche o jogo.
2. Instale o **FH3 Mod Platform** (`DINPUT8.dll` ao lado do `azimuth.exe`).
3. Copie `DesbloqueioMenus.dll` para a pasta `fh3-mods`, ao lado do `azimuth.exe`.
4. Abra o jogo e vá em **Início > MODS > Dev Menu**.

Para desinstalar, apague `fh3-mods\DesbloqueioMenus.dll`, `fh3-mods\DesbloqueioMenus.ini` e a pasta `fh3-mods\DevMenu`.

## Opções

| Seção | Opção | Quando vale |
|---|---|---|
| Carros e Concessionária | Liberar a aba Carros do menu de pausa no mundo aberto | na hora |
| | Liberar a aba Concessionária da garagem | na hora |
| Golias | Liberar a Golias sem levar Byron Bay ao nível 5 | ao abrir o jogo |
| | Golias sem Drivatars (também em eventos de jogadores nessa pista) | na próxima corrida |
| | Golias (Asfalto): corrida separada, toda no asfalto, com ícone, exibição, campeonato, grid completo e linha de corrida | ao abrir o jogo |
| Mapa e Minimapa | Mapa no minimapa (desenho do mapa por baixo das estradas) | ao abrir o jogo |
| | Mapa nítido (Austrália com o dobro da resolução) | ao abrir o jogo |
| | Mapa com relevo (luz e sombra nos morros) | ao abrir o jogo |
| | Minimapa mais inclinado | ao abrir o jogo |
| | Minimapa inteiro (círculo completo, ANNA no canto inferior direito) | ao abrir o jogo |
| Clima e Horário | Controle geral, condição do clima (inclusive chuva fraca e forte, tempestade extrema e neblina), travar, transição | na hora |
| | Horário: período, hora e minuto, congelar o relógio, ciclo de dia e noite e a velocidade dele | na hora |
| | Ajustes finos: chuva, vento, rajadas, nuvens, luz do sol, neblina, água na pista, gotas na câmera | na hora |
| | Restaurar o padrão | na hora |
| Outras | Tráfego: carros de tráfego e Drivatars nas estradas | na hora |
| | Modo fantasma nas áreas de drift e de velocidade | na hora |
| | Árvores quebráveis: todas quebram na batida, caem em três partes e custam 3% da velocidade | na hora |
| | Registro de diagnóstico no `platform.log` | na hora |

Padrão: tudo ligado, menos o controle de clima e horário e o tráfego. As opções ficam em `fh3-mods\DesbloqueioMenus.ini`.

Também sem opção na tela:
- as seções da página MODS abrem e fecham;
- os acentos dos títulos das páginas de outros mods aparecem certos.

## Arquivos gerados a partir do jogo

As opções da Golias, do mapa e do minimapa trocam arquivos do jogo (pela troca de arquivos do Mod Platform, só na
memória). A versão alterada de cada arquivo é feita a partir da cópia do jogo de quem instalou, lida da pasta
`Mount\media` do próprio jogo. Cada arquivo lido tem o CRC conferido.

| O que | Feito de | Onde fica | Tempo |
|---|---|---|---|
| Vagas de evento de Byron Bay (Golias e Golias Asfalto) | `EntityModel` | memória | a cada abertura, junto com os outros: ~0,3 s no total |
| Rota e navegação da Golias (Asfalto) | `openworld/australia/aitracks` | memória | |
| Grid de largada (Grid2501) | `PVSSamplePoints.bin` e as rotas; SHA-256 conferido na entrada e na saída | memória | |
| Perfis do minimapa e HUD da ANNA | `UI` | memória | |
| Máscaras e brilho do minimapa inteiro | `Anthem.zip` | `fh3-mods\DevMenu\MinimapaInteiro` | segundos |
| Mapa nítido (64 tiles + versões menores) | `Map_Australia.zip` e o modelo de `Map_Mountain.zip` | `fh3-mods\DevMenu\MapaNitido` | minutos |
| Mapa com relevo (68 tiles + versões menores) | mapa nítido + pontos de altura das rotas e do PVS | `fh3-mods\DevMenu\MapaRelevo` | minutos |

As imagens são feitas uma vez só:
- em segundo plano, com prioridade baixa, em 1 a 4 threads (um quarto dos núcleos);
- só quando a opção está ligada e o arquivo falta ou está incompleto;
- cada arquivo é gravado num temporário e depois renomeado;
- um conjunto de mapa só é usado completo, a partir da próxima abertura do jogo;
- ao fechar o jogo, a geração para em menos de um segundo e continua na próxima abertura.

O `platform.log` mostra, por exemplo:

```
gerador: dados montados ...
mapa nítido: gerando 64 tiles a partir do jogo (leva alguns minutos, em segundo plano)
gerador: imagens ... já prontas
```

O código da geração está em `src/gerador/`:

| Arquivo | O que faz |
|---|---|
| `zip_jogo.h` | lê os zips do jogo (deflate) e confere o CRC-32 |
| `dados.h` | vagas, rotas, grid, perfis e HUD |
| `bc7.h` | decodifica e codifica BC7 e amplia os tiles |
| `mipmaps.h` | versões menores dos tiles |
| `relevo.h` | luz e sombra a partir das alturas |
| `minimapa_imagens.h` | máscaras e brilho do minimapa |
| `gerador.h` | junta tudo e roda em segundo plano |

## Compilar

```
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_C_COMPILER=x86_64-w64-mingw32-clang -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++
cmake --build build
```

Testes (rodam fora do jogo):

| Teste | Com o quê | O que confere |
|---|---|---|
| `tests/areas_teste.cpp`, `tests/clima_teste.cpp`, `tests/fx_teste.cpp` | nada além do código | áreas de drift e velocidade, clima e efeitos |
| `tests/arvores_teste.cpp`, `tests/partes_teste.cpp` | amostras do mapa e modelos tirados de uma cópia do jogo (não incluídos) | a física, o som e o desenho das árvores quebráveis |
| `tests/gerador_teste.cpp dados <pasta media>` | uma cópia do jogo | os dados montados na memória |
| `tests/gerador_teste.cpp imagens <pasta media> <saída> <referência>` | uma cópia do jogo | as imagens geradas, comparadas com uma referência |
| `tools/test_grid.cpp` | uma cópia do jogo | a entrega dos arquivos pelo mod e o grid de largada |

As ferramentas de `tools/` são as versões de linha de comando do mesmo código. Os scripts Perl antigos (`*.pl`, marcados
"SUBSTITUÍDO") ficam só como referência de como cada arquivo foi estudado.

## Como funciona (resumo)

- Todos os endereços do jogo (`game+0x...`) são da versão 1.0.125.0. Antes de cada gancho, o mod confere os bytes do jogo
  e, se não baterem, não instala aquela parte e diz por quê no `platform.log`.
- Menus: troca as chamadas que desativam as abas Carros e Concessionária.
- Golias e Golias (Asfalto): vagas de evento novas em Byron Bay, rota 2501 montada a partir das rotas 2500, 4004 e 4005,
  e linhas novas no banco de dados do jogo (`add_sql` do platform).
- Clima, horário e tráfego: escrevem, enquanto o jogo roda, nas estruturas de clima e de densidade de tráfego do jogo.
- Modo fantasma: liga o estado fantasma do carro do jogador dentro das áreas de drift e de velocidade.
