# Implementation Plan: Rework do auto ataque com entrega direta e confirmação pelo jogo

**Branch**: `004-auto-attack-rework` | **Date**: 2026-12-10 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `/specs/004-auto-attack-rework/spec.md`

## Summary

Hoje o auto ataque coloca cliques falsos de "Right Attack/Block" na fila global de input e não sabe se o jogo os
aceitou: precisa reenviar o "segurar" a cada quadro, um vigia de 400 ms com até 6 tentativas e tempos fixos no ataque
depois da saída.

Abordagem:

1. **Observar antes de mudar** (US1): hooks que só registram, ligados a uma fila lida na thread principal:
   `TESActionData::Process` (ação escolhida e se foi aceita), `NotifyAnimationGraph` do jogador (eventos que entram no
   grafo), `hkbClipGenerator::Activate/Deactivate` (animações que tocaram) e o sink de anotações que já existe. O
   rastro `[Trace]` da build debug liga tudo a um comando. O cenário 0 do quickstart confirma as premissas (research
   R5a, R10) com a entrega de hoje; R1 e R5b são confirmados no cenário 1, já com a entrega direta.
2. **Entrega direta** (US2): `AttackDelivery` chama `AttackBlockHandler::ProcessButton` com as checagens da research
   R3, dentro de um escopo que liga a ação ao comando. O auto ataque vira o `AutoAttackController`, uma máquina de
   estados guiada por confirmações, com novas tentativas só depois de um sinal de mudança de estado e limite de
   segurança por tempo (R11). O soltar entregue em qualquer saída que não seja o disparo (menu, pausa, troca de modo,
   cancelamento) vai com supressão da ação de soltar (R6), para limpar o handler sem disparar. Vigia, contagem e o
   envio pela fila são apagados (R12).
3. **Clique real encerra o modo arco** (US3): no Hold com Auto Attack, ataque ou block real encerra o modo arco a
   qualquer momento, sempre (a opção da 003 é removida, R13). O disparo em carregamento é cancelado com o mesmo
   soltar com supressão da US2 (R6). A ação depois da saída da 003 passa a usar a mesma entrega e confirmação.
4. ~~**Indisponibilidade** (FR-019)~~: removida em 2026-12-11 (R14).

## Technical Context

**Language/Version**: C++23, MSVC 19.52 (Visual Studio 18 Community)

**Primary Dependencies**: CommonLibSSE NG v19.0.0 (`extern/CommonLibVR-ng`), SKSE64, spdlog, SKSEMenuFramework,
`extern/Detours/HookUtil.hpp`, vcpkg (triplet `x64-windows-static-md`)

**Storage**: `IntegratedBow.ini`: remove `[Patches] CancelHoldExitDelayOnAttackPatch`. `IntegratedBow_Strings.txt`:
remove os textos da opção. Nada salvo no save. Ver [contracts/menu-ini.md](contracts/menu-ini.md).

**Testing**: sem testes automatizados (research R15). Validação na build debug pelo [quickstart.md](quickstart.md),
com o [rastro](contracts/debug-trace.md). Build release e debug sem erros é o portão de compilação.

**Target Platform**: Windows x64; Skyrim SE 1.5.97 e AE 1.6.x, uma DLL; VR recusado (spec 001).

**Project Type**: plugin SKSE (DLL nativa carregada pelo jogo)

**Performance Goals**: sem queda de FPS mensurável em combate com 10+ personagens na release (SC-008). Os hooks de
ação e de clip rodam para todos os atores: para quem não é o jogador, uma comparação de ponteiro e a chamada da
cadeia (G5). Sem hook de `hkbClipGenerator::Update` (R8). Na release, as observações do jogador entram na fila só
quando o controle precisa delas (há um comando pendente ou o arco está sob controle do mod); o rastro não é compilado.

**Constraints**: nenhum comando do mod na fila global (G1); observadores não mudam o resultado, exceto o soltar do
cancelamento (G4); controle só na thread principal (G6); nova tentativa só com sinal (G7); nada fica preso (G8);
convivência com o SkipEquipAnimation nos mesmos slots de vtable; sem código por edição do jogo além do que o
CommonLib já resolve (`VersionShift` do `ProcessButton`).

