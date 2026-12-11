# Implementation Plan: Ataque e block durante a saída do modo Hold

**Branch**: `003-fix-hold-exit-attack-block` | **Date**: 2026-12-09 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `/specs/003-fix-hold-exit-attack-block/spec.md`

## Summary

No modo Hold com Auto Attack, a opção "Cancel hold exit delay on attack" deveria, num único clique durante o período
de graça, sair do modo arco e fazer a arma anterior atacar. Hoje o ataque depois da saída não acontece, e o block não
cancela nada: o personagem faz o bash com o arco.

Causas (research R1, R2):

- `InputGate::IsAttackEvent` compara com `"Left Attack Attack/Block"`, um nome que não existe; o block nunca é
  reconhecido e chega ao jogo com o arco na mão.
- O ataque sintético sai 100 ms depois da saída, antes de a arma anterior voltar, e o jogo o descarta. O clique
  original também chega ao jogo com o arco ainda equipado.
- (US4, achado na análise) Magias não voltam depois do modo arco, em qualquer saída: ao entrar, o mod só registra
  itens de inventário (`GetEquippedEntryData`), e a mão com magia fica registrada como vazia (research R10). Sem isso,
  o block com magia da US3 não funciona.

Abordagem:

1. **Diagnóstico**: cenário 0 do quickstart confirma o nome do evento do block e o ataque perdido.
2. **Reconhecer o block** (R1).
3. **Segurar o clique**: remover do jogo os eventos do botão que cancelou até a ação sintética terminar (R3).
4. **Saída com arma sacada** quando o motivo é ataque ou block (R6).
5. **Esperar o equipamento ficar pronto** e então enviar a ação: toque para ataque, espelho do botão para block (R4,
   R5), com descarte por tempo, menu ou hotkey (R7).
6. **Magias no equipamento anterior** (R10): registrar a magia de cada mão ao entrar e devolvê-la com `EquipSpell` ao
   sair, em todas as saídas.
7. **Texto da opção** e log de diagnóstico (R8, contrato debug-log).

## Technical Context

**Language/Version**: C++23, MSVC 19.52 (Visual Studio 18 Community)

**Primary Dependencies**: CommonLibSSE NG v19.0.0 (`extern/CommonLibVR-ng`), SKSE64, spdlog, SKSEMenuFramework,
vcpkg (triplet `x64-windows-static-md`)

**Storage**: `IntegratedBow.ini` (`CancelHoldExitDelayOnAttackPatch`, sem mudança) e
`IntegratedBow_Strings.txt` (só o texto da opção). Nenhum estado novo é salvo.

**Testing**: sem testes automatizados (R9). Validação na build debug pelo [quickstart.md](quickstart.md). Build
release e debug sem erros é o portão de compilação.

**Target Platform**: Windows x64; Skyrim SE 1.5.97 e AE 1.6.x, uma DLL; VR recusado (spec 001).

**Project Type**: plugin SKSE (DLL nativa carregada pelo jogo)

**Performance Goals**: a checagem de "pronto" (R4) roda por quadro só enquanto há uma ação pendente (no máximo 3 s
por cancelamento): duas leituras de mão, uma de estado e duas variáveis do grafo. A remoção de eventos (R3) é uma
comparação a mais por evento de botão no filtro que já existe.

**Constraints**: nenhum evento do botão que cancelou chega ao jogo com o arco na mão (contrato, garantia 2); a
ação nunca fica presa (garantia 6); comportamento sem mudança com a opção desligada; sem código por edição do jogo.

**Scale/Scope**: módulo `input` (controle de modo, filtro, tempos), um ajuste em `InputGate`, a captura e a devolução
de magias (`ModeController.cpp` e `State/LoadoutRestore.cpp`) e o texto da opção. Sem arquivos novos de código e sem
mudança em `SyntheticInput`: a entrada sintética usa a `MakeGenericButtonEvent`, que já existe.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

A constituição (`.specify/memory/constitution.md`) ainda é o modelo sem preenchimento: não há princípios nem portões
ratificados. **Resultado: PASS (sem portões aplicáveis)**, antes e depois do design.

Restrições herdadas da spec 001 e respeitadas: uma DLL para SE e AE (FR-012), headers em `include/`, código em `src/`,
includes a partir da raiz, `AsActorState()` em vez de cast (R4 lê `GetWeaponState` por ele).

## Project Structure

### Documentation (this feature)

```text
specs/003-fix-hold-exit-attack-block/
├── spec.md
├── plan.md                     # este arquivo
├── research.md                 # Fase 0: causas e decisões R1–R10
├── data-model.md               # Fase 1: equipamento anterior (com magias), motivo de saída, ação depois da saída
├── quickstart.md               # Fase 1: cenários de validação no jogo
├── contracts/
│   ├── grace-cancel-input.md   # garantias de entrada no período de graça
│   └── debug-log.md            # linhas de diagnóstico usadas na validação
├── checklists/
│   └── requirements.md
└── tasks.md                    # Fase 2 (/speckit-tasks; não criado aqui)
```

### Source Code (repository root)

