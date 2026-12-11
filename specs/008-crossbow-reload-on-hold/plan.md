# Implementation Plan: Recarga da besta só ao segurar a hotkey de novo (Hold + Auto Attack)

**Branch**: `008-crossbow-reload-on-hold` | **Date**: 2026-12-11 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `/specs/008-crossbow-reload-on-hold/spec.md`

## Summary

No modo Hold com Auto Attack, o disparo da besta emenda uma recarga longa (mais de 2,1 s) e o período de graça termina
no meio dela. O rastro da build debug (research R1) mostra que essa recarga **não é um evento nem uma ação** do jogo:
ela é a parte final do próprio clip de disparo (`CrossBow_Release.hkx`). Por isso não dá para bloqueá-la num hook. É
preciso interrompê-la depois que o virote sai.

Abordagem:

1. **Interromper depois do disparo** (US1): no `AutoAttackController` (spec 004), no estado `Releasing` com besta, no
   primeiro quadro com a anotação `arrowRelease`, o mod manda ao grafo o evento que tira o personagem do clip de
   disparo (`kCrossbowInterruptEvent`, escolhido no cenário 0 entre `attackStop`, `IdleStop` e
   `IdleForceDefaultState`). A besta fica sacada e sem virote, e a marca `reloadDeferred_` fica ligada.
2. **Recarregar ao segurar a hotkey** (US2): em `WaitingBow`, com a besta pronta e `reloadDeferred_`, o mod manda
   `reloadStart` (o mesmo evento que o jogo usa ao equipar a besta, R2) e entra no estado novo `Reloading`. No fim do
   clip de recarga (ou em `arrowAttach`), arma como hoje se a hotkey ainda estiver segurada.
3. **Período de graça espera a recarga** (FR-009): o contador do período de graça não anda enquanto a besta estiver
   recarregando, seja a recarga do mod ou a do jogo.
4. **Rastro** (FR-011): linhas novas de envio de evento, recarga adiada e período de graça parado.

Portão: o cenário 0 decide o evento de interrupção no jogo, pelo console, antes de qualquer código. Se nenhum
candidato servir, o plano B (só a FR-009) muda a spec e vai ao usuário.

## Technical Context

**Language/Version**: C++23, MSVC 19.52 (Visual Studio 18 Community)

**Primary Dependencies**: CommonLibSSE NG (`extern/CommonLibVR-ng`), SKSE64, spdlog, SKSEMenuFramework; a base de
observação e entrega da spec 004 (`EngineObservers`, `ObservationQueue`, `DeliveryScope`, `AttackDelivery`,
`AutoAttackController`)

**Storage**: nenhum. Nada no save, nada no INI, nenhum texto novo no menu (spec, Assumptions).

**Testing**: sem testes automatizados (research R9). Validação no jogo com a build debug pelo
[quickstart.md](quickstart.md). Build release e debug sem erros é o portão de compilação.

**Target Platform**: Windows x64; Skyrim SE 1.5.97 e AE 1.6.x, uma DLL; VR recusado (spec 001). Bestas exigem o
Dawnguard, presente em toda instalação SE/AE.

**Project Type**: plugin SKSE (DLL nativa carregada pelo jogo)

**Performance Goals**: custo imperceptível. Nenhum hook novo: só leitura de observações que a spec 004 já grava e no
máximo dois eventos de grafo por disparo.

**Constraints**: a recarga só é adiada no escopo da FR-001 (G9); o virote sempre sai antes da interrupção (G10); uma
recarga por disparo (G11); o período de graça nunca acaba com uma recarga tocando (G12); garantias G1 a G8 da spec 004
mantidas; convivência com o SkipEquipAnimation.

**Scale/Scope**: um estado novo e oito campos no `AutoAttackController` (data-model), uma função nova em
`AttackDelivery`, a marcação do clip pelo comando no `RecordClip` de `EngineObservers`, uma mudança no
`IsExitDelayReady` do `BowModeController` (com um campo `graceHeld_`), três constantes e as linhas de rastro. Nenhum
arquivo novo.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

A constituição (`.specify/memory/constitution.md`) ainda é o modelo sem preenchimento: não há princípios nem portões
ratificados. **Resultado: PASS (sem portões aplicáveis)**, antes e depois do design.

Restrições herdadas e respeitadas: uma DLL para SE e AE (spec 001), headers em `include/`, código em `src/`, includes a
partir da raiz, `AsActorState()` para ler o estado de ataque e da arma; controle só na thread principal (spec 004, G6).

## Project Structure

### Documentation (this feature)

