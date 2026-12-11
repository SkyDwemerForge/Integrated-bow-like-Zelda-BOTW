# Data Model: ataque e block durante a saída do modo Hold

**Feature**: [spec.md](spec.md) | **Research**: [research.md](research.md)

Tudo é estado em memória do `BowModeController`, nada é salvo. A única configuração envolvida
(`CancelHoldExitDelayOnAttackPatch` no INI) não muda de nome nem de formato.

## Período de graça (existente, sem mudança)

Representado por `ExitState` com `pending = true` e `delayMs > 0` no modo Hold com Auto Attack e a hotkey solta.
`IsInHoldAutoExitDelay()` continua sendo a regra que diz se um clique está dentro dele.

## Equipamento anterior (existente, ampliado para magias — US4, research R10)

`IntegratedBowState::prevRight` / `prevLeft` (`ChosenInstance { base, extra }`) e `prevRightFormID` /
`prevLeftFormID`. Nenhum campo novo; muda o que `base` pode conter:

| Conteúdo da mão ao entrar | `base` | `extra` | Como volta |
| --- | --- | --- | --- |
| Arma, escudo, tocha, pergaminho (item de inventário) | o item | `ExtraDataList` da cópia | `EquipObject`, como hoje |
| Magia de uma mão | a `SpellItem` | `nullptr` | `EquipSpell` com o slot da mão (`kRightHandEquip`/`kLeftHandEquip`) |
| Magia de duas mãos (ritual) | a `SpellItem` nas duas mãos | `nullptr` | uma única `EquipSpell` com `spell->GetEquipSlot()` |
| Nada (punhos) | `nullptr` | `nullptr` | nada; o arco é tirado da mão |

Regras:

- Captura: `GetEquippedEntryData(hand)` primeiro; se vazio e `GetEquippedObject(hand)->Is(RE::FormType::Spell)`, a
  magia.
- Devolução: itens de inventário primeiro, magias depois; magia só se `player->HasSpell(spell)`.
- O arco é tirado da mão quando **nenhuma** mão recebe item de inventário (inclui o caso "só magias").

## Motivo de saída (novo)

| Valor | Quando | Caminho de `ExitBowMode` |
| --- | --- | --- |
| `Normal` | fim do período de graça, Toggle, Smart, embainhar | atual: guarda a arma se não estava sacada e fora de combate; senão reequipa na hora |
| `AttackOrBlock` | cancelamento do período de graça por ataque ou block | sempre reequipa na hora, arma sacada (R6) |

`CompleteExit(reason)` recebe o motivo; o padrão é `Normal`, então as chamadas existentes não mudam.

## Ação depois da saída (`PostExitActionState`, substitui `PostExitAttackState`)

| Campo | Significado |
| --- | --- |
| `stage` | `Idle`, `WaitingReady`, `Pressed`, `Draining` (ver transições) |
| `button` | `Right` (`"Right Attack/Block"`) ou `Left` (`"Left Attack/Block"`) |
| `shape` | `Tap` (ataque) ou `Mirror` (block), conforme R5 |
| `srcDevice`, `srcIdCode`, `srcUnified` | botão físico que cancelou; usado para remover os eventos dele (R3) e saber se ainda está pressionado (`Inputs().down[srcUnified]`) |
| `startedAtMs` | quando o cancelamento aconteceu; base do limite de 3 s |
| `pressedAtMs` | quando o "pressionar" sintético foi enviado; base dos ~100 ms do toque e do tempo de "segurando" |
| `sawSwap` | a troca de arma foi vista em andamento (`weaponState != kDrawn`, `IsEquipping` ou `IsUnequipping`); sem ela, "pronto" só depois de `kPostExitNoSwapSettleMs` (R4) |
| `desiredRight`, `desiredLeft` | o que `RestorePrevWeaponsAndAmmo` vai equipar em cada mão (`nullptr` = mão vazia; pode ser magia, ver "Equipamento anterior"); copiados de `prevRight`/`prevLeft` **antes** da restauração, que os limpa. Uma magia que o jogador não conhece mais (`!HasSpell`) vira `nullptr`, porque não vai voltar |

### Transições

```text
Idle
  └─ clique de ataque/block no período de graça, opção ligada ─▶ WaitingReady
        (CompleteExit(AttackOrBlock); grava button, shape, src*, desired*, startedAtMs)

WaitingReady
  ├─ equipamento pronto (R4) ─▶ Pressed           (envia "pressionar")
  ├─ Mirror com o botão físico solto ─▶ Idle       (descartado: released; nada é enviado)
  ├─ 3 s sem ficar pronto ──────▶ Draining | Idle (descartado: timeout)
  ├─ menu/estado que bloqueia ──▶ Draining | Idle (descartado: blocked)
  └─ hotkey pressionada / ForceImmediateExit ─▶ Draining | Idle (descartado: hotkey | force)

Pressed (envia "segurando" a cada quadro)
  ├─ Tap:    ~100 ms desde pressedAtMs ─────────────▶ Draining | Idle (envia "soltar")
  └─ Mirror: botão físico solto ────────────────────▶ Idle            (envia "soltar")
  └─ menu/estado que bloqueia ──────────────────────▶ Draining | Idle (envia "soltar")

Draining
  └─ botão físico solto ─▶ Idle
```

`X ─▶ Draining | Idle`: vai para `Draining` se o botão físico ainda estiver pressionado, senão direto para `Idle`.

### Regras

- **Remoção de eventos** (R3), aplicada por `FilterBowEvents`:
  - em `WaitingReady`, `Pressed` e `Draining`: remove todo evento com `device == srcDevice && idCode == srcIdCode`;
  - em `WaitingReady`: remove também qualquer evento `"Left Attack/Block"` ou `"Right Attack/Block"` de outro botão.
- **Um cancelamento por vez** (FR-007): `ProcessSpecialEvents` só inicia uma ação em `Idle`; no mesmo quadro, o
  primeiro evento de ataque/block da lista vence.
- **Mirror solto antes de ficar pronto**: em `WaitingReady`, se o botão físico de block foi solto, a ação é
  descartada (`reason=released`) e nada é enviado: o toque só cancela o modo arco.
- **Pronto** (R4): `IsHandReady(desiredRight, false) && IsHandReady(desiredLeft, true) && weaponState == kDrawn &&
  !IsEquipping && !IsUnequipping`.
- `ForceImmediateExit` e `SetMode` levam o estado para `Idle` sem enviar nada.

## Constantes de tempo (`InputTiming.h`)

| Constante | Valor | Substitui |
| --- | --- | --- |
| `kPostExitReadyTimeoutMs` | 3000 | `kPostExitAttackDownDelayMs` (100) |
| `kPostExitTapMs` | 100 | `kPostExitAttackTapMs` (200) e `kPostExitAttackMinHoldMs` (200) |
| `kPostExitMinSettleMs` | 100 | — (nunca "pronto" antes disso) |
| `kPostExitNoSwapSettleMs` | 350 | — ("pronto" sem ver a troca, ex.: Skip Equip Animation) |
