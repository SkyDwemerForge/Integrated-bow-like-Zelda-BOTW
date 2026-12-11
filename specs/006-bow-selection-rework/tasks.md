---

description: "Task list for spec 006: nova escolha de arco e flecha"
---

# Tasks: Nova escolha de arco e flecha (popup com hover, fallback e Quick Choose)

**Input**: Design documents from `specs/006-bow-selection-rework/`

**Prerequisites**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [data-model.md](data-model.md),
[contracts/](contracts/), [quickstart.md](quickstart.md)

**Tests**: a spec não pede testes automatizados e o repo não tem (research R12). A validação de cada história é pelo
[quickstart.md](quickstart.md), na build debug. Lógica pura fica em headers sem tipos do jogo.

**Organization**: tarefas agrupadas por história da spec. US1 = popup (P1), US2 = fallback (P2), US3 = Quick Choose
(P2), US4 = configurar hotkeys (P2), US5 = fim do método antigo (P3).

## Format: `[ID] [P?] [Story] Description`

- **[P]**: pode rodar em paralelo (arquivos diferentes, sem dependência de tarefa incompleta)
- **[Story]**: história a que a tarefa pertence (US1…US5)
- Caminhos relativos à raiz do repo. Os includes do código usam `Input/…`, `State/…`, `UI/…`, `Config/…`; as pastas no
  disco são `include/input`, `include/State`, `include/UI`, `include/config` (Windows ignora a caixa).

## Regras gerais para toda tarefa

- Log verboso só com `BOW_DEBUG_LOG` (build debug). `spdlog::info/warn` só para o que o contrato manda registrar uma vez.
- Textos visíveis pelo `IntegratedBow::Strings::Get("Chave", "padrão em inglês")`, com a chave adicionada em
  `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`.
- `<imgui.h>` e `SKSEMenuFramework.h` nunca na mesma unidade de compilação (spec 005, R3).
- O Present (`src/UI/HudRender.cpp`, `src/UI/HudDrawer.cpp`) nunca toca em `TESForm`, inventário, menus ou ator: só lê
  snapshots (spec 005, R7).

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: arquivos de recurso distribuídos com o mod.