```text
specs/008-crossbow-reload-on-hold/
├── spec.md
├── plan.md                 # este arquivo
├── research.md             # Fase 0: R1–R9
├── data-model.md           # Fase 1: escopo, campos, estados, descarte, período de graça
├── quickstart.md           # Fase 1: cenários 0–8 no jogo
├── contracts/
│   ├── graph-events.md     # SendGraphEvent, constantes, garantias G9–G12
│   └── debug-trace.md      # linhas [Trace] novas
├── checklists/
│   └── requirements.md
└── tasks.md                # Fase 2 (/speckit-tasks; não criado aqui)
```

### Source Code (repository root)

```text
include/input/
├── AutoAttackController.h  # estado Reloading; campos do data-model (reloadDeferred_, interruptSent_,
│                           #   interruptAccepted_, reloadCommandId_, reloadClipSeen_, reloadClipName_, gameReloading_,
│                           #   holdStartFrame_); sinais arrowRelease e clip de recarga; IsCrossbowReloading();
│                           #   InCrossbowScope()
├── AttackDelivery.h        # GraphCommand e SendGraphEvent()
├── InputTiming.h           # kCrossbowInterruptEvent, kCrossbowReloadEvent, kReloadSafetyLimitMs
└── ModeController.h        # graceHeld_ (linhas grace hold/resume)
src/input/
├── AutoAttackController.cpp  # interrupção em UpdateReleasing; recarga em UpdateWaitingBow; UpdateReloading;
│                             #   descarte (R7); limite de segurança de Reloading; linhas de rastro
├── AttackDelivery.cpp        # SendGraphEvent: DeliveryScope + NotifyAnimationGraph + linha graph
├── EngineObservers.cpp       # RecordClip grava o clip ativado dentro de um DeliveryScope com src=mod e o id (R2)
└── ModeController.cpp        # IsExitDelayReady não soma dt com IsCrossbowReloading(); linhas grace hold/resume
```

**Structure Decision**: projeto único existente. O controle da recarga fica no `AutoAttackController` porque é ele que
entrega o soltar, lê as anotações e decide quando armar (research R6). O `BowModeController` só consulta
`IsCrossbowReloading()` para parar o período de graça. Os eventos de grafo passam por `AttackDelivery`, para que o
rastro os ligue a um comando como já faz com os botões.

## Fases de implementação (para /speckit-tasks)

1. **Portão: cenário 0** (sem código). Testar os candidatos pelo console e anotar o resultado na research R3. Se nenhum
   servir, parar e levar o plano B ao usuário.
2. **Base**: constantes, `SendGraphEvent`, linhas de rastro, `InCrossbowScope()`, sinais `arrowRelease` e clip de
   recarga em `OnObservations`.
3. **Período de graça espera a recarga** (FR-009): `IsCrossbowReloading()` e a mudança em `IsExitDelayReady`. Sozinha
   já corrige a recarga do jogo cortada pelo período de graça (é também o plano B). Cenário 3, parte do período de
   graça.
4. **Interromper e adiar** (US1): `UpdateReleasing` manda a interrupção depois de `arrowRelease`; `reloadDeferred_`;
   descarte (R7) e sem munição (R8). Cenários 1, 4a e 5.
5. **Recarregar ao segurar** (US2): `WaitingBow -> Reloading`, `UpdateReloading`, limite de segurança, soltar no meio.
   Cenários 2, 3 e 4b.
6. **Validação final**: cenários 6, 7 e 8; build release e debug.

## Riscos

| Risco | Mitigação |
| --- | --- |
| Nenhum evento interrompe o clip de disparo sem guardar a besta (R3) | Cenário 0 antes de qualquer código; plano B = só a FR-009, com aprovação do usuário |
| O estado de ataque não volta para `kNone` depois da interrupção, e o próximo `RightAttack` é recusado | Critério do cenário 0; `Releasing` tem limite de 3 s; o rastro mostra o estado |
| `reloadStart` com a besta já sacada não toca a recarga completa | Cenário 0 passo 4; plano B do R2: executar a ação `Dawnguard.esm:0x00590D` como o jogo faz |
| A interrupção chega depois de `arrowAttach` (quadro longo, menu) | Não é mandada (G10); a recarga do jogo segue e a FR-009 segura o período de graça |
| Mods de animação da besta mudam o clip ou as anotações | O fim da recarga é o clip que começou com o evento, não um nome fixo; `arrowRelease` e `arrowAttach` são do jogo base |
| SkipEquipAnimation muda o equipar e a recarga do equipar | Cenário 8 cobre com e sem ele; a recarga do mod é por evento, não por equipar |

## Complexity Tracking

Sem violações a justificar.
