---

description: "Task list for spec 009: Skip Equip Animation no retorno também quando há magia nas mãos"
---

# Tasks: Skip Equip Animation no retorno também quando há magia nas mãos

**Input**: Design documents from `specs/009-fix-skip-equip-spell/`

**Prerequisites**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [data-model.md](data-model.md),
[contracts/](contracts/), [quickstart.md](quickstart.md)

**Tests**: a spec não pede testes automatizados e o repo não tem (research R7). A validação de cada história é a
[matriz do quickstart](quickstart.md#matriz), na build debug, lendo as linhas de
[contracts/debug-trace.md](contracts/debug-trace.md) e as linhas `clip activate|deactivate` da spec 004.

**Organization**: tarefas agrupadas por história da spec. US1 = investigação, matriz "antes" (P1); US2 = arma ou
pergaminho numa mão e magia na outra, sem animação (P1; linhas 5, 6 e 12 a 16 da matriz); US3 = só magia (P2; linhas
7 a 11); US4 = sem regressão (P2; linhas 1 a 4, opção desligada, cenários 4 e 5).

## Format: `[ID] [P?] [Story] Description`

- **[P]**: pode rodar em paralelo (arquivos diferentes, sem dependência de tarefa incompleta)
- **[Story]**: história a que a tarefa pertence (US1…US4)
- **(usuário)**: tarefa no jogo, feita pelo usuário; o agente prepara a build e depois registra o resultado
- **(condicional)**: só é feita se a tarefa de portão indicada pedir; senão, marcar como `[X]` com "não aplicada" e o
  motivo
- Caminhos relativos à raiz do repo. Os includes do código usam `State/…`, `Patchs/…`, `Input/…`; as pastas no disco
  são `include/State`, `include/patchs`, `include/input`.

## Regras gerais para toda tarefa

- Rastro só com `BOW_TRACE` (de `Input/BowTrace.h`, vazio na release), no formato exato de
  [contracts/debug-trace.md](contracts/debug-trace.md).
- `InstantEquipAnim` só é escrito pelo `SkipEquipController`. Nenhum outro arquivo chama `SetGraphVariableBool` com ela.
- Teto de 1000 ms por abertura da janela em todos os caminhos (FR-010).
- Nada novo no save nem no INI. O único texto que muda é a dica da opção (fase 7).
- Build: `cmake --preset release; cmake --build build/release` e depois `cmake --preset debug; cmake --build build/debug`,
  nesta ordem, para o MO2 usar a debug (a última build instalada é a que vale).

---

## Phase 1: Setup

**Purpose**: confirmar que a branch compila antes de mudar qualquer coisa.

- [X] T001 Compilar release e depois debug a partir de `e77ba49` na branch `009-fix-skip-equip-spell`, sem mudanças, e
  anotar avisos que já existem (para não confundir com avisos novos depois); comandos nas regras gerais, arquivos de
  build em `build/release` e `build/debug`

---

## Phase 2: Foundational (rastro, sem mudar comportamento)

**Purpose**: gravar no log tudo o que a matriz precisa (decisão, janela, fim do retorno) **antes** de mexer na decisão,
para que a matriz "antes" e a "depois" sejam lidas do mesmo jeito. Nenhuma tarefa desta fase muda o que o jogador vê.

**⚠️ CRITICAL**: a matriz "antes" (US1) usa a build desta fase.

- [X] T002 Em `include/patchs/SkipEquipController.h`: remover a declaração `Enable(RE::PlayerCharacter* pc, int
  loadDelayMs, bool skip3D)`, que não tem definição (a do `.cpp` é `Enable(pc)`, interna); mudar a assinatura para
  `void EnableAndArmDisable(RE::PlayerCharacter* pc, std::uint64_t delayMs, std::string_view why);` com `#include
  <string_view>`. `why` é um de `return`, `finalize`, `bow-enter` (contrato `skip-window open`).
- [X] T003 Em `src/patchs/SkipEquipController.cpp`: no `State`, acrescentar `std::uint64_t openedAtMs{0}` e `bool
  armed{false}`. Em `EnableAndArmDisable`, gravar `openedAtMs = NowMs()`, `armed = false` e a linha
  `[Trace] f=<n> skip-window open why=<why> cap=<delayMs>` (`BOW_TRACE`, incluir `Input/BowTrace.h`). Em `ArmDisable`,
  `armed = true`. No `Tick`, quando desliga, gravar `skip-window close why=<timer|cap> openMs=<NowMs()-openedAtMs>`
  (`timer` se `armed`, senão `cap`). Em `Cancel`, se havia janela (`token != 0`), gravar `close why=cancel` (defesa:
  hoje nada chama `Cancel()`, então a linha não deve aparecer no log). Não mudar nenhum tempo.
- [X] T004 Passar o motivo nas duas chamadas: `src/input/ModeController.cpp` (entrada no modo arco, hoje
  `EnableAndArmDisable(player, kDisableSkipEquipDelayMs)`) com `"bow-enter"`; `src/State/LoadoutRestore.cpp`
  (`ScopedSkipEquipReturn`) com `"return"` (depende de T002)
- [X] T005 Em `src/State/LoadoutRestore.cpp`, no namespace anônimo: `const char* HandKindName(RE::TESBoundObject const*
  base, bool leftHand)` com os valores e regras da tabela `HandKind` do [data-model](data-model.md): `empty` (nulo),
  `staff` (`TESObjectWEAP::IsStaff()`), `weapon2h` (`IsTwoHandedSword()` ou `IsTwoHandedAxe()`), `weapon1h` (outra
  `TESObjectWEAP`), `shield` (`TESObjectARMO`), `torch` (`FormType::Light`), `scroll` (`FormType::Scroll`), `spell2h`
  (`SpellItem` cujo `GetEquipSlot()` não é o slot "either hand" do `BGSDefaultObjectManager`), `spell1h` (outro
  `SpellItem`), `other`. Só usado no rastro: marcar `[[maybe_unused]]`.
  *Feito:* em vez de `[[maybe_unused]]`, a função fica dentro de `#ifdef INTEGRATEDBOW_DEBUG`, junto com `FormText` e
  `ReadGraphInt`, para evitar o aviso C4505 na release. Arco e besta também contam como `weapon2h`.
- [X] T006 Em `RestorePrevWeaponsAndAmmo` (`src/State/LoadoutRestore.cpp`), logo depois de calcular `doSkipReturn` e
  **sem mudar a regra**: gravar `[Trace] f=<n> skip-return enabled=<0|1> why=<option-off|spell-excluded|on> R=<HandKind>
  L=<HandKind>`, com `option-off` se a opção está desligada, `spell-excluded` se a opção está ligada e `hasSpell()` é
  verdadeiro, `on` caso contrário. `R`/`L` vêm de `st.prevRight.base`/`st.prevLeft.base` (ou do `LookupByID` de
  `prevRightFormID`/`prevLeftFormID` quando a base é nula, a mesma busca que a função já faz). Depende de T005.
- [X] T007 [P] Em `include/State/SessionState.h` (`IntegratedBowState`), acrescentar os campos do data-model "Observação
  do fim do retorno": `bool returnWatchActive{false}; std::uint64_t returnWatchStartMs{0}; RE::TESBoundObject*
  returnWatchRight{nullptr}; RE::TESBoundObject* returnWatchLeft{nullptr}; bool returnWatchDrawn{false}; bool
  returnWatchSawSwap{false}; bool returnWatchSkip{false};`. Em `src/State/SessionState.cpp` (`Reset()`), limpar todos.
- [X] T008 Em `src/State/LoadoutRestore.cpp`: criar um `std::uint64_t NowMs() noexcept` local no namespace anônimo
  (`steady_clock` em milissegundos, igual ao de `src/input/ModeController.cpp:31`; **não existe** `NowMs` em cabeçalho
  nenhum, cada `.cpp` tem a sua cópia). No começo de `RestorePrevWeaponsAndAmmo`, guardar `NowMs()` e se as armas estão
  sacadas (`AsActorState()->GetWeaponState() == RE::WEAPON_STATE::kDrawn`). No fim (antes dos `return`), ligar
  `returnWatchActive` com: `returnWatchStartMs` = o `NowMs()` do começo; `returnWatchRight`/`returnWatchLeft` = o que o
  retorno pôs em cada mão (a base do item; a magia, se `HasSpell`; nulo para mão vazia ou magia esquecida);
  `returnWatchDrawn` = o estado guardado no começo; `returnWatchSawSwap = false`; `returnWatchSkip = doSkipReturn`.
  Uma função nova `void UpdateReturnWatch(RE::PlayerCharacter* player)` no namespace anônimo, chamada na **primeira
  linha** de `UpdateDeferredFinalize` (antes do `if (!st.pendingFinalizeExtras) return;`), aplica a **regra de fim**
  do data-model, que é a de "pronto" da spec 003 (research R4), com `kPostExitMinSettleMs` e `kPostExitNoSwapSettleMs`
  de `Input/InputTiming.h` (`BowInput::Timing`, sem copiar os valores):
  1. `elapsed = NowMs() - returnWatchStartMs`;
  2. troca em andamento = `IsEquipping || IsUnequipping` (via `GetGraphVariableBool`, falso se a variável não
     existir) `|| (returnWatchDrawn && weaponState != kDrawn)`; se verdadeira, `returnWatchSawSwap = true`;
  3. fim quando `elapsed >= kPostExitMinSettleMs` e `IsHandReady` nas duas mãos e sem troca em andamento e
     (`returnWatchSawSwap || elapsed >= kPostExitNoSwapSettleMs`);
  4. ou `elapsed >= 2000` (`timeout=1`).
  No fim, grava `skip-return done ms=<elapsed> R=<form|empty> L=<form|empty> iR=<n> iL=<n> weaponState=<n>
  sawSwap=<0|1>` (com ` timeout=1` no limite), lendo `iRightHandType`/`iLeftHandType` com `GetGraphVariableInt` (`-1`
  se falhar), e desliga `returnWatchActive`. **Não** usar a regra ingênua "mãos prontas e nada equipando": no quadro da
  saída as mãos já informam o item novo e ela seria verdadeira em `t≈0` (research R4). Depende de T007.
  *Feito, com um acréscimo:* a mão esquerda também conta como pronta quando o retorno não pôs nada nela e ela informa
  o item da direita. É a tolerância de `IsPostExitEquipmentReady` da spec 003: uma arma de duas mãos aparece nas duas
  mãos, e sem isso a linha 3 da matriz sempre terminaria em `timeout=1`. Depois do R8 (achado A4), a esquerda também
  conta como pronta quando o retorno não pôs nada nela e ela mostra uma armadura (o escudo é reequipado pelo jogo, não pelo mod).
- [X] T009 *(release e debug sem avisos, como em T001; no log de 2026-12-11 todas as linhas aparecem e o `done` sem
  timeout fica entre 367 e 1866 ms.)* Compilar release e depois debug; sem avisos novos em
  relação a T001. Conferir no log de uma entrada e saída
  qualquer do modo arco as linhas `skip-window open why=bow-enter`, `skip-return`, `skip-window open why=return`,
  `skip-window close` e `skip-return done`, e que o `ms=` da linha `done` é de pelo menos 100.

**Checkpoint**: build debug com o rastro completo e o comportamento de hoje.

---

## Phase 3: User Story 1 — Saber em quais combinações o skip falha (Priority: P1) 🎯 MVP

**Goal**: a matriz "antes" preenchida e a conclusão sobre o teste `hasSpell()` (FR-001 a FR-003).

**Independent Test**: a matriz das 16 linhas, nas duas saídas, preenchida com a build de T009, sem nenhuma mudança de
comportamento.

- [X] T010 [US1] *(feita nas linhas 1 a 10 e 12, saídas normal e por ataque; 11, 13 a 16 e block ficam para o portão,
  ver R8)* (usuário) Rodar o **cenário 1** do [quickstart](quickstart.md) com a build de T009: as 16 linhas, saída
  normal e por ataque, e por block nas linhas 1, 2, 3 e 12 (FR-002), colando no fim de cada linha o trecho de log pedido
  (passo 7 de "Como testar uma linha").
- [X] T011 [US1] Registrar o resultado em [research.md](research.md) como **R8. Matriz "antes"**: a tabela preenchida;
  os nomes dos clips de equipar de magia e se contêm `Equip` (R2, ponto 2); o tempo entre `skip-window close` e o
  primeiro `clip activate` de equipar em cada linha, se houver (R2, ponto 1); as linhas com `why=spell-excluded`;
  qualquer linha com problema de **uso** que não depende do skip; por onde o escudo e a tocha voltam (linhas `[Equip]
  restore`: no retorno, no finalize ou nos dois) e se algum clip de equipar ativa no finalize, o que decide o R5
  (T013/T014). Se o escudo for equipado duas vezes, anotar como achado para o problema do escudo invisível, sem mudar
  nada aqui. Fechar com a conclusão prévia sobre a FR-003 (o que a matriz já diz sobre H1 antes do portão).

**Checkpoint**: US1 entregue. Dá para decidir o resto com dados.

---

## Phase 4: User Story 2 — Arma (ou pergaminho) e magia voltam sem animação (Priority: P1)

**Goal**: linhas 5, 6 e 12 a 16 da matriz sem animação de equipar, com arma e magia usáveis no primeiro comando
(FR-004, FR-006, FR-007; SC-002, SC-003).

**Independent Test**: cenário 2 e depois cenário 3 do quickstart nas linhas 5, 6, 12 a 16; linhas 5 e 6 dez vezes
cada.

### Implementação

- [X] T012 [US2] Em `RestorePrevWeaponsAndAmmo` (`src/State/LoadoutRestore.cpp`): remover o lambda `hasSpell` e fazer
  `doSkipReturn = cfg.skipEquipReturnToMeleePatch.load(std::memory_order_relaxed)` (data-model, "Regra nova: `enabled =
  skipEquipReturnToMeleePatch`. Sem exceção por tipo de mão."). Na linha `skip-return` de T006, `why` passa a ser só
  `option-off` ou `on`. Pergaminhos ganham o skip junto (R6); nada muda em `IsSpellForm`.
- [X] T027 [US2] (do R8, achado A5; FR-007) Em `RestorePrevWeaponsAndAmmo` (`src/State/LoadoutRestore.cpp`): equipar o
  item da mão esquerda com o slot da mão esquerda (`BGSDefaultObjectManager`, `kLeftHandEquip`) quando ele é arma ou
  pergaminho; os outros tipos continuam com slot nulo. Sem isso, na linha 6 (magia / espada) o jogo põe a espada na
  direita enquanto o arco ainda ocupa as duas mãos, e a magia devolvida à direita deixa a mesma espada nas duas mãos.
- [X] T013 [P] [US2] *Não aplicada: o R8 (achado A4) mostrou que o escudo não passa pelo mod e que não houve
  finalize.* (condicional: o R8 da T011 mostrou um clip de equipar ativado durante o finalize com a opção
  ligada) Extras com a janela aberta (R5): em `include/State/SessionState.h`, campo `bool
  pendingFinalizeSkip{false};` ("escrito em `RestorePrevWeaponsAndAmmo`, junto com `pendingFinalizeExtras`, com o valor
  de `enabled`; lido em `UpdateDeferredFinalize`, antes de `ReequipPrevExtraEquipped`; limpo junto com
  `pendingFinalizeExtras` (fim do finalize, load, reset)"). Limpar em `Reset()` de `src/State/SessionState.cpp`.
- [X] T014 [US2] *Não aplicada (mesmo motivo de T013).* (condicional: mesma condição de T013) Em `src/State/LoadoutRestore.cpp`: gravar
  `st.pendingFinalizeSkip = doSkipReturn` onde
  `pendingFinalizeExtras` vira verdadeiro; em `UpdateDeferredFinalize`, se `pendingFinalizeSkip`, envolver a chamada de
  `ReequipPrevExtraEquipped` com `EnableAndArmDisable(player, kSkipReturnFallbackDisableMs, "finalize")` antes e
  `ArmDisable(kSkipReturnDisableAfterMs)` depois (o mesmo par do `ScopedSkipEquipReturn`; pode reutilizar o guard);
  limpar `pendingFinalizeSkip` onde `pendingFinalizeExtras` é limpo. Depende de T012 e T013.
- [X] T015 [US2] *(release e debug sem avisos; inclui T012 e T027)* Compilar release e depois debug. Esta é uma **build de teste** (FR-003): não é entregue nem vai para
  commit de entrega antes de o R9 (T016) registrar a conclusão sobre a exclusão das magias.

### Portão H1 (research R1 a R4)

- [X] T016 [US2] *(R9: critério 1 ok em todas as linhas; critério 2 falhou na linha 11; pergaminho não capturado)*
  (usuário) Rodar o **cenário 2** do quickstart nas linhas 5, 6 e 12 a 16, com a build de T015, e
  registrar em [research.md](research.md) como **R9. Portão H1**, por linha: critério 1 (uso, `iR`/`iL`), 2 (clip de
  equipar depois do `skip-window close`) e 3 (nome do clip de magia).
- [X] T017 [US2] *Aplicada (linha 11). Em vez de um guard, `OpenSkipEquipReturn` devolve o token da janela
  (`EnableAndArmDisable` passou a devolvê-lo), guardado em `returnWatchSkipToken`; `Close(token, why)` só fecha se a
  janela aberta ainda for essa.* (condicional: T016 critério 2 falhou em alguma linha) Aplicar o **R4**. Em
  `include/patchs/SkipEquipController.h`/`src/patchs/SkipEquipController.cpp`: `void Close(std::string_view why);` que
  desliga na hora se há janela aberta e grava `skip-window close why=<why> openMs=<n>`. Em `src/State/LoadoutRestore.cpp`:
  o `ScopedSkipEquipReturn` do retorno deixa de chamar `ArmDisable` no destrutor (o teto de 1000 ms continua), e
  `UpdateReturnWatch` (T008) chama `Close("return-done")` quando a regra de fim é satisfeita **sem** `timeout` e
  `returnWatchSkip` é verdadeiro. A regra é a de T008 (mínimo de 100 ms, troca vista ou 350 ms): é ela que garante que a
  janela não fecha antes de o clip de equipar ativar. O
  guard do finalize (T014) continua com `ArmDisable`. Compilar e repetir T016 nas linhas que falharam.
- [X] T018 [US2] *Não aplicada: o critério 1 passou em todas as linhas (R9).* (condicional: T016 critério 1 falhou em alguma linha) Aplicar o **plano B** (R3). Campos
  `RE::SpellItem* pendingSpellRight{nullptr}; RE::SpellItem* pendingSpellLeft{nullptr};` em
  `include/State/SessionState.h`, limpos em `Reset()` de `src/State/SessionState.cpp` sem equipar. Em
  `include/patchs/SkipEquipController.h`/`.cpp`: `bool IsOpen() noexcept;` (`token != 0`). Em
  `src/State/LoadoutRestore.cpp`: quando o retorno usa o skip, em vez de chamar `EquipPrevSpells` na hora, guardar as
  magias e gravar `skip-return spells-deferred R=<form|-> L=<form|->`; em `UpdateReturnWatch`, no primeiro quadro com a
  janela fechada, chamar `EquipPrevSpells` com elas, gravar `spells-equipped ... why=window-closed` e limpar os campos.
  As regras de `HasSpell` e de magia de duas mãos continuam as de `EquipPrevSpells`. Conferir que a espera de "pronto"
  da spec 003 (`IsPostExitEquipmentReady`, limite `kPostExitReadyTimeoutMs` em `include/input/InputTiming.h`) ainda
  cobre a magia que chega depois; se não, anotar na research e levar ao usuário antes de mudar o limite. Compilar e
  repetir T016 nas linhas que falharam.
- [X] T028 [US2] (do R9, achado A7; FR-004, FR-007) Pergaminho na mão: em `src/input/ModeController.cpp`, a captura
  (`EquippedMagicInHand`, antes `EquippedSpellInHand`) aceita `FormType::Scroll` além de `Spell`, e o log da captura
  mostra `kind=scroll`; em `src/State/LoadoutRestore.cpp`, um pergaminho de duas mãos (slot diferente de "either
  hand") capturado nas duas mãos é equipado uma vez, na direita, com o slot dele, e a esquerda não é equipada.
- [X] T029 [US2] (R10) Magia de duas mãos trocada pelos itens de antes: rastro de `lastOneHandItems` (linhas `enter
  last1h=` e `last1h=` em `skip-return` e `done`) e correção em `RestorePrevWeaponsAndAmmo`
  (`src/State/LoadoutRestore.cpp`): zerar `player->GetInfoRuntimeData().lastOneHandItems` antes de equipar. Falta o
  teste do usuário (Fire Storm depois de espada e magia; linhas 5 a 10 de novo).
- [ ] T019 [US2] (usuário) Rodar o **cenário 3** do quickstart nas linhas 5, 6 e 12 a 16 com a build final desta fase;
  linhas 5 e 6 dez vezes cada (SC-002). Registrar na seção [Validação](#validação) deste arquivo.

**Checkpoint**: o caso relatado corrigido. US2 entregue.

---

## Phase 5: User Story 3 — Mãos só com magia voltam sem animação (Priority: P2)

**Goal**: linhas 7 a 11 da matriz sem animação de equipar, ou com a limitação documentada (FR-005, FR-006, FR-011;
SC-003, SC-005).

**Independent Test**: cenário 2 e depois cenário 3 nas linhas 7 a 11.

- [X] T020 [US3] *(feita junto com a T016; linhas 7 a 11 no R9)* (usuário) Rodar o **cenário 2** do quickstart nas linhas 7 a 11 com a build de T019 e acrescentar o
  resultado ao **R9** de [research.md](research.md).
- [X] T021 [US3] *Não aplicada: a única falha (linha 11, critério 2) é coberta pela T017.* (condicional: T020 falhou no critério 1 ou 2 numa linha que T017/T018 não cobrem) Estender o R4 ou o
  plano B a essa combinação em `src/State/LoadoutRestore.cpp`, do mesmo jeito que T017/T018, compilar e repetir T020
  nas linhas afetadas. Se o problema for só o nome do clip (critério 3), não mudar código: vira limitação na dica (T024).
- [ ] T022 [US3] (usuário) Rodar o **cenário 3** do quickstart nas linhas 7 a 11 e registrar na seção
  [Validação](#validação).

**Checkpoint**: todas as combinações com magia testadas.

---

## Phase 6: User Story 4 — Nada muda para quem não usa magia ou deixa a opção desligada (Priority: P2)

**Goal**: FR-008, FR-009, FR-010 e os casos de borda (sem SkipEquipAnimation, armas guardadas, modo Toggle, nova entrada
logo depois); SC-004.

**Independent Test**: cenários 4 e 5 do quickstart comparados com a matriz "antes" (R8).

- [ ] T023 [US4] (usuário) Rodar o **cenário 4** (passos 1 a 6) e o **cenário 5** do quickstart com a build final.
  Comparar as linhas 1 a 4, 12 e 13 com o R8: nas mãos com arma e escudo o resultado é igual ou melhor (nenhuma
  animação de equipar a mais, item certo, uso ok; FR-009); o escudo não fica invisível em mais casos que antes; com a
  opção desligada a animação toca; a troca pelo favoritos logo depois do retorno toca a animação normal e vem depois do
  `skip-window close`; com a magia esquecida durante o modo arco (passo 7), a mão dela fica vazia e a espada volta sem
  animação. Registrar na seção [Validação](#validação). Se alguma regressão aparecer só com o T014, desfazer o
  T013/T014 sozinhos e anotar no R5.

**Checkpoint**: sem regressão.

---

## Phase 7: Polish & Cross-Cutting Concerns

- [ ] T024 [P] Atualizar a dica da opção conforme [contracts/menu-strings.md](contracts/menu-strings.md), com o texto
  que o resultado de T016, T020 e T021 pede ("quando tudo funciona" ou "com limitação", citando as combinações
  afetadas), nos dois lugares juntos: o texto padrão de `Item_SkipEquipReturnToMelee_Tip` em
  `src/UI/UI_IntegratedBow.cpp` e a linha `Item_SkipEquipReturnToMelee_Tip=` em
  `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`. Nenhuma chave nova.
- [ ] T025 [P] Fechar a [research.md](research.md): no R1, H1 confirmada ou não (com o link para o R9); no R2, R4 e R5,
  "aplicado" ou "não aplicado" com o motivo; no R3, se o plano B entrou e em quais combinações. Só depois disso a
  remoção do teste `hasSpell()` conta como entregue (FR-003).
- [ ] T026 Compilar release e depois debug com tudo junto, sem avisos novos em relação a T001; conferir que
  `InstantEquipAnim` só aparece em `src/patchs/SkipEquipController.cpp` (`grep -rn InstantEquipAnim src include`).

---

## Validação

Preenchida em T019, T022 e T023 (matriz "depois" e cenários 4 e 5).

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (fase 1)**: sem dependência.
- **Foundational (fase 2)**: depende de T001. Bloqueia todas as histórias, porque a matriz "antes" precisa do rastro.
- **US1 (fase 3)**: depende da fase 2. Bloqueia as fases 4 a 7, porque as decisões condicionais e a comparação de
  regressão usam o R8.
- **US2 (fase 4)**: depende de US1. T016 é o portão de T017 e T018.
- **US3 (fase 5)**: depende de US2 (usa a build com T012 e as decisões de T017/T018).
- **US4 (fase 6)**: depende de US2 e US3 (testa a build final).
- **Polish (fase 7)**: T024 e T025 dependem de T016, T020 e T021; T026 é a última tarefa de código.

### Within each phase

- T002 → T003, T004; T005 → T006; T007 → T008; T003, T004, T006, T008 → T009.
- T011 decide T013/T014 (R5). T012, T027 e (T013) → (T014) → T015 → T016 → (T017, T018 se pedidos) → T019.
- T020 → (T021) → T022.

### Parallel Opportunities

- T007 (`SessionState.h`/`.cpp`) em paralelo com T002–T006 (outros arquivos).
- T013 (`SessionState.h`/`.cpp`) em paralelo com T012 (`LoadoutRestore.cpp`).
- T024 (menu) e T025 (research) em paralelo.
- As tarefas de jogo (usuário) são sequenciais: cada uma depende da build anterior.

---

## Parallel Example: Foundational

```text
Task: "T007 campos returnWatch* em include/State/SessionState.h e Reset() em src/State/SessionState.cpp"
Task: "T002 assinatura EnableAndArmDisable(pc, delayMs, why) em include/patchs/SkipEquipController.h"
```

## Parallel Example: User Story 2

```text
Task: "T012 remover hasSpell() em src/State/LoadoutRestore.cpp"
Task: "T013 pendingFinalizeSkip em include/State/SessionState.h e Reset()"
```

---

## Implementation Strategy

### MVP First (US1)

1. Fases 1 e 2: build com o rastro, comportamento de hoje.
2. Fase 3: matriz "antes" e R8. **Parar e revisar**: se a matriz mostrar algo fora do esperado pela research (por
   exemplo, o skip já falha em linhas sem magia, ou o clip de equipar ativa tarde até sem magia), rever o plano antes
   da fase 4.

### Incremental Delivery

1. US1 → dados.
2. US2 → o caso relatado corrigido (pode ser entregue sozinho; a dica provisória diz o que já funciona).
3. US3 → combinações só de magia.
4. US4 + Polish → sem regressão, dica final, research fechada.

---

## Notes

- Commit por fase ou grupo lógico, só quando o usuário pedir.
- Toda tarefa (condicional) que não for aplicada fica marcada com o motivo, para o histórico da decisão.
- O problema conhecido do escudo invisível depois de sair com o arco armado é tratado à parte; aqui só se garante que
  não piora (T023).
