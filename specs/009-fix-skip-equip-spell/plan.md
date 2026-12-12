# Implementation Plan: Skip Equip Animation no retorno também quando há magia nas mãos

**Branch**: `009-fix-skip-equip-spell` | **Date**: 2026-12-11 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `/specs/009-fix-skip-equip-spell/spec.md`

## Summary

Com a opção "Skip equip animation on return to melee" ligada, o retorno do modo arco toca a animação de equipar sempre
que uma das mãos tinha magia. A causa está em `RestorePrevWeaponsAndAmmo`: o teste `hasSpell()` desliga a janela do
skip para o retorno inteiro, inclusive para a mão com arma. A research (R1) mostra que esse teste ficou sem efeito de
março até 2026-12-10, porque a captura não registrava magias, e que a spec 003 o **reativou** ao voltar a registrar
magias. O bug que ele queria evitar (o grafo preso no modo antigo) é do modo **Skip** do SkipEquipAnimation. Este mod usa
o modo **InstantEquipAnim**, que toca a animação de equipar real, acelerada, e deixa o grafo se atualizar.

Abordagem:

1. **Rastro, sem mudar comportamento**: linhas `skip-return`, `skip-window` e `skip-return done`
   ([contracts/debug-trace.md](contracts/debug-trace.md)); o fim do retorno usa a regra de "pronto" da spec 003
   (research R4).
2. **Matriz "antes"** (US1): preencher as 16 combinações da FR-001 com essa build (comportamento de hoje), anotando os
   nomes dos clips de equipar de magia, o tempo até o primeiro clip e por onde o escudo e a tocha voltam. Depois,
   **remover o teste**: `enabled = opção ligada`, sem exceção por tipo de mão; pergaminhos passam a ter o skip como
   armas (R6). Essa build é só de teste até o portão (FR-003).
3. **Portão H1** (cenário 2): com o teste removido, arma e magia funcionam no primeiro comando e o grafo mostra o tipo
   certo de cada mão. Se falhar, plano B (R3): equipar as magias só depois que a janela fecha.
4. **Ajustes condicionais**: janela até o retorno terminar (R4) se um clip de equipar ativar com a janela fechada;
   armaduras da lista de extras com a janela aberta de novo (R5) se um clip de equipar ativar no finalize. O escudo e a
   tocha da mão esquerda já voltam pelo caminho de item, dentro da janela.
5. **Dica do menu** (FR-011, [contracts/menu-strings.md](contracts/menu-strings.md)) e matriz "depois".

## Technical Context

**Language/Version**: C++23, MSVC 19.52 (Visual Studio 18 Community)

**Primary Dependencies**: CommonLibSSE NG (`extern/CommonLibVR-ng`), SKSE64, spdlog, SKSEMenuFramework; o mod externo
SkipEquipAnimation (variável de grafo `InstantEquipAnim`, lida no `Activate` de cada clip com `Equip` no nome); o rastro
da spec 004 (`BOW_TRACE`, linhas `clip activate|deactivate`)

**Storage**: nenhum. Nada no save, nenhuma chave nova no INI. Só muda o texto da dica em
`IntegratedBow_Strings.txt` e o texto padrão no código.

**Testing**: sem testes automatizados (research R7). Validação no jogo com a build debug pelo
[quickstart.md](quickstart.md) (matriz antes e depois). Build release e debug sem erros é o portão de compilação.

**Target Platform**: Windows x64; Skyrim SE 1.5.97 e AE 1.6.x, uma DLL; VR recusado (spec 001)

**Project Type**: plugin SKSE (DLL nativa carregada pelo jogo)

**Performance Goals**: nenhum custo novo por quadro fora do retorno. O fim do retorno já é verificado por quadro em
`UpdateDeferredFinalize` e na espera de "pronto" da spec 003.

**Constraints**: a janela de `InstantEquipAnim` nunca fica aberta além de 1000 ms por abertura (FR-010); cada item volta
para a mesma mão (FR-007); opção desligada = nenhuma janela (FR-008); casos sem magia iguais antes e depois (FR-009);
convivência com o SkipEquipAnimation ausente (nada quebra).

**Scale/Scope**: uma função (`RestorePrevWeaponsAndAmmo`) e o finalize em `LoadoutRestore.cpp`; seis campos de
observação do fim do retorno (`returnWatch*`) em `IntegratedBowState`, mais `pendingFinalizeSkip` se o R5 entrar; linhas
de rastro em `SkipEquipController.cpp`; uma dica no menu. No plano B, mais dois campos e uma chamada adiada de
`EquipPrevSpells`. Nenhum arquivo novo.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

A constituição (`.specify/memory/constitution.md`) ainda é o modelo sem preenchimento: não há princípios nem portões
ratificados. **Resultado: PASS (sem portões aplicáveis)**, antes e depois do design.

Restrições herdadas e respeitadas: uma DLL para SE e AE (spec 001), headers em `include/`, código em `src/`, includes a
partir da raiz; rastro só na build debug (spec 004); captura e devolução de magias como a spec 003 definiu (R10 dela).

## Project Structure

