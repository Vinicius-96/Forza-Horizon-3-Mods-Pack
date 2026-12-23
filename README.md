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
| [**Dev Menu**](#1-dev-menu) | `DesbloqueioMenus.dll` | 1.26.2 | libera menus e a Golias, Golias no asfalto, mapa e minimapa melhores, clima, horário e tráfego | GPL-3.0 |
| [**Aprimoramento Avançado**](#2-aprimoramento-avançado-enhanced-tuning) | `EnhancedTuning.dll` | 0.12.0 | peças novas na oficina: torque, aderência dos pneus e aerodinâmica ativa | GPL-3.0 |
| [**FH3 Mod Platform corrigido**](#3-fh3-mod-platform--versão-corrigida) | `DINPUT8.dll` | 1.5.1 | o carregador de mods, com cinco correções | MIT |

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
    └── EnhancedTuning.dll     ← Aprimoramento Avançado
```

4. Abra o jogo e vá em **Início > MODS**.

Os mods não dependem um do outro: instale só os que quiser, sempre com o `DINPUT8.dll`.

> [!WARNING]
> **Erro "Imagem Incorreta" (status 0xc0e90002) ao abrir o jogo?**
>
> Em alguns casos, o **Controle Inteligente de Aplicativos** (Smart App Control) do Windows 11 bloqueia o
> `DINPUT8.dll`, porque mods da comunidade não têm assinatura digital paga. Os arquivos não estão corrompidos, e o
> bloqueio pode ser passageiro.
>
> **Para resolver, é só desligar o Controle Inteligente de Aplicativos e ligar de novo:**
>
> 1. Abra **Segurança do Windows > Controle de aplicativos e navegador > Configurações do Controle Inteligente de
>    Aplicativos**.
> 2. Mude para **Desativado** e depois volte para **Ativado**.
> 3. Abra o jogo de novo.
>
> Se o erro continuar, deixe o recurso desativado. Atenção: em algumas versões do Windows 11, depois de desativado, o
> recurso só pode ser ligado de novo reinstalando o Windows. O antivírus (Microsoft Defender) continua funcionando
> normalmente.

---

## Mods incluídos

### 1. Dev Menu



**Vídeo: Dev Menu**

https://github.com/user-attachments/assets/a0d8cf03-afb5-4af7-986e-f4652263895d



- **Arquivo:** `DesbloqueioMenus.dll`
- **Versão:** 1.26.2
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
- **Versão:** 0.12.0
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

**Como utilizar:**

Compre e instale as peças na Oficina de Aprimoramentos. O mod pode ser ativado ou desativado pelo menu MODS ou pela
tecla F7.

**Instalação:**

Coloque o arquivo `EnhancedTuning.dll` na pasta `fh3-mods`.

📄 Detalhes técnicos: [`mods/aprimoramento-avancado/README.md`](mods/aprimoramento-avancado/README.md)

---

### 3. FH3 Mod Platform — Versão corrigida

- **Arquivo:** `DINPUT8.dll`
- **Versão:** 1.5.1 (baseada na 1.5.0)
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

**Instalação:**

Coloque o arquivo `DINPUT8.dll` no diretório principal do jogo, ao lado do `azimuth.exe`.

📄 Detalhes das correções: [`mods/mod-platform-corrigido/CORRECOES-PTBR.md`](mods/mod-platform-corrigido/CORRECOES-PTBR.md)

---

## Estrutura do repositório

```
Forza-Horizon-3-Mods-Pack/
├── README.md                        ← esta página
├── pronto-para-usar/                ← DLLs prontas, na estrutura da pasta do jogo
│   ├── LEIA-ME.txt
│   ├── DINPUT8.dll
│   └── fh3-mods/
│       ├── DesbloqueioMenus.dll
│       └── EnhancedTuning.dll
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
    └── mod-platform-corrigido/      ← FH3 Mod Platform 1.5.1 corrigido (C++ e C, MIT)
        ├── src/  include/
        ├── third_party/             ←   MinHook e SQLite
        └── docs/
```

O repositório disponibiliza:

- Código-fonte dos mods.
- Scripts e ferramentas auxiliares de compilação.
- DLLs compiladas e prontas para utilização na pasta `pronto-para-usar`.
- Licenças e créditos dos respectivos autores.

## Compilar

Cada mod tem o seu `CMakeLists.txt`. Os mods foram compilados com **llvm-mingw** (clang, x86_64) e **CMake**:

```
cmake -S mods/dev-menu -B build/dev-menu -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_C_COMPILER=x86_64-w64-mingw32-clang -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++
cmake --build build/dev-menu
```

## Desinstalação

Feche o jogo e apague a DLL do mod (e o `.ini` dele) da pasta `fh3-mods`. No Dev Menu, apague também a pasta
`fh3-mods\DevMenu`. Nenhum arquivo do jogo é alterado.

## Uso de Inteligência Artificial no Desenvolvimento

O desenvolvimento dos meus mods foi realizado com o auxílio do OpenAI Codex e do Claude Code, utilizados na implementação
do código, na criação das DLLs e no desenvolvimento das funcionalidades. O Codex foi usado no grid de largada da Golias
(Asfalto); o restante foi feito com o Claude Code.

Todo o processo de pesquisa, análise, implementação e correção de problemas foi feito com inteligência artificial, sob
minha direção e supervisão.

As ferramentas de IA também foram utilizadas para implementar melhorias e corrigir problemas no FH3 Mod Platform.

Faço questão de deixar essa informação registrada por respeito à comunidade e por acreditar na importância da
transparência sobre o uso de inteligência artificial no desenvolvimento e na distribuição de mods.

## Créditos

- **Pantsedit:** projeto original Enhanced Tuning.
- **Levilente:** FH3 Mod Platform.
- **Trinculo54:** FH2 Mod Platform.
- **Tsuda Kageyu:** MinHook, incluído no FH3 Mod Platform.

Todos os créditos e direitos dos respectivos projetos originais são preservados.

## Licenças

| Pasta | Licença |
|---|---|
| `mods/dev-menu/` | GPL-3.0 (`include/fh3mod.h` e `include/fh3game.h` são do FH3 Mod Platform, MIT) |
| `mods/aprimoramento-avancado/` | GPL-3.0 |
| `mods/mod-platform-corrigido/` | MIT (MinHook: BSD 2-Clause) |

---

<sub>Este é um projeto não oficial, desenvolvido pela comunidade, sem vínculo com a Microsoft, Playground Games, Turn 10
Studios ou Almost There Games. **Não contém arquivos do jogo.** Faça backup do seu save antes de usar.</sub>
