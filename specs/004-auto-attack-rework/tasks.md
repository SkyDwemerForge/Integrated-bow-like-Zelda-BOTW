---

description: "Tarefas do rework do auto ataque: entrega direta ao AttackBlockHandler e confirmação pelo jogo"
---

# Tasks: Rework do auto ataque com entrega direta e confirmação pelo jogo

**Input**: Design documents from `/specs/004-auto-attack-rework/`

**Prerequisites**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [data-model.md](data-model.md),
[contracts/](contracts/), [quickstart.md](quickstart.md)

**Tests**: a spec não pede testes automatizados, e o projeto não tem infraestrutura para eles (research R15). A
verificação é por build (release e debug sem erros), pelo rastro da build debug
([contracts/debug-trace.md](contracts/debug-trace.md)) e pelos cenários no jogo do [quickstart.md](quickstart.md).
Tarefas marcadas **(usuário)** precisam do jogo e não podem ser automatizadas.

**Organization**: as tarefas são agrupadas por user story. A US1 termina com um **portão** (cenário 0) que confirma
as premissas da research antes de qualquer mudança de comportamento.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: pode rodar em paralelo (arquivos diferentes, sem dependência de tarefa incompleta)
- **[Story]**: a user story da tarefa (US1, US2, US3)

## Path Conventions

Projeto único: headers em `include/`, implementação em `src/`, includes a partir da raiz (ex.:
`"Input/Observation.h"`). O CMake pega arquivos novos sozinho (`GLOB_RECURSE CONFIGURE_DEPENDS` em
`cmake/CollectFiles.cmake`). Build pelos presets `debug` e `release` do `CMakePresets.json`, num Developer PowerShell
do Visual Studio (`cmake --preset <preset>` e `cmake --build build/<preset>`). Se o Ninja disser "no work to do",
copie `build\<preset>\INTEGRATEDBOW.dll` (e o `.pdb` na debug) para `D:\ModdingSkyrim\MO2\mods\INTEGRATEDBOW\SKSE\Plugins`.

Nomes usados abaixo vêm do [data-model.md](data-model.md): `AttackCommand`, `DeliveryOutcome`, `ActionResult`,
`Observation`, `ObservationQueue`, `DeliveryScope`, `AutoAttackState`, `AutoAttackAvailability`,
`PostExitActionState`. Garantias G1–G8 vêm de [contracts/attack-pipeline.md](contracts/attack-pipeline.md).

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: partir de uma base com a spec 003 concluída e com as duas builds funcionando.

- [X] T001 (usuário) Confirmar que a spec 003 está concluída e mesclada em `main`, e criar a branch
  `004-auto-attack-rework` a partir dela (`git switch -c 004-auto-attack-rework main`); levar para ela a pasta
  `specs/004-auto-attack-rework/`. O plano assume o `PostExitActionState` da 003 em `include/input/ModeController.h`.
- [X] T002 Compilar os presets `release` e `debug` sem mudanças e registrar o número de avisos de cada um na seção
  "Validação" no fim deste arquivo, como referência para "sem avisos novos".
- [X] T003 (usuário) Preparar o jogo conforme os pré-requisitos do [quickstart.md](quickstart.md) (modo Hold, Auto
  draw ligado, Sheathed delay 1,5 s, arco, flechas, espada, escudo, arma de duas mãos, besta, mouse e controle).

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: tipos, fila de observações, escopo de entrega e rastro, usados por todas as histórias.

**⚠️ CRITICAL**: nenhuma user story começa antes desta fase.

