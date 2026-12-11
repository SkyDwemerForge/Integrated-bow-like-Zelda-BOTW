# Data Model: Conjuntos de arco e flecha com roda de troca rápida

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Research**: [research.md](research.md)

Todos os tipos abaixo são do thread principal (hook de PollInputDevices), exceto os snapshots, lidos pelo Present, e
`BowConfig::setCount`, escrito pela aba General.

## BowSet

Um conjunto (arco + flecha). Valores, sem ponteiros do jogo: sobrevive a load e a saves.

| Campo | Tipo | Regra |
| --- | --- | --- |
| `bowFormID` | `uint32` | `0` = sem arco. Deve ser um `TESObjectWEAP` arco ou besta |
| `bowUniqueID` | `uint16` | A cópia exata (`ExtraUniqueID`). `0` = qualquer cópia do `formID` (R2) |
| `arrowFormID` | `uint32` | `0` = sem flecha (o modo arco usa a equipada). Deve ser um `TESAmmo` |

- `HasBow()` = `bowFormID != 0`. `IsEmpty()` = sem arco e sem flecha.
- O mesmo `(bowFormID, bowUniqueID)` pode estar em vários conjuntos (FR-006).

## BowSets (`BowState::BowSets`, novo)

| Campo | Tipo | Regra |
| --- | --- | --- |
| `sets` | `std::array<BowSet, 8>` | `kMaxSets = 8`. Todos são guardados; só os `N` primeiros aparecem (FR-005) |
| `active` | `uint8` | `0..7`; sempre `< N` depois de `OnFrame` (R4) |
| `lastCount` | `uint8` | O último `N` visto, para detectar a mudança vinda da aba |
| `pendingWheelSet` | `int8` | `-1` ou o conjunto escolhido na roda à espera do fim da saída do modo (R6). Uma escolha nova substitui; load e novo jogo limpam |

Operações (todas no thread principal):

| Operação | Efeito |
| --- | --- |
| `SetBow(i, weap, extra)` | Garante a `ExtraUniqueID` da cópia (R2) e grava em `sets[i]`. `i == active`: também `ChooseBow` (espelho). Devolve se mudou |
| `SetArrow(i, ammo)` | Grava em `sets[i]`. `i == active`: também `SetPreferredArrow` |
| `ClearBow(i)` / `ClearArrow(i)` | Limpa o campo. `i == active`: também `ClearChosenBow` / `SetPreferredArrow(nullptr)` |
| `Activate(i)` | Só se `sets[i]` tem arco **disponível**. `active = i` e `ApplyActiveToMirror()` |
| `ApplyActiveToMirror()` | Espelho = conjunto ativo: `ChooseBow(cópia)` ou `ClearChosenBow()`, e `SetPreferredArrow` (R1) |
| `EnsureMirror()` | Espelho vazio e conjunto ativo com arco disponível: `ApplyActiveToMirror()` |
| `OnMirrorCopyChanged(formID, uid)` | O espelho passou a outra cópia do mesmo arco: atualiza `sets[active].bowUniqueID` |
| `IsAvailable(i)` | Arco do conjunto no inventário, com a cópia certa quando `uid != 0` (R2) |
| `OnFrame()` | Aplica `N` (R4) e o `pendingWheelSet` (R6) |
| `FromPrefs(prefs)` / `ToPrefs()` | Conversão com `SaveBowPrefs` (R3) |
| `Reset()` | Novo jogo: tudo vazio, `active = 0` |

### Transições do conjunto ativo

```text
           Activate(i) [roda, arco disponível, modo inativo]
  ativo=a ─────────────────────────────────────────────────▶ ativo=i  + espelho refeito
     │
     │ N reduzido e a ≥ N
     ▼
  ativo = primeiro visível com arco (ou 0)  + espelho refeito

  roda com o modo saindo ──▶ pendingWheelSet=i ──[modo inativo]──▶ Activate(i)
```

## SaveBowPrefs (mudado)

`Persistence/SaveBowDB.h`. Uma entrada de `SaveBows.json` por save ([contrato](contracts/savebows-json.md)).

| Campo | Tipo | Regra |
| --- | --- | --- |
| `sets` | `std::array<BowSet, 8>` | Novo |
| `active` | `uint8` | Novo |
| `bow`, `bowUniqueID`, `arrow` | como hoje | Escritos com o conjunto ativo; lidos só sem `sets` (save antigo → conjunto 1, FR-008) |

