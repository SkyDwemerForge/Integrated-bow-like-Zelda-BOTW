---

description: "Task list for spec 008: recarga da besta só ao segurar a hotkey de novo (Hold + Auto Attack)"
---

# Tasks: Recarga da besta só ao segurar a hotkey de novo (Hold + Auto Attack)

**Input**: Design documents from `specs/008-crossbow-reload-on-hold/`

**Prerequisites**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [data-model.md](data-model.md),
[contracts/](contracts/), [quickstart.md](quickstart.md)

**Tests**: a spec não pede testes automatizados e o repo não tem (research R9). A validação de cada história é pelo
[quickstart.md](quickstart.md), na build debug, lendo as linhas de [contracts/debug-trace.md](contracts/debug-trace.md).

**Organization**: tarefas agrupadas por história da spec. US1 = disparo sem recarga no período de graça (P1), US2 =
segurar a hotkey de novo recarrega e arma (P1), US3 = os outros modos e o arco continuam iguais (P2).

## Format: `[ID] [P?] [Story] Description`

- **[P]**: pode rodar em paralelo (arquivos diferentes, sem dependência de tarefa incompleta)
- **[Story]**: história a que a tarefa pertence (US1…US3)
- Caminhos relativos à raiz do repo. Os includes do código usam `Input/…`; a pasta no disco é `include/input`.

## Regras gerais para toda tarefa

- Rastro só com `BOW_TRACE` (vazio na release), no formato de [contracts/debug-trace.md](contracts/debug-trace.md).
- Controle só na thread principal, dentro do `ProcessBowLogic` (spec 004, G6). Nenhum hook novo.
- Todo caminho novo só roda com `InCrossbowScope()` verdadeiro (contrato G9). Fora disso, o código da spec 004 segue
  igual.
- Nenhuma opção nova no INI, no menu ou em `IntegratedBow_Strings.txt`.
- Build: `cmake --preset release; cmake --build build/release` e depois `cmake --preset debug; cmake --build build/debug`,
  nesta ordem, para o MO2 usar a debug (a última build instalada é a que vale).

---

## Phase 1: Setup (portão no jogo)

**Purpose**: descobrir no jogo qual evento interrompe o clip de disparo da besta, antes de qualquer código (research R3)

- [X] T001 Rodar o cenário 0 de [quickstart.md](quickstart.md) com a build debug atual: testar `player.sae attackStop`, `player.sae IdleStop` e `player.sae IdleForceDefaultState` logo depois do virote sair, e `player.sae reloadStart` com a besta sacada e sem virote. Anotar em [research.md](research.md) (R3, seção "Resultado do cenário 0", com data e trechos do log) qual candidato cumpriu os quatro critérios: o clip de disparo para; a besta continua sacada (sem `WeaponSheathe`, `GetWeaponState()` em `kDrawn`); `GetAttackState()` volta para `kNone` em até 3 quadros; `reloadStart` em seguida toca a recarga completa e `crossbowAttackStart` arma. Conferir no log a ordem entre a linha `notify '<candidato>'` e a anotação `arrowAttach` do disparo: se o console abriu **depois** de `arrowAttach`, o candidato foi testado num ponto do clip diferente do que o código usa (logo depois de `arrowRelease`), e o resultado vale só como indício; anotar isso na research, e a confirmação definitiva passa a ser o T015. **Se nenhum candidato passar, parar aqui** e levar ao usuário o plano B (só a FR-009: fase 2 sem as partes de interrupção, sem US1/US2), porque ele muda a spec

**Checkpoint**: evento de interrupção escolhido (ou plano B aprovado pelo usuário)

---

## Phase 2: Foundational (base comum)

**Purpose**: constantes, envio de evento de grafo, estado novo e sinais. Bloqueia US1 e US2.