**Scale/Scope**: cinco módulos novos no `input` (observação, entrega, controle do auto ataque, rastro, fila), quatro
hooks novos em `Hooks.cpp`, migração do auto ataque e da ação depois da saída em `ModeController`, remoção da opção
(Config, UI, textos). Base: a spec 003 concluída e mesclada.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

A constituição (`.specify/memory/constitution.md`) ainda é o modelo sem preenchimento: não há princípios nem portões
ratificados. **Resultado: PASS (sem portões aplicáveis)**, antes e depois do design.

Restrições herdadas da spec 001 e respeitadas: uma DLL para SE e AE (FR-021), headers em `include/`, código em `src/`,
includes a partir da raiz, `AsActorState()` em vez de cast (o controle lê `GetAttackState`/`GetWeaponState` por ele),
acessores versionados do CommonLib para campos que mudam de lugar entre edições (`AttackBlockHandler::GetStateData`).

## Project Structure

### Documentation (this feature)

```text
specs/004-auto-attack-rework/
├── spec.md
├── plan.md                    # este arquivo
├── research.md                # Fase 0: decisões R1–R15
├── data-model.md              # Fase 1: comando, resultado, observação, estados
├── quickstart.md              # Fase 1: cenários 0–8 de validação no jogo
├── contracts/
│   ├── attack-pipeline.md     # garantias G1–G8 entre controle, entrega e observadores
│   ├── debug-trace.md         # linhas [Trace] usadas na validação
│   └── menu-ini.md            # o que muda no menu, no INI e nos textos
├── checklists/
│   └── requirements.md
└── tasks.md                   # Fase 2 (/speckit-tasks; não criado aqui)
```

### Source Code (repository root)

```text
include/input/
├── Observation.h          # NOVO: Observation (variantes), ObservationQueue, DeliveryScope (thread_local + id)
├── AttackDelivery.h       # NOVO: AttackCommand, DeliveryOutcome, Deliver()
├── EngineObservers.h      # NOVO: instalação dos hooks de ação, grafo e clip; RecordAnnotation()
├── AutoAttackController.h # NOVO: AutoAttackState e a máquina de estados (data-model)
├── BowTrace.h             # NOVO: macros/funções do rastro [Trace]; vazias na release
├── ModeController.h       # remove attackHold_, PumpAttackHold, Start/StopAutoAttackDraw (vão para o controlador);
│                          #   cancelamento com arco ativo
├── SyntheticInput.h       # remove MakeAttackButtonEvent e DispatchAttackButtonEvent (fica só o replay)
└── InputTiming.h          # remove kAutoDrawWatchdogMs; acrescenta kArmSafetyLimitMs = 1000
src/input/
├── Observation.cpp        # NOVO: fila (mutex, 256 entradas, contador de descartes)
├── AttackDelivery.cpp     # NOVO: checagens R3, ButtonEvent por mão, ProcessButton dentro do escopo
├── EngineObservers.cpp    # NOVO: thunks de TESActionData::Process (com a supressão R6), NotifyAnimationGraph,
│                          #   hkbClipGenerator::Activate/Deactivate; ator do contexto como no SkipEquipAnimation
├── AutoAttackController.cpp # NOVO: transições, classificação de recusas, sinais, limite de segurança
├── BowTrace.cpp           # NOVO: contador de quadros, formatação das linhas
├── ModeController.cpp     # delega o auto ataque; ProcessSpecialEvents cancela no Hold com Auto Attack sempre;
│                          #   SendPostExitButton → AttackDelivery; PostExitAction espera sinal em vez de reenviar
├── EventFilter.cpp        # remove do jogo o clique real que cancela com o arco ativo (como já faz no período de graça)
├── InputHandler.cpp       # ProcessBowLogic: lê a fila, roda o controlador; HandleAnimEvent grava a anotação
├── ReplayState.cpp        # sem mudança de comportamento (replay de input real, G1)
└── SyntheticInput.cpp     # apaga as funções de ataque
src/
└── Hooks.cpp              # instala os hooks novos (EngineObservers)
include/config/Config.h, src/config/Config.cpp  # remove cancelHoldExitDelayOnAttackPatch; Save apaga a chave;
src/UI/UI_IntegratedBow.cpp                     # remove o checkbox da opção
mod resources/SKSE/Plugins/IntegratedBow_Strings.txt  # textos (contrato menu-ini)
```

