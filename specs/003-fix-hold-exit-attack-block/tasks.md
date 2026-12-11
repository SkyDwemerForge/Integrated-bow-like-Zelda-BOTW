---

description: "Tarefas para corrigir ataque e block durante o período de graça do modo Hold"
---

# Tasks: Ataque e block durante a saída do modo Hold

**Input**: Design documents from `/specs/003-fix-hold-exit-attack-block/`

**Prerequisites**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [data-model.md](data-model.md),
[contracts/](contracts/), [quickstart.md](quickstart.md)

**Tests**: a spec não pede testes automatizados, e o projeto não tem infraestrutura para eles (research R9). A
verificação é por build (release e debug sem erros), pelo log da build debug
([contracts/debug-log.md](contracts/debug-log.md)) e pelos cenários no jogo do [quickstart.md](quickstart.md).
Tarefas marcadas **(usuário)** precisam do jogo e não podem ser automatizadas.

**Organization**: as tarefas são agrupadas por user story. A Phase 2 começa com um **portão** (cenário 0) que
confirma as causas antes de qualquer mudança de comportamento.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: pode rodar em paralelo (arquivos diferentes, sem dependência de tarefa incompleta)
- **[Story]**: a user story da tarefa (US1, US2, US3)

## Path Conventions

Projeto único: headers em `include/`, implementação em `src/`, includes a partir da raiz (ex.: `"Input/InputGate.h"`).
Build pelos presets `debug` e `release` do `CMakePresets.json`, num Developer PowerShell do Visual Studio
(`cmake --preset <preset>` e `cmake --build build/<preset>`). O CMake copia a DLL para o MO2 só quando há
recompilação; se o Ninja disser "no work to do", copie `build\<preset>\INTEGRATEDBOW.dll` (e o `.pdb` na debug) para
`D:\ModdingSkyrim\MO2\mods\INTEGRATEDBOW\SKSE\Plugins`.

Nomes usados abaixo (definidos no [data-model.md](data-model.md)): `ExitReason { Normal, AttackOrBlock }`,
`PostExitActionState`, estágios `Idle | WaitingReady | Pressed | Draining`, botão `Right | Left`, forma `Tap | Mirror`.

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: deixar o jogo no estado que todos os cenários do quickstart usam.

- [ ] T001 (usuário) No menu do mod, configurar modo **Hold**, **Auto Attack** ligado, **Cancel hold exit delay on
  attack** ligado (depois da T027 ela se chama **Cancel hold exit delay on attack or block**) e **Sheathed delay** =
  1,5 s; ter no inventário arco escolhido, flechas, espada de uma mão, escudo, segunda espada, arma de duas mãos e um
  pergaminho, e conhecer uma magia de destruição, uma de cura e uma de nível Master; anotar o save usado na seção
  "Validação" deste arquivo (quickstart.md, Pré-requisitos)

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: confirmar as causas (research R1, R2, R10) e preparar o que as três histórias usam: reconhecer o block,
sair com a arma sacada, constantes de tempo e a interface nova do controlador.

**⚠️ CRITICAL**: T002 é um portão. Nenhuma outra tarefa começa antes de ele registrar o resultado.

- [X] T002 (usuário) Rodar o **cenário 0** do quickstart com a build debug **atual** (sem mudanças): confirmar no log
  que a linha `[EventFilter] ShouldFilterBow` do clique de block mostra `userEvent=Left Attack/Block` e que o clique de
  ataque encerra o modo arco sem ataque depois (passos 1–4), e que a magia da mão esquerda não volta depois do modo
  arco (passos 5–6). Registrar o nome exato do evento na seção "Validação". Se o nome for outro, usar o nome do log em
  T003
- [X] T003 [P] Em `src/input/InputGate.cpp`, corrigir `InputGate::IsAttackEvent` para comparar com
  `"Left Attack/Block"` (era `"Left Attack Attack/Block"`) e `"Right Attack/Block"`; em `include/input/InputGate.h` e
  `src/input/InputGate.cpp`, acrescentar `[[nodiscard]] static bool IsLeftAttackEvent(std::string_view ue) noexcept`
  e `IsRightAttackEvent` com os mesmos nomes, e fazer `IsAttackEvent` usar os dois (research R1)
