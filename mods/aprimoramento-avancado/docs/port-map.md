# Port-map: FH2-EnhancedTuning → FH3 (Fase 1)

**Fontes:**
- código do FH2-EnhancedTuning 1.0.0 (`refs/FH2-EnhancedTuning`);
- docs e cabeçalhos do FH3 Mod Platform (repositório em `refs/FH3_ModPlatform`; o platform instalado é o **1.4.2, API 17**);
- o banco `gamedbRC.slt` do FH3, numa cópia em `research/`;
- análise estática de uma cópia do `forza_durango_release_final.exe`. As ferramentas estão em `tools/xref.pl`, `tools/callers.pl` e `tools/rdf.pl`, e a desmontagem do carregador está em `research/loader_19E6A80.asm`.

Nenhum offset abaixo foi inventado. Cada um tem a instrução de onde saiu. "Confirmado (estático)" quer dizer que foi lido no código, mas **ainda não rodou no jogo**.

---

## 1. Diferença fundamental FH2 × FH3

| | FH2 (EnhancedTuning) | FH3 (port) |
|---|---|---|
| Fonte dos valores | O Extra Options entrega uma **conexão SQLite viva** ao banco mesclado em memória (`FH2PluginDatabaseUpdate`). O mod faz `UPDATE` nas linhas do carro. | **Não existe essa conexão.** O `add_sql` do platform altera uma *cópia* do banco **só na inicialização**: vale para todos os carros, inclusive da IA, e exige reiniciar o jogo. |
| Onde o efeito entra | O carro é reconstruído (Car vtable slot 0x48) e o construtor relê o banco. | O **carregador central do carro** (`game+0x19E6A80`) lê o banco e preenche o *spec* (`Car+0x140`) **a cada construção**. Mudar o spec depois de construído não tem efeito, segundo o teste do platform documentado em `fh3-game-notes.md`. |
| Como o port vai agir | — | `hook_call` **só na chamada do carregador feita pela construção do carro em jogo** (`game+0x189BB4F`). O detour chama o original e, se for o carro do jogador, escala os campos do spec. |

**Consequência boa:** o spec sai de fábrica, recém-lido do banco, a cada construção. Escalar `spec = spec × multiplicador` logo depois **nunca acumula**, e x1,00 é de fábrica por definição. A "memória de valores de fábrica" do FH2 (`Stock[]`, `CurveStock[]`, `sql_double` bit-exato) deixa de ser necessária.

---

## 2. Endereços do FH3 (build 1.0.125.0, exe de 05/06/2018, TimeDateStamp 0x5B16ECCA)

| O quê | RVA | Bytes de conferência | Como foi achado |
|---|---|---|---|
| Carregador central do carro | `0x19E6A80` | `48 8B C4 4C 89 40 18 48 89 50 10 48 89 48 08 55 56` | `fh3-game-notes.md` + desmontagem |
| **Chamada do carregador na construção em jogo** (alvo do `hook_call`) | `0x189BB4F` | `E8 2C AF 14 00` | `callers.pl`: único chamador dentro de `0x189BA70` (In-Car build, que o platform já usa) |
| Chamada do teste da tela de tunagem (interceptada desde a 0.10.0) | `0x3E68D9` | — | NOTAS, 0.10.0 |
| Outras chamadas do carregador (**não** tocar: estatísticas, PI, menus) | `0x36EC7A 0x41453F 0x414BBA 0x41CC4F 0x41CF14 0x41D19C 0x1119B0C 0x19D1CAA` | — | `callers.pl` |
| Assinatura do carregador | `rcx` = spec, `rdx`, `r8` = &id do carro, `r9`, pilha: ponteiro, byte, byte, byte (**8 argumentos**) | — | montagem dos argumentos em `0x189BB24..0x189BB4C` |
| Rebuild usado pela loja (equivalente do slot 0x48 do FH2) | `0x3939F0(car, 0)` (e `0x36E310(car)`) | conferir na Fase 2 | `fh3-game-notes.md` (upgrade bridge) |
| Hook de instrução do Wheel Spacers (bitola) | `0x19E9027` (dentro do carregador) | — | código-fonte do Wheel Spacers |
| Torque ao vivo do NitroSystem | `CarDynamics + 0x1198` (ou `+0x10CC`) | — | código-fonte do NitroSystem II |