- [X] T002 [P] Em `include/input/InputTiming.h`, acrescentar `inline constexpr std::string_view kCrossbowInterruptEvent = "<evento escolhido no T001>";`, `inline constexpr std::string_view kCrossbowReloadEvent = "reloadStart";` e `inline constexpr std::uint64_t kReloadSafetyLimitMs = 3000;`, cada um com um comentário apontando para a research (R3, R2) e o contrato [contracts/graph-events.md](contracts/graph-events.md) (incluir `<string_view>` se faltar). **No plano B** (nenhum candidato passou no T001), nenhuma das três constantes entra: sem interrupção e sem recarga feita pelo mod, nada as usa. Nesse caso a fase 2 fica com T004 (só `gameReloading_` e `IsCrossbowReloading`), T005 (só `InCrossbowScope` e `IsCrossbowReloading`), T009, T010 e T011
- [X] T003 [P] Em `include/input/AttackDelivery.h` e `src/input/AttackDelivery.cpp`, criar `struct GraphCommand { std::uint32_t id = 0; bool accepted = false; };` e `GraphCommand SendGraphEvent(RE::PlayerCharacter* player, std::string_view a_event, std::string_view a_why)`: pega `NextAttackCommandId()`, abre `DeliveryScope scope(id, false)` (para o hook de `NotifyAnimationGraph` gravar `src=mod(<id>)`), chama `player->NotifyAnimationGraph(RE::BSFixedString(a_event))`, fecha o escopo e grava `[Trace] f=<n> cmd=<id> graph '<evento>' why=<a_why> result=<1|0>`. Com `player` nulo ou escopo inválido, devolve `accepted=false` sem chamar o grafo. Não usa a fila global de input nem o `AttackBlockHandler` (G1). Em `src/input/EngineObservers.cpp`, `RecordClip`: gravar também quando `DeliveryScope::IsActive()` (como o hook de grafo já faz) e, nesse caso, preencher `obs.commandId = DeliveryScope::CurrentCommandId()` e `obs.source = ObservationSource::Mod`. O escopo é `thread_local` e o grafo ativa o clip de forma síncrona dentro do `NotifyAnimationGraph`, na mesma thread (rastro de 2026-12-11, quadro 4558: clip e notify com o mesmo `tid`), então o clip de recarga sai marcado com o id do comando (research R2)
- [X] T004 Em `include/input/AutoAttackController.h`: acrescentar `Reloading` ao `enum class AutoAttackState` (depois de `Releasing`); os campos `bool reloadDeferred_ = false;`, `bool interruptSent_ = false;`, `bool interruptAccepted_ = false;`, `std::uint32_t reloadCommandId_ = 0;`, `bool reloadClipSeen_ = false;`, `FixedText reloadClipName_;`, `bool gameReloading_ = false;`, `std::uint64_t holdStartFrame_ = 0;` (quadro em que a hotkey foi segurada, gravado na transição `Idle -> WaitingBow why=hotkey`, para a linha `reload start` da FR-011); em `FrameSignals`, `bool arrowRelease = false;`, `bool reloadClipStarted = false;`, `bool reloadClipEnded = false;`; os métodos públicos `[[nodiscard]] bool IsCrossbowReloading() const noexcept;` (data-model: `state_ == Reloading`, ou `gameReloading_`) e privados `[[nodiscard]] static bool InCrossbowScope(RE::PlayerCharacter* player);`, `void SetReloadDeferred(bool deferred, std::string_view why);`, `void UpdateReloading(RE::PlayerCharacter* player);` e `bool StartArming(RE::PlayerCharacter* player);` (o Press de armar que hoje está no fim de `UpdateWaitingBow`, extraído para ser reaproveitado)
- [X] T005 Em `src/input/AutoAttackController.cpp`: `AutoAttackStateName` devolve `"Reloading"`; `InCrossbowScope` = `BowModeController::Get().Mode().holdMode && IsAutoDrawEnabled() && BowState::IsUsingBow()` e a arma da mão direita é `TESObjectWEAP` com `IsCrossbow()` (data-model, "Escopo da regra"); `SetReloadDeferred` só grava `[Trace] f=<n> reload deferred=<0|1> why=<why>` quando o valor muda ou quando `why` é um dos motivos de "disparo terminou sem adiar" (`no-ammo`, `arrowAttach-first`, `interrupt-refused`); os motivos válidos são exatamente os de [contracts/debug-trace.md](contracts/debug-trace.md); `IsCrossbowReloading` conforme T004; extrair `StartArming` do fim de `UpdateWaitingBow` sem mudar o comportamento atual (checagem `HasUsableAmmo`, `DeliverPress`, `Enter(Arming, "bow-ready")`)
- [X] T006 Em `AutoAttackController::OnObservations` (`src/input/AutoAttackController.cpp`): anotação `arrowRelease` liga `signals_.arrowRelease`; um `Clip` `Activate` com `source == Mod` e `commandId == reloadCommandId_` (marcado pelo `RecordClip` do T003), com `reloadCommandId_ != 0` e `reloadClipName_` ainda vazio, guarda o nome em `reloadClipName_`, liga `reloadClipSeen_` e `signals_.reloadClipStarted`; um `Clip` `Deactivate` com esse mesmo nome, com `reloadClipSeen_`, liga `signals_.reloadClipEnded`. A ordem das observações dentro do quadro não importa: o clip é reconhecido pelo id do comando, não por ser o primeiro do quadro nem pelo nome `CrossBow_Reload.hkx` (research R2). Se o grafo só ativar o clip num quadro seguinte (fora do escopo), nenhum clip é marcado e o fim da recarga fica com o estado de ataque voltando a `kNone` depois de `arrowAttach`, ou com o limite de segurança (T017, T018)
- [X] T007 Em `src/input/AutoAttackController.cpp`, `Enter`: ao entrar em `Releasing`, zerar `interruptSent_`, `interruptAccepted_` e `gameReloading_`; ao sair de `Releasing` para qualquer estado, zerar `gameReloading_`; ao entrar em `Reloading`, zerar `reloadClipSeen_` e `reloadClipName_` (o `reloadCommandId_` já foi gravado antes do `Enter`, T016); ao sair de `Reloading`, zerar `reloadCommandId_`, `reloadClipSeen_` e `reloadClipName_`; na transição `Idle -> WaitingBow`, gravar `holdStartFrame_ = NowFrame()`
- [X] T008 Em `AutoAttackController::Update` (`src/input/AutoAttackController.cpp`), acrescentar `case AutoAttackState::Reloading: UpdateReloading(player); break;` (implementação vazia por enquanto, preenchida no T017)
- [X] T009 FR-009 / G12 em `src/input/ModeController.cpp`, `BowModeController::IsExitDelayReady(float dt)`: só somar `dt * 1000` a `exit_.delayTimer` quando `!AutoAttackController::Get().IsCrossbowReloading()`. Gravar `[Trace] f=<n> grace hold reason=<reloading|game-reload> timerMs=<n>` no primeiro quadro parado (`reloading` para `Reloading`, `game-reload` para `gameReloading_`) e `[Trace] f=<n> grace resume timerMs=<n>` no primeiro quadro em que volta a andar (um `bool graceHeld_` novo em `include/input/ModeController.h`, zerado em `ResetExitState`). `IsInHoldAutoExitDelay()` não muda (FR-010)
- [X] T010 Em `AutoAttackController::UpdateReleasing` (`src/input/AutoAttackController.cpp`): com `InCrossbowScope(player)`, `signals_.arrowAttach` com `!interruptAccepted_` liga `gameReloading_` (a recarga do jogo dentro do clip de disparo, research R4/R5). A condição é "sem interrupção **aceita**", não "sem interrupção mandada": se o grafo recusar a interrupção (T012, `interrupt-refused`), a recarga do jogo continua e o período de graça precisa esperar por ela do mesmo jeito (FR-009)
- [X] T011 Build release e debug sem erros nem avisos novos (comandos nas Regras gerais)