- [X] T004 [P] Criar `include/input/Observation.h` com: `enum class ObservationKind { Action, GraphNotify, Clip,
  Annotation }`; struct `Observation` com os campos comuns `frame` (`std::uint64_t`) e `threadIsMain` (`bool`) e os
  campos das variantes do data-model (Action: `ActionResult` + `commandId` "0 se `Unlinked`" + origem
  `mod|real|other`; GraphNotify: `event`, `accepted`, origem `mod(<id>)|real|external`; Clip: `name`, `phase`
  `Activate|Deactivate`; Annotation: `tag`, `duplicate`); `ActionResult` com `kind` `None|Refused|Accepted`,
  `action` (nome ou FormID), `animEvent`, `link` `InScope|LinkedLate|Unlinked`, `suppressed`; a classe
  `ObservationQueue` (singleton, `Push`, `Drain(std::vector<Observation>&)`, "Capacidade fixa (256). Se cheia,
  descarta a mais antiga e incrementa `dropped`"); e `DeliveryScope` (RAII) com `static CurrentCommandId()`,
  `static SuppressRelease()` e `static IsActive()` lidos de `thread_local`, mais `NowFrame()`.
- [X] T005 [P] Criar `include/input/BowTrace.h` e `src/input/BowTrace.cpp`: contador de quadros do mod
  (`BowTrace::BeginFrame()`, `BowTrace::Frame()`), id da thread principal gravado na primeira chamada de
  `BeginFrame`, `BowTrace::IsMainThread()`, e uma macro `BOW_TRACE(...)` que expande para `BOW_DEBUG_LOG("[Trace] f={} "
  ...)` só com `INTEGRATEDBOW_DEBUG` (vazia na release, como `BOW_DEBUG_LOG` em `include/PCH.h`).
- [X] T006 Implementar `src/input/Observation.cpp`: fila com `std::mutex` e buffer circular de 256 entradas; `Push`
  nunca aloca depois da inicialização; `Drain` troca o conteúdo sob o mutex e devolve `dropped` zerado; o
  `thread_local` do `DeliveryScope` e o construtor/destrutor que gravam e limpam id e `suppressRelease`. G3: se já
  houver escopo ativo, o construtor marca o escopo como inválido e registra `BOW_TRACE("deliver nested ...")`.
  Depende de T004.
- [X] T007 Criar `include/input/AttackDelivery.h` só com os tipos do data-model (sem implementação ainda):
  `AttackCommand` (`id` "crescente na sessão; nunca 0", `hand` `Right|Left`, `phase` `Press|Hold|Release` com "`Hold`
  só depois de um `Press` entregue da mesma mão", `origin` `AutoDraw|PostExit|Cancel`, `suppressRelease` "verdadeiro só
  em `origin = Cancel`", `frame`, `delivery`, `action`), `DeliveryOutcome` com os motivos `handler-unavailable`,
  `handler-disabled`, `fighting-disabled`, `menu`, `paused`, `cannot-process`, e `AutoAttackAvailability` com
  `handler`, `action`, `graph`, `clip`, `reason` e `IsAvailable()` = "os quatro verdadeiros". Depende de T004.
- [X] T008 Em `src/Hooks.cpp`, chamar `BowTrace::BeginFrame()` no início do `PollInputDevicesHook::thunk` (antes de
  qualquer outra lógica, inclusive quando `a_events` é nulo). Depende de T005.
- [X] T009 Compilar `debug` e `release` sem erros nem avisos novos (comparar com T002).

**Checkpoint**: base pronta; nada muda no comportamento do jogo.

---

## Phase 3: User Story 1 - Rastro de cada comando pelas etapas do jogo (Priority: P1) 🎯 MVP

**Goal**: observar as etapas 3 a 6 (ação, grafo, clip, anotação) para cada comando, com a entrega de hoje, sem mudar
o comportamento.

**Independent Test**: cenário 0 do [quickstart.md](quickstart.md): o rastro mostra, para armar e disparar, a ação, o
evento de grafo, o clip e a anotação, ligados ao comando; ataques com o mouse real aparecem como `src=real`; guardar a
arma aparece como `src=external`; a release não grava `[Trace]`.

### Implementation for User Story 1

- [X] T010 [US1] Criar `include/input/EngineObservers.h` e `src/input/EngineObservers.cpp` com o hook de
  `TESActionData::Process` (vfunc 0x05 de `RE::VTABLE_TESActionData[0]`, instalado com `REL::Relocation` +
  `write_vfunc`, guardando o original). O thunk chama o original **sempre** (a supressão da R6 entra só na T023),
  compara `source` com o jogador e, para outros atores, sai sem mais nada (G5). Para o jogador, monta `ActionResult`:
  `kind` (`Accepted` se o original devolveu `true`, senão `Refused`), nome da ação pelo `BGSDefaultObjectManager`
  (`kActionRightAttack`, `kActionRightRelease`, `kActionLeftAttack`, `kActionLeftRelease`, `kActionRightPowerAttack`,
  `kActionLeftPowerAttack`, `kActionDualAttack`; senão `0x<FormID>`), `animEvent` e `result` de `ActionOutput`,
  `link = InScope` com `commandId = DeliveryScope::CurrentCommandId()` se `DeliveryScope::IsActive()`, senão
  `Unlinked`; grava na `ObservationQueue`. Também marca, num `thread_local`, que um `Process` do jogador está em
  andamento (usado pela T011 para a origem `real`).
- [X] T011 [US1] Em `src/input/EngineObservers.cpp`, hook de `NotifyAnimationGraph` (vfunc 0x01 de
  `RE::VTABLE_PlayerCharacter[3]`, como no SkipEquipAnimation `src/hook.cpp`): chama o original sempre, devolve o
  mesmo resultado, e grava `GraphNotify` com o evento, o retorno e a origem `mod(<id>)` se dentro de um
  `DeliveryScope`, `real` se dentro de um `Process` do jogador fora de escopo, `external` nos outros casos.
- [X] T012 [US1] Em `src/input/EngineObservers.cpp`, hooks de `hkbClipGenerator::Activate` (0x04) e `Deactivate`
  (0x07) de `RE::VTABLE_hkbClipGenerator[0]`; **sem** hook de `Update` (research R8). O ator vem do contexto como no
  SkipEquipAnimation (`BShkbAnimationGraph` em `reinterpret_cast<const std::byte*>(a_context.character) - 0xC0`,
  campo `holder`); se não for o jogador, só chama o original. Para o jogador, grava `Clip` com `animationName` e a fase.
  Chama o original antes de gravar em `Activate` e depois de gravar em `Deactivate`.
- [X] T013 [US1] Em `src/input/EngineObservers.cpp`, função `RecordAnnotation(std::string_view tag)` que grava
  `Annotation`, com `duplicate = true` quando o mesmo tag já foi gravado no mesmo quadro (FR-009); e
  `EngineObservers::Install(AutoAttackAvailability&)`, que instala os quatro pontos e marca `action`, `graph` e
  `clip` conforme cada slot de vtable não nulo depois do `write_vfunc` (research R14).
- [X] T014 [US1] Em `src/input/InputHandler.cpp`, `HandleAnimEvent` passa a chamar `RecordAnnotation(tag)` antes de
  `OnAnimEvent` (comportamento de `OnAnimEvent` sem mudança).
- [X] T015 [US1] Em `src/Hooks.cpp`, chamar `EngineObservers::Install(...)` em `Hooks::Install_Hooks()`, depois dos
  hooks atuais, e guardar a `AutoAttackAvailability` num acessor global declarado em `include/input/AttackDelivery.h`
  (`GetAutoAttackAvailability()`). `handler` fica falso até a T025.
- [X] T016 [US1] Em `src/input/InputHandler.cpp`, no início de `ProcessBowLogic`, drenar a `ObservationQueue` e
  escrever cada observação no formato de [contracts/debug-trace.md](contracts/debug-trace.md) (linhas `action`,
  `notify`, `clip`, `anno`, `queue dropped`). Por enquanto só o rastro consome a fila.
- [X] T017 [US1] Em `src/input/ModeController.cpp`, sem mudar o envio: dar um id de comando (contador de
  `AttackCommand`) a cada `MakeAttackButtonEvent`/`SendPostExitButton` e registrar `BOW_TRACE("cmd={} deliver ... result=queued")`
  com mão, fase e origem, para que o cenário 0 possa ligar as ações por proximidade de quadro.
- [X] T018 [US1] Compilar `debug` e `release`; conferir que a release não contém a string `[Trace]`
  (`findstr /c:"[Trace]" build\release\INTEGRATEDBOW.dll` sem resultado).
- [X] T019 [US1] (usuário) **Portão**: rodar o **cenário 0** do quickstart e responder a tabela dele. Registrar as
  respostas na seção "Validação" e em `specs/004-auto-attack-rework/research.md` (R5a, R10), trocando cada
  "[verificar no cenário 0]" pelo resultado.
- [X] T020 [US1] **Só se o cenário 0 mostrar que as ações do input real não passam por `TESActionData::Process`
  (R5a)**: trocar o hook da T010 por um detour em `RELOCATION_ID(40551, 41557)` (`Hook::stl::write_detour`, como o
  `EquipObjectHook` em `src/Hooks.cpp`), mantendo o mesmo thunk e o mesmo `Observation`; repetir o passo 4 do cenário 0.

**Checkpoint**: rastro completo com a entrega de hoje; premissas confirmadas. Este é o MVP: já serve para diagnosticar
os defeitos atuais.

---

## Phase 4: User Story 2 - Auto Attack arma o arco de forma confiável (Priority: P1)

**Goal**: entregar os comandos direto ao `AttackBlockHandler` e controlar o auto ataque por uma máquina de estados
guiada por confirmações, sem vigia por tempo nem fila global.

**Independent Test**: cenários 1 e 2 do quickstart: 50 entradas com mouse e controle, arco arma em pelo menos 49,
novas tentativas só depois de sinal, nenhum `safety-limit`; falhas provocadas mostram etapa e motivo. (O cenário 7,
peça indisponível, saiu com a FR-019 em 2026-12-11, T057.)

### Implementation for User Story 2

- [X] T021 [US2] Implementar `src/input/AttackDelivery.cpp`: `Deliver(AttackCommand&)` faz as checagens da research
  R3 **nesta ordem** (`handler-unavailable`, `handler-disabled` via `IsInputEventHandlingEnabled()`,
  `fighting-disabled` via `RE::ControlMap::GetSingleton()->IsFightingControlsEnabled()`, `menu` via
  `InputGate::IsInputBlockedByMenus()`, `paused` via `RE::UI::GetSingleton()->GameIsPaused()`, `cannot-process` via
  `CanProcess`); se todas passarem, ajusta o `ButtonEvent` da mão (um por mão, criado uma vez com
  `RE::ButtonEvent::Create(kMouse, "Right Attack/Block"|"Left Attack/Block", 0|1, valor, heldSecs)` e reaproveitado),
  abre `DeliveryScope(cmd.id, cmd.suppressRelease)` e chama `attackBlockHandler->ProcessButton(ev,
  &PlayerControls::data)`. Grava `delivery` e registra a linha `deliver` do contrato (para `Hold`, só a primeira e a
  última da sequência). G1: nenhum caminho de `Deliver` usa a fila sintética.
- [X] T022 [US2] Em `src/input/AttackDelivery.cpp`, ligar ações a comandos: guardar os comandos entregues ainda sem
  ação; ao drenar a fila (T016), uma `Action` `InScope` preenche o comando do id; uma `Unlinked` do jogador cujo tipo
  bate com o esperado pelo comando pendente mais recente (`Press` → `*Attack`, `Release` → `*Release`), até o fim do
  quadro seguinte à entrega, vira `LinkedLate`; ao fim do quadro seguinte sem ação, `kind = None` e a linha
  `action none` (research R5, FR-006).
- [X] T023 [US2] Em `src/input/EngineObservers.cpp` (thunk da T010), aplicar a exceção da G4: se
  `DeliveryScope::SuppressRelease()` for verdadeiro e a ação do jogador for `RightRelease` ou `LeftRelease`, **não**
  chamar o original, devolver `false` e gravar `ActionResult` com `suppressed = true`. Em qualquer outro caso, o
  comportamento da T010 não muda.
- [X] T024 [US2] Em `include/input/InputTiming.h`, remover `kAutoDrawWatchdogMs` e acrescentar
  `inline constexpr std::uint64_t kArmSafetyLimitMs = 1000;` (research R11).
- [X] T025 [US2] Em `src/input/AttackDelivery.cpp`, `UpdateHandlerAvailability()`, chamada uma vez por quadro até o
  primeiro quadro com jogador carregado: marca `handler` quando `PlayerControls::GetSingleton()` e
  `attackBlockHandler` não forem nulos; registra a linha `availability` do contrato na primeira vez e sempre que
  mudar. Na build debug, ler `[Debug] SimulateUnavailablePiece` (ver T031) e forçar a peça indicada para falso.
  *Desfeita pela T057.*
- [X] T026 [US2] Criar `include/input/AutoAttackController.h` e `src/input/AutoAttackController.cpp` com
  `AutoAttackState` (`Idle`, `WaitingBow`, `Arming`, `Blocked`, `Drawn`, `Releasing`, `Cancelling`, `Unavailable`),
  os campos `state`, `commandId`, `enteredAtMs`, `lastRefusal`, `retries` ("só para o rastro; não há limite de
  contagem"), e as transições da tabela do [data-model.md](data-model.md) para Idle, WaitingBow, Arming, Blocked,
  Drawn e Releasing (Cancelling entra na US3). Toda transição registra a linha `auto <antes> -> <depois> why=...`.
  Regra: "o soltar só é entregue sem supressão no estado `Releasing`"; nos caminhos de menu, pausa, carregar save e
  troca de modo, o soltar vai com `suppressRelease = true` se houve `Press` (a supressão é feita pela T023, que vem
  antes desta tarefa).
- [X] T027 [US2] Em `src/input/AutoAttackController.cpp`, classificar recusas como na tabela da research R11
  (não entregue → permanente; nenhuma ação + troca de arma/arma não sacada/clip de equipar ativo → passageiro; nenhuma
  ação + `GetCurrentAmmo()` nulo → permanente; ação recusada → passageiro) e liberar **uma** nova tentativa por sinal
  de mudança de estado observado (fim de clip, anotação, `notify` aceito, mudança de `GetWeaponState()`, mudança de
  `GetAttackState()`, `IsEquipping`/`IsUnequipping` de 1 para 0), registrando `auto retry ... signal=...`. Sem sinal,
  nenhuma nova tentativa (G7). Limite de segurança: `kArmSafetyLimitMs` em Arming/Blocked/WaitingBow →
  `Idle` + linha `auto safety-limit` com `attackState` e `weaponState`.
- [X] T028 [US2] Em `src/input/AutoAttackController.cpp`, confirmações e interrupções (research R11): armado quando
  `RightAttack` aceito **e** (`GetAttackState()` em `kBowAttached`/`kBowDrawn` **ou** anotação `arrowAttach`);
  disparo quando `RightRelease` aceito **e** (`kBowReleased` **ou** `bowReset`); em `Drawn`, interrupção quando
  `GetAttackState()` volta a `kNone` sem soltar do mod, `WeaponSheathe`, ou o arco sai da mão direita → `Idle` sem
  entregar soltar, linha `auto interrupted cause=...`. Em `Drawn`, entregar `Hold` a cada quadro com `heldDownSecs`
  crescente (research R4). Estados lidos por `player->AsActorState()`. Besta (research R11): a recarga depois do
  disparo faz parte de `Releasing`; o controle só vai a `Idle` quando a recarga termina (o estado de ataque volta a
  `kNone` depois de `kBowReleased`) e nunca a trata como recusa ou interrupção.
- [X] T029 [US2] Em `include/input/ModeController.h` e `src/input/ModeController.cpp`, delegar o auto ataque ao
  `AutoAttackController`: apagar `AttackHoldState`/`attackHold_`, `PumpAttackHold`, `StartAutoAttackDraw`,
  `StopAutoAttackDraw` e `ScheduleAutoAttackDraw`; os pontos que os chamavam (`OnAnimEvent` em `EnableBumper` e
  `bowReset`, `OnKeyReleased`, a entrada no modo arco, a saída e o reset de modo) passam a avisar o controlador
  (hotkey segurada/solta, modo arco ativo/encerrado, reset). Manter `BowState::SetAutoAttackHeld` coerente com
  `state != Idle` enquanto outros arquivos o lerem.
- [X] T030 [US2] Em `src/input/InputHandler.cpp`, em `ProcessBowLogic`: depois de drenar a fila (T016), repassar as
  observações a `AttackDelivery` (T022) e ao `AutoAttackController`, chamar `UpdateHandlerAvailability()` (T025) e
  `AutoAttackController::Update(player, dt)`; remover a chamada `ctrl.PumpAttackHold(dt)`. Com
  `!GetAutoAttackAvailability().IsAvailable()`, o controlador fica em `Unavailable` e não entrega nada (G9). Filtro
  da release (plan, Performance Goals): acrescentar `ObservationQueue::SetAcceptingPlayerObservations(bool)` em
  `include/input/Observation.h`; sem `INTEGRATEDBOW_DEBUG`, os thunks de `src/input/EngineObservers.cpp` só gravam
  observações do jogador quando aceito; o controle liga o aceite quando há comando pendente, `PostExitActionState`
  fora de `Idle` ou `AutoAttackState` fora de `Idle`/`Unavailable`, e desliga quando nada disso vale. Na debug, o
  aceite fica sempre ligado (o rastro mostra tudo).
- [X] T031 [P] [US2] Em `include/config/Config.h` e `src/config/Config.cpp`, só na build debug
  (`#ifdef INTEGRATEDBOW_DEBUG`): ler `[Debug] SimulateUnavailablePiece` (`handler|action|graph|clip`, vazio por
  padrão) num campo `debugSimulateUnavailablePiece` (`std::string`). Não gravar essa chave no `Save`. *Desfeita pela
  T057.*
- [X] T032 [P] [US2] Em `src/UI/UI_IntegratedBow.cpp` (`DrawAutoDrawAndDelaySection`): quando
  `!GetAutoAttackAvailability().IsAvailable()`, desenhar o checkbox "Auto draw arrow" entre `ImGui::BeginDisabled()` e
  `ImGui::EndDisabled()`, sem alterar `cfg.autoDrawEnabled`, e mostrar na dica o texto
  `Item_AutoDrawEnabled_Unavailable` seguido de `reason`. Nenhuma notificação na tela (FR-019). *Desfeita pela T057.*
- [X] T033 [P] [US2] Em `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`, acrescentar
  `Item_AutoDrawEnabled_Unavailable=Auto draw is unavailable on this game version: a required game hook could not be
  installed. Check INTEGRATEDBOW.log.`, e usar o mesmo texto como padrão no `Strings::Get` da T032. *Desfeita pela
  T057.*
- [X] T034 [US2] Em `include/input/SyntheticInput.h` e `src/input/SyntheticInput.cpp`, apagar `MakeAttackButtonEvent`
  e `DispatchAttackButtonEvent` (FR-018, research R12); manter `MakeGenericButtonEvent`, `EnqueueSyntheticEvent` e
  `FlushSyntheticInput`, usados pelo replay da spec 002 e, até a T043, pelo `SendPostExitButton`. Remover a linha
  `result=queued` da T017 para o auto ataque.
- [X] T035 [US2] Compilar `debug` e `release` sem erros nem avisos novos; procurar referências restantes a
  `kAutoDrawWatchdogMs`, `PumpAttackHold`, `attackHold_` e `DispatchAttackButtonEvent` em `include/` e `src/` (devem
  ser zero).
- [X] T036 [US2] (usuário) Rodar o **cenário 1** do quickstart e, no primeiro armar, conferir `link=in-scope` (R5b)
  e, na metade do controle, que a entrega direta funciona (R1); registrar na seção "Validação" quantos dos 50
  armaram, quantas novas tentativas houve, se alguma veio sem sinal ou houve `safety-limit`, a maior diferença em
  quadros entre confirmação e transição (SC-004, passo 4) e o resultado das entradas com besta. Anotar R1, R5b e os
  estados da recarga da besta em `research.md`.
- [X] T037 [US2] (usuário) Rodar os **cenários 2 e 7** do quickstart; registrar na seção "Validação" a etapa e o
  motivo de cada falha provocada e o comportamento do menu com a peça simulada.
- [X] T038 [US2] Se T036 ou T037 falharem, analisar as linhas `[Trace] auto`, `deliver` e `action` e corrigir em
  `src/input/AutoAttackController.cpp` ou `src/input/AttackDelivery.cpp`; repetir o cenário que falhou.
- [X] T057 [US2] Remover a disponibilidade (FR-019 removida, clarificação de 2026-12-11): apagar
  `AutoAttackAvailability`, `GetAutoAttackAvailability()` e `UpdateHandlerAvailability()` de
  `include/input/AttackDelivery.h` e `src/input/AttackDelivery.cpp`; `EngineObservers::Install()` sem parâmetro
  (`src/input/EngineObservers.cpp`, `include/input/EngineObservers.h`, `src/Hooks.cpp`); o estado `Unavailable` de
  `AutoAttackController`; a checagem em `CanCancelBowMode` (`src/input/ModeController.cpp`); o checkbox desativado de
  `src/UI/UI_IntegratedBow.cpp` (volta ao da `main`); `debugSimulateUnavailablePiece` de `Config`; a chave
  `Item_AutoDrawEnabled_Unavailable` dos textos. As checagens de cada entrega (R3) ficam.

**Checkpoint**: auto ataque pela entrega direta, sem vigia nem fila global; US1 continua funcionando.

---

## Phase 5: User Story 3 - Ataque ou block real sai do modo arco, inclusive com o arco armado (Priority: P2)

**Goal**: no Hold com Auto Attack, ataque ou block real encerra o modo arco a qualquer momento, sem disparar; a ação
depois da saída usa a mesma entrega e confirmação; a opção da 003 é removida.

**Independent Test**: cenários 3, 4 e 6 do quickstart: com o arco armado, 20 cliques (10 ataque, 10 block) nunca
disparam e sempre encerram o modo arco, com a ação feita em pelo menos 19; os cenários da 003 dão resultados iguais
ou melhores; um INI antigo com a opção é aceito e a chave some.

### Implementation for User Story 3

- [X] T039 [US3] Em `src/input/ModeController.cpp` (`ProcessSpecialEvents`), trocar a condição do cancelamento: em
  vez de `cfg.cancelHoldExitDelayOnAttackPatch && IsInHoldAutoExitDelay()`, cancelar quando o modo for Hold com Auto
  Attack e o modo arco estiver ativo **ou** no período de graça, para todo pressionar de `InputGate::IsAttackEvent(ue)`
  (mouse ou controle), sem novo cancelamento enquanto houver um `PostExitActionState` pendente (FR-016, FR-023).
  Registrar a linha `cancel source=<R|L> device=... while=<estado do controlador|Grace>`. Ordem no quadro (spec, Edge
  Cases: "o clique vence"): o cancelamento é avaliado antes de processar a soltura da hotkey (`OnKeyReleased`) que
  chega no mesmo quadro; se houve cancelamento, a soltura não entrega o `Release` de disparo.
- [X] T040 [US3] Em `src/input/AutoAttackController.cpp`, transição para `Cancelling` a partir de `Drawn`, `Arming`,
  `Blocked` e `WaitingBow` (tabela do data-model): se houve `Press`, entregar `Release` com `origin = Cancel` e
  `suppressRelease = true`; em seguida pedir a saída com `ExitReason::AttackOrBlock` ao `BowModeController`;
  `Cancelling` → `Idle` quando a saída do modo arco terminar.
- [X] T041 [US3] Em `src/input/EventFilter.cpp`, estender o `ShouldSwallowButton` (`BowModeController`) para remover
  do jogo o clique real que cancelou com o arco ativo, do mesmo jeito que a 003 já faz no período de graça, até o
  botão físico ser solto (o jogo nunca recebe esse clique com o arco na mão; FR-016).
- [X] T042 [US3] Em `src/input/ModeController.cpp`, impedir que o modo arco volte enquanto a hotkey continuar
  segurada depois de um cancelamento com a hotkey pressionada: marcar `GetHotkeyRuntime().suppressUntilReleased = true`
  (o mesmo mecanismo já usado depois da saída) ao concluir a saída por `AttackOrBlock` com `hotkeyDown` (FR-022).
- [X] T043 [US3] Em `src/input/ModeController.cpp`, migrar a ação depois da saída: `SendPostExitButton` passa a montar
  um `AttackCommand` (`origin = PostExit`, mão do `PostExitActionState`) e chamar `AttackDelivery::Deliver`; cada
  `Press` espera o `ActionResult`; recusa passageira volta a `WaitingReady` e só tenta de novo depois de um sinal de
  mudança de estado (mesma regra da T027), dentro de `kPostExitReadyTimeoutMs`; recusa permanente descarta a ação.
  `kPostExitTapMs` continua definindo só a duração do toque. As linhas `[GraceCancel] press|release` passam a trazer
  `cmd=<id>`.
- [X] T044 [US3] Em `include/input/SyntheticInput.h` e `src/input/SyntheticInput.cpp`, depois da T043, confirmar que
  `MakeGenericButtonEvent`/`EnqueueSyntheticEvent` só são usados por `src/input/ReplayState.cpp` (G1); se sim, deixar
  um comentário de uma linha dizendo que a fila sintética serve só ao replay de input real.
- [X] T045 [P] [US3] Em `include/config/Config.h` e `src/config/Config.cpp`, remover `cancelHoldExitDelayOnAttackPatch`
  e a leitura da chave no `Load`; no `Save`, depois de reabrir o INI, chamar
  `ini.Delete("Patches", "CancelHoldExitDelayOnAttackPatch")` e não gravar mais a chave (research R13).
- [X] T046 [P] [US3] Em `src/UI/UI_IntegratedBow.cpp`, remover o checkbox e a dica da opção "Cancel hold exit delay
  on attack" (bloco que usa `cfg.cancelHoldExitDelayOnAttackPatch`); se a dica do modo Hold ou do Auto draw citar a
  opção, trocar por: ataque ou block encerra o modo arco a qualquer momento com Auto Attack.
- [X] T047 [P] [US3] Em `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`, apagar
  `Item_CancelHoldExitDelayOnAttackPatch` e `Item_CancelHoldExitDelayOnAttackPatch_Tip`, e ajustar a dica do Hold/Auto
  draw do mesmo jeito que a T046.
- [X] T048 [US3] Compilar `debug` e `release` sem erros nem avisos novos; procurar `cancelHoldExitDelayOnAttackPatch`
  em `include/` e `src/` (deve ser zero).
- [X] T049 [US3] (usuário) Rodar o **cenário 3** do quickstart; registrar na seção "Validação" quantos dos 20
  cliques dispararam flecha (esperado 0), em quantos o modo arco terminou e em quantos a ação aconteceu, e os passos 4
  (hotkey segurada) e 5 (durante o equipar).
- [X] T050 [US3] (usuário) Rodar os **cenários 4 e 6** do quickstart; registrar na seção "Validação" a comparação com
  os resultados da 003 e o resultado do INI antigo.
- [X] T051 [US3] Se T049 ou T050 falharem, analisar as linhas `cancel`, `action ... suppressed`, `[GraceCancel]` e
  `auto` e corrigir em `src/input/ModeController.cpp`, `src/input/AutoAttackController.cpp` ou
  `src/input/EngineObservers.cpp`; repetir o cenário que falhou.

**Checkpoint**: todas as histórias funcionando.

---

## Phase 6: Polish & Cross-Cutting Concerns

**Purpose**: matriz de edições, convivência, desempenho e fechamento.

- [X] T052 (usuário) Rodar o **cenário 5** do quickstart (SE 1.5.97 e AE, com e sem o SkipEquipAnimation);
  registrar na seção "Validação" o resultado das quatro combinações.
- [X] T053 (usuário) Rodar o **cenário 8** do quickstart na release (FPS sem e com o rework); registrar os números.
- [X] T054 Revisar `src/input/EngineObservers.cpp` contra as garantias G4 e G5: todo caminho de cada thunk chama a
  função anterior (exceto a supressão da T023) e, para outros atores, não aloca, não trava mutex e não formata texto.
- [X] T055 [P] Atualizar `specs/004-auto-attack-rework/research.md` com os resultados finais das premissas e, se a T020
  foi usada, registrar o detour como decisão em vigor em R5.
- [X] T056 Atualizar `**Status**` em `specs/004-auto-attack-rework/spec.md` para `Implemented` quando T036, T037,
  T049, T050, T052 e T053 estiverem registradas sem falha aberta.

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: T001 antes de tudo (a base precisa ter a 003). T002 e T003 depois.
- **Foundational (Phase 2)**: depende de T001. T004 e T005 em paralelo; T006 e T007 depois da T004; T008 depois da
  T005; T009 por último.
- **US1 (Phase 3)**: depende da Phase 2. **T019 é portão**: a US2 só começa depois dele (e da T020, se necessária).
- **US2 (Phase 4)**: depende da US1 (usa os observadores e a fila consumida em `ProcessBowLogic`).
- **US3 (Phase 5)**: depende da US2 (usa `AttackDelivery`, `AutoAttackController` e a regra de novas tentativas).
  T045–T047 (remoção da opção) só dependem da T039 e podem rodar em paralelo com T040–T044.
- **Polish (Phase 6)**: depois da US3.

### Within Each User Story

- US1: T010 → T011 → T012 → T013 (mesmo arquivo) → T014, T015, T016, T017 → T018 → T019 → (T020).
- US2: T021 → T022 (mesmo arquivo) → T023 (supressão, `EngineObservers.cpp`) → T025; T024 antes de T027; T026 → T027
  → T028 (mesmo arquivo) → T029 → T030 → T034 → T035 → T036/T037 → (T038). T031, T032 e T033 em paralelo com
  T026–T030.
- US3: T039 → T040 → T041 → T042 → T043 → T044 → T048 → T049/T050 → (T051).
- Build antes de cada validação no jogo.

### Parallel Opportunities

- T004 (`Observation.h`) e T005 (`BowTrace`).
- Na US2: T031 (`Config`), T032 (`UI_IntegratedBow.cpp`) e T033 (`IntegratedBow_Strings.txt`), entre si e com o
  trabalho em `AutoAttackController.cpp`.
- Na US3: T045 (`Config`), T046 (`UI_IntegratedBow.cpp`) e T047 (`IntegratedBow_Strings.txt`), entre si e com
  T040–T044.
- Fora isso, `ModeController.cpp`, `EngineObservers.cpp` e `AutoAttackController.cpp` concentram o trabalho, e as
  tarefas em cada um são sequenciais.

---

## Parallel Example: Phase 2

```text
  Task: "T004 Criar include/input/Observation.h (Observation, ObservationQueue, DeliveryScope)"
  Task: "T005 Criar include/input/BowTrace.h e src/input/BowTrace.cpp (contador de quadros, BOW_TRACE)"
```

## Parallel Example: User Story 2

```text
Junto com T026–T030 (AutoAttackController e ModeController):
  Task: "T031 [Debug] SimulateUnavailablePiece em include/config/Config.h e src/config/Config.cpp"
  Task: "T032 Auto draw desativado quando indisponível em src/UI/UI_IntegratedBow.cpp"
  Task: "T033 Item_AutoDrawEnabled_Unavailable em mod resources/SKSE/Plugins/IntegratedBow_Strings.txt"
```

## Parallel Example: User Story 3

```text
Depois da T039, junto com T040–T044:
  Task: "T045 Remover cancelHoldExitDelayOnAttackPatch em Config.h/Config.cpp e apagar a chave no Save"
  Task: "T046 Remover o checkbox da opção em src/UI/UI_IntegratedBow.cpp"
  Task: "T047 Remover os textos da opção em mod resources/SKSE/Plugins/IntegratedBow_Strings.txt"
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Phase 1 e Phase 2.
2. Phase 3 (US1): observação com a entrega de hoje.
3. **Parar no portão T019**: as respostas do cenário 0 decidem se o hook de ação fica (R5a) ou vira detour (T020) e
   confirmam as demais premissas.
4. O MVP já entrega valor: o rastro diagnostica os defeitos atuais sem mudar o jogo.

### Incremental Delivery

1. Setup + Foundational → base pronta, sem mudança de comportamento.
2. US1 → rastro e portão (MVP).
3. US2 → entrega direta e máquina de estados; validar cenários 1, 2 e 7.
4. US3 → clique real encerra o modo arco, ação depois da saída migrada, opção removida; validar cenários 3, 4 e 6.
5. Polish → matriz SE/AE e SkipEquipAnimation, desempenho, status.

---

## Validação

Preencher durante a implementação.

| Tarefa | Resultado |
|---|---|
| T002 avisos de referência | release 0, debug 0 (avisos do próprio projeto em build limpa, 2026-12-10). Base: branch `004-auto-attack-rework` criada a partir de `003-fix-hold-exit-attack-block` (a 003 tem o código pronto, mas ainda não foi mesclada em `main`; fazer rebase na `main` depois da mesclagem). |
| T019 cenário 0 (R5a, R10) | 1ª rodada (2026-12-10 22:36, AE 1.7.104, modo Smart, só mouse): **R5a não** — ataques de arco e espada geraram `notify attackStart/bowAttackStart/attackRelease`, mas o vfunc `TESActionData::Process` só viu 4× `0x000489F1 refused` (durante `weaponSwing`); nenhuma `RightAttack`/`RightRelease`. Por isso a T020 foi aplicada. **R10 inconclusivo**: tudo saiu `main=0`, inclusive notify de ataque; falta saber se o hook de input roda na thread principal (rastro agora grava `tid=`). Eventos do arco: notify `bowAttackStart`, `attackRelease`; anotações `bowDrawStart`, `arrowAttach`, `arrowRelease`, `bowReset`. Guardar/sacar: `WeapEquip`/`Unequip` `src=external` ✓. 2ª rodada (22:56, com vfunc e detour juntos): o detour vê `RightAttack` (`bowAttackStart`/`attackStart`), `RightRelease` (`attackRelease`), `RightPowerAttack` recusado (ruído do botão segurado com arco), `WeapEquip`, `Unequip`, todas `src=real`; o vfunc só viu as mesmas 4× `0x000489F1` que o detour também viu → **T020 aplicada, vfunc removido**. **R10**: o hook de input e as observações rodam num grupo de 6 threads que muda quase a cada quadro; não há thread principal fixa; `main=` redefinido como "thread do hook de input deste quadro" e linhas com `tid=`. Ações do input real são síncronas dentro do repasse do input. Research R5, R6, R7, R10, R11 atualizadas. |
| T035 build US2 | release 0 erros / 0 avisos do projeto, debug 0 / 0 (2026-12-10 23:11; um C4100 em `CheckSafetyLimit` no release corrigido antes). Nenhuma referência a `kAutoDrawWatchdogMs`, `PumpAttackHold`, `attackHold_`, `DispatchAttackButtonEvent`, `MakeAttackButtonEvent` em `include/` e `src/`. DLL release sem `[Trace]`. A linha de disponibilidade virou `[AutoAttack] availability` (nível info, também no release); contrato e quickstart atualizados. Acrescentado `kReleaseSafetyLimitMs = 3000` para `Releasing` (research R11). |
| T036 cenário 1 (R1, R5b, armou X/50, novas tentativas, safety-limit, SC-004, besta) | 2026-12-10 23:20–23:26, Hold. 24 tentativas (15 no mouse, 9 no controle; 12 com Enhanced Stalhrim Crossbow, 12 com Long Bow; várias logo depois de trocar de arma). **22/24 armaram e dispararam**, todas as 9 no controle → **R1 sim**. Todas as ações do mod com `link=in-scope` → **R5b sim**. As 2 falhas foram munição que a arma não aceita: besta na primeira entrada (`RightAttack -> refused`, nenhum sinal por 30 quadros, `safety-limit`) e Long Bow com `Steel Bolt` equipado vindo da besta (15 recusas, 14 `auto retry` a cada virada de câmera, até soltar a hotkey). Corrigido: `HasUsableAmmo` (nenhuma munição, ou virote com arco, ou flecha com besta) checado antes do Press e na recusa → `no-ammo` permanente, sem novas tentativas (research R11). Sem `auto interrupted`; recarga da besta sem recusa (`fired` 60–84 quadros depois do release aceito). SC-004: `arrowAttach` → `Drawn` em 1 quadro (11/11); na besta, o estado do ataque é lido a cada quadro. |
| T037 cenários 2 e 7 | 1ª rodada (2026-12-10 23:57, INI em `Mode = Smart`). Cenário 2: sem munição 2× → `WaitingBow -> Idle why=no-ammo`, sem `deliver` ✓; `DisablePlayerControls` 3× → `not-delivered reason=fighting-disabled` ✓; kill move do jogo com o arco armado → `interrupted cause=attack-state-none`, sem disparo, novas tentativas só depois de anotação ✓; stagger não testado (sem mod de stagger). **Menu 3× ✗**: o soltar com supressão saía `not-delivered reason=menu` e a soltura da hotkey durante o menu era descartada (`OnHotkeyAcceptedReleased blocked=true`, comportamento da `main`): ao fechar o menu o arco seguia puxado sem nada pressionado. Corrigido: `auto owed-release` (o soltar sai ao fechar o menu) e `mode release-over-menu` (Hold, e Smart depois de segurar). Cenário 7: a linha mostrou `action=1 reason=-`, a simulação não foi aplicada; o log agora mostra o INI lido e o valor da chave, e a comparação ignora maiúsculas. Repetir menu e cenário 7. 2ª rodada (2026-12-11 00:23): o soltar devido saiu ao fechar o menu, mas o soltar com supressão não desfaz a animação de arco armado → decisão: o menu **pausa** o controle (spec Edge Cases, data-model, research R6). 3ª rodada (01:57): menu ✓ (hotkey segurada: segue armado, `resumed ... hotkey=1`, soltar dispara; solta durante o menu: `release-over-menu` e dispara ao fechar). Stagger 4× (Modern Stagger Lock): `interrupted cause=attack-state-none`, nenhum disparo ✓; no stagger grande, as novas tentativas pararam sem sinal por 1 s e o `safety-limit` travou o rearmar até soltar a hotkey ✗ → corrigido: o limite de armar não corre enquanto o jogo segura o personagem (stagger, recuo, derrubado, kill move), e o fim disso é o sinal `game-hold-end` (research R11). Pendente: stagger grande de novo. **Cenário 7 adiado** por decisão do usuário (2026-12-11); fica para a fase de Polish. Cenário 7 removido com a FR-019 (2026-12-11, T057). |
| T048 build US3 | 2026-12-11: release 0 erros / 0 avisos do projeto, debug 0 / 0 (um C4189 no release corrigido antes). Zero referências a `cancelHoldExitDelayOnAttackPatch` em `include/` e `src/`; a chave do INI só aparece no `ini.Delete` do `Save`. Também removida do `mod resources/SKSE/Plugins/IntegratedBow.ini` de exemplo. A fila sintética ficou só para o replay (`ReplayState.cpp`, T044). |
| T049 cenário 3 | 1ª rodada (2026-12-11 02:16, `Mode = Smart` segurando, só mouse, mãos vazias na 1ª e espada nas outras). 10 cancelamentos (4 ataque e 3 block com o arco armado, 2 em `Releasing`, 1 no período de graça): **nenhuma flecha disparada pelo clique** (todo `origin=Cancel` com `suppress=1` → `RightRelease -> suppressed`); modo arco terminou nos 10; **ação feita nos 10** (ataque: `RightAttack -> accepted` com `attackStart`/`AttackStartH2HRight`; block: `LeftAttack -> accepted` com `blockStart`, solto com `LeftRelease`/`blockStop`). Passo 4 ✓: com a hotkey segurada depois do cancelamento, `Tick: suppressed` e o modo arco só voltou depois de soltar e apertar de novo (10/10). Achado: com arma corpo a corpo (e mãos vazias), o `RightAttack` não sai no Press, sai no primeiro Hold; o Press fica `action=none`, e por isso "nenhuma ação" no Press conta como feito (research R11). Faltam: passo 5 (durante o equipar), passo 6 (soltar e clicar no mesmo quadro), controle, e completar 20 cliques. 2ª rodada (2026-12-11 03:09): passo 5 ✓ (clique em `WaitingBow` durante o equipar: `cancel ... while=WaitingBow`, `[GraceCancel] press ... action=accepted`), mais 1 cancelamento em `Releasing` ✓. Stagger longo (Modern Stagger Lock) ✓: sem `safety-limit`; em um, novas tentativas até o arco voltar a armar (`retry ... signal=clip-end` → `Drawn`); no outro, emendado com kill move, tentativas recusadas até soltar a hotkey. Ativar o arco durante o equipar do escudo ✗: `auto safety-limit state=WaitingBow weaponState=2` em 1 s; o jogo ficou em `kDrawing` 2,7 s sem evento e o arco só ficou pronto depois, com o controle travado até soltar. Corrigido: sacar/equipar em curso também mantém a espera (research R11). Repetir: ativar o arco durante o equipar. **Encerrada em 2026-12-11** pelo usuário: a validação registrada basta (passos 6, controle e os 20 cliques não serão rodados). |
| T050 cenários 4 e 6 | 1ª rodada (02:16). Cenário 6 ✓: a opção não aparece no menu e a chave sumiu do INI ao salvar. Cenário 4 parcial: 3 cancelamentos depois de soltar a hotkey (`while=Grace`/`Releasing`), todos com a ação aceita e `cmd=` nas linhas `[GraceCancel] press|release`; faltam os cenários 1–6 da 003 completos. Também removido `NoLeftBlockPatch` (chave que nenhum código lê) do INI de exemplo, e o `Save` passa a apagá-la de INIs antigos. **Problema em aberto, anterior à 004** (também na `main`, fora do escopo): com espada e escudo, sair do modo arco com o arco sacado deixa o escudo equipado (block funciona) mas invisível; o mod só equipa espada e munição, quem põe o escudo de volta é o jogo. Não acontece com a saída de arma guardada nem na troca pelo favoritos. Descartados: `SkipEquipReturnToMeleePatch` (desligado, continua) e `Actor::Update3DModel()` 0,4 s depois da troca com o escudo equipado (log 03:38, `worn=1`, continua). Desequipar e reequipar à mão resolve. **Encerrada em 2026-12-11** pelo usuário, com o que já foi registrado; sem falha aberta da 004 (T051 sem pendência). |
| T054 revisão G4/G5 | 2026-12-11. `ActionPerformDetour`: outro ator só compara ponteiro e chama o original; no jogador, o único caminho que não chama o original é o soltar com supressão dentro do escopo (T023). `NotifyAnimationGraphHook` e `ClipActivateHook` chamam o original antes de olhar o ator; `ClipDeactivateHook` registra e chama o original em todo caminho. Para outros atores nenhum deles aloca, trava mutex ou formata texto (só comparação de ponteiro, e no clip a conta de endereço do `hkbCharacter`). O mutex de `RecentAnnotations` só roda para anotações do jogador. Sem mudança. |
| T055 research | 2026-12-11: R1, R5 (b) e a besta (R11) marcados como confirmados no cenário 1; o detour da T020 registrado como decisão em vigor da R5 (já estava desde o cenário 0). |
| T052 cenário 5 | **Encerrada em 2026-12-11** pelo usuário sem rodar a matriz. Testado só no AE 1.7.104, com os patches de pular animação do próprio mod; SE 1.5.97 e o SkipEquipAnimation não foram testados. |
| T053 cenário 8 | **Encerrada em 2026-12-11** pelo usuário sem medir FPS. A release só registra observações do jogador enquanto um controle precisa delas (T030), e a revisão da T054 confirmou que os hooks não alocam, não travam e não formatam texto para outros atores. |
| T056 status | 2026-12-11: `spec.md` em `Implemented`. Em aberto fora do escopo: escudo invisível ao sair com o arco sacado (anterior à 004, ver linha da T050). A correção do `WaitingBow` durante o equipar (T049, 2ª rodada) ainda não foi repetida no jogo. |
| T052 cenário 5 | |
| T053 cenário 8 | |

---

## Notes

- [P] = arquivos diferentes, sem dependência de tarefa incompleta.
- Commitar ao fim de cada tarefa ou grupo lógico.
- Parar em cada checkpoint para validar a história.
- Nenhuma tarefa coloca comandos do mod na fila global depois da T034 (G1); o replay da spec 002 continua.