### Documentation (this feature)

```text
specs/009-fix-skip-equip-spell/
├── spec.md
├── plan.md                 # este arquivo
├── research.md             # Fase 0: R1–R7 (R8 = resultado da matriz "antes", preenchido na implementação)
├── data-model.md           # Fase 1: HandKind, decisão, janela, campo novo, plano B
├── quickstart.md           # Fase 1: matriz e cenários 1–5 no jogo
├── contracts/
│   ├── debug-trace.md      # linhas [Trace] skip-return / skip-window
│   └── menu-strings.md     # dica da opção (FR-011)
├── checklists/
│   └── requirements.md
└── tasks.md                # Fase 2 (/speckit-tasks; não criado aqui)
```

### Source Code (repository root)

```text
include/State/
└── SessionState.h          # IntegratedBowState::returnWatch* (fim do retorno); pendingFinalizeSkip (só com o R5);
                            #   pendingSpellRight/Left (só no plano B)
src/State/
└── SessionState.cpp        # Reset() limpa os campos novos
src/State/
└── LoadoutRestore.cpp      # remove hasSpell(); linha skip-return; HandKind para o rastro; NowMs() local;
                            #   UpdateReturnWatch com a regra de "pronto" da spec 003 e a linha skip-return done;
                            #   (R5) pendingFinalizeSkip e janela reaberta em ReequipPrevExtraEquipped;
                            #   (R4) fechar a janela no fim do retorno; (plano B) magias depois da janela
src/patchs/
└── SkipEquipController.cpp # linhas skip-window open/close com motivo e tempo aberta; (R4) fechar por pedido
include/patchs/
└── SkipEquipController.h   # (R4) motivo da abertura e Close(why); remove a declaração antiga
                            #   Enable(pc, loadDelayMs, skip3D), que não tem definição
src/UI/
└── UI_IntegratedBow.cpp    # texto padrão da dica
mod resources/SKSE/Plugins/
└── IntegratedBow_Strings.txt  # Item_SkipEquipReturnToMelee_Tip
```

**Structure Decision**: projeto único existente. A decisão do skip continua em `RestorePrevWeaponsAndAmmo`, que é quem
sabe o que volta para cada mão; a janela continua no `SkipEquipController`, que é o único dono de `InstantEquipAnim`.
O fim do retorno usa `IsHandReady`, que o finalize já tem, junto com a regra de "pronto" da spec 003 (mínimo de 100 ms,
troca vista ou 350 ms, constantes de `InputTiming.h`), para não criar uma segunda definição de "pronto" (research R4).

## Fases de implementação (para /speckit-tasks)

1. **Rastro** (sem mudar comportamento): `HandKind`, linhas `skip-return`, `skip-window`, `skip-return done` com a
   regra de fim da research R4. Build debug.
2. **Matriz "antes"** (US1): cenário 1 do quickstart com a build da fase 1. Resultado na research como R8. Depois,
   remover `hasSpell()`. Build debug de teste.
3. **Portão H1** (cenário 2). Se o uso falhar em alguma linha, aplicar o plano B (R3) e repetir. Se um clip de equipar
   ativar com a janela fechada, aplicar o R4 e repetir.
4. **Extras com a janela** (R5, só se o R8 mostrar clip de equipar no finalize): `pendingFinalizeSkip` e a janela
   reaberta em `ReequipPrevExtraEquipped`.
5. **Dica do menu** com o texto que o resultado do portão pede ([contracts/menu-strings.md](contracts/menu-strings.md)).
6. **Validação final**: cenários 3, 4 e 5; build release e debug (a debug por último).

## Riscos

| Risco | Mitigação |
| --- | --- |
| H1 falsa: com InstantEquipAnim, o grafo também fica errado na troca arma ↔ magia | Portão do cenário 2 antes de seguir; plano B (R3) mantém o skip na arma e a magia com animação normal |
| Clips de equipar magia sem `Equip` no nome: a magia não é pulada | Medido no cenário 1; limitação documentada na dica (FR-011); mudança no SkipEquipAnimation fica fora |
| O clip de equipar ativa depois que a janela fecha (troca com magia mais lenta) | Medido nos cenários 1 e 2; R4 fecha a janela no fim do retorno, com teto de 1000 ms |
| Janela mais longa vaza para uma troca do jogador | Teto de 1000 ms mantido; cenário 4 passo 3 |
| Escudo invisível piora com a janela reaberta no finalize | R5 só entra se o R8 pedir; cenário 4 passo 1 compara com a matriz "antes"; o R5 pode ser desfeito sozinho |
| A regra de fim do retorno fecha cedo demais (mãos já informam o item novo no quadro da saída) | Mesma regra de "pronto" da spec 003 (100 ms mínimo, troca vista ou 350 ms); `sawSwap` no rastro mostra qual caso valeu |
| A espera de "pronto" da spec 003 (ataque na saída) muda de tempo quando a troca fica instantânea | `kPostExitNoSwapSettleMs` já cobre trocas sem animação; saída por ataque está em toda linha da matriz |

## Complexity Tracking

Sem violações a justificar.
