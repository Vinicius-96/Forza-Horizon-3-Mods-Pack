# Correções desta versão (FH3 Mod Platform 1.5.2 corrigido)

Esta pasta é o **FH3 Mod Platform 1.5.0** com oito correções, numerada como **1.5.2**.

- **FH3 Mod Platform:** de **Levilente**, [github.com/Levilente/FH3_ModPlatform](https://github.com/Levilente/FH3_ModPlatform).
- **Base:** é um fork do **FH2 Mod Platform**, de **Trinculo54**,
  [github.com/Trinculo54/fh2-mod-platform](https://github.com/Trinculo54/fh2-mod-platform).
- **Licença:** MIT (`LICENSE`, mantida como no original). MinHook (BSD 2-Clause) e SQLite (domínio público) estão em
  `third_party/`.
- **As correções** foram feitas com o **Claude Code** (Anthropic), também sob MIT.
- **Linguagem:** C++ e C, compilado com CMake e llvm-mingw.
- O resto deste repositório (README.md, CHANGELOG.md, docs/) está em inglês, como no original.

## Instalação

Copie `DINPUT8.dll` para a pasta do jogo, ao lado do `azimuth.exe`, com o jogo fechado. A DLL pronta está em
`pronto-para-usar/` na raiz deste repositório.

## Correções

### 1. Erros a cada troca de tela (`src/settings.cpp`, `switch_view`)

Um bloco de diagnóstico ("notify test") falhava a cada troca de tela e enchia o `platform.log` de linhas
"notify_changed faulted" (centenas numa sessão). O bloco e o aviso extra na página saíram. A página MODS funciona igual.

### 2. Peças de mods presas a um carro vendido (`src/upgrades.cpp`)

Quando um carro saía da garagem (vendido ou removido), as peças de mods dele continuavam no `platform-upgrades.ini`. Se
o jogo reutilizasse o número da vaga, outro carro podia herdá-las. Agora `upgrades_forget_garage` apaga as peças do
carro que saiu.

No log: `upgrades: garage car N left the garage; its custom upgrades were cleared (k)`.

### 3. Título da janela de venda (`src/sellcar.cpp`)

A janela de venda trocava o título de uma janela do jogo ("Selecione uma ação") e, se fosse fechada com B, esse título
ficava preso em outras janelas. Agora a janela nasce com um título próprio, e o título do jogo volta logo depois.

### 4. Créditos pagos antes de o carro sair (`src/sellcar.cpp`)

Os créditos da venda entravam antes de conferir se o carro tinha mesmo saído da garagem. Agora:
- um gancho na remoção do jogo identifica o carro;
- os créditos só entram depois que o carro some da garagem do perfil;
- a conferência acontece na hora e a cada 250 ms, por até 30 s;
- se o carro não sair nesse tempo, nada é pago.

No log: `[Sell Car] sell: garage car N removed and paid`.

### 5. Valores mudados pelo próprio mod não apareciam na tela (`src/settings.cpp`, `settings_set` / `settings_set_slider`)

Quando um mod mudava o valor de uma linha de dentro do retorno de outra linha (por exemplo, o "restaurar padrão" do
clima do Dev Menu, ou um período do dia que muda a hora), o valor era guardado, mas a tela continuava mostrando o antigo
até a página ser aberta de novo. O próximo toque nessa linha partia do valor antigo e o gravava de volta. Agora as linhas
mudadas durante o retorno são avisadas à tela logo depois dele, e o valor novo aparece na hora.

### 6. Arquivos de um mod que não abriu continuavam no jogo (`src/platform.cpp`, `src/files.cpp`, `src/absent_mods.hpp`)

Quando um mod não era carregado (desligado, apagado ou recusado pelo Windows), os arquivos que ele tinha posto na
`mediaoverride` ainda eram lidos pelo jogo e só eram apagados uns 15 s depois, no meio do carregamento. Agora saem antes
de o jogo ler qualquer coisa.

### 7. O jogador não era avisado (`src/platform.cpp`, `src/load_errors.hpp`)

Se um mod não abre, uma janela diz qual e por quê (por exemplo, recusado pelo Controle Inteligente de Aplicativos), e o
`platform.log` explica o erro. Para desligar o aviso: `[notice] LoadFailures=0` em `fh3-mods\platform.ini`.

### 8. Falha momentânea ao gravar arquivos (`src/files.cpp`)

Um arquivo em uso por um instante (antivírus, indexador) fazia a gravação falhar com erro 5. Agora há novas tentativas por
um tempo curto e, se não der, o erro verdadeiro vai para o registro.

## O que não mudou

A página MODS, a API para os mods (as mesmas 37 exportações, ainda API 18) e os arquivos de configuração são os mesmos da 1.5.0. Mods
feitos para a 1.5.0 funcionam sem mudança.