**Structure Decision**: projeto único existente. O `BowModeController` continua dono do modo arco, da saída e da ação
depois da saída; o auto ataque sai dele para o `AutoAttackController`, que só conversa com `AttackDelivery` e lê
observações. Os hooks ficam em `EngineObservers` e só escrevem na fila, para que o controle nunca dependa da thread em
que o jogo chamou o hook. A observação de clips segue o SkipEquipAnimation, mas o código é próprio (os mods continuam
independentes).

## Fases de implementação (para /speckit-tasks)

1. **Base de observação** (US1): `Observation`, `BowTrace`, `EngineObservers` com os quatro pontos, só registrando,
   com a entrega de hoje.
2. **Portão: cenário 0**. Responder a tabela do quickstart e anotar na research. Se R5a falhar, trocar o hook de ação
   pelo detour (plano B) antes de seguir.
3. **Entrega direta** (US2): `AttackDelivery` com as checagens; supressão do soltar no hook de ação (R6), usada por
   toda saída que não seja o disparo; `AutoAttackController` com a máquina de estados, classificação de recusas,
   sinais e limite; filtro de observações na release; `ModeController` delega; apagar vigia, contagem e envio pela
   fila do auto ataque. Validar R1 e R5b no primeiro uso e os cenários 1 e 2.
4. ~~**Disponibilidade** (FR-019)~~: removida em 2026-12-11.
5. **Clique real encerra o modo arco** (US3): cancelamento no Hold com Auto Attack a qualquer momento, avaliado antes
   da soltura da hotkey no mesmo quadro; filtro remove o clique do jogo; o modo arco não volta com a hotkey segurada
   (FR-022). Cenário 3.
6. **Ação depois da saída** (US3): `SendPostExitButton` → `AttackDelivery`; espera por sinal em vez de reenvio.
   Cenário 4.
7. **Remoção da opção** (FR-023): Config, UI, textos. Cenário 6.
8. **Validação final**: build release e debug; cenários 5 e 8.

## Riscos

| Risco | Mitigação |
|---|---|
| O handler não passa pelo `TESActionData::Process` (R5a) | Cenário 0 detecta; plano B: detour em `RELOCATION_ID(40551, 41557)`, mesmo contrato |
| A ação acontece fora do `ProcessButton` (R5b) | Ligação `linked-late` até o fim do quadro seguinte; o rastro mostra quantas foram assim |
| Sem o "segurar" por quadro o handler se comporta diferente | O bombeamento continua (R4); só é revisto depois, fora desta feature |
| Suprimir `RightRelease` deixa o grafo em estado de arco armado até a troca de arma | A saída do modo arco começa no mesmo quadro; cenário 3 confirma que nenhuma flecha sai e a arma anterior volta |
| Hooks de clip/grafo em outra thread | Fila com mutex e controle só na thread principal (R10, G6) |
| Custo dos hooks de ação/clip em combate grande | Saída imediata para outros atores (G5); sem `Update`; cenário 8 mede |
| Ordem de instalação com o SkipEquipAnimation | Cadeia preservada nos dois mods (G4); cenário 5 cobre as duas presenças |
| A spec 003 muda antes de ser mesclada | Fase 6 trabalha sobre `PostExitActionState` como a 003 deixar; se mudar, ajustar só a entrega |
| Busca de id fatal no CommonLib | Ids de vtable existem em SE e AE; runtimes fora disso já são recusados (spec 001, R14) |

## Complexity Tracking

| Ponto | Por que é necessário | Alternativa mais simples rejeitada porque |
|---|---|---|
| Supressão do `RightRelease`/`LeftRelease` dentro do escopo de cancelamento (R6, G4) | A FR-016 exige cancelar o disparo sem soltar a flecha, e o handler precisa receber o soltar para não ficar com o botão "segurado" | Escrever no estado interno do handler (sem garantia de cobrir tudo) ou soltar depois da troca de arma (o soltar viraria ação da arma anterior). A FR-010 da spec foi ajustada para registrar essa única exceção |
| Fila de observações com mutex | Hooks de grafo e clip podem rodar fora da thread principal | Tratar no thunk exigiria travar o estado do controle inteiro |