**Checkpoint**: base pronta. Com só esta fase, o período de graça já não termina no meio da recarga do jogo (é o plano B)

**Progresso (2026-12-11)**: T001 deu `attackStop` (research R3, "Resultado do cenário 0"). Fase 2 completa; release e
debug compilam sem avisos. Uma diferença de assinatura: `StartArming(player, why)` recebe o motivo da transição
(`bow-ready`, `reload-refused`, `reloaded`), para não repetir o `Enter` em quem chama. O descarte por troca de arma ou
fim do modo arco fica em `DiscardStaleReload`, chamado no começo do `Update` (T014), e também tira o controle de
`Reloading`.

---

## Phase 3: User Story 1 - Disparar com a besta sem recarga durante o período de graça (Priority: P1) 🎯 MVP

**Goal**: depois do disparo com a besta no Hold com Auto Attack, a recarga não começa; o período de graça corre com o
personagem livre; sem a hotkey, o modo arco sai sem cortar animação.

**Independent Test**: cenário 1 do [quickstart.md](quickstart.md) (20 disparos sem segurar a hotkey de novo) e
cenários 4a e 5.

- [X] T012 [US1] Em `AutoAttackController::UpdateReleasing` (`src/input/AutoAttackController.cpp`), antes da checagem de `fired`: com `InCrossbowScope(player)`, `signals_.arrowRelease`, `!interruptSent_` e `!signals_.arrowAttach` (G10), chamar `AttackDelivery::SendGraphEvent(player, kCrossbowInterruptEvent, "crossbow-interrupt")`, ligar `interruptSent_` e copiar o `accepted` do resultado para `interruptAccepted_`. Se o grafo recusar, `SetReloadDeferred(false, "interrupt-refused")` e seguir o fluxo atual (recarga do jogo, T010). Se `arrowAttach` chegar sem interrupção mandada, `SetReloadDeferred(false, "arrowAttach-first")`
- [X] T013 [US1] Ainda em `UpdateReleasing`, **antes** da regra atual de `fired`: com `interruptAccepted_` e `AttackState(player) == ATTACK::kNone`, `Enter(AutoAttackState::Idle, "reload-deferred")`, `SetReloadDeferred(HasUsableAmmo(player), HasUsableAmmo(player) ? "interrupted" : "no-ammo")` (research R8: sem munição não há recarga a adiar) e `return`. A ordem importa: depois da interrupção, `kNone` também satisfaz `sawReleased_ && kNone`, e se a regra de `fired` vier primeiro a transição sai como `why=fired` e `reloadDeferred_` nunca liga. A regra de `fired` (`bowReset` ou `sawReleased_ && kNone`) fica igual para todos os outros casos; o limite `kReleaseSafetyLimitMs` continua cobrindo o caso de `kNone` nunca chegar
- [X] T014 [US1] Descarte da recarga adiada (FR-008, research R7) em `src/input/AutoAttackController.cpp`: `SetReloadDeferred(false, "cancel")` em `BeginCancel`; `"reset"` quando `Update` trata `resetRequested_`; `"safety-limit"` em `CheckSafetyLimit` antes do `LeaveToIdle`; e, no começo de `Update` (depois de `ReadStateSignals`), `"exit"` quando `reloadDeferred_ && !BowState::IsUsingBow()` e `"weapon-changed"` quando `reloadDeferred_` e a mão direita deixou de ter uma besta. Em `Idle` com `reloadDeferred_` o controle só espera a hotkey ou o fim do modo arco (sem entregar nada)
- [ ] T015 [US1] Build debug e rodar os cenários 1, 4a e 5 de [quickstart.md](quickstart.md); conferir no log `graph '<evento>' why=crossbow-interrupt result=1`, `reload deferred=1 why=interrupted`, `auto Releasing -> Idle why=reload-deferred`, `reload deferred=0 why=cancel` e `why=no-ammo`

