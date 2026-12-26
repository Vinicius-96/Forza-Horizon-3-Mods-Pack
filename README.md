<div align="center">

# Forza Horizon 3 - Mods Pack

**Mods em português para o Forza Horizon 3 no PC (Azimuth)**

![Jogo](https://img.shields.io/badge/Forza%20Horizon%203-1.0.125.0-0a7bd8)
![Plataforma](https://img.shields.io/badge/PC-Azimuth-555555)
![Idioma](https://img.shields.io/badge/idioma-pt--BR-009c3b)
![Linguagem](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Feito com IA](https://img.shields.io/badge/feito%20com-Claude%20Code%20%2B%20Codex-8A2BE2)

[**Baixar o pacote pronto**](../../releases/latest) · [Instalação](#instalação-rápida) · [Mods](#mods-incluídos) · [Uso de IA](#uso-de-inteligência-artificial-no-desenvolvimento) · [Créditos](#créditos)

</div>

---

## Visão geral

| Mod | Arquivo | Versão | O que faz | Licença |
|---|---|---|---|---|
| [**Dev Menu**](#1-dev-menu) | `DesbloqueioMenus.dll` | 1.28.2 | libera menus e a Golias, Golias no asfalto, mapa e minimapa melhores, clima, horário, tráfego e árvores quebráveis | GPL-3.0 |
| [**Aprimoramento Avançado**](#2-aprimoramento-avançado-enhanced-tuning) | `EnhancedTuning.dll` | 0.12.2 | peças novas na oficina: torque, aderência dos pneus e aerodinâmica ativa | GPL-3.0 |
| [**FH3 Mod Platform corrigido**](#3-fh3-mod-platform--versão-corrigida) | `DINPUT8.dll` | 1.5.2 | o carregador de mods, com oito correções | MIT |
| [**Sistema Nitro**](#4-sistema-nitro-nitrosystem-ii-modificado) | `NitroSystemII.dll` | 1.1.0-rc3 | nitro comprado na oficina, com tanque, chamas e medidor no velocímetro (versão modificada do NitroSystem II) | MIT |

## Requisitos

- Forza Horizon 3, versão de Xbox One **1.0.125.0**, rodando no PC pelo **Azimuth**.
- O **FH3 Mod Platform** (`DINPUT8.dll`) é obrigatório para os outros mods. A versão corrigida está neste repositório.
- A pasta `fh3-mods` fica ao lado do `azimuth.exe`. Crie a pasta se ela não existir.
- Instale sempre com o jogo fechado.

## Instalação rápida

1. Baixe o **FH3-Mods-Pack.zip** em [Releases](../../releases/latest) (ou use a pasta [`pronto-para-usar`](pronto-para-usar)).
2. Feche o jogo.
3. Copie o conteúdo do zip para a pasta do jogo, onde fica o `azimuth.exe`:

```
Pasta do jogo/
├── azimuth.exe
├── DINPUT8.dll                ← FH3 Mod Platform (obrigatório)
└── fh3-mods/
    ├── DesbloqueioMenus.dll   ← Dev Menu
    ├── EnhancedTuning.dll     ← Aprimoramento Avançado
    └── NitroSystemII.dll      ← Sistema Nitro
```

4. Abra o jogo e vá em **Início > MODS**.

Os mods não dependem um do outro: instale só os que quiser, sempre com o `DINPUT8.dll`.

> [!WARNING]
> **Erro "Imagem Incorreta" (status 0xc0e90002) ao abrir o jogo, ou um mod que não aparece?**
>
> O **Controle Inteligente de Aplicativos** (Smart App Control) do Windows 11 pode recusar uma DLL sem assinatura digital
> que ele ainda não conhece. O arquivo não está corrompido. **Não desligue a proteção.** O que fazer:
>
> 1. Confira se o arquivo é o deste repositório: os SHA-256 estão em [`SHA256SUMS.txt`](pronto-para-usar/SHA256SUMS.txt).
> 2. Espere e tente de novo mais tarde com o **mesmo** arquivo. A resposta vem da nuvem da Microsoft e pode mudar em
>    minutos; não há prazo garantido.
> 3. Se o jogo abre mas um mod falta, a plataforma avisa qual foi e por quê. Os outros mods continuam funcionando.
> 4. Se o `DINPUT8.dll` for recusado, o jogo não abre. Volte para a versão anterior dele, que o Windows já aceitava, ou
>    tire o arquivo da pasta para jogar sem mods.
>
> A solução definitiva é a assinatura digital por uma autoridade confiável, que este projeto ainda não tem.

---

## Mods incluídos

### 1. Dev Menu



**Vídeo: Dev Menu**

https://github.com/user-attachments/assets/a0d8cf03-afb5-4af7-986e-f4652263895d



**Vídeo: Golias (Asfalto) no mapa**

https://github.com/user-attachments/assets/99968f12-d6fc-49c8-ba2b-82701da3cacb



**Vídeo: Modo fantasma na área de velocidade**

https://github.com/user-attachments/assets/13702399-814d-4b6e-b08b-ec57536c8cfc



**Vídeo: Modo fantasma na área de drift**

https://github.com/user-attachments/assets/1e9e748f-4695-4a48-869f-c8e8c01aedda



**Vídeo: Árvores quebráveis**

https://github.com/user-attachments/assets/c7b22c45-3b46-43fb-89cf-662b812b4c4a











- **Arquivo:** `DesbloqueioMenus.dll`
- **Versão:** 1.28.2
- **Linguagem:** C++20, com ferramentas de apoio em Perl e PowerShell.
- **Licença:** GPL-3.0.
- **Desenvolvimento:** Claude Code e OpenAI Codex.

**Funcionalidades:**

- Desbloqueio da aba Carros e da Concessionária.
- Desbloqueio da corrida Golias.
- Opção para correr a Golias sem Drivatars.
- Nova versão da Golias 100% no asfalto, com ícone próprio no mapa, traçado atualizado e grid de largada.
- Mapa desenhado no minimapa.
- Minimapa inteiro (círculo completo).
- Mapa com maior nitidez.
- Mapa com relevo.
- Minimapa com maior inclinação.
- Sistema de controle de clima e horário.
- Opção para ativar e desativar o tráfego.
- Modo fantasma nas áreas de drift e de velocidade.
- Árvores quebráveis: todas quebram na batida, caem em três partes e custam só 3% da velocidade.

**Como utilizar:**

Acesse Início > MODS > Dev Menu.

As alterações de clima, tráfego e modo fantasma são aplicadas em tempo real. As alterações relacionadas à Golias, ao mapa
e ao minimapa exigem a reinicialização do jogo.

**Instalação:**

Coloque o arquivo `DesbloqueioMenus.dll` na pasta `fh3-mods`.

Na primeira execução, as imagens do mapa são geradas automaticamente em segundo plano, utilizando os arquivos do próprio
jogo. Elas passam a valer na próxima vez que o jogo for aberto.

📄 Detalhes técnicos: [`mods/dev-menu/README.md`](mods/dev-menu/README.md)

---

### 2. Aprimoramento Avançado (Enhanced Tuning)



**Vídeo: Aprimoramento Avançado**

https://github.com/user-attachments/assets/374b9fac-4023-4177-9766-21a0195bdb26



**Vídeo: Aerodinâmica ativa**

https://github.com/user-attachments/assets/488f2264-472d-46a4-9736-50bc7015460b



**Vídeo: Aderência dos pneus**

https://github.com/user-attachments/assets/6c19ab58-0a84-414d-bd71-630b42601353



- **Arquivo:** `EnhancedTuning.dll`
- **Versão:** 0.12.2
- **Linguagem:** C++20, com scripts em Perl.
- **Licença:** GPL-3.0.
- **Desenvolvimento:** Claude Code, com base no
  [Enhanced Tuning](https://github.com/Pantsedit/FH2-EnhancedTuning) de **Pantsedit**, a quem são atribuídos os devidos
  créditos.

**Funcionalidades:**

Adiciona três novas peças à Oficina de Aprimoramentos:

- **Torque do motor:** multiplicadores de 1,5x e 2x.
- **Aderência dos pneus:** multiplicadores de 1,5x a 3x.
- **Aerodinâmica ativa:** três níveis que empurram o carro contra a pista, sem mudar o visual:

  | Nível | No chão (força extra para baixo) | No ar, subindo (lombada ou rampa) |
  |---|---|---|
  | 1 — Aero Ativa de Rua | 0,5 g | segura a subida com até 1,5 g |
  | 2 — Aero Ativa Esportiva | 1,0 g | segura a subida com até 3,0 g |
  | 3 — Aero Ativa de Corrida | 1,5 g | segura a subida com até 4,5 g |

  No chão, a força cresce com a velocidade e chega ao valor da tabela a partir de cerca de 200 km/h. Com o carro no ar e
  descendo, vale a mesma força do chão, para ele voltar mais rápido à pista. A força nunca empurra o carro para cima.

Os aprimoramentos são aplicados individualmente ao veículo em que as peças forem instaladas.

**Novidades da 0.12.2:**

- Ligar ou desligar o mod muda o torque do motor na hora, junto com a aderência e a aerodinâmica.
- Na Oficina, a velocidade final é a da peça em destaque: pare 1 segundo no torque de 1,5x ou 2x para ver o valor.
- Correções de estabilidade e menos uso de memória e de processador. A lista completa está no
  [`CHANGELOG.md`](mods/aprimoramento-avancado/CHANGELOG.md).

> [!NOTE]
> **Atualização futura:** está prevista uma atualização para a **Aderência dos pneus** e a **Aerodinâmica ativa**. Ainda
> não há data.

**Como utilizar:**

Compre e instale as peças na Oficina de Aprimoramentos. O mod pode ser ativado ou desativado pelo menu MODS ou pela
tecla F7, com efeito imediato.

**Instalação:**

Coloque o arquivo `EnhancedTuning.dll` na pasta `fh3-mods`.

📄 Detalhes técnicos: [`mods/aprimoramento-avancado/README.md`](mods/aprimoramento-avancado/README.md)

---

### 3. FH3 Mod Platform — Versão corrigida

- **Arquivo:** `DINPUT8.dll`
- **Versão:** 1.5.2 (baseada na 1.5.0)
- **Linguagem:** C++ e C.
- **Licença:** MIT.
- **Autor original:** [Levilente](https://github.com/Levilente/FH3_ModPlatform), baseado no
  [FH2 Mod Platform](https://github.com/Trinculo54/fh2-mod-platform) de Trinculo54.

**Funcionalidades:**

- Carregamento de mods personalizados.
- Integração dos mods à interface do jogo.
- Adição da página MODS ao menu principal.

**Correções implementadas nesta versão:**

- Correção dos erros registrados no log durante as transições de tela.
- Correção dos valores que um mod muda pelo próprio menu (como o "restaurar padrão" do clima), que só apareciam na tela ao abrir a página de novo.
- Correção das peças de mods que permaneciam vinculadas a veículos vendidos.
- Correção do título da janela de venda que permanecia indevidamente em outras janelas.
- Correção do pagamento de créditos antes da conclusão da venda do veículo.
- Correção dos arquivos de um mod que não abriu: eles continuavam no jogo e só eram apagados durante o carregamento.
- Aviso ao abrir o jogo quando um mod não pôde ser carregado, com o nome e o motivo.
- Novas tentativas ao gravar um arquivo que está em uso por um instante.

**Instalação:**

Coloque o arquivo `DINPUT8.dll` no diretório principal do jogo, ao lado do `azimuth.exe`.

📄 Detalhes das correções: [`mods/mod-platform-corrigido/CORRECOES-PTBR.md`](mods/mod-platform-corrigido/CORRECOES-PTBR.md)

---

### 4. Sistema Nitro (NitroSystem II modificado)

- **Arquivo:** `NitroSystemII.dll`
- **Versão:** 1.1.0-rc3 (baseada na 1.1.0-rc2 do original)
- **Linguagem:** C++, compilado com Zig.
- **Licença:** MIT.
- **Projeto original:** [NitroSystem II para FH3](https://github.com/qiangqiang101/NitroSystem-II-FH3), de **Levilente**,
  baseado no [NitroSystem](https://github.com/qiangqiang101/NitroSystem) de **qiangqiang101** (direitos autorais de
  **Bartholomew Ho**). Todo o mérito do mod é deles.

**Funcionalidades (do original):**

- Kit de Nitro comprado na Oficina de Aprimoramentos, carro por carro, em três estágios.
- Impulso, tanque, chamas no escapamento, medidor de nitro no velocímetro, sons, tremor da câmera, campo de visão maior,
  vinheta e linhas de velocidade.
- Opções em Início > MODS > Sistema Nitro.

**Mudanças desta versão:**

- Tudo em português, com os acentos corretos. No jogo o mod aparece como **Sistema Nitro**.
- Ligar e desligar o nitro com um toque no botão.
- Nova opção "Tempo para encher o tanque" (5 s por padrão).
- Sem nitro com o carro no ar (usa a detecção do Aprimoramento Avançado, se ele estiver instalado).
- "Ocultar o medidor sem o kit" vale na hora, sem reiniciar.
- Tanque no formato do Forza Horizon 2 no velocímetro analógico, sem resto de cor nos segmentos vazios.
- Vinheta e linhas de velocidade em ciano, a cor da marcha do FH3.
- Correções de estabilidade: troca de carro, fechamento do jogo e conferência do código do jogo antes de instalar.

**Instalação:**

Coloque o arquivo `NitroSystemII.dll` na pasta `fh3-mods`.

⚠️ Como no original, a DLL contém versões modificadas de arquivos do jogo (velocímetro, texturas do painel e efeito do
escapamento) e os sons do nitro. Esses arquivos pertencem à Microsoft / Playground Games e não fazem parte da licença MIT.

📄 Lista completa das mudanças, créditos e licenças: [`mods/sistema-nitro/MUDANCAS-PTBR.md`](mods/sistema-nitro/MUDANCAS-PTBR.md)

---

## Estrutura do repositório

```
Forza-Horizon-3-Mods-Pack/
├── README.md                        ← esta página
├── BUILD_AND_SIGNING.md             ← como compilar, instalar e assinar
├── infra/                           ← scripts de compilar, instalar e diagnosticar
├── .github/workflows/               ← compilação automática no GitHub
├── pronto-para-usar/                ← DLLs prontas, na estrutura da pasta do jogo
│   ├── LEIA-ME.txt
│   ├── DINPUT8.dll
│   └── fh3-mods/
│       ├── DesbloqueioMenus.dll
│       ├── EnhancedTuning.dll
│       └── NitroSystemII.dll
└── mods/                            ← código-fonte
    ├── dev-menu/                    ← Dev Menu (C++20, GPL-3.0)
    │   ├── src/                     ←   código do mod (src/gerador: arquivos gerados do jogo)
    │   ├── include/                 ←   cabeçalhos do FH3 Mod Platform
    │   ├── tests/                   ←   testes
    │   └── tools/                   ←   ferramentas de apoio
    ├── aprimoramento-avancado/      ← Aprimoramento Avançado (C++20, GPL-3.0)
    │   ├── src/  include/  tests/
    │   ├── docs/                    ←   documentação técnica
    │   └── tools/                   ←   scripts de pesquisa
    ├── mod-platform-corrigido/      ← FH3 Mod Platform 1.5.2 corrigido (C++ e C, MIT)
    │   ├── src/  include/
    │   ├── third_party/             ←   MinHook e SQLite
    │   └── docs/
    └── sistema-nitro/               ← Sistema Nitro, NitroSystem II modificado (C++, MIT)
        ├── src/  include/  tests/
        ├── hud/  particles/  sounds/  icons/   ← arquivos compilados para dentro da DLL
        ├── ptbr/                    ←   tradução
        └── docs/  scripts/
```

O repositório disponibiliza:

- Código-fonte dos mods.
- Scripts e ferramentas auxiliares de compilação.
- DLLs compiladas e prontas para utilização na pasta `pronto-para-usar`.
- Licenças e créditos dos respectivos autores.

## Compilar

O jeito mais simples, no Windows e sem instalar nada, é usar os scripts da pasta `infra`:

```powershell
.\infra\BaixarFerramentas.ps1      # só na primeira vez: compilador e CMake oficiais, com SHA-256 conferido
.\infra\Compilar.ps1 -Conferir     # compila todos, testa e confere se o resultado se repete
```

As DLLs saem em `build-infra\saida`. O GitHub faz o mesmo a cada mudança no código. Os detalhes estão em
[`BUILD_AND_SIGNING.md`](BUILD_AND_SIGNING.md).

> A DLL do Sistema Nitro em `pronto-para-usar` foi gerada antes desses scripts. Por isso o SHA-256 dela é diferente do que
> você obtém ao compilar.

Também dá para compilar um mod de cada vez, à mão. Cada mod tem o seu `CMakeLists.txt`, menos o Sistema Nitro. Os mods foram compilados com **llvm-mingw** (clang, x86_64) e **CMake**:

```
cmake -S mods/dev-menu -B build/dev-menu -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_C_COMPILER=x86_64-w64-mingw32-clang -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++
cmake --build build/dev-menu
```

O Sistema Nitro também pode ser compilado com **Zig**: `mods/sistema-nitro/BUILD_WINDOWS.cmd` (veja o `README.md` dele).

## Desinstalação

Feche o jogo e apague a DLL do mod (e o `.ini` dele) da pasta `fh3-mods`. No Dev Menu, apague também a pasta
`fh3-mods\DevMenu`. Nenhum arquivo do jogo é alterado.

## Uso de Inteligência Artificial no Desenvolvimento

O desenvolvimento dos meus mods foi realizado com o auxílio do OpenAI Codex e do Claude Code, utilizados na implementação
do código, na criação das DLLs e no desenvolvimento das funcionalidades. O Codex foi usado no grid de largada da Golias
(Asfalto); o restante foi feito com o Claude Code.

Todo o processo de pesquisa, análise, implementação e correção de problemas foi feito com inteligência artificial, sob
minha direção e supervisão.

As ferramentas de IA também foram utilizadas para implementar melhorias e corrigir problemas no FH3 Mod Platform e no
Sistema Nitro.

Faço questão de deixar essa informação registrada por respeito à comunidade e por acreditar na importância da
transparência sobre o uso de inteligência artificial no desenvolvimento e na distribuição de mods.

## Créditos

- **Pantsedit:** projeto original Enhanced Tuning.
- **Levilente:** FH3 Mod Platform e NitroSystem II para FH3 (base do Sistema Nitro).
- **qiangqiang101:** NitroSystem original, do Forza Horizon 2.
- **Bartholomew Ho:** titular dos direitos autorais do NitroSystem original.
- **Trinculo54:** FH2 Mod Platform.
- **Tsuda Kageyu:** MinHook, incluído no FH3 Mod Platform.

Todos os créditos e direitos dos respectivos projetos originais são preservados.

## Licenças

| Pasta | Licença |
|---|---|
| `mods/dev-menu/` | GPL-3.0 (`include/fh3mod.h` e `include/fh3game.h` são do FH3 Mod Platform, MIT) |
| `mods/aprimoramento-avancado/` | GPL-3.0 |
| `mods/mod-platform-corrigido/` | MIT (MinHook: BSD 2-Clause) |
| `mods/sistema-nitro/` | MIT (`LICENSE`, com os direitos autorais originais; `LICENSE-fh2mod-MIT.txt` do FH2 Mod Platform). Os arquivos do jogo em `hud/`, `particles/` e `sounds/` não fazem parte da licença |

---

<sub>Este é um projeto não oficial, desenvolvido pela comunidade, sem vínculo com a Microsoft, Playground Games, Turn 10
Studios ou Almost There Games. O Dev Menu, o Aprimoramento Avançado e o FH3 Mod Platform não contêm arquivos do jogo.
O Sistema Nitro, como o projeto original, contém versões modificadas de alguns arquivos do jogo (velocímetro, texturas do
painel e efeito do escapamento) e os sons do nitro. Esses arquivos pertencem à Microsoft / Playground Games e aos seus
licenciadores, estão aqui só para o mod funcionar com o jogo e não fazem parte das licenças deste repositório. Se você é
dono desses direitos e quer que algum seja removido, abra uma issue. Faça backup do seu save antes de usar.</sub>
