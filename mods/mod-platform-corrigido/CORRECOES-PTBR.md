# Correções desta versão (FH3 Mod Platform 1.5.0 corrigido)

Esta pasta é o **FH3 Mod Platform 1.5.0** com quatro correções.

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

## O que não mudou

A página MODS, a API para os mods (as mesmas 37 exportações) e os arquivos de configuração são os mesmos da 1.5.0. Mods
feitos para a 1.5.0 funcionam sem mudança.