**Checkpoint**: US1 funciona sozinha. Sem a US2, segurar a hotkey de novo arma a besta sem recarga visível (o jogo
aceita o `RightAttack`); isso é esperado até a fase seguinte

---

## Phase 4: User Story 2 - Segurar a hotkey de novo recarrega e arma (Priority: P1)

**Goal**: com a recarga adiada, segurar a hotkey no período de graça faz a recarga e depois arma; uma recarga por
disparo; soltar no meio termina a recarga sem disparar, e o período de graça só conta depois dela.

**Independent Test**: cenários 2, 3 e 4b do [quickstart.md](quickstart.md).

- [X] T016 [US2] Em `AutoAttackController::UpdateWaitingBow` (`src/input/AutoAttackController.cpp`), depois de `IsBowReady(player)` e da checagem de munição: com `reloadDeferred_` e `InCrossbowScope(player)`, chamar `AttackDelivery::SendGraphEvent(player, kCrossbowReloadEvent, "crossbow-reload")`. Aceito: guardar o id em `reloadCommandId_`, gravar `[Trace] f=<n> reload start cmd=<id> holdFrame=<holdStartFrame_>` (FR-011: qual segurar da hotkey fez a recarga) e `Enter(AutoAttackState::Reloading, "reload-on-hold")`. Recusado: `SetReloadDeferred(false, "reload-refused")` e seguir para `StartArming` no mesmo quadro, sem passar por `Reloading` (data-model: `WaitingBow --reloadStart recusado--> Arming`, com `why=reload-refused`)
- [X] T017 [US2] Implementar `AutoAttackController::UpdateReloading` (`src/input/AutoAttackController.cpp`): a recarga termina com `signals_.reloadClipEnded` ou com `AttackState == kNone` depois de `arrowAttach` (o que vier primeiro; `arrowAttach` sai no meio da recarga, research R2); então `SetReloadDeferred(false, "done")` e, se `WantsDraw()`, `StartArming(player)` com `Enter(Arming, "reloaded")`, senão `Enter(Idle, "reloaded-hotkey-up")`. Durante `Reloading` nada é entregue ao `AttackBlockHandler` e nenhum novo `reloadStart` é mandado, mesmo que a hotkey seja solta e segurada de novo (G11, FR-007). Ataque ou block real continuam passando por `BeginCancel`, que já funciona em qualquer estado não `Idle` (FR-010)
- [X] T018 [US2] Em `AutoAttackController::CheckSafetyLimit` (`src/input/AutoAttackController.cpp`), tratar `Reloading` com `kReloadSafetyLimitMs`; ao atingir, `SetReloadDeferred(false, "safety-limit")` e `LeaveToIdle("safety-limit", false)` (não há Press entregue). O tempo recomeça a cada `signals_.any`, como em `WaitingBow`
- [ ] T019 [US2] Build debug e rodar os cenários 2 (incluindo o caso de segurar a hotkey de novo **antes** de o virote sair), 3 e 4b de [quickstart.md](quickstart.md); conferir `auto WaitingBow -> Reloading why=reload-on-hold`, `reload start cmd=<id> holdFrame=<f>`, um único `graph 'reloadStart'` por disparo, `auto Reloading -> Arming why=reloaded`, `auto Reloading -> Idle why=reloaded-hotkey-up`, e `grace hold reason=reloading` / `grace resume` com a saída "S delay" depois do `resume`

