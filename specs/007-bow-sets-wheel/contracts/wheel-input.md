# Contract: entrada da roda, saída do modo arco e ordem por frame

**Requisitos**: FR-013 a FR-020, FR-023 a FR-026 | **Research**: R5, R6, R7

## §1. Ordem por frame (hook de PollInputDevices)

```text
UpdateBowInputState            (inalterado)
HandleCaptureEvents            (inalterado)
InventoryFrame                 (inalterado: popup e Quick Choose no inventário)
WheelFrame                     NOVO
  ├─ roda aberta: Wheel::FilterEvents(head)  (§3) e checagem de fechamento (§4)
  └─ roda fechada, fora de menus: ResolveOwners(...) só para o dono Popup (§2)
       └─ disparou: ExitForWheel() se preciso (§5), Wheel::Open()
if (!blocked): ProcessSpecialEvents, FilterBowEvents   (inalterados; com a roda aberta já não veem ataques nem hotkeys)
ProcessBowLogic                (HotkeyDetector recebe blocked || Wheel::IsOpen())
BowSets::OnFrame               NOVO (N mudou, escolha pendente)
Hud::State::OnFrame, Popup::OnFrame, Wheel::OnFrame (publica WheelSnapshot e SetsSnapshot)
...
```

"Fora de menus" = `!InputGate::IsInputBlockedByMenus()` e sem captura de hotkey e sem janela do Menu Framework. Inclui
os estados do jogador que já bloqueiam a ativação (montado, em diálogo, kill move, morto), Edge Cases.

## §2. Abrir a roda

- O dono `Popup` do resolvedor da spec 006 dispara com o combo de teclado ou o de controle completo.
- Combo da ativação contido no do popup (ativação `V`, popup `Shift + V`), completados no mesmo frame: vale a roda; a
  ativação ganha `suppressUntilReleased` e não entra.
- Combo do popup contido no da ativação (popup `H`, ativação `Shift + H`): o resolvedor faz a roda esperar até 0,3 s; se
  a ativação completar, a roda não abre.
- Ao abrir: `openedBy` = o dispositivo do combo que completou (os dois completos no mesmo frame: teclado); `passRelease` = os códigos apertados neste momento cujo
  aperto chegou ao jogo; `pointer = (0, 0)`; `hovered = -1`; `RE::PlaySound("UIMenuFocus")`.

## §3. Filtro com a roda aberta

| Evento | Ação |
| --- | --- |
| `kMouseMove` | Removido. `pointer += (dx, dy) × 1.0`, limitado a `ringRadius` |
| `kThumbstick` direito | Removido. Com módulo maior que 0,25: `pointer = normalize(x, -y) × ringRadius`. Senão mantém |
| `kThumbstick` esquerdo | Passa (o jogador anda) |
| Botão, código no combo do popup ou da ativação | Removido (aperto, segurar e soltura), exceto a soltura de um código em `passRelease` |
| Botão do mouse, `LT`, `RT`, user event de ataque ou bloqueio | Removido, exceto soltura em `passRelease`. Depois de uma puxada manual cancelada (§5), a soltura do botão de ataque também é removida |
| `Esc` (aperto) ou `Y` do controle (aperto) | Removido; fecha a roda sem escolher (§4). A soltura também é removida |
| Qualquer outro botão (WASD, pular, correr, agachar, favoritos...) | Passa |
| `kChar` | Passa |

`hovered = SliceAt(pointer, N, 0.35 × raioInterno)`, recalculado a cada evento.

## §4. Fechar a roda

| Gatilho | Resultado |
| --- | --- |
| Uma tecla do combo `openedBy` sai de `down` | Fecha. `hovered >= 0`: escolhe (§6). `-1`: nada. `UIMenuOK` se mudou, `UIMenuCancel` se não |
| `Esc` / `Y` | Fecha, nada muda, `UIMenuCancel` |
| Qualquer menu abre, `IsInputBlockedByMenus()`, captura de hotkey, janela do Menu Framework, load | Fecha, nada muda, sem som |

Fechar zera `pointer`, `hovered` e `passRelease`. Fechar nunca reativa o modo arco (FR-026).

## §5. `BowModeController::ExitForWheel()`

Chamada no frame em que a roda vai abrir, quando `IsUsingBow() || IsEquipingBow() || Exit().pending`:

1. `AutoAttackController::Get().BeginCancel()`: corda solta sem disparo (FR-025). Se o auto ataque não estava no
   controle e o estado de ataque do jogador é `kBowDraw`, `kBowAttached` ou `kBowDrawn` (puxada manual): mandar uma
   soltura suprimida (`AttackCommand{hand = Right, phase = Release, origin = Cancel, suppressRelease = true}` pelo
   `AttackDelivery::Deliver`) e devolver `true` (`ConsumeAttackButtons`), para a roda tirar de `passRelease` os
   botões de ataque físicos apertados.
2. `CancelPostExitAction("wheel")`.
3. `Exit().pending`: `delayMs = 0` (sai agora, mantendo `waitForEquip`). Senão, com o modo ativo:
   `ScheduleExitBowMode(!IsBowEquipped(), 0)`.
4. `hotkeyDown = false`; `GetHotkeyRuntimeMut().suppressUntilReleased = true`.

A saída corre pelo caminho normal (`UpdateExitPending` → `CompleteExit(Normal)` → `ExitBowMode`), com sheathe fora de
combate e restauração imediata em combate. A restauração desequipa `modeBow` e `modeAmmo` (research R6).

Log (debug): `[Wheel] exit bow mode for the wheel (using={}, equipping={}, exitPending={})`.

## §6. Escolher um conjunto

```text
i = hovered
sets[i] sem arco ou indisponível ──▶ nada (log "[Wheel] set {} not selectable")
modo inativo (!IsUsingBow && !IsEquipingBow) ──▶ BowSets::Activate(i)
senão ──▶ pendingWheelSet = i (aplicado por BowSets::OnFrame quando o modo ficar inativo; sem descarte por tempo)
```

`Activate` não equipa nada (FR-018): só refaz o espelho, e a HUD mostra o par novo no frame seguinte.

## §7. Popup no inventário (mudanças sobre a spec 006, contrato `popup-input.md`)

- O cursor abre sobre o arco do conjunto ativo.
- `Choose()` / `Clear()` agem no `(conjunto, elemento)` sob o cursor (`HitRing`).
- Clique fora de todos os pares e das dicas fecha o popup, como hoje.
- Nenhuma outra regra muda (retenção de 0,3 s, botões do controle, trava de FR-004a).
