# Data Model: Skip Equip Animation no retorno também quando há magia nas mãos

Nada vai para o save nem para o INI. Tudo é estado de memória do retorno ou linha de rastro da build debug.

## Tipo de mão (`HandKind`)

O que estava numa mão ao entrar no modo arco, lido de `prevRight`/`prevLeft` (base e `FormID`, a mesma busca de
`RestorePrevWeaponsAndAmmo`). Usado só para o rastro e para a matriz; nenhuma decisão de skip depende dele depois da
mudança (R1), exceto no plano B (R3), que separa magias de itens.

| Valor | Regra |
| --- | --- |
| `empty` | base nula e `FormID` 0 |
| `weapon1h` | `TESObjectWEAP` de uma mão (inclui adaga e cajado; o cajado aparece como `staff` só no rastro) |
| `weapon2h` | `TESObjectWEAP` de duas mãos |
| `staff` | `TESObjectWEAP` do tipo cajado |
| `shield` | `TESObjectARMO` na mão esquerda |
| `torch` | `TESObjectLIGH` (volta pelo caminho de item, nunca pelos extras; research R5) |
| `scroll` | `FormType::Scroll` (item de inventário) |
| `spell1h` | `SpellItem` com slot "either hand" |
| `spell2h` | `SpellItem` com outro slot (magia de duas mãos) |
| `other` | qualquer outro tipo |

## Decisão do skip do retorno

Calculada uma vez no começo de `RestorePrevWeaponsAndAmmo`.

| Campo | Tipo | Significado |
| --- | --- | --- |
| `enabled` | bool | a janela abre neste retorno |
| `why` | texto | `option-off` (opção desligada), `spell-excluded` (só antes da remoção do teste, R1) ou `on` |
| `right`, `left` | `HandKind` | para o rastro |

Regra nova: `enabled = skipEquipReturnToMeleePatch`. Sem exceção por tipo de mão.

## Janela do skip (`SkipEquipController`)

Estado existente, sem mudança de forma: `disableAtMs`, `token`, `g_skipToken`. A variável do grafo é
`InstantEquipAnim`.

| Momento | Hoje | Depois |
| --- | --- | --- |
| Abre | começo do retorno, teto de 1000 ms | igual |
| Fecha | 200 ms depois do fim da função | igual, **ou** (só se o R4 for aplicado) quando o retorno termina, com o mesmo teto |
| Reabre | nunca | em `ReequipPrevExtraEquipped`, se o retorno usou o skip, **só se o R5 for aplicado** |

Cada abertura e cada fechamento gravam uma linha `skip-window` ([contracts/debug-trace.md](contracts/debug-trace.md)).

## Campo novo em `IntegratedBowState` (só se o R5 for aplicado)

| Campo | Tipo | Escrito | Lido | Limpo |
| --- | --- | --- | --- | --- |
| `pendingFinalizeSkip` | bool | `RestorePrevWeaponsAndAmmo`, junto com `pendingFinalizeExtras`, com o valor de `enabled` | `UpdateDeferredFinalize`, antes de `ReequipPrevExtraEquipped` | junto com `pendingFinalizeExtras` (fim do finalize, load, reset) |

## Observação do fim do retorno (campos novos em `IntegratedBowState`)

Serve à linha `skip-return done` e, se o R4 for aplicado, ao fechamento da janela. Independe dos extras: o finalize só
roda quando há extras, a observação roda em todo retorno.

| Campo | Tipo | Escrito | Lido | Limpo |
| --- | --- | --- | --- | --- |
| `returnWatchActive` | bool | fim de `RestorePrevWeaponsAndAmmo` | por quadro, no começo de `UpdateDeferredFinalize` | quando a linha `done` sai, no reset da sessão e no próximo retorno |
| `returnWatchStartMs` | uint64 | idem (`NowMs()` do começo do retorno) | idem | idem |
| `returnWatchRight`, `returnWatchLeft` | `TESBoundObject*` | o que o retorno pôs em cada mão (nulo para mão vazia ou magia não conhecida) | idem | idem |
| `returnWatchDrawn` | bool | idem: `weaponState == kDrawn` no começo do retorno | idem | idem |
| `returnWatchSawSwap` | bool | por quadro, quando uma troca em andamento é vista | idem | idem |
| `returnWatchSkip` | bool | idem: o retorno abriu a janela (`enabled`) | R4 (`Close("return-done")` só se verdadeiro) | idem |

Regra de fim (research R4, a mesma de "pronto" da spec 003), avaliada a cada quadro:

1. `elapsed = NowMs() - returnWatchStartMs`.
2. Troca em andamento = `IsEquipping || IsUnequipping || (returnWatchDrawn && weaponState != kDrawn)`. Se verdadeira,
   `returnWatchSawSwap = true`.
3. Fim quando `elapsed >= kPostExitMinSettleMs` (100 ms) **e** `IsHandReady(right) && IsHandReady(left)` **e** sem
   troca em andamento **e** (`returnWatchSawSwap || elapsed >= kPostExitNoSwapSettleMs` (350 ms)).
4. Ou `elapsed >= 2000` (`timeout=1`).

As constantes vêm de `include/input/InputTiming.h` (`BowInput::Timing`).

## Plano B (só se H1 falhar, R3)

| Campo | Tipo | Significado |
| --- | --- | --- |
| `pendingSpellRight`, `pendingSpellLeft` | `SpellItem*` | magias que esperam a janela fechar |

Fluxo: o retorno equipa os itens com a janela aberta e guarda as magias; quando a janela fecha, `EquipPrevSpells` roda
com elas e os campos são limpos. Load, novo jogo e reset limpam sem equipar. As regras de magia esquecida
(`HasSpell`) e de magia de duas mãos continuam as de `EquipPrevSpells`.

## Matriz de investigação

Uma linha por combinação da FR-001, preenchida duas vezes (antes e depois). Formato e colunas no
[quickstart](quickstart.md#matriz).