**Checkpoint**: US1 e US2 completas: ciclo disparar, segurar, recarregar, armar, disparar

---

## Phase 5: User Story 3 - Os outros modos e o arco continuam iguais (Priority: P2)

**Goal**: nada muda fora de "besta no Hold com Auto Attack".

**Independent Test**: cenário 6 do [quickstart.md](quickstart.md).

- [X] T020 [US3] Revisar `src/input/AutoAttackController.cpp`, `src/input/AttackDelivery.cpp` e `src/input/ModeController.cpp`: todo `SendGraphEvent`, toda mudança de `reloadDeferred_` para verdadeiro e todo `gameReloading_` exigem `InCrossbowScope(player)` (G9); o arco nunca entra em `Reloading` nem liga `gameReloading_`; o caminho de `fired` do arco não muda
- [ ] T021 [US3] Build debug e rodar o cenário 6 de [quickstart.md](quickstart.md) (arco no Hold com Auto Attack; besta no Toggle; besta no Hold sem Auto Attack; besta fora do modo arco); confirmar que o log não tem nenhuma linha `graph '...'`, `reload deferred` ou `grace hold`

**Checkpoint**: todas as histórias validadas

---

## Phase 6: Polish & Cross-Cutting Concerns

- [ ] T022 Rodar os cenários 7 (roda da spec 007, stagger, menu de pausa, "S delay" = 0) e 8 (SE e AE, com e sem o SkipEquipAnimation) de [quickstart.md](quickstart.md) e anotar o resultado de cada cenário 0 a 8 em [checklists/requirements.md](checklists/requirements.md), seção "Notes"
- [ ] T023 Atualizar [research.md](research.md) com o que os cenários mostraram de diferente do previsto (por exemplo, o tempo real da recarga do `reloadStart` e se `reloadClipEnded` ou o `kNone` depois de `arrowAttach` chega primeiro)
- [ ] T024 Build release e debug finais sem erros nem avisos novos, nesta ordem; na release, conferir que o log não tem linhas `[Trace]`