### 2.1 Campos do spec (`r14` = spec dentro do carregador)

| Coluna do banco | Gravada em | Instrução | Observação |
|---|---|---|---|
| `GameDragScale` | **spec+0x158** | `0x19E7AFA vmovss %xmm2,0x158(%r14)` | **Presa em [0,5; 1,5]** (constantes `0x2D3D48C` = 1,5 e `0x3561CE4` = 0,5) |
| `GameTorqueScale` | **spec+0x15C** | `0x19E7B75 vmovss %xmm6,0x15C(%r14)` | **Presa em [0,5; 1,5]**: torque 2x pelo banco é impossível nesta coluna |
| `Mass` (CarBodyWeight) | **spec+0x160** | sub-carregador `0x19FAC40(rcx = spec+0x160)`, `0x19FACA6 vmovss %xmm0,(%rdi)` | |
| `CMHeight` (altura do CG) | **spec+0x168** | mesmo sub-carregador, `0x19FAD40 vmovss %xmm0,0x8(%rdi)` | metros (0,26 a 1,14 no banco) |
| `BodyAeroForwardDownforceFront` | **spec+0x1A0** | `0x19EC740(rcx = spec+0x190)`, `0x19ECA6D …,0x10(%rbx)` | um segundo bloco em `0x19ECDCF` (para-choque/asa) também é lido |
| `BodyAeroForwardDownforceRear` | **spec+0x1A4** | `0x19ECB13 …,0x14(%rbx)` | `+0x1A8` também é gravado logo depois |
| `GameFrictionScaleBraking` | **spec+0x2E0** | `0x19ED010(rcx = spec+0x2E0)`, `0x19ED089 …,(%rsi)` | uma segunda chamada usa um buffer da pilha |
| `FinalDriveRatio` | **spec+0x540** | `0x19FA1E0(rcx = spec+0x534)`, `0x19FA37F …,0xC(%rsi)` | |
| `FrontLatFrictionScale` | **spec+0x5BC** | `0x19E8313` | |
| `FrontLongFrictionScale` | **spec+0x5C0** | `0x19E8375` | |
| `RearLatFrictionScale` | **spec+0x5C4** | `0x19E83DD` | |
| `RearLongFrictionScale` | **spec+0x5C8** | `0x19E8445` | |
| `ModelFront/RearTrackOuter` (bitola) | spec+0xF4 / +0xF8 | `0x19E8FBB` | já documentado; o Wheel Spacers soma a largura aqui |

**Lidos, mas com a cadeia até o spec ainda não fechada** (as funções intermediárias não recebem o spec diretamente):

| Coluna | Sub-carregador | Grava em | Chamado de |
|---|---|---|---|
| `DefSwaybarStiffness` | `0x19EBF30` | `+0x6C` do sub-objeto | `0x19EBEEA` |
| `SteerMaxAngle` | `0x19F5ED0` | `+0x00` | `0x19F47B5` (`rcx = r14+0x5C` de uma função intermediária) |
| `SteerSpeedSensitiveMinMaxAngle` | `0x19F5ED0` | `+0x20 / +0x24` | |
| `FixListingRearFricScale` | `0x19F02B0` | `+0x00` | `0x19F4824` (`rcx = r14+0xD8`) |
| `List_TorqueCurve.TorqueScale` | `0x19EF090` | — | `0x19EF867` (`rcx = r13+0xA1C`) |
| `LatFrontScalarMax/Clamp` (possível teto de grip) | `0x19CE8B0` | — | `0x19E9BCB` |

---

## 3. Tabela de recursos

**Status:** **ok** = equivalente confirmado; **adaptar** = existe, mas muda a forma ou falta um detalhe; **não portável** = sem equivalente seguro por enquanto.