- [X] T004 [P] Em `include/input/InputTiming.h`, remover `kPostExitAttackDownDelayMs`, `kPostExitAttackTapMs` e
  `kPostExitAttackMinHoldMs` e acrescentar `inline constexpr std::uint64_t kPostExitReadyTimeoutMs = 3000;` e
  `inline constexpr std::uint64_t kPostExitTapMs = 100;` (data-model.md, "Constantes de tempo"; "100 ms fica abaixo do
  limite de power attack do jogo", research R5)
- [X] T005 Em `include/input/ModeController.h`: (a) acrescentar `enum class ExitReason : std::uint8_t { Normal,
  AttackOrBlock };`; (b) trocar `void CompleteExit();` por `void CompleteExit(ExitReason reason = ExitReason::Normal);`
  e acrescentar o parâmetro `ExitReason reason` em `ExitBowMode`; (c) substituir `PostExitAttackState` por
  `PostExitActionState` com os campos do data-model (`stage`, `button`, `shape`, `srcDevice`, `srcIdCode`,
  `srcUnified`, `startedAtMs`, `pressedAtMs`, `desiredRight`, `desiredLeft`, mais `lastWaitLogMs` para limitar o log
  `wait` a uma linha a cada 100 ms) e os enums `PostExitStage { Idle, WaitingReady, Pressed, Draining }`,
  `PostExitButton { Right, Left }`, `PostExitShape { Tap, Mirror }`; (d) trocar `void PumpPostExitAttackTap();` por
  `void PumpPostExitAction(RE::PlayerCharacter* player, bool inputBlocked);` e declarar
  `[[nodiscard]] bool ShouldSwallowButton(RE::INPUT_DEVICE dev, std::uint32_t idCode, std::string_view ue) const;`,
  `void CancelPostExitAction(std::string_view reason);` e o privado
  `[[nodiscard]] bool IsPostExitEquipmentReady(RE::PlayerCharacter* player);`; (e) renomear o acessor
  `PostExitAttack()` para `PostExitAction()`
- [X] T006 Em `src/input/ModeController.cpp`, implementar `CompleteExit(ExitReason reason)` repassando o motivo a
  `ExitBowMode`; em `ExitBowMode`, quando `reason == ExitReason::AttackOrBlock`, pular o caminho
  `pendingRestoreAfterSheathe`/`SetWeaponDrawn(player, false)` e ir sempre para `RestorePrevWeaponsAndAmmo` (arma volta
  sacada, research R6); trocar o log por `[ModeController] ExitBowMode: reason=<Normal|AttackOrBlock> path=<sheathe|
  immediate> ...`. As outras chamadas de `CompleteExit()` (em `UpdateExitPending`) continuam com `Normal`
- [X] T007 Em `src/input/ModeController.cpp`, remover `PumpPostExitAttackTap` e todo uso de `postExitAttack_`; criar
  os corpos vazios de `PumpPostExitAction`, `ShouldSwallowButton` (retorna `false`), `CancelPostExitAction` (volta para
  `Idle`) e `IsPostExitEquipmentReady` (retorna `false`) para o projeto compilar; em `src/input/InputHandler.cpp`,
  trocar `ctrl.PumpPostExitAttackTap();` por `ctrl.PumpPostExitAction(player, blocked);`
- [X] T008 Compilar a build debug sem erros (depende de T003–T007)

**Checkpoint**: block é reconhecido como evento de cancelamento, e a saída por ataque ou block volta com a arma
sacada; ainda não há ação depois da saída.

---

## Phase 3: User Story 1 - Atacar durante o período de graça ataca com a arma anterior (Priority: P1) 🎯 MVP

**Goal**: um clique de ataque no período de graça encerra o modo arco, nenhum evento desse botão chega ao jogo com o
arco na mão, e a arma anterior faz **um** ataque simples assim que estiver pronta.

**Independent Test**: cenários 1, 2 e 3 do quickstart (espada como arma anterior; clicar, segurar, e armas guardadas
antes).

### Implementation for User Story 1

- [X] T009 [US1] Em `BowModeController::ProcessSpecialEvents` (`src/input/ModeController.cpp`), no ramo da opção
  `cancelHoldExitDelayOnAttackPatch`: trocar a condição `!postExitAttack_.pending` por `postExitAction_.stage ==
  PostExitStage::Idle` (só um cancelamento por vez, FR-007; o primeiro evento da lista vence). Antes de chamar
  `CompleteExit`, gravar no estado: `button` (`Left` se `InputGate::IsLeftAttackEvent(ue)`, senão `Right`),
  `shape = PostExitShape::Tap` (o `Mirror` do botão esquerdo entra na US2), `srcDevice = dev`,
  `srcIdCode = btn->idCode`, `srcUnified = InputUtil::ToUnifiedIndex(dev, idCode)`, e `desiredRight`/`desiredLeft`
  copiados de `BowState::Get().prevRight.base`/`prevLeft.base`, resolvendo pelo `prevRightFormID`/`prevLeftFormID` com
  `RE::TESForm::LookupByID<RE::TESBoundObject>` quando a base for `nullptr` (mesma regra de
  `RestorePrevWeaponsAndAmmo`; "copiados ... **antes** da restauração, que os limpa"). Se a base for magia
  (`Is(RE::FormType::Spell)`) e `!player->HasSpell(spell)`, gravar `nullptr` ("Uma magia que o jogador não conhece
  mais (`!HasSpell`) vira `nullptr`, porque não vai voltar", data-model.md). Depois chamar
  `CompleteExit(ExitReason::AttackOrBlock)`, manter `rt.suppressUntilReleased = true`, gravar `startedAtMs = NowMs()`
  e `stage = PostExitStage::WaitingReady`. Logar `[GraceCancel] start ...` e `[GraceCancel] exit
  reason=AttackOrBlock path=immediate` (contracts/debug-log.md)
- [X] T010 [US1] Implementar `ShouldSwallowButton` em `src/input/ModeController.cpp`: em `WaitingReady`, `Pressed` e
  `Draining`, `true` para todo evento com `dev == srcDevice && idCode == srcIdCode`; em `WaitingReady`, `true` também
  para qualquer evento em que `InputGate::IsAttackEvent(ue)`; senão `false` (data-model.md, "Remoção de eventos";
  research R3)
- [X] T011 [US1] Em `BowInput::FilterBowEvents` (`src/input/EventFilter.cpp`), para cada `ButtonEvent`, antes de
  `ShouldFilterBow`, remover o evento da lista quando
  `BowModeController::Get().ShouldSwallowButton(dev, rawCode, btn->QUserEvent())` for verdadeiro, logando
  `[GraceCancel] swallow device=<mouse|gamepad> idCode=<n> userEvent=<nome> value=<v> stage=<...>`. Isso vale também
  para o evento de "pressionar" que causou o cancelamento, que o `FilterBowEvents` vê no mesmo quadro, logo depois de
  `ProcessSpecialEvents` (contrato grace-cancel-input, garantia 2)
- [X] T012 [US1] Implementar `IsPostExitEquipmentReady(player)` em `src/input/ModeController.cpp`: `true` quando a mão
  direita tem `desiredRight` e a esquerda tem `desiredLeft` (mesma comparação de `IsHandReady` em
  `src/State/LoadoutRestore.cpp`: `GetEquippedObject(leftHand)->As<RE::TESBoundObject>() == desired`, e `nullptr`
  quer dizer mão vazia), `player->AsActorState()->GetWeaponState() == RE::WEAPON_STATE::kDrawn`, e as variáveis do
  grafo `IsEquipping` e `IsUnequipping` são `false` (`player->GetGraphVariableBool`); se `GetGraphVariableBool`
  retornar `false` (variável não encontrada), ignorar essa condição. Logar no máximo a cada 100 ms
  `[GraceCancel] wait t=<ms> rightOK=<0|1> leftOK=<0|1> weaponState=<n> isEquipping=<0|1|?> isUnequipping=<0|1|?>`
  (research R4)
- [X] T013 [US1] Implementar `PumpPostExitAction(player, inputBlocked)` em `src/input/ModeController.cpp` para a forma
  `Tap`, seguindo as transições do data-model: em `WaitingReady`, descartar com `reason=blocked` se `inputBlocked`, com
  `reason=timeout` se `NowMs() - startedAtMs >= kPostExitReadyTimeoutMs`; senão, se `IsPostExitEquipmentReady`, logar
  `ready t=<ms>`, enviar "pressionar" (`value 1.0`, `held 0.0`), gravar `pressedAtMs` e ir para `Pressed`. Em
  `Pressed`: enviar "segurando" (`value 1.0`, `held = (NowMs() - pressedAtMs)/1000`) a cada chamada; quando passar
  `kPostExitTapMs`, ou se `inputBlocked`, enviar "soltar" (`value 0.0`, `held` atual), logar `release held=<ms>` e ir
  para `Draining` se `Inputs().down[srcUnified]` ainda for verdadeiro, senão `Idle`. Em `Draining`: ir para `Idle`
  quando o botão físico for solto. Eventos sintéticos com
  `BowState::detail::MakeGenericButtonEvent(RE::INPUT_DEVICE::kMouse, <"Right Attack/Block" ou "Left Attack/Block">,
  <srcIdCode se srcDevice for mouse, senão 0 para Right e 1 para Left>, value, held)` enviados por
  `BowState::detail::EnqueueSyntheticEvent` (research R5). Logar `press ...` e `idle`
- [X] T014 [US1] Implementar `CancelPostExitAction(reason)` em `src/input/ModeController.cpp`: se o estágio for
  `Pressed`, enviar "soltar" antes; logar `discard reason=<reason> stage=<...>`; ir para `Draining` se o botão físico
  ainda estiver pressionado, senão `Idle` (research R7). Chamar com `"hotkey"` no começo de `OnKeyPressed`, com
  `"force"` em `ForceImmediateExit` e usar no ramo de descarte de T013; em `SetMode` (`src/input/InputHandler.cpp`),
  zerar o estado para `Idle` sem enviar nada (`ctrl.PostExitAction() = {}`)
- [X] T015 [US1] Compilar a build debug sem erros e instalar no MO2
- [ ] T016 [US1] (usuário) Rodar os **cenários 1, 2 e 3** do quickstart; registrar na seção "Validação" quantos dos
  20 cancelamentos atacaram (meta ≥ 19, nenhum duplo; SC-001) e o maior tempo entre o primeiro `wait` com
  `rightOK=1 leftOK=1` e o `press` (meta ≤ 1000 ms; SC-003). Não usar `ready` → `press`, que o mod define sozinho

**Checkpoint**: US1 funciona sozinha: ataque no período de graça vira ataque com a arma anterior; block já sai do
modo arco sem bash, mas por enquanto faz um toque (não segura).

---

## Phase 4: User Story 2 - Block durante o período de graça sai do modo arco e bloqueia (Priority: P1)

**Goal**: block no período de graça sai do modo arco e o equipamento anterior bloqueia enquanto o botão físico
estiver pressionado; nunca bash com o arco.

**Independent Test**: cenário 4 do quickstart (escudo; arma de duas mãos; apertar e soltar rápido).

### Implementation for User Story 2

- [X] T017 [US2] Em `ProcessSpecialEvents` (`src/input/ModeController.cpp`), gravar `shape = PostExitShape::Mirror`
  quando `button == Left`, e `Tap` quando `Right` (research R5, tabela)
- [X] T018 [US2] Em `PumpPostExitAction` (`src/input/ModeController.cpp`), forma `Mirror`: ao sair de `WaitingReady`,
  se `Inputs().down[srcUnified]` já for falso, descartar a ação com `reason=released` sem enviar nada ("Mirror solto
  antes de ficar pronto", data-model.md; regra revista em T033); em `Pressed`, enviar "segurando" enquanto o botão físico estiver pressionado e, quando ele
  for solto (ou `inputBlocked`), enviar "soltar", logar `release held=<ms>` e ir para `Idle` (FR-004)
- [X] T019 [US2] Compilar a build debug sem erros e instalar no MO2
- [ ] T020 [US2] (usuário) Rodar o **cenário 4** do quickstart; registrar na seção "Validação" quantos dos 20
  cancelamentos bloquearam (meta ≥ 19) e quantas vezes houve bash com o arco (meta 0; SC-002)

**Checkpoint**: US1 e US2 funcionam juntas.

---

## Phase 5: User Story 4 - Magias equipadas voltam depois do modo arco (Priority: P2)

**Goal**: em qualquer saída do modo arco, cada magia que estava em uma mão volta para a mesma mão (research R10).

**Independent Test**: cenário 10 do quickstart (espada + magia em todas as formas de saída; magias nas duas mãos;
magia + escudo; magia de nível Master; pergaminho).

**Nota**: vem antes da US3 (também P2) porque o caso da magia da US3 depende dela. Não depende das US1 e US2: pode ser
feita logo depois da Phase 2.

### Implementation for User Story 4

- [X] T021 [US4] Em `BowModeController::EnterBowMode` (`src/input/ModeController.cpp`), antes de `SetPrevWeapons`:
  para cada mão, se `GetEquippedEntryData(hand)` for `nullptr` e `player->GetEquippedObject(hand)` for magia
  (`Is(RE::FormType::Spell)`), passar a magia como `base` daquela mão (`->As<RE::TESBoundObject>()`, `SpellItem`
  deriva de `MagicItem : TESBoundObject`) com `extra = nullptr`. Pergaminhos continuam vindo pela entrada do
  inventário. Logar uma linha por mão: `[Equip] enter capture hand=<right|left> kind=<item|spell|empty>
  form=<FormID hex|none> name='<nome>'` (contracts/debug-log.md, "Equipamento anterior com magias"; FR-013, FR-015)
- [X] T022 [P] [US4] Em `BowState::RestorePrevWeaponsAndAmmo` (`src/State/LoadoutRestore.cpp`): (a) para cada mão cuja
  base é magia (`Is(RE::FormType::Spell)`), pular `ResolveLiveExtra`/`FindAnyInstanceExtraForBase` e não chamar
  `EquipObject`; (b) trocar a condição de tirar o arco (`!rightBase && !leftBase`) por "nenhuma mão recebe item de
  inventário" (base nula ou magia nas duas), para o arco sair também quando só há magias; (c) depois dos itens de
  inventário, devolver as magias com `equipMgr->EquipSpell(player, spell, slot)` só se `player->HasSpell(spell)`:
  magia de uma mão (o slot da magia, `spell->GetEquipSlot()`, é o objeto padrão
  `BGSDefaultObjectManager::kEitherHandEquip`) → `slot` = objeto padrão `kRightHandEquip` ou `kLeftHandEquip`
  conforme a mão; magia de duas mãos (slot diferente de `kEitherHandEquip`) → uma única chamada com
  `spell->GetEquipSlot()`, mesmo que as duas mãos a tenham registrado. Obter os slots com
  `RE::BGSDefaultObjectManager::GetSingleton()->GetObject<RE::BGSEquipSlot>(...)`. Logar cada magia
  `[Equip] restore spell hand=<right|left|both> form=<FormID hex> name='<nome>' result=<equipped|not-known>` (FR-014,
  FR-015). O teste `hasSpell()` existente (desliga o Skip Equip Return com magia) continua como está
- [X] T023 [US4] Compilar a build debug sem erros e instalar no MO2
- [ ] T024 [US4] (usuário) Rodar o **cenário 10** do quickstart; registrar na seção "Validação" em quantas das 10
  entradas e saídas a espada e a magia voltaram às mãos certas (meta 10; SC-006) e o resultado dos passos 2–6. Se a
  magia se perder quando a arma volta no mesmo quadro, aplicar a mitigação do plan.md (Riscos) em
  `src/State/LoadoutRestore.cpp` e repetir

**Checkpoint**: magias voltam em todas as saídas; o caso da magia da US3 pode ser validado.

---

## Phase 6: User Story 3 - O botão usado decide a ação feita depois da saída (Priority: P2)

**Goal**: a mesma lógica cobre duas armas, magia, mãos vazias e controle, sem código específico para cada caso.
Depende da US4 para o caso da magia.

**Independent Test**: cenários 5 e 6 do quickstart.

### Implementation for User Story 3

- [ ] T025 [US3] (usuário) Rodar os **cenários 5 e 6** do quickstart (duas espadas, magia na esquerda, mãos vazias;
  com os gatilhos do controle: 20 cancelamentos por ataque, 20 por block e o passo de regressão com a opção
  desligada); registrar cada resultado e as contagens na seção "Validação"
- [ ] T026 [US3] Se algum caso de T025 falhar, analisar as linhas `[GraceCancel] wait` e `swallow` do log e corrigir em
  `src/input/ModeController.cpp` (regra de "pronto" para magia ou mãos vazias) ou `src/input/EventFilter.cpp`
  (remoção de eventos do controle); repetir o caso que falhou. Se tudo passar, marcar como concluída sem mudanças

**Checkpoint**: todas as histórias funcionam.

---

## Phase 6b: Correção após o primeiro teste no jogo (2026-12-10)

**Purpose**: o primeiro teste mostrou que o cancelamento funciona com os dois botões, mas nem o ataque nem o block
acontecem depois: o log tem `ready t=0`, porque no quadro da saída as mãos já informam a espada, o estado continua
`kDrawn` e a animação de equipar ainda não começou (research R4, "Correção após o primeiro teste"). O usuário também
definiu que um toque no botão de block só cancela o modo arco.

- [X] T033 [US2] Em `PumpPostExitAction` (`src/input/ModeController.cpp`), forma `Mirror` em `WaitingReady`: se o botão
  físico foi solto, descartar com `CancelPostExitAction("released")`, sem enviar nada (FR-004 revisto)
- [X] T034 [US1] Em `IsPostExitEquipmentReady` (`src/input/ModeController.cpp`) e `include/input/InputTiming.h`: nunca
  "pronto" antes de `kPostExitMinSettleMs` (100 ms); marcar `sawSwap` em `include/input/ModeController.h` quando
  `weaponState != kDrawn`, `IsEquipping` ou `IsUnequipping`; pronto = mãos certas, sem troca em andamento, e
  (`sawSwap` ou `kPostExitNoSwapSettleMs`, 350 ms); logar `sawSwap` na linha `wait` e os eventos de animação recebidos
  enquanto a ação espera (`[GraceCancel] anim ...`, `OnAnimEvent`)
- [X] T035 Compilar release e debug sem erros nem avisos e instalar a debug no MO2
- [X] T037 [US1] Em `IsPostExitEquipmentReady` e `OnAnimEvent` (`src/input/ModeController.cpp`) e
  `include/input/ModeController.h`: marcar `sawEquipOut` ao receber `WeapEquip_Out` ou `EnableBumper` em
  `WaitingReady`; "pronto" com mãos certas, `kDrawn` e `sawEquipOut`, sem esperar `IsEquipping` (o atraso de ~400 ms do
  teste de 17:25); `IsHandHolding` aceita escudo ou tocha numa mão esperada vazia (o `timeout` com escudo do mesmo
  teste); no `Mirror`, esperar `pendingFinalizeExtras == false` para bloquear com o escudo (research R4, "Segundo
  ajuste")
- [X] T038 Compilar release e debug sem erros nem avisos e instalar a debug no MO2
- [X] T039 [US1] Em `IsPostExitEquipmentReady` (`src/input/ModeController.cpp`): com arma de duas mãos, a mão esquerda
  esperada vazia vale como pronta quando segura a arma esperada na direita (o `timeout` do teste de 17:24 era o Iron
  Greatsword, não escudo). Em `ProcessSpecialEvents` e no novo `OnPostExitFreshPress` (`ModeController.cpp/.h`):
  clique novo antes de pronto substitui a ação pendente (`rearm`); clique novo do mesmo botão depois do `press` encerra
  a ação do mod e vai direto para o jogo (`superseded`) (research R4, "Terceiro ajuste")
- [X] T040 Compilar release e debug sem erros nem avisos e instalar a debug no MO2
- [ ] T036 (usuário) Repetir os **cenários 1 e 4** do quickstart (incluindo o passo 5 do cenário 4: toque rápido só
  cancela) e enviar o log; se ainda falhar, as linhas `wait` e `anim` mostram em que momento a arma fica pronta

---

## Phase 7: Polish & Cross-Cutting Concerns

- [X] T027 [P] Em `src/UI/UI_IntegratedBow.cpp`, trocar os textos padrão de `Item_CancelHoldExitDelayOnAttackPatch`
  para `Cancel hold exit delay on attack or block` e de `Item_CancelHoldExitDelayOnAttackPatch_Tip` para `In Hold +
  Auto Attack, after releasing the hotkey there is a short grace period before exiting. If you attack or block during
  that grace period (without re-holding the hotkey), bow mode ends immediately and your previous weapon performs that
  attack or block as soon as it is ready.` (research R8, FR-010). Não mudar as chaves
- [X] T028 [P] Em `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`, aplicar os mesmos dois textos de T027 nas
  linhas `Item_CancelHoldExitDelayOnAttackPatch=` e `Item_CancelHoldExitDelayOnAttackPatch_Tip=`
- [X] T029 Conferir com `grep` que não sobrou nenhuma referência a `PostExitAttack`, `PumpPostExitAttackTap`,
  `kPostExitAttack` ou `"Left Attack Attack/Block"` em `include/` e `src/`
- [X] T030 Compilar as builds **release** e **debug** sem erros nem avisos novos; confirmar que a release não grava
  nenhuma linha `[GraceCancel]` (os logs usam só `BOW_DEBUG_LOG`)
- [ ] T031 (usuário) Rodar os **cenários 7, 8 e 9** do quickstart (descarte, opção desligada, Toggle/Smart, voltar a
  segurar a hotkey no período de graça, Skip Equip Animation, SE e AE); registrar na seção "Validação"
- [ ] T032 Atualizar `**Status**` em `specs/003-fix-hold-exit-attack-block/spec.md` para `Implemented` quando T016,
  T020, T024, T025 e T031 tiverem passado

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: sem dependências.
- **Foundational (Phase 2)**: depende de T001. **T002 é portão**: T003–T008 só depois dele.
- **US1 (Phase 3)**: depende da Phase 2 inteira.
- **US2 (Phase 4)**: depende da US1 (usa o estado, a remoção de eventos e o `PumpPostExitAction` criados nela; só
  acrescenta a forma `Mirror`).
- **US4 (Phase 5)**: depende só da Phase 2 (e, no código, de nada das US1/US2). Pode ser feita antes, depois ou em
  paralelo com US1/US2; fica nesta posição por ser P2.
- **US3 (Phase 6)**: depende de US1, US2 e US4 (só validação e ajustes; o caso da magia precisa da US4).
- **Polish (Phase 7)**: T027 e T028 podem rodar a qualquer momento depois da Phase 2; T029–T032 no fim.

### Within Each User Story

- `ModeController.h` (T005) antes de qualquer mudança em `ModeController.cpp`, `EventFilter.cpp` e `InputHandler.cpp`.
- Em US1: T009 → T010 → T011 → T012 → T013 → T014 → T015 → T016. T009–T010 e T012–T014 mexem no mesmo arquivo e não
  rodam em paralelo.
- Em US4: T021 e T022 em arquivos diferentes (`ModeController.cpp` e `LoadoutRestore.cpp`) → T023 → T024.
- Build antes de cada validação no jogo.

### Parallel Opportunities

- T003 (`InputGate`) e T004 (`InputTiming.h`) em paralelo, depois do portão T002.
- T022 (`LoadoutRestore.cpp`) em paralelo com qualquer tarefa da US1/US2, que não mexem nesse arquivo.
- T027 (`UI_IntegratedBow.cpp`) e T028 (`IntegratedBow_Strings.txt`) em paralelo entre si e com qualquer fase a partir
  da Phase 3.
- Fora isso, quase tudo está em `src/input/ModeController.cpp`, então as histórias US1–US3 são sequenciais.

---

## Parallel Example: Phase 2

```text
Depois de T002 (portão):
  Task: "T003 Corrigir IsAttackEvent e criar IsLeftAttackEvent/IsRightAttackEvent em src/input/InputGate.cpp"
  Task: "T004 Trocar as constantes de tempo em include/input/InputTiming.h"
```

## Parallel Example: User Story 4

```text
Junto com a US1 ou a US2:
  Task: "T022 Devolver magias com EquipSpell em src/State/LoadoutRestore.cpp"
Depois que a tarefa da US1/US2 em ModeController.cpp terminar:
  Task: "T021 Registrar a magia de cada mão em EnterBowMode (src/input/ModeController.cpp)"
```

## Parallel Example: Polish

```text
  Task: "T027 Textos padrão da opção em src/UI/UI_IntegratedBow.cpp"
  Task: "T028 Mesmos textos em mod resources/SKSE/Plugins/IntegratedBow_Strings.txt"
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Phase 1 e Phase 2, incluindo o portão T002.
2. Phase 3 (US1).
3. **Parar e validar**: cenários 1–3. Já corrige o defeito "ataque depois da saída não acontece", e o block já deixa
   de fazer bash (sai do modo arco com um toque do botão esquerdo).

### Incremental Delivery

1. Base → US1 → validar (MVP).
2. US2 → validar: o block passa a segurar.
3. US4 → validar: magias voltam em todas as saídas.
4. US3 → validar com outros equipamentos, magia e controle.
5. Polish: texto da opção, builds finais e cenários de regressão.

---

## Validação

Preencher durante as tarefas **(usuário)**.

| Tarefa | Cenário | Resultado | Observações |
| --- | --- | --- | --- |
| T001 | Pré-requisitos | | save usado: |
| T002 | 0 | Portão aprovado pelo log | nome do evento de block: `Left Attack/Block` (mouse 1); ataque: `Right Attack/Block` (mouse 0). Fonte: `INTEGRATEDBOW.log` da build anterior, sessão de 2026-12-09 12:20 (53 e 54 eventos). Os passos 1–6 no jogo não foram refeitos: a perda do ataque foi relatada pelo usuário, e a perda da magia vem da leitura do código (R10); os cenários 1, 4 e 10 revalidam os três defeitos. |
| 1º teste | 1, 4 (2026-12-10 17:11) | Falhou | O cancelamento funcionou com os dois botões; o ataque e o block depois da saída não aconteceram. Log: `ready t=0` (corrigido em T033–T035). |
| 2º teste | 1 (2026-12-10 17:24–17:25) | Parcial | Espada: ataque saiu, mas com ~400 ms de atraso (`ready t=399`). Montante (duas mãos): `timeout`, sem ataque (`leftOK=0`), e os cliques seguintes engolidos por 3 s. Corrigido em T037–T040. |
| T036 | 1, 4 (após a correção) | | |
| T016 | 1, 2, 3 | | ataques em 20: ; maior `wait` (mãos OK) → `press`: |
| T020 | 4 | | blocks em 20: ; bash com arco: |
| T024 | 10 | | mãos certas em 10: ; passos 2–6: |
| T025 | 5, 6 | | controle — ataques em 20: ; blocks em 20: ; bash: |
| T031 | 7, 8, 9 | | |

## Notes

- [P] = arquivos diferentes, sem dependências.
- Commit depois de cada fase ou grupo lógico.
- Os logs novos usam só `BOW_DEBUG_LOG`, para a release ficar sem nenhum deles.
- Fora do escopo: o handler de `EnableBumper` marca "arco equipado" também quando a arma anterior termina de equipar
  (plan.md, Riscos). Se o cenário 7.3 mostrar efeito disso, abrir uma issue separada.
