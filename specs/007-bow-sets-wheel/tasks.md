---

description: "Task list for spec 007: conjuntos de arco e flecha com roda de troca rápida"
---

# Tasks: Conjuntos de arco e flecha com roda de troca rápida

**Input**: Design documents from `specs/007-bow-sets-wheel/`

**Prerequisites**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [data-model.md](data-model.md),
[contracts/](contracts/), [quickstart.md](quickstart.md)

**Tests**: a spec não pede testes automatizados e o repo não tem (research R11). A validação de cada história é pelo
[quickstart.md](quickstart.md), na build debug. Lógica pura (`PlaceRing`, `HitRing`, `SliceAt`, leitura do JSON,
escolha do ativo ao reduzir N) fica sem tipos do jogo.

**Organization**: tarefas agrupadas por história da spec. US1 = montar conjuntos no inventário (P1), US2 = roda fora de
menus (P1), US3 = abrir a roda com o modo arco ativo (P2), US4 = número de conjuntos (P2), US5 = saves antigos (P3).

## Format: `[ID] [P?] [Story] Description`

- **[P]**: pode rodar em paralelo (arquivos diferentes, sem dependência de tarefa incompleta)
- **[Story]**: história a que a tarefa pertence (US1…US5)
- Caminhos relativos à raiz do repo. Os includes do código usam `Input/…`, `State/…`, `UI/…`, `Config/…`,
  `Persistence/…`; as pastas no disco são `include/input`, `include/State`, `include/UI`, `include/config`,
  `include/persistence` (Windows ignora a caixa).

## Regras gerais para toda tarefa

- Log verboso só com `BOW_DEBUG_LOG` (build debug), com os prefixos `[Sets]` e `[Wheel]`. `spdlog::info/warn` só para o
  que o contrato manda registrar uma vez.
- Textos visíveis pelo `IntegratedBow::Strings::Get("Chave", "padrão em inglês")`, com a chave adicionada em
  `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`.
- `<imgui.h>` e `SKSEMenuFramework.h` nunca na mesma unidade de compilação (spec 005, R3).
- O Present (`src/UI/HudRender.cpp`, `src/UI/HudDrawer.cpp`) nunca toca em `TESForm`, inventário, menus ou ator: só lê
  snapshots (spec 005, R7).
- `BowState::BowSets` e `IntegratedBow::Wheel` são do thread principal (hook de PollInputDevices). A aba do menu só
  grava `BowConfig::setCount` (atomic).
- O espelho (`IntegratedBowState::chosenBow`, `BowConfig::chosenBowFormID/chosenBowUniqueID/preferredArrowFormID`)
  **nunca** escreve de volta no conjunto, exceto o `uniqueID` da mesma arma (research R1).

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: arquivos de recurso distribuídos com o mod.