```text
include/input/
├── ModeController.h      # PostExitActionState (substitui PostExitAttackState), ExitReason, CompleteExit(reason),
│                         #   consulta para o filtro (ShouldSwallowButton), PumpPostExitAction
├── InputGate.h           # R1: IsLeftAttackEvent / IsRightAttackEvent
└── InputTiming.h         # kPostExitReadyTimeoutMs, kPostExitTapMs; remove kPostExitAttack*
src/input/
├── InputGate.cpp         # R1: "Left Attack/Block"
├── ModeController.cpp    # R3–R7: início do cancelamento, ExitBowMode com motivo, máquina de estados da ação,
│                         #   descarte em OnKeyPressed/ForceImmediateExit; log [GraceCancel]
│                         #   R10: EnterBowMode registra a magia de cada mão
├── EventFilter.cpp       # R3: remover eventos do botão de origem (e do outro botão em WaitingReady)
└── InputHandler.cpp      # chamar o passo da ação por quadro (substitui PumpPostExitAttackTap); SetMode zera o estado
src/State/
└── LoadoutRestore.cpp    # R10: RestorePrevWeaponsAndAmmo devolve magias com EquipSpell e tira o arco quando
                          #   nenhuma mão recebe item de inventário
src/UI/
└── UI_IntegratedBow.cpp  # R8: texto padrão da opção e da dica
mod resources/SKSE/Plugins/
└── IntegratedBow_Strings.txt  # R8: mesmo texto
```

**Structure Decision**: projeto único existente. A lógica do período de graça fica no `BowModeController`, dono do
período de graça e da saída; o `FilterBowEvents` só consulta o estado dele para remover eventos, como já faz com a
hotkey. As magias ficam onde o equipamento anterior já é registrado (`EnterBowMode`) e devolvido
(`RestorePrevWeaponsAndAmmo`). `SyntheticInput` e `EventFilter.h` não mudam.

## Fases de implementação (para /speckit-tasks)

1. **Diagnóstico** (cenário 0): com a build debug atual, confirmar `userEvent=Left Attack/Block` no log, o ataque
   perdido e a magia perdida. **Portão**: se o nome do evento for outro, ajustar o R1 antes de seguir.
2. **Base** (R1, R6, tempos): `IsAttackEvent`, `IsLeftAttackEvent`/`IsRightAttackEvent`, `ExitReason` e
   `CompleteExit(reason)`, novas constantes. A entrada sintética usa a `MakeGenericButtonEvent` existente.
3. **US1 – ataque** (R3, R4, R5 toque, R7): estado `PostExitActionState`, remoção no filtro, espera de "pronto",
   toque, descarte, log. Validar com os cenários 1–3.
4. **US2 – block** (R5 espelho): forma `Mirror`, segurar enquanto o botão físico estiver pressionado, mirror solto
   antes de ficar pronto vira toque. Validar com o cenário 4.
5. **US4 – magias** (R10): captura em `EnterBowMode`, devolução em `RestorePrevWeaponsAndAmmo`. Validar com o
   cenário 10. Vem antes da US3 porque o caso da magia da US3 depende dela.
6. **US3 – outros equipamentos e controle**: só validação (cenários 5 e 6); ajustes se algum caso falhar.
7. **Texto da opção** (R8).
8. **Validação final**: build release e debug; cenários 7, 8 e 9.

## Riscos

| Risco | Mitigação |
| --- | --- |
| `IsEquipping`/`IsUnequipping` não existem ou não refletem a troca com a arma sacada | Log `wait` mostra os sinais por quadro; se a variável não for encontrada, a regra usa só mãos + `kDrawn` (R4). |
| "Pronto" chega cedo demais e o jogo ainda descarta o ataque | Cenário 1 mede; se acontecer, exigir os sinais por 2 quadros seguidos ou acrescentar uma espera curta configurada em `InputTiming.h`. |
| Evento sintético de mouse não funciona para quem usa controle | O auto ataque já usa esse caminho com controle; cenário 6 confirma. |
| Remover os eventos do botão deixa o jogo com estado de botão inconsistente | Remoção até o botão físico ser solto (`Draining`); o jogo nunca vê "segurando" sem "pressionar". |
| `EquipSpell` sem o slot certo põe a magia na mão errada, ou a magia de duas mãos ocupa só uma | Slot da mão para magia de uma mão; `spell->GetEquipSlot()` para ritual (R10); cenário 10, passos 2–4. |
| Equipar a magia logo depois da arma, no mesmo quadro, faz o jogo descartar uma das duas | Itens primeiro, magias depois (R10); se o cenário 10 mostrar perda, adiar as magias para depois de as mãos terem os itens (mesma espera do `UpdateDeferredFinalize`). |
| O handler de `EnableBumper` marca "arco equipado" quando a arma anterior termina de equipar | Já acontece hoje e não faz parte desta correção; a ação nova não depende de `IsBowEquipped`. Anotar para uma correção separada se o cenário 7.3 mostrar efeito. |

## Complexity Tracking

Sem violações a justificar (não há portões na constituição).