| Recurso | FH2 (como faz) | FH3 (equivalente) | Status |
|---|---|---|---|
| Carregador do mod | Plugin do Extra Options (`FH2PluginInitialize`) | `fh3mod_init` do Mod Platform (API 17); a DLL vai em `fh3-mods\` | **ok** |
| Acesso aos valores | `UPDATE` na conexão viva do banco mesclado | `hook_call` em `0x189BB4F` e escala do spec após o carregador | **adaptar** |
| Escala de torque ("Horsepower") | `List_TorqueCurve.TorqueScale` da curva de série (sem trava) + `SimPeakPower/Torque` | **spec+0x15C × escala** depois da trava. Testar no jogo se há outra trava depois; senão usar `List_TorqueCurve.TorqueScale` (sub-carregador `0x19EF090`) | **adaptar** |
| Curva baixa/alta | Edita as células v0..v245 da curva de série | As células vão para o spec por `0x19EF090`, offsets ainda não mapeados | **não portável por enquanto** (fase posterior) |
| Boost (turbo/blower) | `MaxScale`, `ZeroRPMScale`, `RedlineRPMScale` das tabelas de turbo/blower | Colunas existem; offsets do spec não mapeados | **não portável por enquanto** |
| Redline | `Camshaft.RedlineRPM` + `Data_Car.SimRedlineAngVel` | Colunas existem; offsets não mapeados | **não portável por enquanto** |
| Top speed (relação final) | `FinalDriveRatio` ÷ escala | **spec+0x540** | **ok** |
| Massa | `CarBodyWeight.Mass/InitialMass` | **spec+0x160** | **ok** |
| Ângulo de esterço | `SteerMaxAngle/Filtered` | Sub-carregador `0x19F5ED0`, cadeia aberta. **O prompt pede para não aumentar**, então fica fora | **não portável por enquanto** (desnecessário) |
| Atrito do freio | `List_UpgradeBrakes.GameFrictionScaleBraking` | **spec+0x2E0** | **ok** |
| **Grip dianteiro/traseiro** | `ChassisStiffness.{Front,Rear}{Lat,Long}FrictionScale` (lateral e longitudinal juntos) | **spec+0x5BC/0x5C0/0x5C4/0x5C8**, agora com **lateral e longitudinal separados**, como o prompt pede | **ok** |
| Arrasto | `Data_Car.GameDragScale` | **spec+0x158**, escrito depois da trava | **ok** |
| **Downforce F/T** | `Data_Car.BodyAeroForwardDownforce{Front,Rear}` com piso para carros com sustentação | **spec+0x1A0 / +0x1A4**, mesma regra de piso (3 carros do FH3 têm sustentação traseira) | **ok** |
| MW Handling | Mistura grip, downforce, `FixListingRearFricScale`, esterço por velocidade, contra-esterço, freio de mão e freio | Grip, downforce e freio: **ok**. `FixListingRearFricScale` e esterço: cadeia aberta. Ver §5 | **adaptar** (parcial) |
| **Anti-capotamento (novo)** | — | **CG (spec+0x168) reduzido por carro** para manter o limite de capotamento acima do grip (§4), mais downforce. Estabilizadoras: offset a fechar. `DamageDiffSettings.AllowRollover*` **não é referenciada pelo jogo** e foi descartada | **adaptar** |
| **Direção estável (novo)** | — | Não mexer no esterço. Grip traseiro ≥ dianteiro. Opcionalmente `FixListingRearFricScale` (estabilidade traseira nativa), quando o offset fechar | **adaptar** |
| Linhas compartilhadas | Conta carros por motor, curva e drivetrain e avisa no log | No FH3 **nenhuma carroceria nem motor de série é compartilhado**, e cada estabilizadora tem linha própria. Além disso o port age no spec de **um** carro, então não há como afetar outro carro | **ok** (o aviso fica, mas não dispara) |
| Distinguir jogador × IA | Car+0x118 = id do carro dirigido | `upgrade_garage_for_car(car_id, FH3MOD_CAR_MAKE_DRIVEN)` (API 14), chamado **dentro** da construção | **ok** |
| Reconstrução imediata | Car vtable slot 0x48 (`0xf75610`) + re-preparação da garagem | Candidato: `0x3939F0(car, 0)` + `0x36E310(car)`, o rebuild da loja. Precisa de teste no jogo. Plano B: o efeito vale na próxima construção (entrar ou sair da garagem, trocar de carro, começar corrida) | **adaptar** |
| Página de tuning nativa (aba ENHANCED TUNING) | Tabela de abas, XAML e propriedades nativas (~30 endereços do FH2) | **Página MODS** (`add_setting`, sliders e escolhas) para o perfil global, mais **`add_tuning_row`** (Tuning > Molas) para override por carro | **adaptar** (mais simples e sem patch de UI) |
| Botão "Get in Car" ao sair do Tuning | Hook no parser de XML do `pause.xml` | Não é necessário | **não portável** (desnecessário) |
| HP nas telas de estatística | Hook de exibição em `0xccafe0/0xccb110` | Sem equivalente mapeado no FH3. Fora do escopo inicial | **não portável por enquanto** |
| `tunes.ini` por carro | `[Car<Id>]` em `tunes.ini` | Igual: `EnhancedTuning.ini` (perfil global) + `tunes.ini` (override por id de modelo) em `fh3-mods\` | **ok** |
| Log | `log_utf8` do Extra Options | `api->log` → `platform.log` | **ok** |
| Conferência de bytes antes de patch | `memcmp` próprio | `memcmp` com os bytes da §2, mais a conferência do próprio platform contra o exe em disco | **ok** |
| Desligar/recarregar | Não existe no FH2 | `fh3mod_shutdown` + `disable_hooks`; hot reload (F9) | **ok** |
| Hotkey liga/desliga | Não existe | `add_hotkey` (F7 / LB+RB+Y) | **ok** |
| Save com valores de fábrica | O FH2 tinha risco de PI/estatísticas irem para a linha da garagem | O hook pega **só** a chamada `0x189BB4F`; as chamadas de estatística e PI (`0x36EC7A` e outras) ficam de fábrica. **Testar:** `Profile0_Career_Garage` (TopSpeed/PI) antes e depois | **adaptar** (verificar no jogo) |

### 3.1 API fh2_plugin.h → fh3mod.h

| FH2 (Extra Options) | FH3 Mod Platform |
|---|---|
| `FH2PluginInitialize(ctx)` | `fh3mod_init(api)` + `register_mod` |
| `ctx->game_image` | `api->wait_for_code(timeout)` (espera o Extra Options terminar os patches) |
| `ctx->log_utf8` | `api->log(mod, texto)` |
| `FH2PluginDatabaseUpdate` (conexão viva) | Sem equivalente. `add_sql` + `apply_database` só na inicialização (não será usado no núcleo) |
| `FH2PluginVehicleUpdate(frame)` (carro dirigido a cada quadro) | `upgrade_active_garage()` ou hook no controlador do HUD `0xB26690` (`+0x120` = Car) |
| hooks de entrada próprios (`entry_hook.c`) | `hook_function` / `hook_call` / `hook_instruction` (MinHook do platform, encadeável) |
| byte patches próprios | `patch_bytes(..., expect, ...)` |
| sliders nativos do Tuning | `add_setting` (`FH3_SETTING_SLIDER` / `_CHOICE`) e `add_tuning_row` |
| — | `add_hotkey`, `fh3mod_shutdown`, `is_reloading`, `request_save_snapshot` |

---

## 4. Anti-capotamento: o cálculo

Modelo de corpo rígido:
- O carro **escorrega** antes de capotar se `a_grip = μ·g < a_cap = (t/2 ÷ h)·g`.
- `t` = bitola (spec+0xF4/+0xF8, **já com o Wheel Spacers aplicado**, porque o hook roda depois do carregador). `h` = altura do CG (spec+0x168).
- O downforce soma carga vertical no centro e aumenta as duas forças na mesma proporção, então não muda a razão. Mesmo assim, ajuda a aderência em velocidade.

| Carro (banco do FH3) | t/2h = limite de capotamento | Grip de fábrica (~`SimLatGees60MPH`) | Grip ×2,5 | Situação |
|---|---|---|---|---|
| Esportivo típico (bitola 1,6 m, CG 0,45 m) | ~1,8 g | ~1,0 g | ~2,5 g | **capota** |
| SUV/pick-up (Jeep Wagoneer, Toyota FJ40, Gurkha) | ~1,1 g | ~0,7 g | ~1,8 g | **capota** |

**Regra do port, aplicada por carro em cada construção:**

    μ_alvo = μ_fábrica × escala_lateral × 1,15        (folga para nitro e zebras)
    h_novo = min(h, (t/2) ÷ μ_alvo)                   (só abaixa, nunca sobe)
    h_novo ≥ 0,30 × h                                  (piso de sanidade, logado se atingido)

`μ_fábrica` vem de `Data_Car.SimLatGees60MPH` (lido uma vez por modelo, só leitura) ou, sem ele, de 1,2 por segurança. Com isso o limite de capotamento fica sempre acima do grip. O `docs/stability.md` da Fase 2 vai detalhar o cálculo e registrar o valor de cada carro no log.

Se o CG mais baixo não bastar (por exemplo, se o spec+0x168 for recalculado depois), o próximo passo seria endurecer as estabilizadoras, depois que a cadeia `0x19EBF30` fechar. Hook no momento de rolagem: **só com endereço confirmado**, e hoje não há nenhum.

## 5. Estabilidade de direção e MW Handling

- **Esterço:** não mexer (`SteerMaxAngle` fica de fábrica).
- **Equilíbrio:** traseiro ≥ dianteiro. Padrão: lateral 2,5x na frente e 2,6x atrás. Longitudinal 2,0x na frente e **2,4x atrás**, porque torque 2x mais nitro precisa de tração traseira.
- **Do MW Handling, entra no port:** downforce com piso (cura a sustentação traseira dos 3 carros que têm), freio ×1,3 e grip escalado por classe.
- **Fica de fora até o offset fechar:** `FixListingRearFricScale`, menos esterço em velocidade, contra-esterço e freio de mão.
- **Atenção:** o "contra-esterço 1000" e o "esterço mais rápido" do MW deixam a direção **mais nervosa**, contra o objetivo de direção estável. **Recomendação: não portar essas duas partes.**

## 6. Interação com NitroSystem II e Universal Wheel Spacers

| Ponto | NitroSystem II | Wheel Spacers | EnhancedTuning (port) | Conflito? |
|---|---|---|---|---|
| Hooks | Backfire (`0x1DFD9C0`, `0x1E741B0`), fila de apresentação (`0x1A30DA0`), `Car::Update` (`0x18B8D20`), quantidade de boost (`0x1D3D370`), consulta ao banco (via platform) | `hook_instruction` em `0x19E9027` (dentro do carregador) | `hook_call` em `0x189BB4F` (a chamada do carregador) | **Não.** Pontos diferentes. O platform encadeia hooks, e um `hook_call` na chamada não se sobrepõe a um hook de instrução dentro da função |
| Banco | `UPDATE BackfireLevels` via `add_sql`; linhas do upgrade bridge | linhas do upgrade bridge | **nenhum `add_sql`** no núcleo | **Não** |
| Torque | multiplica **ao vivo** `CarDynamics+0x1198` sobre a base que o jogo gravou | — | multiplica o torque **no spec, na construção** | **Não**, mas os dois se somam: base 2x × nitro (até 1 + 0,6 × 2,0 = 2,2x no estágio 3) = **até ~4,4x**. O nitro trata o valor do jogo como base, então não há briga |
| Bitola | — | soma a largura em spec+0xF4/F8 | **lê** a bitola final para o cálculo de CG | Não; os espaçadores **ajudam** o anti-capotamento |
| Ordem de carga | NitroSystemII.dll | WheelSpacers.dll | EnhancedTuning.dll (ordem alfabética; irrelevante, porque os pontos são diferentes) | — |

**Estabilidade com nitro:** o grip longitudinal traseiro padrão (2,4x) e a folga de 15% no CG cobrem o pico com nitro. Se ainda destracionar, a Fase 3 ajusta.

## 7. Plano de implementação (Fase 2)

1. **Esqueleto:** CMake + llvm-mingw, `fh3mod.h` 1.4.2 em `include/`, exportando `fh3mod_init` e `fh3mod_shutdown`. Exigir `api_version >= 14` (todas as chamadas usadas existem na API 17 instalada).
2. **Hook:** numa thread, `wait_for_code`, conferir `E8 2C AF 14 00` em `0x189BB4F` e o prólogo do carregador, depois `hook_call`. Se algo não bater, nada é aplicado e o log diz por quê.
3. **Detour** (8 argumentos repassados sem mudança):
   1. chama o original;
   2. lê o id do carro (`*r8`, normalizando modelo × 1000 + variante);
   3. se o mod estiver ligado e o carro for do jogador (`upgrade_garage_for_car(id, FH3MOD_CAR_MAKE_DRIVEN) > 0`, com opção de "aplicar também à IA" desligada por padrão), aplica o perfil global ou o override do `tunes.ini`;
   4. confere a sanidade de cada campo (finito, dentro de faixa) antes de gravar;
   5. registra uma linha por construção no log.
4. **Anti-capotamento:** a regra da §4, com toggle próprio.
5. **Estabilidade:** traseiro ≥ dianteiro forçado, mais o downforce com piso, com toggle próprio.
6. **Página MODS (pt-BR):**
   - liga/desliga geral;
   - sliders: Torque 1,0–3,0; Grip lateral 1,0–4,0; Grip longitudinal 1,0–4,0; Freio; Downforce; Massa; Arrasto; Relação final;
   - toggles: Anti-capotamento, Estabilidade de direção, Aplicar à IA;
   - Restaurar (padrões);
   - hotkey F7.
7. **Aplicar na hora:** testar `0x3939F0(car, 0)` como rebuild ao vivo, com bytes conferidos. Se não for seguro, usar a regra "vale na próxima construção" e um aviso na descrição.
8. **Override por carro:** `add_tuning_row` em Tuning > Molas, com um "multiplicador do carro" por garagem, salvo em `tunes.ini`.
9. **Desligar:** com o mod desligado (ou no shutdown), o detour só repassa a chamada, e o próximo rebuild volta o carro ao de fábrica.
10. **Documentos:** `docs/stability.md`, README, CREDITS (Pantsedit, Levilente/Trinculo54, MinHook), LICENSE GPL-3.0, CHANGELOG.

### 7.1 Pendências que só o jogo responde (a Fase 3 começa por elas)

1. Spec+0x15C acima de 1,5 dá mesmo mais torque, ou existe outra trava depois?
2. Spec+0x5BC.. acima de ~1,15 dá mais grip, ou `Lat*ScalarMax/Clamp` corta?
3. Spec+0x168 menor reduz a rolagem?
4. `0x3939F0` é seguro para rebuild ao vivo?
5. O save (`Profile0_Career_Garage`: PI e TopSpeed) continua de fábrica?

Para responder rápido, a primeira build terá um modo de diagnóstico (`DebugLog=1`) que registra os valores de fábrica e os aplicados de cada construção.

## 8. Decisões para o usuário

1. **Aplicar à IA:** por padrão só no carro do jogador (sugestão), ou em todos os carros, como o FH2 fazia sem querer?
2. **Curva baixa/alta, boost e redline:** ficam para uma fase posterior (precisam mapear mais cadeias do spec). Pode ser?
3. **Contra-esterço e esterço rápido do MW Handling:** recomendação de não portar, porque deixam a direção nervosa.