- [X] T001 [P] Acrescentar ao fim de `mod resources/SKSE/Plugins/IntegratedBow.ini` a seção `[Sets]` com o comentário e `Count = 4`, exatamente como em [contracts/savebows-json.md](contracts/savebows-json.md#sets-em-integratedbowini)
- [X] T002 [P] Em `mod resources/SKSE/Plugins/IntegratedBow_Styles.ini`: acrescentar `ActiveColor = 0xFFFFFFFF` (com o comentário) à seção `[Popup]` e criar a seção `[Wheel]` com `Scale = 1.2`, `OffsetX = 0`, `OffsetY = 0`, `ActiveColor = 0xFFFFFFFF`, `HighlightColor = 0xFF7AD2FF`, `HoverFillColor = 0x40FFFFFF`, `BackdropColor = 0x40000000` e os comentários de [contracts/wheel-style-ini.md](contracts/wheel-style-ini.md#wheel-nova)

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: conjuntos com espelho, gravação, número N, restauração segura, anel e desenho de um par. Tudo o que US1 e
US2 usam.

**⚠️ CRITICAL**: nenhuma história começa antes desta fase.

### Configuração e gravação

- [X] T003 [P] Em `include/config/Config.h`: acrescentar a `BowConfig` `std::atomic<int> setCount{4};` e as constantes `inline constexpr int kMinSets = 1; inline constexpr int kMaxSets = 8; inline constexpr int kDefaultSets = 4;`. Em `src/config/Config.cpp`: em `Load`, ler `[Sets] Count` com `_getInt(ini, "Sets", "Count", kDefaultSets)`; valor fora de `1 .. 8` é trazido para o limite mais próximo e registra uma vez `spdlog::info("[Config] [Sets] Count={} out of 1..8, using {}", …)`; em `Save`, gravar `ini.SetLongValue("Sets", "Count", setCount)` (FR-002, FR-027, research R4)
- [X] T004 [P] Em `include/persistence/SaveBowDB.h`: criar `struct SaveBowSet { std::uint32_t bow{0}; std::uint16_t bowUniqueID{0}; std::uint32_t arrow{0}; };` e acrescentar a `SaveBowPrefs` os campos `std::array<SaveBowSet, 8> sets{}; std::uint8_t active{0}; bool hasSets{false};` (mantendo `bow`, `bowUniqueID`, `arrow`). Em `src/persistence/SaveBowDB.cpp`: escrever `"version": 4` e, por save, `bow`/`bowUniqueID`/`arrow` (o conjunto ativo) mais `sets` (sempre 8 objetos `{bow, bowUniqueID, arrow}`) e `active`; ler `sets` quando for array (faltando = vazios, além de 8 = ignorados, campo ausente ou não numérico = 0, `hasSets = true`) e `active` (ausente ou fora de `0..7` = 0), conforme [contracts/savebows-json.md](contracts/savebows-json.md#leitura). A leitura sem `sets` deixa `hasSets = false` (tratada em US5)
- [X] T005 [P] Em `include/State/ChosenBow.h` e `src/State/ChosenBow.cpp`: expor `[[nodiscard]] std::uint16_t EnsureUniqueID(RE::TESBoundObject const* base, RE::ExtraDataList* extra);` que chama o `ResolveUniqueID` interno (garante a `ExtraUniqueID` da cópia; research R2), e `[[nodiscard]] bool IsBowCopyAvailable(std::uint32_t formID, std::uint16_t uniqueID);` (true se o `TESObjectWEAP` existe e está no inventário do jogador; com `uniqueID != 0`, só se `FindLiveExtraByUniqueID` acha a cópia)

### Conjuntos (`BowSets`)

- [X] T006 Criar `include/State/BowSets.h` com, no namespace `BowState`: `struct BowSet { std::uint32_t bowFormID{0}; std::uint16_t bowUniqueID{0}; std::uint32_t arrowFormID{0}; bool HasBow() const; bool IsEmpty() const; };`, `inline constexpr std::size_t kMaxSets = 8;` e o namespace `BowSets` com as funções de [data-model.md](data-model.md#bowsets-bowstatebowsets-novo): `const BowSet& At(std::size_t i)`, `std::uint8_t Active()`, `int VisibleCount()` (lê `setCount`, `1..8`), `bool SetBow(std::size_t i, RE::TESObjectWEAP* weap, RE::ExtraDataList* extra)`, `bool SetArrow(std::size_t i, RE::TESAmmo const* ammo)`, `bool ClearBow(std::size_t i)`, `bool ClearArrow(std::size_t i)`, `bool Activate(std::size_t i)`, `void ApplyActiveToMirror()`, `void EnsureMirror()`, `void OnMirrorCopyChanged(std::uint32_t formID, std::uint16_t uniqueID)`, `bool IsAvailable(std::size_t i)`, `void RequestWheelActivate(std::size_t i)`, `void OnFrame()`, `void FromPrefs(const IntegratedBow::SaveBowPrefs&)`, `IntegratedBow::SaveBowPrefs ToPrefs()`, `void Reset()`, e a função pura `[[nodiscard]] std::uint8_t ActiveAfterCountChange(const std::array<BowSet, kMaxSets>&, std::uint8_t active, int count)` (ativo `< count` fica; senão o primeiro `< count` com arco, ou 0)
- [X] T007 Implementar `src/State/BowSets.cpp`: estado `std::array<BowSet, 8> g_sets`, `std::uint8_t g_active`, `std::uint8_t g_lastCount`, `std::int8_t g_pendingWheelSet{-1}`. `SetBow`: só arcos/bestas, `uniqueID = EnsureUniqueID(weap, extra)`, grava; com `i == active` chama `BowState::ChooseBow(weap, extra)`; devolve se o conjunto mudou. `SetArrow`/`ClearBow`/`ClearArrow`: idem com `SetPreferredArrow`/`ClearChosenBow`/`SetPreferredArrow(nullptr)` quando `i == active`. `Activate(i)`: recusa se `i >= VisibleCount()` ou `!IsAvailable(i)`; senão `g_active = i` e `ApplyActiveToMirror()`. `ApplyActiveToMirror`: com arco, `ChooseBow(weap, FindLiveExtraByUniqueID(base, uid))` (com `uid == 0` ou cópia não achada, `extra = nullptr`), senão `ClearChosenBow()`; depois `SetPreferredArrow` com a flecha do conjunto (ou `nullptr`); por fim `RefreshInventoryListIfOpen()`. `EnsureMirror`: espelho vazio (`!HasChosenBow()`) e conjunto ativo com arco disponível → `ApplyActiveToMirror()`. `OnMirrorCopyChanged`: só se `formID == g_sets[g_active].bowFormID`, atualiza o `bowUniqueID`. Logs `[Sets]` em cada mudança (research R1, R2)
- [X] T008 Em `src/State/ChosenBow.cpp`, dentro de `EnsureChosenBowInInventory`: nos dois caminhos que trocam a cópia do espelho (`foundAnyExtra` e `anyFound`), chamar `BowSets::OnMirrorCopyChanged(formID, uniqueID)` depois de gravar em `cfg`. O caminho que termina em `ClearChosenBow()` **não** mexe no conjunto (research R1, Edge Case "arco saiu do inventário")
- [X] T009 Em `src/input/ModeController.cpp`, `OnKeyPressed`: chamar `BowState::BowSets::EnsureMirror()` logo antes de `BowState::EnsureChosenBowInInventory()` (research R1: o arco do conjunto ativo voltou ao inventário)
- [X] T010 Em `src/plugin.cpp`: `kNewGame` chama `BowState::BowSets::Reset()` (e o espelho vazio, como hoje); `kPostLoadGame` com entrada no `SaveBowDB` e `prefs.hasSets` chama `BowSets::FromPrefs(prefs)` e `BowSets::ApplyActiveToMirror()` no lugar do bloco atual de `LoadChosenBow`/`SetPreferredArrow` (o arco cujo form não existe mais fica no conjunto e só o espelho fica vazio); sem entrada, `BowSets::Reset()` e espelho vazio; `kSaveGame` grava `BowSets::ToPrefs()` (com `bow`/`bowUniqueID`/`arrow` = conjunto ativo). `ApplyPrefsToConfig`/`ReadPrefsFromConfig` deixam de ser usados para gravar (FR-004, research R3)

### Restauração segura

- [X] T011 Em `include/State/SessionState.h`: acrescentar a `IntegratedBowState` `ChosenInstance modeBow{}; RE::TESAmmo* modeAmmo{nullptr};` e limpar os dois em `src/State/SessionState.cpp` (`Reset`). Em `src/input/ModeController.cpp`: em `EnterBowMode`, gravar `st.modeBow = {bow, bowExtra}` logo depois do `EquipObject` do arco e `st.modeAmmo = preferred` só quando a flecha preferida foi equipada (senão `nullptr`); em `ForceImmediateExit`, zerar `modeBow` e `modeAmmo` (data-model "IntegratedBowState", research R6)
- [X] T012 Em `src/State/LoadoutRestore.cpp`, `RestorePrevWeaponsAndAmmo`: desequipar `st.modeBow` (com fallback para `st.chosenBow` se `modeBow.base` for nulo, para estados de antes da atualização) no lugar de `st.chosenBow`, e no ramo sem `prevAmmo` desequipar `st.modeAmmo` no lugar de `GetPreferredArrow()`; zerar `modeBow` e `modeAmmo` no fim (research R6)

### Anel e desenho de um conjunto

- [X] T013 [P] Em `include/UI/HudLayout.h`: acrescentar `inline constexpr int kMaxRing = 8;`, `struct RingPlacement { Vec2 center; float ringRadius = 0.f; float innerRadius = 0.f; float pxScale = 1.f; int count = 0; std::array<Placement, kMaxRing> pairs; };` e as funções puras `PlaceRing(const HudStyle& st, float scale, float offsetX, float offsetY, int n, float screenW, float screenH)` (par com a geometria da HUD escalada por `st.scale * scale * UiScale`; conjunto `i` no ângulo `-90° + i·360°/n`; `R = max(extent, 1.15·extent / (2·sin(π/n)))` com `extent` = diagonal da caixa do par, e `R = 0` com `n = 1`; centro = centro da tela + offsets × `UiScale`; `innerRadius = max(0, R - extent/2)`), `struct RingHit { int set = -1; PopupElement element = PopupElement::None; }; RingHit HitRing(const RingPlacement&, const HudStyle&, Vec2 pt)` (por par, a flecha antes do arco, como `HitElement`), `int SliceAt(Vec2 pointer, int n, float deadzone)` (`-1` dentro da zona morta; senão o setor do ângulo, conjunto 0 no alto, sentido horário) e `Rect RingHintsRect(const RingPlacement&)` (faixa embaixo do anel, como `PopupHintsRect`) (research R8)
- [X] T014 [P] Em `include/UI/HudStyle.h`: acrescentar `std::uint32_t activeColor = 0xFFFFFFFFu;` a `PopupStyle`; criar `struct WheelStyle { float scale = 1.2f; float offsetX = 0.f; float offsetY = 0.f; std::uint32_t activeColor = 0xFFFFFFFFu; std::uint32_t highlightColor = 0xFF7AD2FFu; std::uint32_t hoverFillColor = 0x40FFFFFFu; std::uint32_t backdropColor = 0x40000000u; bool operator==(const WheelStyle&) const = default; };` e o campo `WheelStyle wheel;` em `HudStyle`. Em `src/UI/HudStyle.cpp`: ler e gravar `[Popup] ActiveColor` e as sete chaves de `[Wheel]` com as faixas de [contracts/wheel-style-ini.md](contracts/wheel-style-ini.md#wheel-nova) (`Scale` `0.5 .. 4.0` com `Range::kPopupScaleMin/Max`, offsets `-2000 .. 2000`)
- [X] T015 [P] Em `include/UI/HudSnapshot.h`: acrescentar `struct SetView { bool empty = true; bool hasBow = false; bool available = false; std::uint32_t bowFormID = 0; WeaponKind bowKind = WeaponKind::Bow; IconKey bowIcon; std::uint32_t ammoFormID = 0; AmmoKind ammoKind = AmmoKind::Arrow; IconKey ammoIcon; std::int32_t ammoCount = 0; std::string bowName; std::string ammoName; };`, `struct SetsSnapshot { std::uint8_t count = 0; std::uint8_t active = 0; std::array<SetView, 8> sets; };` e `PublishSets`/`ReadSets` no namespace `Snapshot`, com o mesmo mutex (data-model "Snapshots")
- [X] T016 Em `src/UI/HudState.cpp` e `include/UI/HudState.h`: expor `void BuildSetsSnapshot(bool preview)` que, para cada um dos `VisibleCount()` conjuntos, preenche um `SetView` (`IsAvailable`, `ResolveIcon` com um cache por `formID`, `CountInInventory` da flecha, nomes) e publica com `Snapshot::PublishSets`; com `preview`, usa ícones internos e `kPreviewCount` nos conjuntos vazios. Só é chamada pelo popup e pela roda (research R9)
- [X] T017 Em `src/UI/HudState.cpp`, `OnFrame`: tratar o arco ativo indisponível como "sem arco". Guardar `g_bowAvailable`, recalculado com `BowState::IsBowCopyAvailable(cfg.chosenBowFormID, cfg.chosenBowUniqueID)` quando o `formID` muda, a cada 250 ms (o `kCountRefresh` da contagem) e quando o sink de `TESContainerChangedEvent` vê o `formID` do arco (estender o `ContainerSink` com um `g_watchedBow` atômico, como `g_watchedAmmo`); com `!g_bowAvailable`, `bow = nullptr` para o resto do frame (a HUD some, salvo `ShowWithoutItems`, e volta quando o arco volta) (Edge Case "arco de um conjunto saiu do inventário", research R1)
- [X] T018 Em `src/UI/HudDrawer.cpp`: extrair do `DrawPopup` atual uma função `DrawPair(ImDrawList* dl, const SetView& v, const Layout::Placement& p, const HudStyle& st, bool hoverBow, bool hoverArrow, bool acceptsBow, bool acceptsArrow, std::uint32_t highlightColor, std::uint32_t hoverFillColor, float alpha)` que desenha o arco, a flecha (sempre por cima), ícones, quantidade, preenchimento de hover e anel de destaque, e `DrawSetNumber(dl, index, count, p, st, alpha)` (número `1..N` pequeno, ao lado do par, na fonte da HUD; com `count == 1` não desenha nada, para o popup ficar igual ao da spec 006). `DrawCount` passa a receber a quantidade em vez da `HudSnapshot` inteira

**Checkpoint**: compila em release e debug; um save atual carrega com o par no conjunto ativo e o modo arco, a HUD e o
DIII funcionam como antes; entrar e sair do modo arco não muda (quickstart 22).

---

## Phase 3: User Story 1 - Montar vários conjuntos no inventário (Priority: P1) 🎯 MVP

**Goal**: o popup do inventário mostra os N pares em anel; escolher e limpar agem no par clicado; o Quick Choose age no
conjunto ativo.

**Independent Test**: no inventário, montar o conjunto 1 com um arco e flechas de aço e o conjunto 2 com uma besta e
virotes; fechar e reabrir o jogo e ver os dois conjuntos salvos (quickstart 1–6, 22).

- [X] T019 [US1] Em `include/UI/HudSnapshot.h`: trocar `PopupSnapshot::hovered` por `std::int8_t hoveredSet = -1;` e `std::uint8_t hoveredElement = 0;` (`Layout::PopupElement`) e ajustar os usos em `src/UI/Popup.cpp` e `src/UI/HudDrawer.cpp`
- [X] T020 [US1] Em `src/UI/Popup.cpp`: `Place` passa a usar `Hud::Layout::PlaceRing(st, st.popup.scale, st.popup.offsetX, st.popup.offsetY, BowSets::VisibleCount(), w, h)`; `Hovered` usa `HitRing`; `Open` põe o cursor no centro do arco do conjunto ativo; `OnFrame` chama `Hud::State::BuildSetsSnapshot(false)` ao abrir e a cada 250 ms com o popup aberto (e `BuildSetsSnapshot(true)` na prévia) e publica `hoveredSet`/`hoveredElement`; o clique fora de todos os pares e de `RingHintsRect` fecha, como hoje; o texto de status usa o item do elemento sob o cursor como hoje (contrato [wheel-input.md §7](contracts/wheel-input.md#7-popup-no-inventário-mudanças-sobre-a-spec-006-contrato-popup-inputmd))
- [X] T021 [US1] Em `src/UI/Popup.cpp`: `ApplyBow`/`ApplyAmmo` passam a receber o índice do conjunto e chamar `BowSets::SetBow(i, weap, item.extra)` / `BowSets::SetArrow(i, ammo)`; `detail::Choose()` e `detail::Clear()` agem no `hoveredSet` (`ClearBow`/`ClearArrow`), mantendo a trava `CanChangeChoice()` (FR-012a) e `RefreshInventoryListIfOpen()` quando o conjunto ativo muda; `OnQuickChoose()` usa `BowSets::Active()` como índice, com a mesma mensagem e som (FR-011, FR-012)
- [X] T022 [US1] Em `src/UI/HudDrawer.cpp`, `DrawPopup`: ler `Snapshot::ReadSets()`, calcular `PlaceRing` como em T020 e desenhar, para cada conjunto, `DrawPair` (hover pelo `hoveredSet`/`hoveredElement`, destaque `acceptsBow`/`acceptsArrow` em todos os pares, cores de `st.popup`), o anel `st.popup.activeColor` em volta do par ativo e `DrawSetNumber`; dicas em `RingHintsRect`; cursor como hoje. O parâmetro `HudSnapshot` deixa de ser usado para os ícones (FR-009, FR-010)
- [X] T023 [P] [US1] Em `src/UI/HudTab.cpp`, seção do popup: acrescentar `Color(L("HUD_PopupActive_Label", "Active set"), st.popup.activeColor)`; adicionar a chave `HUD_PopupActive_Label=Active set` em `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`

**Checkpoint**: US1 pronta e testável sozinha (quickstart 1–6, 22).

---

## Phase 4: User Story 2 - Trocar o conjunto ativo pela roda, fora de menus (Priority: P1)

**Goal**: segurar a hotkey do popup fora de menus abre a roda; apontar e soltar escolhe o conjunto ativo; o jogo segue;
o movimento passa; câmera e ataques ficam com a roda.

**Independent Test**: montar dois conjuntos (US1), sair do inventário, segurar a hotkey do popup, apontar o conjunto 2,
soltar, ativar o modo arco e ver o arco e a flecha do conjunto 2 (quickstart 7–14, 25, 26).

- [X] T024 [P] [US2] Em `include/UI/HudSnapshot.h`: acrescentar `struct WheelSnapshot { bool open = false; bool preview = false; float pointerX = 0.f; float pointerY = 0.f; std::int8_t hovered = -1; HintDevice hintDevice = HintDevice::Keyboard; std::array<int, 3> hotkeyKeys{-1, -1, -1}; std::string hintUse; std::string hintCancel; std::string title; std::string subtitle; };` e `PublishWheel`/`ReadWheel` (data-model "WheelSnapshot")
- [X] T025 [US2] Criar `include/UI/Wheel.h` (namespace `IntegratedBow::Wheel`, sem ImGui): `bool IsOpen()`, `void Open(bool byGamepad)`, `void ConsumeAttackButtons()`, `void Close(const char* reason, bool choose)`, `void FilterEvents(RE::InputEvent** evns)`, `void OnFrame(float dt)`, `void MarkPreview()`, e em `detail`: `void MovePointer(float dx, float dy)`, `void SetRightStick(float x, float y)`
- [X] T026 [US2] Implementar `src/UI/Wheel.cpp`: `WheelState` de [data-model.md](data-model.md#wheelstate-integratedbowwheel-novo) (`open`, `openedBy`, `pointer`, `hovered`, `passRelease` como `std::bitset<BowInput::kMaxCode>`, `lastRefreshMs`). `Open`: guarda `openedBy`, marca em `passRelease` os códigos com `Inputs().down` ligados, zera `pointer`/`hovered`, chama `Hud::State::BuildSetsSnapshot(false)`, toca `UIMenuFocus`. `ConsumeAttackButtons()`: tira de `passRelease` os códigos de botão de ataque (mouse esquerdo, `RT`, e os códigos mapeados para `Right Attack/Block`) que estão em `down`. `Close(reason, choose)`: com `choose` e `hovered >= 0`, chama o §6 do contrato (`BowSets::Activate(hovered)` se `!IsUsingBow() && !IsEquipingBow()`, senão `BowSets::RequestWheelActivate(hovered)`), toca `UIMenuOK` se mudou ou `UIMenuCancel` se não; zera o estado. `OnFrame`: fecha sem escolher se `InputGate::IsInputBlockedByMenus()`, captura de hotkey ou janela do Menu Framework (contrato §4); atualiza o `SetsSnapshot` a cada 250 ms; recalcula `hovered = Layout::SliceAt(pointer, N, 0.35f * ring.innerRadius)`; publica `WheelSnapshot` com `title`/`subtitle` = nome do arco e da flecha do conjunto apontado; sem conjunto apontado ou conjunto sem arco, `title = Wheel_NoSet` e `subtitle` vazio; arco fora do inventário, `subtitle = Wheel_Unavailable`; conjunto sem flecha, `subtitle = Wheel_NoArrow`; `hotkeyKeys` = o combo `openedBy` da hotkey do popup, `hintDevice` de `st.buttonIcons`; prévia por 250 ms após `MarkPreview()`. `MovePointer` soma e limita a `ring.ringRadius`; `SetRightStick` com módulo `> 0.25` põe `pointer = normalize(x, -y) × ringRadius`, senão mantém (research R7)
- [X] T027 [US2] Implementar `src/UI/WheelInput.cpp` (`Wheel::FilterEvents`) seguindo a tabela de [contracts/wheel-input.md §3](contracts/wheel-input.md#3-filtro-com-a-roda-aberta): `kMouseMove` removido → `MovePointer`; analógico direito removido → `SetRightStick`; analógico esquerdo passa; botões no combo do popup ou da ativação removidos (aperto, segurar e soltura), exceto a soltura de código em `passRelease`; botões do mouse, `LT`/`RT` e user events de ataque/bloqueio (`InputGate::IsAttackEvent`) removidos, exceto soltura em `passRelease` (depois de `ConsumeAttackButtons()` a soltura do botão de ataque também é removida, FR-025); aperto de `Esc` (0x01) ou `Y` do controle fecha com `Close("esc", false)` e é removido (a soltura também); `kChar` e o resto passam. Depois do laço: se alguma tecla do combo `openedBy` não está mais em `Inputs().down`, `Close("release", true)` (contrato §4)
- [X] T028 [US2] Em `src/Hooks.cpp`: criar `WheelFrame(RE::InputEvent** head, float dt)` chamada logo depois de `InventoryFrame` (contrato §1). Com a roda aberta: `Wheel::FilterEvents(head)`. Com a roda fechada, fora de menus (`!InputGate::IsInputBlockedByMenus()`, sem captura, sem Menu Framework, inventário fechado): rodar um `OwnerResolverState` **próprio** de fora de menus com `ResolveOwners(..., active = true, ...)` e, quando o dono `Popup` dispara, `Wheel::Open(byGamepad)` com `byGamepad = ComboDown(popup.gp) && !ComboDown(popup.kb)` (os dois completos: teclado) e `GetHotkeyRuntimeMut().suppressUntilReleased = true`. Dentro de menus, `ResolveOwners(..., active = false, ...)` nesse estado. Chamar `Wheel::OnFrame(dt)` depois de `Popup::OnFrame(dt)` nos dois ramos do hook (com e sem eventos)
- [X] T029 [US2] Em `src/input/InputHandler.cpp`, `ProcessBowLogic`: passar `blocked || IntegratedBow::Wheel::IsOpen()` como `blocked` para `HotkeyDetector::Tick`, para a ativação não disparar com a roda aberta (Edge Case "hotkey de ativação apertada com a roda aberta")
- [X] T030 [US2] Em `src/UI/HudDrawer.cpp` e `include/UI/HudDrawer.h`: `void DrawWheel(const WheelSnapshot& snap, const SetsSnapshot& sets, const HudStyle& st, float screenW, float screenH)` no foreground draw list: fundo `st.wheel.backdropColor` (sem fundo na prévia); `PlaceRing(st, st.wheel.scale, st.wheel.offsetX, st.wheel.offsetY, sets.count, …)`; para cada conjunto `DrawPair` com `alpha = available ? 1 : 0.4`, preenchimento `hoverFillColor` e anel `highlightColor` no `hovered`, anel `activeColor` no ativo, `DrawSetNumber` (nada com `count == 1`); uma linha fina do centro até `center + pointer`; `title`/`subtitle` no centro; dicas em `RingHintsRect`: ícones do combo `hotkeyKeys` + `hintUse`, e `[Esc]`/`[Y]` + `hintCancel`, com o desenho de `DrawHints`: ícones do Wheeler quando existem; sem o Wheeler, os nomes das teclas em texto (FR-022). Em `src/UI/HudRender.cpp`: chamar `Drawer::DrawWheel(Snapshot::ReadWheel(), Snapshot::ReadSets(), style, w, h)` depois de `DrawPopup`
- [X] T031 [P] [US2] Adicionar em `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt` a seção `; ==== Wheel ====` com `Wheel_Hint_Use=Release: use`, `Wheel_Hint_Cancel=Cancel`, `Wheel_NoSet=No set`, `Wheel_NoArrow=Equipped arrow`, `Wheel_Unavailable=Bow not in the inventory`

**Checkpoint**: US1 e US2 funcionam; a roda troca o conjunto ativo fora de menus (quickstart 7–14, 25, 26).

---

## Phase 5: User Story 3 - Abrir a roda com o modo arco ativo sai do modo (Priority: P2)

**Goal**: com o modo arco ativo, entrando ou saindo, a hotkey do popup cancela o disparo, sai do modo pelo caminho
normal e abre a roda; trocar de conjunto nesse meio-tempo é seguro.

**Independent Test**: ativar o modo arco, segurar a hotkey do popup e ver as armas de antes voltarem e a roda abrir;
escolher outro conjunto, ativar o modo e ver o arco novo (quickstart 15–18).

- [X] T032 [US3] Em `include/input/ModeController.h` e `src/input/ModeController.cpp`: criar `bool ExitForWheel();` (devolve se a puxada manual foi cancelada) conforme [contracts/wheel-input.md §5](contracts/wheel-input.md#5-bowmodecontrollerexitforwheel): se nada estiver ativo (`!IsUsingBow() && !IsEquipingBow() && !exit_.pending`) só retorna; senão `AutoAttackController::Get().BeginCancel()`; se o auto ataque não estava no controle (`!IsControlling()` antes da chamada) e o estado de ataque do jogador (`AsActorState()->GetAttackState()`) é `kBowDraw`, `kBowAttached` ou `kBowDrawn`, mandar uma soltura suprimida (`AttackCommand{hand = AttackHand::Right, phase = AttackPhase::Release, origin = AttackOrigin::Cancel, suppressRelease = true}` por `AttackDelivery::Deliver`) e devolver `true` para o chamador chamar `Wheel::ConsumeAttackButtons()` (puxada manual nos modos apertar/smart ou sem auto draw, FR-025); depois `CancelPostExitAction("wheel")`, com `exit_.pending` faz `exit_.delayMs = 0`, senão `ScheduleExitBowMode(!BowState::IsBowEquipped(), 0)`; depois `hotkeyDown = false` e `GetHotkeyRuntimeMut().suppressUntilReleased = true`; log `[Wheel] exit bow mode for the wheel (using={}, equipping={}, exitPending={})`
- [X] T033 [US3] Em `src/Hooks.cpp`, `WheelFrame`: no frame em que o dono `Popup` dispara fora de menus, chamar `BowInput::BowModeController::Get().ExitForWheel()` antes de `Wheel::Open(...)` e, se devolver `true`, `Wheel::ConsumeAttackButtons()` logo depois de abrir (FR-023, FR-024, FR-025)
- [X] T034 [US3] Em `src/State/BowSets.cpp`: `RequestWheelActivate(i)` grava `g_pendingWheelSet = i`, substituindo uma pendente (log `[Sets] pending set {} until bow mode ends`); em `OnFrame`, com pendente e `!IsUsingBow() && !IsEquipingBow()` → `Activate(i)` e limpa (sem descarte por tempo, FR-017); `Reset()` e `FromPrefs()` limpam a pendente. Chamar `BowState::BowSets::OnFrame()` em `src/Hooks.cpp` logo depois de `BowInput::ProcessBowLogic(dt)`, nos dois ramos do hook (data-model, transições; research R6)

**Checkpoint**: US3 pronta (quickstart 15–18); regressão do modo arco nas specs 003/004 sem mudança.

---

## Phase 6: User Story 4 - Configurar o número de conjuntos (Priority: P2)

**Goal**: a aba General define N de 1 a 8; popup e roda mostram N; conjuntos além de N ficam guardados; o ativo fora de N
passa ao primeiro visível com arco.

**Independent Test**: mudar o número para 6 na aba General, abrir o popup e a roda e contar 6; reiniciar e ver 6
(quickstart 19–21, 27).

- [X] T035 [US4] Em `src/State/BowSets.cpp`, `OnFrame`: ler `VisibleCount()`; quando diferente de `g_lastCount`, guardar o novo valor e, se `g_active >= count`, `g_active = ActiveAfterCountChange(g_sets, g_active, count)` e `ApplyActiveToMirror()` (log `[Sets] count {} -> active {}`). Rodar o mesmo ajuste ao fim de `FromPrefs` (FR-005, research R4)
- [X] T036 [US4] Em `src/UI/UI_IntegratedBow.cpp`, `DrawGeneralTab`: depois de `DrawAutoDrawAndDelaySection`, separador e um controle inteiro de 1 a 8 com o `ImGui::InputInt` do arquivo (é o `ImGuiMCP` do Menu Framework, `namespace ImGui = ImGuiMCP;`; nunca incluir `<imgui.h>` aqui), limitando o valor a `1 .. 8`, ligado a `cfg.setCount`, com o rótulo `General_SetCount_Label` e a dica `General_SetCount_Tip`; mudar marca `dirty = true` (contrato [savebows-json.md, Aba General](contracts/savebows-json.md#aba-general))
- [X] T037 [P] [US4] Adicionar em `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`, na parte da aba General: `General_SetCount_Label=Number of sets` e `General_SetCount_Tip=How many bow and arrow sets the inventory popup and the wheel show (1 to 8). Sets beyond this number are kept and come back if you raise it.`

**Checkpoint**: US4 pronta (quickstart 19–21, 27).

---

## Phase 7: User Story 5 - Saves antigos viram o conjunto 1 (Priority: P3)

**Goal**: um save da versão anterior carrega com o par antigo no conjunto 1, ativo.

**Independent Test**: carregar um save da versão anterior com arco escolhido e flecha preferida e ver o conjunto 1 com
os dois, ativo, e o modo arco usando os dois (quickstart 23).

- [X] T038 [US5] Em `src/State/BowSets.cpp`, `FromPrefs`: com `prefs.hasSets == false`, `g_sets[0] = {prefs.bow, prefs.bowUniqueID, prefs.arrow}`, os outros vazios e `g_active = 0`; a leitura da versão 1 (número puro) já vira `prefs.bow` em `src/persistence/SaveBowDB.cpp` e cai aqui também (FR-008, contrato [savebows-json.md, Leitura](contracts/savebows-json.md#leitura))
- [X] T039 [US5] Em `src/plugin.cpp`, `kPostLoadGame`: usar `BowSets::FromPrefs(prefs)` + `ApplyActiveToMirror()` também quando `prefs.hasSets == false` (remove o caminho antigo de `LoadChosenBow`/`SetPreferredArrow` que sobrou de T010) e registrar uma vez `spdlog::info("[Sets] save without sets: old pair moved to set 1")`

**Checkpoint**: todas as histórias prontas.

---

## Phase 8: Polish & Cross-Cutting Concerns

- [X] T040 [P] Em `src/UI/HudTab.cpp`: seção recolhível `HUD_Section_Wheel` ("Wheel (in game)") depois da seção do popup, com `Wheel::MarkPreview()` enquanto aberta e os controles `Number` de escala (`Range::kPopupScaleMin/Max`), offset X e Y (`±Range::kPopupOffsetMax`) e `Color` de `activeColor`, `highlightColor`, `hoverFillColor`, `backdropColor` de `st.wheel` (contrato [wheel-style-ini.md, Aba HUD](contracts/wheel-style-ini.md#aba-hud)); em `src/UI/Wheel.cpp`, a prévia chama `BuildSetsSnapshot(true)` (o popup e a roda nunca ficam abertos juntos, e as duas prévias publicam o mesmo conteúdo de exemplo, então dividir o `SetsSnapshot` não gera conflito)
- [X] T041 [P] Adicionar em `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`: `HUD_Section_Wheel=Wheel (in game)`, `HUD_WheelScale_Label=Scale`, `HUD_WheelOffsetX_Label=Offset X`, `HUD_WheelOffsetY_Label=Offset Y`, `HUD_WheelActive_Label=Active set`, `HUD_WheelHighlight_Label=Highlight`, `HUD_WheelHoverFill_Label=Hover fill`, `HUD_WheelBackdrop_Label=Backdrop`
- [X] T042 [P] Atualizar `README.md`: conjuntos (até 8, número na aba General), popup em anel, roda fora de menus (segurar a hotkey do popup, apontar, soltar; Esc/Y cancela; o jogo não pausa), saída do modo arco ao abrir a roda, a seção `[Wheel]` do estilo, e a recomendação de usar combos com modificador (risco do plano: a primeira tecla de um combo chega ao jogo)
- [X] T043 Build `release` e `debug` sem avisos (`cmake --preset release; cmake --build build/release` e `cmake --preset debug; cmake --build build/debug`, nesta ordem, para o MO2 usar a debug)
- [ ] T044 Rodar a [quickstart.md](quickstart.md) inteira na build debug, com teclado e mouse e com controle, e anotar no checklist o resultado de cada cenário; conferir os logs `[Sets]` e `[Wheel]`

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: sem dependências.
- **Foundational (Phase 2)**: depois do Setup. Bloqueia todas as histórias.
- **US1 (Phase 3)**: depois da Foundational.
- **US2 (Phase 4)**: depois da Foundational. Usa os conjuntos montados por US1 para o teste, mas não o código de US1
  (pode montar conjuntos editando o `SaveBows.json`). T030 depende de T018.
- **US3 (Phase 5)**: depois de US2 (T033 mexe no `WheelFrame` de T028).
- **US4 (Phase 6)**: depois da Foundational; para ver o efeito, depois de US1 ou US2.
- **US5 (Phase 7)**: depois de T010.
- **Polish (Phase 8)**: T040 depois de T026; T043–T044 por último.

### Dentro da Foundational

- T003, T004, T005 em paralelo → T006 → T007 → T008, T009, T010.
- T011 → T012.
- T013, T014, T015 em paralelo → T016 (depende de T006 e T015) → T017 (depende de T005) → T018.

### Parallel Opportunities

- Setup: T001 e T002.
- Foundational: T003, T004, T005, T013, T014, T015 (arquivos diferentes); T011–T012 em paralelo com T006–T010.
- US1: T023 em paralelo com T019–T022.
- US2: T024 e T031 em paralelo com T025–T027.
- US4: T037 em paralelo com T035–T036.
- Polish: T040, T041, T042.

## Parallel Example: Foundational

```text
T003 setCount e [Sets] Count       → include/config/Config.h, src/config/Config.cpp
T004 SaveBowPrefs v4               → include/persistence/SaveBowDB.h, src/persistence/SaveBowDB.cpp
T005 EnsureUniqueID / disponível   → include/State/ChosenBow.h, src/State/ChosenBow.cpp
T013 PlaceRing / HitRing / SliceAt → include/UI/HudLayout.h
T014 WheelStyle e ActiveColor      → include/UI/HudStyle.h, src/UI/HudStyle.cpp
T015 SetView / SetsSnapshot        → include/UI/HudSnapshot.h
```

## Parallel Example: User Story 2

```text
T024 WheelSnapshot                 → include/UI/HudSnapshot.h
T031 textos da roda                → mod resources/SKSE/Plugins/IntegratedBow_Strings.txt
(enquanto T025–T027 criam Wheel.h, Wheel.cpp e WheelInput.cpp)
```

## Implementation Strategy

### MVP First (User Story 1)

1. Setup + Foundational (T001–T018).
2. US1 (T019–T023): conjuntos montados no inventário e salvos.
3. **Parar e validar** com a quickstart 1–6 e 22: já dá para guardar vários conjuntos, embora só o ativo seja usado.

### Incremental Delivery

1. MVP (US1).
2. US2: a roda troca o conjunto ativo (o valor principal da feature).
3. US3: abrir a roda no modo arco.
4. US4: N configurável.
5. US5: saves antigos (curto; pode ir junto com o MVP se houver saves em andamento).
6. Polish: aba HUD da roda, textos, README, builds e quickstart inteira.

## Notes

- [P] = arquivos diferentes, sem dependência de tarefa incompleta.
- Commit ao fim de cada fase.
- Lembrete da memória do projeto: o MO2 usa a última build feita; para logs `[Sets]`/`[Wheel]`, build debug por último.