- [X] T001 [P] Usar os ícones de botão do Wheeler (dependência do mod), em `SKSE/Plugins/wheeler/resources/key/`, sem copiar nada para o mod: `Mouse_Left_Key_Dark.svg`, `Mouse_Right_Key_Dark.svg`, `Esc_Key_Dark.svg`, `XboxSeriesX_A.svg`, `XboxSeriesX_B.svg`, `XboxSeriesX_Y.svg`, `PS5_Cross.svg`, `PS5_Circle.svg`, `PS5_Triangle.svg` (research R4; trocado em 2026-12-11, antes eram cópias do Integrated Magics em `IntegratedBow/resources/buttons/`)
- [X] T002 [P] Atualizar `mod resources/SKSE/Plugins/IntegratedBow.ini`: remover `ScanCode1`, `ScanCode2`, `ScanCode3` de `[Input]` e acrescentar as seções `[ActivationInput]` (`KeyboardScanCode1 = 47`, demais `-1`, `GamepadButton1..3 = -1`) e `[PopupInput]` (`KeyboardScanCode1 = 35`, `KeyboardScanCode2/3 = -1`, `GamepadButton1 = 9`, `GamepadButton2 = 8`, `GamepadButton3 = -1`), exatamente como em [contracts/config-ini.md](contracts/config-ini.md#seções-novas)
- [X] T003 [P] Acrescentar a seção `[Popup]` ao fim de `mod resources/SKSE/Plugins/IntegratedBow/styles.ini` com as chaves, comentários e padrões de [contracts/popup-style-ini.md](contracts/popup-style-ini.md#chaves) (`Scale = 1.6`, `OffsetX = 0`, `OffsetY = 0`, `ButtonIcons = Xbox`, `HighlightColor = 0xFF7AD2FF`, `HoverFillColor = 0x40FFFFFF`, `BackdropColor = 0x80000000`)

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: combos separados no runtime, escolha sem equipar, leitura do hover, retenção e resolvedor no inventário,
esqueleto do popup. Tudo isso é usado por mais de uma história.

**⚠️ CRITICAL**: nenhuma história começa antes desta fase. Ao fim dela o mod compila, o modo arco ativa pelo combo de
teclado (`V`) como antes, e no inventário as teclas das hotkeys já são retidas e resolvidas (os destinos ainda são
vazios).

### Combos separados (research R8, data-model ComboConfig/HotkeyBinding)

- [X] T004 [P] Criar `include/input/HotkeyCombo.h`, header puro (sem `RE::`), no namespace `BowInput`: `using Combo = std::array<int, 3>`; `struct HotkeyBinding { Combo kb{-1,-1,-1}; Combo gp{-1,-1,-1}; }` (códigos unificados); `constexpr int kGamepadIndexCount = 16`; funções `IsKeyboardOrMouseCode(int)` (`0..265`), `GamepadIndexToUnified(int idx)` (`266 + idx` para `0..15`, senão `-1`), `UnifiedToGamepadIndex(int)`; `SanitizeKb(int)` ("`-1` (vazio), scan code `0..255` ou mouse `256..265`. Código de controle vira `-1`"); `SanitizeGpIndex(int)` ("`-1` (vazio) ou índice de botão `0..15`… Qualquer outro valor vira `-1`"); `ComboEmpty(const Combo&)`; `ComboKeySet(const Combo&)` (conjunto sem `-1`, teclas repetidas contam uma vez); `ComboSameKeys(a,b)` ("mesmo conjunto de teclas, em qualquer ordem", ambos não vazios); `ComboStrictSubset(a,b)` ("superconjunto estrito"); `ComboContains(const Combo&, int code)`; `template<class DownFn> bool ComboDown(const Combo&, DownFn isDown)` (falso se vazio; todas as teclas não `-1` apertadas); `ComboLength(const Combo&)` (tamanho do conjunto)
- [X] T005 Em `include/config/Config.h`, trocar `ScanCode1/2/3` de `BowConfig` por `struct ComboConfig { std::array<std::atomic<int>,3> kb; std::array<std::atomic<int>,3> gp; }` (comentário: `kb` = scan code ou mouse `256..265`, `gp` = índice `0..15`) e os membros `ComboConfig activation` (padrão `kb = {47,-1,-1}`, `gp = {-1,-1,-1}`) e `ComboConfig popup` (padrão `kb = {35,-1,-1}`, `gp = {9,8,-1}`)
- [X] T006 Em `src/config/Config.cpp`, implementar `_loadCombo(ini, section, out, defaults)` e `_saveCombo(ini, section, in)` com as chaves `KeyboardScanCode1..3` e `GamepadButton1..3`; ler `[ActivationInput]` e `[PopupInput]` em `Load()` com as regras de [contracts/config-ini.md](contracts/config-ini.md#valores): seção ausente → padrões; seção presente e chave ausente → `-1`; valor não inteiro → `-1`; passar cada valor por `SanitizeKb`/`SanitizeGpIndex` de `Input/HotkeyCombo.h`. Não ler mais `[Input] ScanCode1..3`; se alguma delas existir, `spdlog::info("[Config] old [Input] ScanCode1..3 ignored; activation hotkey reset to defaults (spec 006)")` uma vez. Em `Save()`, gravar as duas seções e `ini.Delete("Input", "ScanCode1")` (e 2, 3), ao lado dos `Delete` de `[Patches]` que já existem (depende de T004, T005)
- [X] T007 Em `include/input/HotkeyDetector.h`, trocar `HotkeyConfig { bowCombo }` por `HotkeyBinding` de `Input/HotkeyCombo.h` (o `HotkeyDetector::Tick` recebe `const HotkeyBinding&`); em `src/input/HotkeyDetector.cpp`, o combo está apertado se `ComboDown(kb)` **ou** `ComboDown(gp)`; o teste de exclusividade (`ComboExclusiveNow`, `ComboExclusiveReleaseOk`) usa só o combo que está completo (o de teclado se os dois estiverem) e trata como "do combo" qualquer tecla de `kb` ou `gp` (research R8). Remover os helpers locais duplicados em favor dos de `HotkeyCombo.h` (depende de T004)
- [X] T008 Em `src/input/EventFilter.cpp`, `ShouldFilterBow` considera a tecla do combo se ela está em `kb` **ou** `gp` do binding de ativação, e "combo todo apertado" se qualquer um dos dois está; em `src/input/ModeController.cpp:106`, o mesmo teste de pertença para `GetHotkeyConfig()` (agora binding de ativação) (depende de T007)
- [X] T009 Em `include/input/InputHandler.h`, `include/input/HotkeyRuntime.h` e `src/input/InputHandler.cpp`: trocar `SetCombo(k1,k2,k3)` por `SetBindings(const IntegratedBow::ComboConfig& activation, const IntegratedBow::ComboConfig& popup)`, que converte para `HotkeyBinding` (teclado direto, controle por `GamepadIndexToUnified`) e guarda `g_activation` e `g_popup`; `GetHotkeyConfig()` vira `GetActivationBinding()` e ganha `GetPopupBinding()`; manter o reset de runtime que `SetCombo` fazia (`hotkeyDown=false`, `prevRawComboDown=false`, pendências zeradas); os resets da retenção do inventário e do resolvedor entram depois, em T017 e T018. Atualizar os chamadores em `src/plugin.cpp:285` e `src/UI/UI_IntegratedBow.cpp:49` (Apply changes) (depende de T005, T007)

### Reenvio com o dispositivo certo (research R6)

- [X] T010 [P] Em `include/input/ReplayState.h` e `src/input/ReplayState.cpp`, acrescentar `RE::INPUT_DEVICE device{RE::INPUT_DEVICE::kMouse}` a `BowRetainedEvent` e usar `ev.device` em `MakeGenericButtonEvent` no `DrainOneBowDeferredEvent` (o filtro de fora dos menus continua gravando `kMouse` onde grava hoje, para não mudar o comportamento atual); expor `void EnqueueReplay(RE::INPUT_DEVICE dev, std::uint32_t rawIdCode, const RE::BSFixedString& userEvent, float value, float heldSecs)` que cria o evento sintético com `BowState::detail::MakeGenericButtonEvent` e `EnqueueSyntheticEvent`, para a retenção do inventário

### Escolha sem equipar (research R3)

- [X] T011 Em `include/State/ChosenBow.h` e `src/State/ChosenBow.cpp`: renomear `SetChosenBow` para `ChooseBow(RE::TESObjectWEAP*, RE::ExtraDataList*)` e **tirar o toggle**: se `st.chosenBow.base == newBase && st.chosenBow.extra == extra`, retornar sem mudar nada (log `[ChosenBow] ChooseBow: same bow, no change`); retornar `bool` (true se mudou). `SetPreferredArrow` passa a retornar `bool` (true se mudou; `nullptr` limpa). `ClearChosenBow` passa a retornar `bool` (false se já não havia arco). Acrescentar `bool CanChangeChoice()` (`!IsUsingBow() && !IsEquipingBow()`, a mesma condição do método antigo; FR-004a, research R3) e `void RefreshInventoryListIfOpen()`, que, pela `SKSE::GetTaskInterface()->AddTask`, pega `RE::UI::GetSingleton()->GetMenu<RE::InventoryMenu>()` e, se aberto e `GetRuntimeData().itemList` não nulo, chama `itemList->Update(RE::PlayerCharacter::GetSingleton())` (FR-029). Atualizar o único outro chamador de `SetChosenBow` (`src/Hooks.cpp:42`, que sai em T048; por ora, chamar `ChooseBow`)

### Item em hover (research R1, data-model ConsideredItem)

- [X] T012 [P] Criar `include/State/ConsideredItem.h` e `src/State/ConsideredItem.cpp`, namespace `BowState`: `enum class ConsideredKind { None, Weapon, Ammo, Other }`, `enum class ConsideredSource { NativeList, GfxPath, LastEquipped }`, `struct ConsideredItem { ConsideredKind kind; RE::TESBoundObject* base; RE::ExtraDataList* extra; ConsideredSource source; std::string name; }` e `enum class ConsiderTarget { Any, Weapon, Ammo }`. `ConsideredItem ReadConsidered(ConsiderTarget)`: (1) lista nativa: `InventoryMenu` aberto → `GetRuntimeData().itemList` → `GetSelectedItem()` → `item->data.objDesc`; `base = objDesc->GetObject()`, `extra` = primeira entrada não nula de `objDesc->extraLists` (ou nulo); (2) se falhar, GFx no `uiMovie` do menu: `selectedEntry.formId` em `_root.Menu_mc.inventoryLists.itemList` e depois `_root.Menu_mc.itemList` (número ou string, como `TryGFxFormID` do Magics em `src/Adapters/Inbound/HoveredForm.cpp`), `extra = nullptr`; (3) se as duas falharem, deixar um ponto de extensão `TryLastEquipped(target)` que por ora retorna `None` (US2 preenche). `kind`: `Weapon` se `TESObjectWEAP` com `IsBow() || IsCrossbow()`, `Ammo` se `TESAmmo`, `Other` se outro objeto, `None` se nada. "Hover lido" = passo 1 ou 2 deu um objeto, mesmo que `Other` (FR-003: não cai no fallback). `name` = `objDesc->GetDisplayName()` ou `base->GetName()`. Log debug `[Popup] considered=<name> kind=<k> source=<s>`

### Retenção e resolvedor no inventário (research R6, R7; contrato §2, §3)

- [X] T013 [P] Criar `include/input/InventoryMenuHold.h` e `src/input/InventoryMenuHold.cpp`, porte de `D:\repositorios\Integrated-Magics\src\Input\MagicMenuHold.cpp` e `include\Input\MagicMenuHold.h`, com `constexpr float kInventoryHoldSec = 0.3f`. Estado `InventoryMenuHoldState { std::deque<HeldEvent> queue, outbox; std::array<Fate,kMaxCode> fate; }` com `HeldEvent = { device, rawIdCode, userEvent, value, heldSecs, unifiedCode, isPress, ageSecs }` e `Fate = None|Held|Handing|Passed|Consumed` (data-model MenuHoldState). Donos = os 4 combos (`GetActivationBinding().kb/.gp`, `GetPopupBinding().kb/.gp`), com o teste "tecla apertada" do `BowInput::Inputs()`. Funções: `FilterInventoryEvents(RE::InputEvent** evns, InventoryMenuHoldState&)` (regras da tabela de [contracts/popup-input.md §2](contracts/popup-input.md#2-retenção-das-teclas-da-hotkey-popup-fechado); roda do mouse sempre passa; código unificado por `InputUtil::ToUnifiedIndex`), `TickInventoryHold(float dt, InventoryMenuHoldState&)` (passos 1–3 do §2), `PopInventoryOutbox(InventoryMenuHoldState&)` → `std::optional<HeldEvent>`, `ClearInventoryHold(InventoryMenuHoldState&, const char* reason)`. Logs `[MenuHold] …` conforme o contrato (depende de T004, T009)
- [X] T014 [P] Criar `include/input/HotkeyOwnerResolver.h` (puro, sem `RE::`) e `src/input/HotkeyOwnerResolver.cpp`, porte reduzido de `D:\repositorios\Integrated-Magics\src\Input\QuickBindResolver.cpp`: `enum class Owner : std::uint8_t { Popup = 0, Activation = 1 }`; `struct OwnerResolverState { std::uint8_t wasDown; std::uint8_t pending; std::array<float,2> pendingSecs; }`; `std::uint8_t ResolveOwners(OwnerResolverState&, bool active, float dt, const HotkeyBinding& popup, const HotkeyBinding& activation, DownFn isDown)` que devolve os bits dos donos que disparam neste frame, com as regras 1–3 de [contracts/popup-input.md §3](contracts/popup-input.md#3-resolvedor-de-donos-popup-fechado): comparações de "mais longo que contém" só entre combos do mesmo dispositivo (`kb` com `kb`, `gp` com `gp`, via `ComboStrictSubset`); empate de combo igual completando junto → `Popup`; janela de 0,3 s; com `active == false`, descarta pendências e só atualiza `wasDown`. `ResetOwners(OwnerResolverState&)`. Logs `[Resolver] …` (depende de T004)

### Esqueleto do popup e ligação no hook (contrato, ordem por frame)

- [X] T015 Criar `include/UI/Popup.h` e `src/UI/Popup.cpp`, namespace `IntegratedBow::Popup`, com as entradas que as histórias preenchem: `bool IsOpen()`, `void OnPopupHotkey()` (por ora só log), `void OnQuickChoose()` (por ora só log), `void Close(const char* reason)`, `void OnFrame()` (por ora: se o inventário não está aberto e o popup está, `Close("inventory closed")`), `bool FilterEvents(RE::InputEvent** evns)` (por ora retorna sem mexer). Sem ImGui neste arquivo
- [X] T016 Em `src/Hooks.cpp` (`PollInputDevicesHook::thunk`), seguir a ordem de [contracts/popup-input.md](contracts/popup-input.md) depois de `HandleCaptureEvents`: calcular `inInventory` (`RE::UI::IsMenuOpen("InventoryMenu")`), `menuFramework` (acrescentar `static bool IsMenuFrameworkWindowOpen()` a `BowInput::InputGate` em `include/input/InputGate.h` e `src/input/InputGate.cpp`, que retorna `SKSEMenuFramework::IsAnyBlockingWindowOpened()`; `IsInputBlockedByMenus` passa a chamá-la; assim `Hooks.cpp` não inclui `SKSEMenuFramework.h`) e `capturing` (`BowInput::IsCaptureModeActive()`); se `inInventory && !menuFramework && !capturing`: se `Popup::IsOpen()` → `Popup::FilterEvents(&head)` e `ClearInventoryHold(…,"popup open")`; senão → `FilterInventoryEvents`, `TickInventoryHold(dt)`, e `ResolveOwners(active=true)`, chamando `Popup::OnPopupHotkey()` para o bit `Popup` e `Popup::OnQuickChoose()` para o bit `Activation`. Fora disso, `ResolveOwners(active=false)` e, na transição de saída do inventário, `ClearInventoryHold(…,"inventory closed")`. Depois de `Hud::State::OnFrame()`, chamar `Popup::OnFrame()`. Antes de `FlushSyntheticInput`, reenviar um evento de `PopInventoryOutbox` por frame com `EnqueueReplay` (T010). Os estados de retenção e resolvedor ficam em `src/input/InventoryMenuHold.cpp` e `src/input/HotkeyOwnerResolver.cpp` como estáticos com getters (depende de T010, T013, T014, T015)
- [X] T017 Em `src/input/InputHandler.cpp`, ligar o reset da retenção (`ClearInventoryHold(…,"bindings changed")`) dentro de `SetBindings` (depende de T009, T013)
- [X] T018 Em `src/input/InputHandler.cpp`, ligar o reset do resolvedor (`ResetOwners`) dentro de `SetBindings` (depende de T009, T014)
- [ ] T019 Build `release` e `debug` sem avisos (`cmake --preset release; cmake --build build/release`, depois `debug`); no jogo, `V` ativa o modo arco como na `main`, e no inventário, com a build debug, apertar `H` gera `[MenuHold] … consumed` e `[Resolver] Popup fired`; `V` gera `[Resolver] Activation fired`; uma tecla qualquer da lista passa (quickstart 11, 21 parcial)

**Checkpoint**: base pronta; as histórias podem começar.

---

## Phase 3: User Story 1 - Escolher arco e flecha pelo popup (Priority: P1) 🎯 MVP

**Goal**: no inventário, a hotkey do popup abre o popup com os dois círculos; clique esquerdo escolhe o item em hover
no círculo que o aceita, clique direito limpa; Esc, clique fora, a hotkey ou fechar o inventário fecham. Controle: A
escolhe, B limpa, Y fecha.

**Independent Test**: quickstart 1–8 (com o hover lido; sem fallback).

- [X] T020 [P] [US1] Em `include/UI/HudStyle.h` e `src/UI/HudStyle.cpp`, acrescentar `struct PopupStyle { float scale = 1.6f; float offsetX = 0.f; float offsetY = 0.f; enum class ButtonIcons : std::uint8_t { Xbox, PlayStation } buttonIcons = Xbox; std::uint32_t highlightColor = 0xFF7AD2FF; std::uint32_t hoverFillColor = 0x40FFFFFF; std::uint32_t backdropColor = 0x80000000; }` como membro `popup` de `HudStyle`, com leitura e gravação da seção `[Popup]` e validação de [contracts/popup-style-ini.md](contracts/popup-style-ini.md#chaves): `Scale` em `0.5 .. 4.0`, `OffsetX/OffsetY` em `-2000 .. 2000`, `ButtonIcons` `Xbox|PlayStation`, cores `0xAABBGGRR` (o formato do resto do `styles.ini`); valor ausente ou inválido usa o padrão daquela chave. "Restore defaults" (que já existe) também cobre `popup`
- [X] T021 [P] [US1] Em `include/UI/HudLayout.h` (puro), acrescentar `Placement PlacePopup(const HudStyle&, float screenW, float screenH)` (mesma geometria relativa de `Place`, escalada por `st.popup.scale`, centrada na tela mais `offsetX/offsetY` em pixels de referência 1080p multiplicados por `UiScale`) e `enum class PopupElement : std::uint8_t { None, Bow, Arrow }` com `PopupElement HitElement(const Placement&, const HudStyle&, Vec2 p)`: para cada elemento, acerto pela forma dele (círculo: distância ≤ raio; cantos arredondados: retângulo arredondado com o raio de canto do estilo; polígono: ponto-no-polígono nos vértices do estilo, escalados como o desenho); testar o da flecha primeiro (ele vence na sobreposição). E `Rect PopupHintsRect(const Placement&, float pxScale)` para a faixa de dicas embaixo do popup
- [X] T022 [P] [US1] Em `include/UI/HudSnapshot.h`, acrescentar `enum class HintDevice : std::uint8_t { Keyboard, Xbox, PlayStation }` e `struct PopupSnapshot { bool open = false; float cursorX = 0.f, cursorY = 0.f; std::uint8_t hovered = 0; bool acceptsBow = false, acceptsArrow = false; std::string consideredName; bool locked = false; HintDevice hintDevice = HintDevice::Keyboard; std::string toastText; std::uint64_t toastStartMs = 0; }` com `PopupSnapshotStore::Publish/Read` sob o mesmo `detail::g_mutex`; e `namespace Screen { inline std::atomic<float> g_w{1920.f}, g_h{1080.f}; }` para o tamanho de tela do último Present. Os ícones, tipos e contagem do popup vêm do `HudSnapshot` já publicado (escolha atual)
- [X] T023 [US1] Em `src/UI/HudState.cpp` (`OnFrame`), preencher o `HudSnapshot` com arco, flecha, ícones e contagem **também** quando a HUD não deve ser desenhada (`shouldDraw = false`), para o popup usar a escolha atual com o inventário aberto; o desenho da HUD continua decidido só por `shouldDraw` (depende de T022)
- [X] T024 [US1] Em `src/UI/HudRender.cpp` (`PresentHook::thunk`), gravar `Screen::g_w/g_h` com `io.DisplaySize` a cada frame (depende de T022)
- [X] T025 [P] [US1] Em `include/UI/HudIcons.h` e `src/UI/HudIcons.cpp`, carregar no init (junto de `InitBuiltins`) os 9 SVGs de `wheeler/resources/key/` (T001) como texturas, com `enum class ButtonIcon { MouseLeft, MouseRight, Esc, PadChoose, PadClear, PadClose }` e `GetButtonIcon(ButtonIcon, HintDevice)` (Xbox: A/B/Y; PlayStation: Cross/Circle/Triangle; teclado: mouse esquerdo/direito/Esc). Arquivo ausente: `nullptr` e uma linha de log; o desenho cai para texto (`LMB`, `RMB`, `Esc`, `A`, `B`, `Y`). Sem recolorir pelo `iconColor` da HUD
- [X] T026 [US1] Em `src/UI/Popup.cpp`, implementar `PopupState` (data-model) e abrir/fechar: `OnPopupHotkey()` abre se fechado (lê `ReadConsidered(ConsiderTarget::Any)` uma vez, cursor no centro de `PlacePopup` com `Screen::g_w/g_h`, esconde o inventário com `_root.Menu_mc._visible = false` no `uiMovie` do `InventoryMenu` e marca `menuHidden`) e fecha se aberto; `Close(reason)` volta `_root.Menu_mc._visible = true` se `menuHidden`, zera o estado e loga `[Popup] close (<reason>)`. `OnFrame()` fecha quando o inventário fecha ou quando um destes menus está aberto (`RE::UI::IsMenuOpen`): `Journal Menu`, `Console`, `Loading Menu`, `Main Menu`, `MessageBoxMenu`, `Tutorial Menu` (data-model, transições; **não** usar `GameIsPaused()`, que é verdadeiro com o inventário aberto); calcula `hovered` com `HitElement`, `locked = !BowState::CanChangeChoice()`, `acceptsBow = !locked && considered.kind == Weapon`, `acceptsArrow = !locked && considered.kind == Ammo`, e publica o `PopupSnapshot` (depende de T011, T012, T015, T021, T022)
- [X] T027 [US1] Em `src/UI/Popup.cpp`, implementar as ações de [contracts/popup-input.md §1](contracts/popup-input.md#1-popup-aberto): Com `!BowState::CanChangeChoice()` (FR-004a), `Choose()` e `Clear()` sobre um elemento não fazem nada (log `-> locked`); o "clique fora" continua fechando. `Choose()` — sobre `Bow` com `considered.kind == Weapon`: `BowState::ChooseBow(considered.base->As<TESObjectWEAP>(), considered.extra)`; sobre `Arrow` com `kind == Ammo`: `BowState::SetPreferredArrow(considered.base->As<TESAmmo>())`; fora dos dois elementos e da faixa `PopupHintsRect`: `Close("click outside")`; qualquer outro caso: nada. `Clear()` — sobre `Bow`: `BowState::ClearChosenBow()`; sobre `Arrow`: `BowState::SetPreferredArrow(nullptr)`; fora: nada. Antes de escolher, confirmar que o item ainda está no inventário do jogador (FR-004); se não, nada. Chamar `RefreshInventoryListIfOpen()` quando `ChooseBow` retornar `true` **e** quando `ClearChosenBow` retornar `true` (FR-029 cobre a retirada da marca). Logs `[Popup] choose|clear <bow|arrow> -> <result>` (depende de T026)
- [X] T028 [US1] Criar `include/UI/PopupInput.h` e `src/UI/PopupInput.cpp` com `bool FilterPopupEvents(RE::InputEvent** evns)` chamado por `Popup::FilterEvents`: tira da lista todo `kMouseMove`, `kThumbstick` e evento de botão, exceto soltura (`value == 0`) de tecla que não tem papel no popup (passa para o menu); traduz conforme a tabela do §1: delta do mouse → cursor; analógico esquerdo com `|eixo| > 0.15f` → cursor `+= eixo * 12.f` (y invertido); aperto do mouse esquerdo ou do controle `kA` → `Choose()`; aperto do mouse direito ou `kB` → `Clear()`; aperto de Esc (`0x01`) ou `kY` → `Close("esc")`; o combo do popup (`GetPopupBinding()`, teclado ou controle) completando → `Close("hotkey")`. Prender o cursor à tela. Atualizar `lastDevice` (teclado/mouse ou controle) a cada evento. Os botões do controle ficam em constantes `kPadChoose = kA`, `kPadClear = kB`, `kPadClose = kY` com um comentário citando research R5 (o Magics usa `kX` para escolher) (depende de T026, T027)
- [X] T029 [US1] Em `src/UI/HudDrawer.cpp`, desenhar o popup quando `PopupSnapshot.open` (independente de `HudSnapshot.shouldDraw`): fundo de tela inteira com `BackdropColor`; os dois elementos em `PlacePopup` com as mesmas rotinas de forma, anel, ícone e número da HUD; anel extra de `HighlightColor` no elemento com `acceptsBow`/`acceptsArrow`; preenchimento `HoverFillColor` no elemento `hovered`; elemento sem item (arco ou flecha limpos) desenhado vazio; faixa de dicas em `PopupHintsRect` com ícone + texto para escolher (`Popup_Hint_Choose`), limpar (`Popup_Hint_Clear`), fechar (`Popup_Hint_Close`) e o `consideredName` (ou `Popup_Hint_NoItem` se vazio); com `locked`, sem destaque e com `Popup_Hint_BowModeActive` no lugar do nome, com os ícones de `GetButtonIcon(…, hintDevice)` (teclado quando o último dispositivo foi teclado/mouse; `ButtonIcons` do estilo quando foi controle); cursor por último, como o triângulo de `DrawOverlayAndCursor` do Magics (`D:\repositorios\Integrated-Magics\src\UI\Popupdrawer.cpp:156`). Os textos chegam resolvidos no snapshot (o Present não lê `Strings` se isso exigir I/O; se `Strings::Get` for só memória, pode ser chamado aqui) (depende de T020–T025)
- [X] T030 [US1] Em `src/UI/Popup.cpp`, preencher `hintDevice` no snapshot: `Keyboard` se `lastDevice` é teclado/mouse; senão `Xbox` ou `PlayStation` conforme `HudStyle.popup.buttonIcons` (depende de T028)
- [X] T031 [P] [US1] Acrescentar a `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt` as chaves `Popup_Hint_Choose=Choose`, `Popup_Hint_Clear=Clear`, `Popup_Hint_Close=Close`, `Popup_Hint_NoItem=No item selected`, `Popup_Hint_BowModeActive=Leave bow mode to change the bow or arrow`, num bloco comentado `# Choose popup (in game) — hints`
- [X] T032 [US1] Em `src/UI/HudTab.cpp`, nova seção **Popup** com os seis campos de `PopupStyle` (`Scale`, `OffsetX`, `OffsetY`, `ButtonIcons` como combo Xbox/PlayStation, `HighlightColor`, `HoverFillColor`, `BackdropColor` como editores de cor como os da HUD) e prévia: enquanto a aba HUD está aberta e a seção Popup expandida, publicar um `PopupSnapshot` de prévia (`open = true`, `consideredName = "—"`, cursor no centro), pelo mesmo carimbo de prévia da spec 005 (`MarkPreview`); textos `HUD_Section_Popup`, `HUD_PopupScale_Label`, `HUD_PopupOffsetX_Label`, `HUD_PopupOffsetY_Label`, `HUD_PopupButtonIcons_Label`, `HUD_PopupHighlight_Label`, `HUD_PopupHoverFill_Label`, `HUD_PopupBackdrop_Label` em `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt` (depende de T020, T026)
- [ ] T033 [US1] Validar quickstart 1–8, 24 e a parte do popup do 26 na build debug (build debug por último no MO2); anotar no fim deste arquivo, em "Implementation log", o resultado e se o "(chosen)" e o ícone do DIII aparecem na hora ou só ao reabrir (FR-029)

**Checkpoint**: US1 completa e testável sozinha (MVP).

---

## Phase 4: User Story 2 - Fallback para o último item equipado (Priority: P2)

**Goal**: quando o hover não pode ser lido, vale o último arco/besta ou flecha/virote equipado.

**Independent Test**: quickstart 17–18.

- [X] T034 [P] [US2] Criar `include/State/LastEquipped.h` e `src/State/LastEquipped.cpp`: sink de `RE::TESEquipEvent` que, para o jogador (`actor` == `PlayerCharacter`), com `equipped == true`, e fora de `BowState::IsUsingBow()`, `BowState::IsEquipingBow()` e da restauração do equipamento (usar o indicador que `src/State/LoadoutRestore.cpp` já mantém; se não houver, acrescentar um `std::atomic_bool` lá durante `RestorePrevWeaponsAndAmmo`), grava em atômicos `weaponFormID` + `weaponUniqueID` (arco ou besta) ou `ammoFormID` (flecha ou virote), mais um contador de ordem para saber qual dos dois foi o mais recente. `RegisterLastEquippedSink()`; getters `GetLastWeapon()` → `{formID, uniqueID, order}` e `GetLastAmmo()` → `{formID, order}`
- [X] T035 [US2] Em `src/plugin.cpp`, no `kDataLoaded`, ao lado de `IntegratedBow::Hud::State::RegisterSinks()`, chamar `BowState::RegisterLastEquippedSink()` (depende de T034)
- [X] T036 [US2] Em `src/State/ConsideredItem.cpp`, preencher `TryLastEquipped(target)`: `Weapon` → último arco (resolve a cópia viva por `uniqueID` com a mesma lógica de `LoadChosenBow(bow, uniqueID)`/`ResolveLiveExtra`, sem mexer na escolha); `Ammo` → última flecha; `Any` → o mais recente dos dois; o item MUST estar no inventário do jogador (FR-004), senão `None`. `source = LastEquipped` (depende de T012, T034)
- [X] T037 [US2] Em `src/UI/Popup.cpp`, com `considered.source == LastEquipped` lido com `ConsiderTarget::Any` ao abrir, recalcular por elemento: o círculo do arco aceita o último arco e o da flecha a última flecha (FR-002 diz "para o círculo do arco… e … para o círculo da flecha"), guardando os dois candidatos (`consideredBow`, `consideredAmmo`) e usando o do elemento clicado em `Choose()`; o destaque e o nome nas dicas seguem o elemento sob o cursor (depende de T027, T036)
- [ ] T038 [US2] Validar quickstart 17–18 na build debug (log `source=LastEquipped` e `source=NativeList`) e anotar em "Implementation log"

**Checkpoint**: US1 + US2 funcionam.

---

## Phase 5: User Story 3 - Quick Choose com a hotkey do modo arco (Priority: P2)

**Goal**: no inventário, a hotkey de ativação escolhe o item em hover sem abrir o popup, com mensagem e som.

**Independent Test**: quickstart 9–12.

- [X] T039 [US3] Em `src/UI/Popup.cpp`, implementar `OnQuickChoose()` conforme [contracts/popup-input.md §4](contracts/popup-input.md#4-quick-choose): com `!BowState::CanChangeChoice()` (FR-004a), nada, sem som nem mensagem (log `-> locked`); senão `ReadConsidered(ConsiderTarget::Any)`; `Weapon` → `ChooseBow`; `Ammo` → `SetPreferredArrow`; outro → nada; item fora do inventário → nada. Se mudou: `RefreshInventoryListIfOpen()` (arco), `RE::PlaySound("UIMenuOK")`, e `toastText` = `Strings::Get("QuickChoose_Bow", "Bow chosen: {}")` ou `QuickChoose_Arrow` ("Preferred arrow: {}") com o nome, `toastStartMs = agora`. Se não mudou: sem som nem mensagem. Log `[QuickChoose] <name> -> <bow|arrow|ignored>` (depende de T011, T012, T026)
- [X] T040 [US3] Em `src/UI/HudDrawer.cpp`, desenhar o toast do `PopupSnapshot` por 2 s a partir de `toastStartMs` (fade nos últimos 0,3 s), no alto da tela e centrado (FR-018a), com a fonte da HUD e fundo semitransparente, por cima de qualquer menu (o overlay do mod desenha por cima do inventário) (depende de T022, T039)
- [X] T041 [P] [US3] Acrescentar a `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt` as chaves `QuickChoose_Bow=Bow chosen: {}` e `QuickChoose_Arrow=Preferred arrow: {}` num bloco `# Quick Choose (in game)`
- [ ] T042 [US3] Validar quickstart 9–12 e 26 na build debug e anotar em "Implementation log"

**Checkpoint**: US1 + US2 + US3 funcionam.

---

## Phase 6: User Story 4 - Configurar as hotkeys com combos separados (Priority: P2)

**Goal**: aba Controls com combo de teclado e combo de controle para a ativação e para o popup; captura por
dispositivo; aviso de conflito.

**Independent Test**: quickstart 13–16.

- [X] T043 [US4] Em `include/input/InputHandler.h` e `src/input/InputHandler.cpp`, a captura ganha um filtro: `RequestHotkeyCapture(CaptureDevice dev)` com `enum class CaptureDevice { KeyboardMouse, Gamepad }`; `HandleCaptureEvents` ignora eventos do outro dispositivo; para `Gamepad`, devolve o **índice** `0..15` (`GamepadIdToIndex`), não o código unificado; para `KeyboardMouse`, scan code ou `256 + botão` (FR-022a, [contracts/config-ini.md](contracts/config-ini.md#aba-controls))
- [X] T044 [US4] Em `src/UI/UI_IntegratedBow.cpp`, substituir `DrawHotkeysSection` por duas seções, **Bow mode hotkey** (`cfg.activation`) e **Choose popup hotkey (inventory)** (`cfg.popup`), cada uma com uma linha `Keyboard / mouse` (3 campos) e uma linha `Gamepad` (3 campos); `DrawInputWithCapture` recebe o `CaptureDevice` do campo; ao digitar um número no campo, aplicar `SanitizeKb`/`SanitizeGpIndex`. "Apply changes" chama `BowInput::SetBindings(cfg.activation, cfg.popup)` e `cfg.Save()` (depende de T009, T043)
- [X] T045 [US4] Em `src/UI/UI_IntegratedBow.cpp`, embaixo das duas seções, um aviso em cor de alerta quando `ComboSameKeys(popup.kb, activation.kb)` ou `ComboSameKeys(popup.gp, activation.gp)` (FR-024; texto `Item_HotkeyConflict`) (depende de T044)
- [X] T046 [P] [US4] Em `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`, trocar `Item_InputKeys`, `Item_InputKey1..3`, `Item_InputGeneralTip` pelas chaves novas: `Item_ActivationHotkey=Bow mode hotkey`, `Item_PopupHotkey=Choose popup hotkey (inventory)`, `Item_ComboKeyboard=Keyboard / mouse`, `Item_ComboGamepad=Gamepad`, `Item_InputComboTip` (mantida), `Item_InputGeneralTip=Press 'Cap' to capture. Keyboard fields accept keyboard and mouse; gamepad fields accept gamepad buttons only. -1 disables.`, `Item_HotkeyConflict=The popup hotkey is the same as the bow mode hotkey on the same device: in the inventory it opens the popup and Quick Choose does not run.`
- [ ] T047 [US4] Validar quickstart 13–16 e anotar em "Implementation log"

**Checkpoint**: US1–US4 funcionam.

---

## Phase 7: User Story 5 - Fim do método antigo (Priority: P3)

**Goal**: segurar a hotkey ao equipar não escolhe mais nada; o equipar acontece normalmente.

**Independent Test**: quickstart 19–20.

- [X] T048 [US5] Em `src/Hooks.cpp` (`EquipObjectHook::thunk`), remover o ramo `if (isBowLike && !BowState::IsEquipingBow() && !usingBow && BowInput::IsHotkeyDown()) { ChooseBow(...); return; }` e o ramo da munição `if (BowInput::IsHotkeyDown() && !IsUsingBow() && !IsEquipingBow()) { SetPreferredArrow(ammo); return; }`; manter o ramo `usingBow && !isBowLike` (sair do modo arco ao equipar outra arma). Se `BowInput::IsHotkeyDown()` ficar sem usuários, removê-lo de `include/input/InputHandler.h` e `src/input/InputHandler.cpp`
- [X] T049 [US5] Atualizar `README.md`: a seção de como escolher o arco passa a descrever o popup (`H` / `RB + LB`), o Quick Choose (hotkey do modo arco no inventário) e os combos separados; nota de atualização: "a hotkey do modo arco volta ao padrão (`V`) depois de atualizar; reconfigure na aba Controls"
- [ ] T050 [US5] Validar quickstart 19–20 e anotar em "Implementation log"

**Checkpoint**: todas as histórias funcionam.

---

## Phase 8: Polish & Cross-Cutting Concerns

- [ ] T051 Validar quickstart 21–23 e 25 (fora do inventário, Integrated Magics junto, sem SKSE Menu Framework, tempo) e anotar em "Implementation log"
- [X] T052 [P] Rodar o `clang-format` do repo (`.clang-format`) nos arquivos novos e alterados
- [X] T053 Build `release` e `debug` sem avisos; build `debug` por último se ainda houver teste em jogo (memória do projeto: o MO2 usa a última build)
- [ ] T054 Revisar [checklists/requirements.md](checklists/requirements.md) e o status da [spec.md](spec.md) (`Draft` → `Implemented`, com a data da validação)

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: sem dependências; T001–T003 em paralelo.
- **Foundational (Phase 2)**: depois do Setup; bloqueia todas as histórias.
- **US1 (Phase 3)**: depois da Phase 2.
- **US2 (Phase 4)**: depois da Phase 2; T037 depende de T027 (US1). Sem US1, US2 se testa pelo Quick Choose (US3) com
  `source=LastEquipped`.
- **US3 (Phase 5)**: depois da Phase 2; T039 usa `Popup.cpp` (estado do toast) mas não depende do popup aberto.
- **US4 (Phase 6)**: depois da Phase 2 (os combos já existem no config e no runtime; esta fase é a aba Controls).
- **US5 (Phase 7)**: depois de US1 ou US3 (o jogador precisa de uma forma nova de escolher antes de a antiga sair).
- **Polish (Phase 8)**: depois das histórias desejadas.

### Within Phase 2

T004 → T005 → T006; T004 → T007 → T008; T005 + T007 → T009; T010, T011, T012 independentes; T004 + T009 → T013;
T004 → T014; T010 + T013 + T014 + T015 → T016; T009 + T013 → T017; T009 + T014 → T018; tudo → T019.

### Within US1

T020, T021, T022, T025, T031 em paralelo → T023, T024 → T026 → T027 → T028 → T029 → T030 → T032 → T033.

### Parallel Opportunities

- Phase 1: T001, T002, T003.
- Phase 2: T004, T010, T011, T012, T015 juntos; depois T013 e T014 juntos.
- US1: T020, T021, T022, T025, T031 juntos.
- US2 (T034) e US4 (T043) podem andar em paralelo com US1 depois da Phase 2.

---

## Parallel Example: User Story 1

```text
Task: "T020 PopupStyle em include/UI/HudStyle.h e src/UI/HudStyle.cpp"
Task: "T021 PlacePopup e HitElement em include/UI/HudLayout.h"
Task: "T022 PopupSnapshot e Screen em include/UI/HudSnapshot.h"
Task: "T025 ícones de botão em include/UI/HudIcons.h e src/UI/HudIcons.cpp"
Task: "T031 textos das dicas em mod resources/SKSE/Plugins/IntegratedBow_Strings.txt"
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Phase 1 + Phase 2 (T019 confirma que o modo arco não mudou).
2. Phase 3 (US1).
3. **Parar e validar** quickstart 1–8.

### Incremental Delivery

1. Setup + Foundational → base.
2. US1 → popup (MVP).
3. US2 → fallback.
4. US3 → Quick Choose.
5. US4 → aba Controls com os combos separados.
6. US5 → remove o método antigo.
7. Polish.

---

## Notes

- Os botões do controle no popup seguem a clarificação da spec, que usa os nomes do PlayStation: Cruz escolhe, Círculo
  limpa, Triângulo fecha (A, B e Y no Xbox; FR-012, FR-014). O Magics usa X do Xbox para escolher. É uma constante em
  `src/UI/PopupInput.cpp` (research R5).
- Commit por tarefa ou grupo lógico.

## Implementation log

### 2026-12-11 — /speckit-implement (código)

- Feito: T001–T018, T020–T032, T034–T037, T039–T041, T043–T046, T048, T049, T052, T053. `release` e `debug` compilam
  sem avisos do compilador (o único aviso é o do vcpkg sobre `builtin-baseline`, que já existia). A `debug` foi a
  última build.
- Falta, só no jogo: T019 (parte no jogo), T033, T038, T042, T047, T050, T051 e T054. Ainda não há resultado sobre o
  FR-029 ("(chosen)" e ícone do DIII na hora ou só ao reabrir).
- Desvios e decisões:
  - T028: não há `include/UI/PopupInput.h`. `Popup::FilterEvents` é declarado em `Popup.h` e implementado em
    `src/UI/PopupInput.cpp`.
  - Com o popup aberto, `Tab` passa para o menu, para o inventário poder fechar (o popup fecha junto, FR-012).
  - As teclas que o popup usou (escolher que fechou, `Esc`/Y, o combo do popup) ficam marcadas como consumidas, e a
    soltura delas não chega ao menu.
  - O bloqueio do modo arco (FR-004a) também impede trocar a flecha, no popup e no Quick Choose.
  - Cor do destaque: o `styles.ini` usa `0xAABBGGRR`; o padrão dourado ficou `0xFF7AD2FF` (contrato atualizado).
  - O popup e a mensagem do Quick Choose usam o draw list de primeiro plano do ImGui, por cima das janelas.
  - Pré-visualização do popup na aba HUD: abrir o cabeçalho "Choose popup (inventory)" mostra o popup por 250 ms a
    cada quadro em que ele fica aberto.
  - `clang-format`: os arquivos novos foram formatados inteiros; nos arquivos que já existiam, só as linhas alteradas
    (para não reformatar código fora da feature).
  - Os 9 ícones de botão vêm do Wheeler, que passa a ser dependência: o mod lê `SKSE/Plugins/wheeler/resources/key/`
    e não traz cópia. Sem o Wheeler, as dicas caem para texto e o log avisa.
  - 2026-12-11, pedido do autor: os ícones da HUD e do popup também passam a ser os do Wheeler. Ordem: custom do
    Wheeler (`wheeler/resources/icons_custom/FID_…`) e depois o padrão do tipo em `wheeler/resources/icons/`. A pasta
    `IntegratedBow/resources/icons` (padrões e `unique/`) saiu do mod; o único ícone distribuído é o `bolt.svg`, em
    `mod resources/SKSE/Plugins/wheeler/resources/icons/`. O `styles.ini` virou `SKSE/Plugins/IntegratedBow_Styles.ini`,
    ao lado da DLL; o caminho antigo só é lido quando o novo não existe. Contratos `hud-icons.md` e `hud-style-ini.md`
    (spec 005) atualizados.
  - 2026-12-11, pedido do autor: ícones `KWD_<editor ID da keyword>.svg` do Wheeler também valem, depois do `FID_` e
    antes do padrão do tipo, na ordem das keywords do registro.
  - 2026-12-11, pedido do autor: (1) as dicas do popup não apareciam (nem o nome do item e a mensagem do Quick
    Choose): a fonte da HUD só tinha os caracteres da contagem. Agora há uma segunda fonte, `Font::TextFont()`, com
    letras latinas, gregas e cirílicas, para todo texto. As dicas passaram a "Assign", "Remove" e "Close"
    (`Popup_Hint_*` no `IntegratedBow_Strings.txt`). (2) Novo ícone da hotkey do modo arco na HUD, embaixo do arco,
    ligado por padrão, seção `[ActivationHint]` (contrato `popup-style-ini.md`).
  - 2026-12-11, pedido do autor: os ícones de botão não trocam mais com o dispositivo. Nova opção "Button icons"
    (`[General] ButtonIcons = Keyboard | Xbox | PlayStation`, padrão `Keyboard`) para o popup e para a hotkey do modo
    arco; saiu `[Popup] ButtonIcons`. FR-013 revisto.