---

## Dependencies & Execution Order

### Phase Dependencies

- **Phase 1 (T001)**: sem dependências. **Bloqueia tudo**: define `kCrossbowInterruptEvent` ou leva ao plano B.
- **Phase 2**: depende do T001. T002 e T003 em paralelo; T004 → T005 → T006/T007/T008 (mesmo arquivo, em sequência);
  T009 depende do T004/T005 (`IsCrossbowReloading`); T010 depende do T004; T011 fecha a fase.
- **Phase 3 (US1)**: depende da Phase 2.
- **Phase 4 (US2)**: depende da Phase 2 e, na prática, da US1 (só há recarga adiada se a US1 a criar).
- **Phase 5 (US3)**: depende das US1 e US2 (é uma revisão de não regressão do código delas).
- **Phase 6**: depende de todas.

### User Story Dependencies

- **US1 (P1)**: só da base. Entrega a correção do problema relatado.
- **US2 (P1)**: usa o `reloadDeferred_` criado pela US1. Sem a US1, os caminhos da US2 nunca rodam.
- **US3 (P2)**: verificação sobre US1 e US2.

### Within Each User Story

- As tarefas de código de uma história mexem quase todas em `src/input/AutoAttackController.cpp`: rodar em sequência.
- A tarefa de validação no jogo fecha cada história.

### Parallel Opportunities

- T002 (`InputTiming.h`) e T003 (`AttackDelivery.h/.cpp` e `EngineObservers.cpp`) em paralelo.
- T009 (`ModeController.cpp/.h`) pode correr em paralelo com T006–T008 (`AutoAttackController.cpp`), depois do T005.
- Fora isso, o trabalho é sequencial: as histórias mexem no mesmo arquivo e na mesma máquina de estados.

---

## Parallel Example: Phase 2

```text
Task: "T002 Constantes em include/input/InputTiming.h"
Task: "T003 SendGraphEvent em include/input/AttackDelivery.h e src/input/AttackDelivery.cpp"

# depois do T005:
Task: "T009 Período de graça espera a recarga em src/input/ModeController.cpp"
Task: "T006 Sinais arrowRelease e clip de recarga em src/input/AutoAttackController.cpp"
```

---

## Implementation Strategy

### MVP First (US1)

1. T001: portão no jogo. Se falhar, plano B com o usuário.
2. Phase 2: base, incluindo a FR-009 (já útil sozinha).
3. Phase 3: US1. **Parar e validar** com os cenários 1, 4a e 5.

### Incremental Delivery

1. Base → o período de graça já espera a recarga do jogo (plano B entregue de graça).
2. US1 → a recarga não começa sozinha; o problema relatado some.
3. US2 → segurar a hotkey de novo recarrega e arma.
4. US3 + Polish → não regressão, compatibilidade, builds finais.

---

## Notes

- [P] = arquivos diferentes, sem dependência de tarefa incompleta.
- Commit ao fim de cada fase, só quando o usuário pedir.
- O README não descreve o período de graça nem a recarga: não há texto de usuário para atualizar.
