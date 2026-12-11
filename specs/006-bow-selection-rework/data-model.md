# Data Model: Nova escolha de arco e flecha

**Feature**: [spec.md](spec.md) | **Research**: [research.md](research.md)

Os tipos abaixo são de projeto: nomes finais podem mudar no código, mas campos, regras e transições valem.

## ComboConfig (config, persistido)

Uma hotkey do mod: um combo de teclado e um de controle (FR-022).

| Campo | Tipo | Regra |
| --- | --- | --- |
| `kb[3]` | `atomic<int>` | `-1` (vazio), scan code `0..255` ou mouse `256..265`. Código de controle vira `-1` (FR-022a). |
| `gp[3]` | `atomic<int>` | `-1` (vazio) ou índice de botão `0..15` (tabela de `GamepadIdToIndex`). Qualquer outro valor vira `-1`. |

- Um combo com todos os campos `-1` nunca completa.
- Teclas repetidas no mesmo combo contam uma vez.
- Dois combos são **iguais** se têm o mesmo conjunto de teclas, em qualquer ordem (FR-024).
- Um combo **contém** outro se o conjunto dele é um superconjunto estrito do outro (FR-020).

`BowConfig` troca `ScanCode1..3` por `ComboConfig activation` e `ComboConfig popup`. Padrões em
[research.md R8](research.md#r8-hotkeys-com-combos-separados-fr-022-a-fr-024-fr-030); formato em
[contracts/config-ini.md](contracts/config-ini.md).

## HotkeyBinding (runtime)

Cópia de um `ComboConfig` em códigos unificados (controle = `266 + índice`), usada pelo `HotkeyDetector`, pelo
`EventFilter`, pelo `InventoryMenuHold` e pelo resolvedor. Recarregada no "Apply changes" e no início do jogo, como o
`SetCombo` de hoje.

| Campo | Tipo |
| --- | --- |
| `kb` | `std::array<int, 3>` (unificado) |
| `gp` | `std::array<int, 3>` (unificado) |

Substitui `HotkeyConfig::bowCombo`.

## ConsideredItem (runtime, thread principal)

O item que uma escolha vai usar (FR-001 a FR-004).

| Campo | Tipo | Notas |
| --- | --- | --- |
| `kind` | `None \| Weapon \| Ammo \| Other` | `Weapon` = arco ou besta; `Ammo` = flecha ou virote |
| `base` | `TESBoundObject*` | nulo se `None` |
| `extra` | `ExtraDataList*` | a linha exata (lista nativa) ou nulo (GFx, fallback sem cópia viva) |
| `source` | `NativeList \| GfxPath \| LastEquipped` | só para o log |
| `name` | `std::string` | para as dicas do popup e a mensagem do Quick Choose |

Obtido por `ReadConsidered(target)`, onde `target` diz qual tipo se quer no fallback (o do arco usa o último arco
equipado; o da flecha, a última flecha). Com hover lido, `target` não muda o resultado.

## LastEquipped (runtime, atômicos)

Escrito pelo sink de `TESEquipEvent` (R2), lido no thread principal.

| Campo | Tipo |
| --- | --- |
| `weaponFormID` | `atomic<uint32>` |
| `weaponUniqueID` | `atomic<uint16>` |
| `ammoFormID` | `atomic<uint32>` |

Só equipes do jogador, com `equipped == true`, fora do modo arco e fora da restauração do equipamento.

## PopupState (runtime, thread principal)

| Campo | Tipo | Notas |
| --- | --- | --- |
| `open` | `bool` | |
| `considered` | `ConsideredItem` | lido uma vez, ao abrir |
| `cursor` | `Vec2` | em pixels de tela; começa no centro do popup, preso à tela |
| `hovered` | `None \| Bow \| Arrow` | elemento sob o cursor (o da flecha vence na sobreposição) |
| `menuHidden` | `bool` | se `_root.Menu_mc._visible` foi posto em `false` e precisa voltar |

### Transições

```text
Fechado --(combo do popup completo no inventário)--> Aberto [lê considered; esconde o menu]
Aberto  --(combo do popup | Esc | Y | clique fora)--> Fechado [mostra o menu]
Aberto  --(inventário fecha | outro menu abre por cima | menu fecha por fora)--> Fechado
Aberto  --(escolher sobre elemento que aceita, CanChangeChoice)--> Aberto [aplica a escolha; atualiza a lista]
Aberto  --(limpar sobre elemento, CanChangeChoice)--> Aberto [limpa a escolha; atualiza a lista se era o arco]
Aberto  --(escolher ou limpar, !CanChangeChoice)--> Aberto [nada muda; dica "saia do modo arco"]
```

"Outro menu abre por cima" = algum destes menus fica aberto junto do inventário: `Journal Menu`, `Console`,
`Loading Menu`, `Main Menu`, `MessageBoxMenu`, `Tutorial Menu`. Não usa `GameIsPaused()`, que já é verdadeiro com o
inventário aberto.

`CanChangeChoice()` = `!BowState::IsUsingBow() && !BowState::IsEquipingBow()` (FR-004a, research R3).

"Clique fora" = escolher (clique esquerdo ou A) com o cursor fora dos dois elementos e fora da faixa de dicas.

## PopupSnapshot (main → Present)

Publicado junto do `HudSnapshot`, sob o mesmo mutex. Sem tipos do jogo.

| Campo | Tipo |
| --- | --- |
| `open` | `bool` |
| `cursor` | `Vec2` |
| `hovered` | `None \| Bow \| Arrow` |
| `acceptsBow`, `acceptsArrow` | `bool` (destaque, FR-008) |
| `locked` | `bool`: `!CanChangeChoice()`; sem destaque e com a dica `Popup_Hint_BowModeActive` (FR-004a) |
| `bowIcon`, `ammoIcon`, `bowKind`, `ammoKind`, `ammoCount` | como no `HudSnapshot` (escolha atual) |
| `consideredName` | `std::string` |
| `hintDevice` | `Keyboard \| Xbox \| PlayStation` |
| `toast` | `{ text, startMs }` da última mensagem do Quick Choose (R9) |

## MenuHoldState (runtime, thread principal)

Porte do `MagicMenuHoldStore` do Magics (R6).

| Campo | Tipo | Notas |
| --- | --- | --- |
| `queue` | `deque<HeldEvent>` | apertos e solturas retidos, em ordem |
| `outbox` | `deque<HeldEvent>` | liberados, esperando reenvio (um por frame) |
| `kbFate`, `gpFate` | `array<Fate, N>` | `None \| Held \| Handing \| Passed \| Consumed` por tecla |

`HeldEvent = { device, rawIdCode, userEvent, value, heldSecs, unifiedCode, isPress, ageSecs }`.

## OwnerResolverState (runtime)

Porte do `QuickBindState` reduzido a dois donos (R7).

| Campo | Tipo |
| --- | --- |
| `wasDown` | bits `{Popup, Activation}` do frame anterior |
| `pending` | bits dos donos esperando um combo mais longo |
| `pendingSecs[2]` | `float` |

## Escolha (efeito, reaproveitado)

Arco escolhido e munição preferida não mudam de forma: `BowConfig::chosenBowFormID`, `chosenBowUniqueID`,
`preferredArrowFormID`, o `SaveBowDB` por save e a marca " (chosen)" no `ExtraTextDisplayData` da cópia. A única mudança
de regra é o fim do toggle (R3): escolher o arco que já é o escolhido não muda nada.