## IntegratedBowState (mudado)

`State/SessionState.h`.

| Campo novo | Tipo | Regra |
| --- | --- | --- |
| `modeBow` | `ChosenInstance` | O arco que `EnterBowMode` equipou. A restauração desequipa este, não o espelho (R6) |
| `modeAmmo` | `TESAmmo*` | A flecha preferida que `EnterBowMode` equipou, ou `nullptr`. A restauração desequipa esta |

Os dois são limpos no fim de `RestorePrevWeaponsAndAmmo`, em `ForceImmediateExit` e em `Reset`.

## BowConfig (mudado)

| Campo novo | Tipo | Regra |
| --- | --- | --- |
| `setCount` | `std::atomic<int>` | `1..8`, padrão 4. `[Sets] Count` no `IntegratedBow.ini` (FR-002, FR-027) |

`chosenBowFormID`, `chosenBowUniqueID` e `preferredArrowFormID` continuam, como espelho do conjunto ativo.

## WheelState (`IntegratedBow::Wheel`, novo)

| Campo | Tipo | Regra |
| --- | --- | --- |
| `open` | `bool` | |
| `openedBy` | `enum {Keyboard, Gamepad}` | Qual combo abriu: soltar uma tecla **dele** escolhe (FR-015) |
| `pointer` | `Vec2` | Vetor do centro, em pixels de tela, limitado ao raio do anel (R7) |
| `hovered` | `int8` | `-1` (centro) ou o conjunto do setor apontado |
| `passRelease` | `bitset<kMaxCode>` | Códigos apertados antes de abrir: a soltura passa para o jogo (R7) |
| `lastRefreshMs` | `int64` | Para atualizar o `SetsSnapshot` a cada 250 ms (R9) |

Transições:

```text
 fechada ──[hotkey do popup completa, fora de menus, IsInputBlockedByMenus()==false]──▶ aberta
            (modo arco ativo/entrando/saindo: ExitForWheel() antes, R5)
 aberta ──[solta tecla do combo openedBy]──▶ fechada + escolhe hovered (Activate ou pendente; -1 = nada)
 aberta ──[Esc / Y]──▶ fechada, nada muda
 aberta ──[um menu abre / IsInputBlockedByMenus() / capture / Menu Framework]──▶ fechada, nada muda
```

## Popup (mudado)

`PopupState` ganha `hoveredSet` (`int8`). `Choose()` e `Clear()` passam a agir em `(hoveredSet, elemento)` por
`BowSets::SetBow/SetArrow/ClearBow/ClearArrow`. O Quick Choose age em `BowSets::active`. As travas de FR-004a não mudam.

## Snapshots (`UI/HudSnapshot.h`)

### SetView (novo)

| Campo | Tipo |
| --- | --- |
| `empty`, `hasBow`, `available` | `bool` |
| `bowKind`, `bowIcon` | `WeaponKind`, `IconKey` |
| `ammoFormID`, `ammoKind`, `ammoIcon`, `ammoCount` | como na `HudSnapshot` (`ammoFormID == 0`: círculo da flecha vazio) |
| `bowName`, `ammoName` | `std::string` |

### SetsSnapshot (novo)

| Campo | Tipo | Regra |
| --- | --- | --- |
| `count` | `uint8` | `N` |
| `active` | `uint8` | |
| `sets` | `std::array<SetView, 8>` | Só os `count` primeiros valem |

Publicado só com o popup ou a roda abertos, ou em prévia (R9).

### PopupSnapshot (mudado)

`hovered` passa a `hoveredSet` + `hoveredElement`. `acceptsBow`/`acceptsArrow` valem para todos os conjuntos (todos
aceitam o mesmo tipo de item).

### WheelSnapshot (novo)

| Campo | Tipo |
| --- | --- |
| `open`, `preview` | `bool` |
| `pointerX`, `pointerY` | `float` (vetor relativo ao centro) |
| `hovered` | `int8` |
| `hintDevice` | `HintDevice` |
| `hotkeyKeys` | `std::array<int, 3>` (o combo que abriu, para o ícone da dica "soltar") |
| `hintUse`, `hintCancel`, `title`, `subtitle` | `std::string` (títulos = nomes do arco e da flecha apontados) |

## Estilo (`UI/HudStyle.h`)

`WheelStyle` novo, `PopupStyle` com `activeColor` novo ([contrato](contracts/wheel-style-ini.md)).
