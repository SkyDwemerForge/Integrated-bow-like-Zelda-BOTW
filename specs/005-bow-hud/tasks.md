---

description: "Tarefas da HUD do arco: ícone do arco escolhido, ícone e contagem de flechas, HUD configurável com SVGs"
---

# Tasks: HUD do arco com ícone e contador de flechas

**Input**: Design documents from `/specs/005-bow-hud/`

**Prerequisites**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [data-model.md](data-model.md),
[contracts/](contracts/), [quickstart.md](quickstart.md)

**Tests**: a spec não pede testes automatizados, e o projeto não tem infraestrutura para eles (research R15). A
verificação é por build (`release` e `debug` sem avisos) e pelos cenários no jogo da [quickstart.md](quickstart.md).
Tarefas marcadas **(usuário)** precisam do jogo e não podem ser automatizadas.

**Organization**: as tarefas são agrupadas por user story. A Phase 2 termina com um **portão** no jogo (HUD de teste
desenhada junto com a do Integrated Magics), que confirma a research R1 antes do resto.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: pode rodar em paralelo (arquivos diferentes, sem dependência de tarefa incompleta)
- **[Story]**: a user story da tarefa (US1, US2, US3)

## Path Conventions

Projeto único: headers em `include/`, implementação em `src/`, includes a partir da raiz (ex.: `"UI/HudStyle.h"`). O
CMake pega arquivos novos de `src/` sozinho (`cmake/CollectFiles.cmake`). Build pelos presets num Developer PowerShell
do Visual Studio 18: `cmake --preset release; cmake --build build/release` e `cmake --preset debug; cmake --build
build/debug`. **A última build feita é a que o MO2 usa**: faça a `debug` por último antes de testar com log. Se o Ninja
disser "no work to do", copie `build\<preset>\INTEGRATEDBOW.dll` (e o `.pdb` na debug) para
`D:\ModdingSkyrim\MO2\mods\INTEGRATEDBOW\SKSE\Plugins`.

**Código de referência**: o Integrated Magics em `D:\repositorios\Integrated-Magics`. Arquivos citados como "porte de"
devem ser copiados e adaptados (namespace `IntegratedBow::Hud`, log `[HUD]`, macro `BOW_DEBUG_LOG` no lugar de
`MAGIC_DEBUG_LOG`), sem mudar o comportamento.

**Caminhos de dados**: sempre a partir de `IntegratedBow::GetThisDllDir()` (`include/config/ConfigPath.h`), que é
`Data/SKSE/Plugins`. Ex.: `GetThisDllDir() / "IntegratedBow" / "styles.ini"`. Caminhos relativos lidos do ini (fonte)
também são resolvidos a partir dessa pasta, ou do diretório do jogo se começarem com `.\Data\`.

**Regra de inclusão** (research R3): `<imgui.h>` e `"SKSEMenuFramework.h"` **nunca** no mesmo `.cpp`. Os arquivos
`src/UI/Hud*.cpp` usam só `<imgui.h>`; `src/UI/UI_IntegratedBow.cpp` usa só `ImGuiMCP`. Headers compartilhados
(`HudStyle.h`, `HudSnapshot.h`, `HudLayout.h`) não incluem nenhum dos dois.

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: dependências novas de build e espaço de hooks.

- [X] T001 Adicionar `imgui` ao `vcpkg.json` com `"features": ["dx11-binding", "win32-binding", "freetype"]` e travar a versão com `"overrides": [{ "name": "imgui", "version": "1.89.1" }]` (mesmo formato do `D:\repositorios\Integrated-Magics\vcpkg.json`); manter o `builtin-baseline` atual
- [X] T002 No `CMakeLists.txt`: `find_package(imgui CONFIG REQUIRED)`, `target_link_libraries(${PROJECT_NAME} PRIVATE imgui::imgui)` e `${CMAKE_CURRENT_SOURCE_DIR}/extern/nanosvg` em `target_include_directories(... PRIVATE ...)`
- [X] T003 [P] Copiar `nanosvg.h` e `nanosvgrast.h` de `D:\repositorios\Integrated-Magics\extern\lib\` para `extern/nanosvg/`, com um `extern/nanosvg/LICENSE.txt` (zlib, texto do cabeçalho do próprio arquivo)
- [X] T004 Reservar o trampolim **uma vez só, no carregamento do plugin** (research R2): em `src/plugin.cpp`, dentro de `SKSE_PLUGIN_LOAD`, logo depois de `SKSE::Init(skse)` e `InitializeLogger()`, chamar `SKSE::AllocTrampoline(128)`; em `src/Hooks.cpp`, **remover** o `SKSE::AllocTrampoline(64)` de `Hooks::Install_Hooks()` e, no fim dessa função (que continua rodando no `kDataLoaded`, depois de todos os hooks), logar `"[Hooks] hook space: {} / {} B used"` com `SKSE::GetTrampoline().allocated_size()` e `capacity()`
- [X] T005 Build `release` e `debug` limpas, sem avisos novos, confirmando que o vcpkg baixou o imgui e que nada da HUD existe ainda

**Checkpoint**: o projeto compila com ImGui e nanosvg disponíveis.

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: estilo, snapshot, render próprio e ícones padrão. Tudo que as três histórias usam.

**⚠️ CRITICAL**: nenhuma história começa antes do portão T017.

### Tipos e lógica pura

- [X] T006 [P] Criar `include/UI/HudStyle.h` com os tipos do [data-model.md](data-model.md#hudstyle), sem ImGui: `enum class Anchor` (9 valores, na ordem `TopLeft, TopCenter, TopRight, MiddleLeft, Center, MiddleRight, BottomLeft, BottomCenter, BottomRight`), `enum class Shape { Circle, Rounded, Polygon }`, `enum class VisibilityFlag : uint8_t { Always=1, BowModeActive=2, InCombat=4, WeaponDrawn=8 }`, `struct ShapeVertex {float x, y;}`, `ElementStyle`, `NumberStyle`, `IconColorStyle`, `FontStyle`, `HudStyle` com **todos os campos e padrões da tabela do data-model** (arco: raio `40`, ícone `1.10`; flechas: raio `24`, ícone `0.80`, `iconOffsetY = 0.28`; número: `size 14`, `offsetY -0.42`, `gap 1`, `zeroColor 0xFF4040E0`; layout: `BottomRight`, `offsetX -260`, `offsetY -20`, `arrowOffsetY -0.95`; `fadeTime 0.15`), um campo `uint32_t revision` e `bool fontDirty`. Declarar `HudStyle Snapshot()`, `void Edit(const std::function<void(HudStyle&)>&)` (incrementa `revision`), `void Load()`, `void Save()`, `HudStyle Defaults()` e `std::vector<ShapeVertex> RegularPolygon(int n)`
- [X] T007 [P] Criar `include/UI/HudSnapshot.h` com `enum class WeaponKind { Bow, Crossbow }`, `enum class AmmoKind { Arrow, Bolt }`, `enum class IconSource { Builtin, Unique, Wheeler }`, `struct IconCandidate { IconSource source; std::string path; }`, `struct IconKey { RE::FormID formID; std::vector<IconCandidate> candidates; }` (candidatos em ordem de prioridade; vazio = só o padrão do tipo), `struct HudSnapshot` com os campos do [data-model.md](data-model.md#hudsnapshot) (`shouldDraw`, `preview`, `bowFormID`, `bowKind`, `bowIcon`, `ammoFormID`, `ammoKind`, `ammoIcon`, `ammoCount`) e `void Publish(const HudSnapshot&)` / `HudSnapshot Read()` sob `std::mutex` (inline, como `SnapshotHudView`/`StoreHudView` do Magics em `include/UI/HudState.h` de lá)
- [X] T008 [P] Criar `include/UI/HudLayout.h` com funções puras, sem tipos do jogo nem ImGui (research R12): `Vec2 AnchorPoint(Anchor, float screenW, float screenH)`; `float UiScale(float screenH)` = `screenH / 1080`; `Vec2 BowCenter(...)` a partir da âncora, offsets × `UiScale` e a meia-extensão do conjunto (para a HUD nunca sair da tela pela âncora); `Vec2 ArrowCenter(bowCenter, bowRadius, arrowOffsetX, arrowOffsetY)`; `Rect IconRect(center, radius, iconSize, iconOffsetX, iconOffsetY)`; `std::string FormatCount(int n)` (`0`–`999` como está; `>= 1000` com uma casa e sufixo `k`, ex.: `1250 → "1.2k"`, `10400 → "10.4k"`; negativo → `"0"`); `float FitNumberSize(float wanted, float textWAt1px, float textHAt1px, center, radius, Rect icon, float gap, float offsetY)` que reduz em passos de 5% até a caixa do texto caber na corda do círculo naquela altura e terminar `gap` px acima do topo do ícone, com mínimo de 50% de `wanted`
- [X] T009 Implementar `src/UI/HudStyle.cpp`: estado global + mutex; `Defaults()`; `RegularPolygon(16)` como padrão de `polygon`; `Load()` com `CSimpleIniA` (UTF-8) em `GetThisDllDir() / "IntegratedBow" / "styles.ini"` seguindo [contracts/hud-style-ini.md](contracts/hud-style-ini.md): seções `[General] [Layout] [Bow] [Arrows] [Number] [Icons] [Font]`; cores `0xAARRGGBB` com ou sem `u`; booleanos `true/false/1/0` sem caixa; âncora por nome ou `0`–`8`; forma por nome; polígono por `PolygonCount` + `V0..Vn = x,y`; **cada chave ausente, não numérica, `NaN` ou fora da faixa do data-model volta ao padrão só dela, com um `spdlog::warn("[HUD] styles.ini [{}] {} invalid, using default")`**; polígono com menos de 3 vértices válidos → `RegularPolygon(16)`; arquivo ausente → padrões sem erro. `Save()` grava todas as chaves, cores com sufixo `u`, criando a pasta se faltar
- [X] T010 Em `src/plugin.cpp`, dentro de `SKSE_PLUGIN_LOAD` (não no `kDataLoaded`), chamar `IntegratedBow::Hud::Style::Load()` depois de `IntegratedBow::Strings::Load()`. O init do D3D roda antes do `kDataLoaded` e lê o estilo para a fonte, então o estilo precisa estar carregado no carregamento do plugin, como no `LoadPlugin` do Magics

### Render próprio (research R1)

- [X] T011 [P] Criar `include/UI/HudFont.h` e `src/UI/HudFont.cpp`: `void LoadFromStyle()` (chamada no init, depois de `ImGui_ImplDX11_Init`) carrega a fonte de `FontStyle.path` no tamanho `NumberStyle.size × 2` (para encolher sem serrilhar) com faixa só de `0-9 . k -` (research R13); fonte ausente → `AddFontDefault()` e um `warn`; `void RebuildIfNeeded()` reconstrói o atlas quando `HudStyle.fontDirty` **e** o tamanho e o caminho pedidos estão parados há pelo menos 300 ms (para arrastar o slider de tamanho na aba HUD não reconstruir a cada tick; o número usa tamanho por chamada enquanto isso), chamando `ImGui_ImplDX11_InvalidateDeviceObjects()` como `src/UI/FontLoader.cpp` do Magics; `ImFont* NumberFont()`
- [X] T012 Criar `include/UI/HudRender.h` (`namespace IntegratedBow::Hud::Render { void Install(); }`) e `src/UI/HudRender.cpp`, porte de `src/Adapters/Inbound/D3DInitHook.cpp` e `DXGIPresentHook.cpp` do Magics: (a) hook de init `Hook::stl::write_call<InitImpl>(REL::RelocationID(75595, 77226), REL::VariantOffset(0x9, 0x275, 0x9))` que chama o original, pega `RE::BSGraphics::Renderer::GetDevice()`, `GetImmediateContext`, acha a janela (`FindGameWindow`, classe `"Skyrim Special Edition"`), cria **o próprio** `ImGuiContext`, liga `io.ConfigFlags |= ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange`, `io.IniFilename = nullptr`, `ImGui_ImplWin32_Init`, `ImGui_ImplDX11_Init`, chama `HudFont::LoadFromStyle()` e `HudIcons::InitBuiltins()` e marca `g_ready`; **sem** hook de WndProc; (b) hook de Present `write_call<PresentImpl>(REL::RelocationID(75461, 77246), REL::VariantOffset(0x9, 0x9, 0x15))` que chama o original, sai se `!g_ready`, faz `ImGui::SetCurrentContext(g_ctx)`, `HudFont::RebuildIfNeeded()`, `HudIcons::PumpUploads()`, `ImGui_ImplDX11_NewFrame()`, `ImGui_ImplWin32_NewFrame()`, lê o tamanho do back buffer pelo RTV (`QueryBackbufferSize` do Magics), `ImGui::NewFrame()`, `HudDrawer::Draw(...)`, `ImGui::EndFrame()`, `ImGui::Render()`, `ImGui_ImplDX11_RenderDrawData`. Logar `"[Hooks] HUD D3D init hook installed"` e `"[Hooks] HUD present hook installed"`. Usar o `HookUtil.hpp` que o mod já tem
- [X] T013 Em `src/plugin.cpp`, dentro de `SKSE_PLUGIN_LOAD`, chamar `IntegratedBow::Hud::Render::Install()` depois do `Style::Load()` de T010 e antes do `RegisterListener`. **Não** chamar de `Hooks::Install_Hooks()`: ela roda no `kDataLoaded`, quando o init do D3D já passou, e o hook de init nunca dispararia (a HUD ficaria invisível). Os demais hooks do mod continuam no `kDataLoaded` como hoje

### Ícones padrão (research R4, R6)

- [X] T014 [P] Criar `include/UI/SvgDecode.h` (porte de `include/UI/SvgDecode.h` do Magics: `struct DecodedSvg {int width, height; std::vector<unsigned char> rgba;}` e `bool DecodeSvgFile(const char* path, int targetSize, DecodedSvg& out)`) e `include/UI/HudIcons.h` com: `struct IconImage { ID3D11ShaderResourceView* srv; int w, h; std::vector<unsigned char> source; }`; `void InitBuiltins()`; `const IconImage* Builtin(WeaponKind)`/`Builtin(AmmoKind)`; `const IconImage* Get(const IconKey&, fallback)`; `void PumpUploads()`; `void ApplyColorGradingIfChanged(const IconColorStyle&)`
- [X] T015 Implementar `src/UI/HudIcons.cpp`: o **único** `.cpp` com `#define NANOSVG_IMPLEMENTATION` e `#define NANOSVGRAST_IMPLEMENTATION` antes dos includes do nanosvg; `DecodeSvgFile` portado de `src/UI/TextureManager.cpp` do Magics (rasteriza em `targetSize` × `targetSize`, proporção mantida, centralizado); criação de textura D3D11 `R8G8B8A8_UNORM` + SRV portada de `CreateTextureFromPixels`; `InitBuiltins()` lê `bow.svg`, `crossbow.svg`, `arrow.svg`, `bolt.svg` de `GetThisDllDir() / "IntegratedBow/resources/icons"` em **256 px**, de forma síncrona; ausente ou inválido → `warn` uma vez e ícone nulo (o elemento fica sem ícone, sem travar); log `"[HUD] graphics ready: {}/4 built-in icons, font {}"`. Recolorir (tinta, saturação, brilho, `tintStrength`) portado de `UpdateImageColorGrading` do Magics, refeito a partir de `source` só quando `IconColorStyle` muda; `alpha` aplicado na cor do vértice no desenho
- [X] T016 [P] (necessária para T015 e o portão T017) Criar quatro SVGs **originais**, monocromáticos (traço/preenchimento `#FFFFFF`, fundo transparente, `viewBox="0 0 64 64"`) em `mod resources/SKSE/Plugins/IntegratedBow/resources/icons/`: `bow.svg` (arco recurvo com corda), `crossbow.svg` (besta vista de cima), `arrow.svg` (flecha diagonal com penas), `bolt.svg` (virote curto, ponta larga). Sem copiar arte de outro jogo (research R16). Criar também `mod resources/SKSE/Plugins/IntegratedBow/resources/icons/unique/.gitkeep`

### Portão

- [ ] T017 Desenho de teste temporário em `src/UI/HudRender.cpp`: um círculo de raio 40 no canto inferior direito com o ícone `bow.svg` no centro, sempre visível fora do menu principal. Build `debug`, abrir o jogo **com o Integrated Magics instalado** e confirmar (usuário): o círculo de teste e a HUD do Magics aparecem ao mesmo tempo, sem piscar; o menu do SKSE Menu Framework continua abrindo; o log tem as linhas de T012 e T004 e a linha `"[HUD] graphics ready: 4/4 built-in icons"` (prova de que o hook de init disparou). Se falhar, parar e revisar a research R1 antes de seguir. Remover o desenho de teste depois

**Checkpoint**: render próprio convivendo com o Magics, estilo carregado, ícones padrão em textura.

---

## Phase 3: User Story 1 - Ver o arco selecionado e as flechas restantes (Priority: P1) 🎯 MVP

**Goal**: a HUD mostra o arco escolhido no elemento grande e, no pequeno sobreposto em cima, o número de flechas acima
do ícone delas, com contagem viva, regras de visibilidade e fade. Só ícones padrão e estilo padrão.

**Independent Test**: cenários 1–5, 10, 11, 14, 16 e 17 da [quickstart.md](quickstart.md).

### Estado no thread principal (research R7, R8, R9)

- [X] T018 [US1] Criar `include/UI/HudState.h` (`namespace IntegratedBow::Hud::State { void OnFrame(float dt); void RegisterSinks(); void MarkPreview(); }`) e `src/UI/HudState.cpp` com `OnFrame`: (1) **bloqueio forte**: sem jogador, ou `Main Menu`, `Loading Menu` ou `Fader Menu` abertos → publica `shouldDraw = false`; (2) **bloqueio suave**: algum menu da lista do Magics (`MagicMenu, TweenMenu, InventoryMenu, StatsMenu, MapMenu, Journal Menu, ContainerMenu, BarterMenu, Crafting Menu, Lockpicking Menu, Sleep/Wait Menu, Dialogue Menu, Console, Mod Configuration Menu, BestiaryMenu, OstimSceneMenu, Dialogue Topic Menu`, de `ComputeSoftBlocked` em `src/Application/HudController.cpp` do Magics) aberto; (3) `!RE::UI::GetSingleton()->IsShowingMenus()`; (4) `RE::PlayerCamera::GetSingleton()->IsInFreeCameraMode()`; (5) filme do `HUD Menu` invisível (`ui->GetMenu<RE::HUDMenu>()` → `uiMovie->GetVisible()`); (2)–(5) escondem a HUD salvo no modo prévia; (6) `HudStyle.enabled == false` → esconde; (7) flags: `Always`, ou `BowModeActive && BowState::IsUsingBow()`, ou `InCombat && player->IsInCombat()`, ou `WeaponDrawn` com `AsActorState()->GetWeaponState()` em `kDrawn/kWantToDraw/kDrawing`; (8) sem arco escolhido (`cfg.chosenBowFormID == 0` ou lookup nulo) → esconde, salvo prévia (FR-005)
- [X] T019 [US1] Em `src/UI/HudState.cpp`, resolver arco e flecha: arco = `RE::TESForm::LookupByID<RE::TESObjectWEAP>(cfg.chosenBowFormID)`, `bowKind = IsCrossbow() ? Crossbow : Bow`; flecha = `BowState::GetPreferredArrow()`, senão `player->GetCurrentAmmo()`; `ammoKind = IsBolt() ? Bolt : Arrow`; sem flecha → `ammoFormID = 0`, `ammoCount = 0`. Nesta fase, `bowIcon.candidates` e `ammoIcon.candidates` ficam vazios, o que desenha sempre o padrão do tipo (US3 completa a escolha)
- [X] T020 [US1] Em `src/UI/HudState.cpp`, contagem: total do `TESAmmo` no inventário do jogador (`player->GetInventory(filtro pelo objeto)` → `count`), recalculada só se a HUD vai aparecer e quando (a) um `TESContainerChangedEvent` envolve o jogador (`oldContainer` ou `newContainer` = FormID do jogador) e `baseObj == ammoFormID` (sink novo, marca sujo), (b) `ammoFormID` mudou, ou (c) passaram 250 ms da última contagem. `RegisterSinks()` registra o sink em `RE::ScriptEventSourceHolder`
- [X] T021 [US1] Em `src/Hooks.cpp`, no thunk de `PollInputDevicesHook`, chamar `IntegratedBow::Hud::State::OnFrame(dt)` depois de `BowInput::ProcessBowLogic(dt)`, sem mudar a ordem nem o retorno do que já existe (FR-025). Em `src/plugin.cpp`, chamar `Hud::State::RegisterSinks()` no `kDataLoaded`

### Desenho (research R11, R12)

- [X] T022 [US1] Criar `include/UI/HudDrawer.h` e `src/UI/HudDrawer.cpp` com `void Draw(const HudSnapshot&, const HudStyle&, float screenW, float screenH, float dt)`: anda o alfa do fade (`alpha += ±dt / fadeTime`, `fadeTime == 0` troca na hora, limite 0–1); se `alpha == 0` não desenha nada; janela ImGui de tela cheia sem fundo, sem decoração, sem input (`NoBackground | NoDecoration | NoInputs | NoSavedSettings | NoFocusOnAppearing | NoBringToFrontOnFocus`); centros por `HudLayout::BowCenter` e `ArrowCenter` com `scale × UiScale`; desenha o elemento grande e depois o pequeno (ou o contrário se `drawArrowOnTop == false`); toda cor multiplicada pelo alfa
- [X] T023 [US1] Em `src/UI/HudDrawer.cpp`, função `DrawElement(ImDrawList*, center, radius, const ElementStyle&, const IconImage*, alpha)`: fundo e anel por forma — `Circle`: `AddCircleFilled` + `AddCircle(…, ringWidth)` (anel omitido se `ringWidth == 0`); `Rounded`: quadrado inscrito de lado `2 × radius`, `AddRectFilled` + `AddRect` com `cornerSize`; `Polygon`: vértices × `radius`, preenchimento em leque a partir do centroide (porte de `PolyFill::Triangulate`, `include/UI/PolyFill.h` do Magics) com `AddTriangleFilled`, anel com `AddPolyline(…, ImDrawFlags_Closed, ringWidth)`; ícone com `AddImage` no `HudLayout::IconRect`, cor `IM_COL32(255,255,255, iconColor.alpha × alpha)`; ícone nulo → só fundo e anel. Cores do estilo estão em `0xAARRGGBB`: converter para `ImU32` (`ABGR` no ImGui) numa função única
- [X] T024 [US1] Em `src/UI/HudDrawer.cpp`, número no elemento pequeno (FR-014, FR-014a): texto `HudLayout::FormatCount(ammoCount)`; tamanho por `HudLayout::FitNumberSize` medindo com `NumberFont()->CalcTextSizeA(1.f, …)`; centro horizontal no centro do elemento, vertical em `offsetY × radius`, terminando pelo menos `gap` px acima do topo do `IconRect`; sombra com `shadowColor` deslocada `shadowOffsetX/Y` se `shadow`; cor `zeroColor` quando `ammoCount == 0`; `AddText(font, size, pos, color, text)` (tamanho por chamada, sem reconstruir atlas)
- [X] T025 [US1] Ligar o desenho no Present em `src/UI/HudRender.cpp`: ler `HudSnapshot::Read()` e `Style::Snapshot()` uma vez por quadro, chamar `HudIcons::ApplyColorGradingIfChanged`, escolher os ícones (`Builtin(bowKind)`, `Builtin(ammoKind)` ou nulo se `ammoFormID == 0`) e chamar `HudDrawer::Draw` com o `dt` de `ImGui::GetIO().DeltaTime`

### Recursos padrão

- [X] T026 [P] [US1] Copiar `D:\repositorios\Integrated-Magics\SKSE\Plugins\IntegratedMagics\resources\fonts\FuturaStd-Book.otf` para `mod resources/SKSE/Plugins/IntegratedBow/resources/fonts/` (ver risco de licença, research R13)
- [X] T027 [P] [US1] Criar `mod resources/SKSE/Plugins/IntegratedBow/styles.ini` exatamente com o "Arquivo padrão" de [contracts/hud-style-ini.md](contracts/hud-style-ini.md), com os 16 vértices de `V0` a `V15` escritos por extenso nas seções `[Bow]` e `[Arrows]` (polígono regular, `V0 = 0.000000,-1.000000`, sentido horário, mesmos valores do `[SlotShape]` do `styles.ini` do Magics)

### Validação

- [ ] T028 [US1] Build `release` e depois `debug`, sem avisos. Rodar (usuário) os cenários 1, 2, 3, 4, 5, 10, 11, 14, 16 e 17 da [quickstart.md](quickstart.md) e anotar o resultado de cada um nesta tarefa; um cenário falho vira tarefa nova antes de seguir

**Checkpoint**: MVP. A HUD funciona com ícones padrão e estilo do `styles.ini`.

---

## Phase 4: User Story 2 - Personalizar a aparência da HUD (Priority: P2)

**Goal**: aba HUD do menu com todos os campos, prévia ao vivo, salvar e restaurar padrões; edição à mão do
`styles.ini` tolerante a erro.

**Independent Test**: cenários 7, 8, 9 e 13 da [quickstart.md](quickstart.md).

- [X] T029 [US2] Modo prévia (research R10): em `src/UI/HudState.cpp`, `MarkPreview()` grava o tempo atual num `std::atomic<int64_t>`; `OnFrame` liga `preview` se o último carimbo tem menos de 250 ms; em prévia, ignora os itens (2)–(5) e (7)–(8) de T018 (mantém o bloqueio forte e `enabled`); sem arco escolhido, publica `bowKind = Bow`, `ammoKind = Arrow`, `ammoCount = 37` com ícones padrão
- [X] T030 [US2] Em `src/UI/UI_IntegratedBow.cpp`, substituir o corpo de `DrawHudTab(bool& dirty)`: chamar `Hud::State::MarkPreview()` no início; ler `Style::Snapshot()` para uma cópia local; desenhar os controles com `ImGuiMCP` e, quando algum muda, aplicar com `Style::Edit(...)` e `dirty = true`. Seções (`SeparatorText`), com faixas do [data-model.md](data-model.md#hudstyle): **General** (`Enabled`; checkboxes `Always`, `Bow mode active`, `In combat`, `Weapon drawn`; `FadeTime` 0–2 s); **Position** (combo de âncora com os 9 valores; `OffsetX`/`OffsetY` ±4000; `Scale` 0.25–4; `ArrowOffsetX`/`ArrowOffsetY` ±3; `ArrowOnTop`); **Bow** e **Arrows** (mesmo bloco para cada `ElementStyle`: combo de forma `Circle/Rounded/Polygon`; `Radius` 8–200; `CornerSize` 0–radius só com `Rounded`; `RingWidth` 0–20; `IconSize` 0.1–2; `IconOffsetX`/`IconOffsetY` ±1; `ColorEdit4` de fundo e anel); **Number** (`Size` 6–64, marca `fontDirty`; `Color`; `ZeroColor`; `OffsetY` ±1; `Gap` 0–20; `Shadow`, `ShadowColor`, `ShadowOffsetX/Y` ±10); **Icons** (`TintColor`, `TintStrength` 0–1, `Saturation` 0–255, `Brightness` 0–255, `Alpha` 0–255); **Font** (`InputText` do caminho, marca `fontDirty` ao confirmar). Conversão `0xAARRGGBB` ↔ `float[4]` numa função local
- [X] T031 [US2] Editor de polígono em `src/UI/UI_IntegratedBow.cpp`, visível só com forma `Polygon`, um por elemento: botões de preset (`16 sides` = `RegularPolygon(16)`, `Hexagon` = 6, `Diamond` = 4, `Star` = estrela de 5 pontas com raio interno 0.45, como `SlotShapeConfig::SetStar` do Magics); área quadrada de 200 px com `ImGuiMCP::GetWindowDrawList()` mostrando o polígono e os vértices; arrastar um vértice com o mouse muda `x, y` (limitado a [-1, 1]); botões "+ vertex" (insere no meio da maior aresta) e "- vertex" (mínimo 3, máximo 64). Porte enxuto do editor de `src/UI/MENU.cpp` do Magics (`Shape_CustomShape`)
- [X] T032 [US2] Em `src/UI/UI_IntegratedBow.cpp`, botão "Restore defaults" no fim da aba: `Style::Edit([](auto& s){ s = Style::Defaults(); s.fontDirty = true; })` e `dirty = true` (FR-017). Em `DrawPendingApplyBar`, ao clicar "Apply changes", chamar também `IntegratedBow::Hud::Style::Save()`
- [X] T033 [P] [US2] Adicionar ao `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`, numa seção `; ==== HUD tab ====` no lugar de `HUD_Empty`, uma chave `HUD_*` para cada rótulo, tooltip e botão de T030–T032 (ex.: `HUD_Section_General=General`, `HUD_Enabled=Show HUD`, `HUD_Show_Always=Always`, `HUD_Show_BowMode=When bow mode is active`, `HUD_Show_Combat=In combat`, `HUD_Show_WeaponDrawn=With weapon drawn`, `HUD_FadeTime=Fade time (s)`, `HUD_Anchor=Anchor`, `HUD_Anchor_BottomRight=Bottom right`…, `HUD_Shape_Circle=Circle`, `HUD_Shape_Rounded=Rounded`, `HUD_Shape_Polygon=Polygon`, `HUD_RestoreDefaults=Restore defaults`), em inglês, e usar exatamente essas chaves com `IntegratedBow::Strings::Get(key, fallback)` em `src/UI/UI_IntegratedBow.cpp`
- [ ] T034 [US2] Build `release` e depois `debug`. Rodar (usuário) os cenários 7, 8, 9 e 13 da [quickstart.md](quickstart.md) e anotar os resultados. No cenário 7, cronometrar do momento em que a aba HUD abre até a posição, o tamanho e as cores mudarem: deve ficar abaixo de 2 minutos (SC-003)

**Checkpoint**: US1 e US2 funcionando; a HUD é configurável pelo menu e pelo arquivo.

---

## Phase 5: User Story 3 - Usar ícones próprios para cada arco e cada flecha (Priority: P3)

**Goal**: ícone por item na ordem único do mod → Wheeler → padrão, lido sob demanda, sem travar.

**Independent Test**: cenário 6 da [quickstart.md](quickstart.md).

- [X] T035 [P] [US3] Portar `include/UI/WheelerIconName.h` e `src/UI/WheelerIconName.cpp` do Magics como estão (`ParseWheelerIconName`: `FID_`, `_0x` e `.svg` sem caixa, divide no último `_0x`, ID de 1 a 8 dígitos hex), só trocando o namespace
- [X] T036 [P] [US3] Portar `include/UI/IconDecodeWorker.h` e `src/UI/IconDecodeWorker.cpp` do Magics (uma thread destacada, iniciada no primeiro `Submit`; `Take(max)` devolve os resultados mais antigos primeiro; a thread só chama `DecodeSvgFile` e não toca em jogo, D3D nem ImGui)
- [X] T037 [US3] Em `src/UI/HudIcons.cpp`, índice do Wheeler: `void IndexWheelerIcons()` lista uma vez `GetThisDllDir() / "wheeler/resources/icons_custom"` (pasta ausente → índice vazio, sem log de erro), converte cada nome válido em FormID de runtime com `RE::TESDataHandler::GetSingleton()->LookupFormID(localID, plugin)` e guarda `FormID → caminho`, só para formas que são `TESObjectWEAP` (arco ou besta) ou `TESAmmo`. Chamar no `kDataLoaded` em `src/plugin.cpp`
- [X] T038 [US3] Em `src/UI/HudState.cpp`, resolver `IconKey` quando o arco ou a flecha mudam (thread principal, research R5): para a forma, obter o plugin (`GetFile(0)->GetFilename()`) e o ID local (`GetLocalFormID()`, que já trata plugins leves); montar `IconKey.candidates` com **todos** os arquivos que existem (`std::filesystem::exists`), nesta ordem: `unique/<plugin>/<ID local %08X>.svg`, `unique/<plugin>__<ID local %08X>.svg`, `unique/<FormID %08X>.svg` em `GetThisDllDir() / "IntegratedBow/resources/icons"` (`IconSource::Unique`), depois o caminho do índice do Wheeler (T037, `IconSource::Wheeler`); nenhum → lista vazia (padrão do tipo). Logar (debug) `"[HUD] icon bow={:08X} source={}"` e `"[HUD] icon ammo={:08X} source={}"`
- [X] T039 [US3] Em `src/UI/HudIcons.cpp`, cache por item (data-model, IconKey e IconCache): `Get(key, fallback)` com `candidates` não vazio cria a entrada `Queued` com índice de candidato `0` e chama `IconDecodeWorker::Submit({formID, candidates[0].path, 256})` na primeira vez, e devolve `fallback` enquanto `Queued` ou `Failed`; `PumpUploads()` (no Present, antes do `NewFrame`) pega até **2** resultados por quadro: sucesso → cria a textura (`Ready`); falha → um `warn` `"[HUD] icon {} failed: {}"` e **submete o próximo candidato** (FR-009: único corrompido cai para o Wheeler); sem próximo candidato → `Failed` (padrão do tipo, sem nova tentativa na sessão). Uma chave nova (arco ou flecha trocados com candidatos diferentes) recomeça do índice 0; entradas ficam até o jogo fechar; recolorir também os `Ready` quando `IconColorStyle` muda
- [X] T040 [US3] Em `src/UI/HudRender.cpp`, trocar a escolha de ícone de T025 por `HudIcons::Get(snapshot.bowIcon, Builtin(bowKind))` e `HudIcons::Get(snapshot.ammoIcon, Builtin(ammoKind))`
- [ ] T041 [US3] Build `release` e depois `debug`. Rodar (usuário) o cenário 6 da [quickstart.md](quickstart.md), incluindo um SVG único corrompido **com** um ícone do Wheeler para o mesmo item (deve aparecer o do Wheeler) e um corrompido sem Wheeler (deve aparecer o padrão), e anotar os resultados

**Checkpoint**: as três histórias funcionam.

---

## Phase 6: Polish & Cross-Cutting Concerns

- [ ] T042 Rodar (usuário) o cenário 12 da [quickstart.md](quickstart.md) com o Integrated Magics no padrão, em 16:9, 21:9 e 4:3, e redimensionando a janela no modo janela, e fixar os valores finais de `OffsetX`/`OffsetY` em `include/UI/HudStyle.h` (padrões), `mod resources/SKSE/Plugins/IntegratedBow/styles.ini` e [contracts/hud-style-ini.md](contracts/hud-style-ini.md) (research R14)
- [ ] T043 Rodar (usuário) o cenário 15 da [quickstart.md](quickstart.md) (FPS com e sem HUD) e anotar o resultado; se passar de 1 FPS, medir o tempo de `OnFrame` e do desenho na build debug antes de otimizar
- [X] T044 [P] Atualizar o `README.md`: seção "HUD" com o caminho do `styles.ini`, a pasta de ícones e os nomes aceitos (resumo de [contracts/hud-icons.md](contracts/hud-icons.md)), e a nota de que o SKSE Menu Framework continua opcional (a HUD funciona sem ele)
- [ ] T045 [P] Confirmar a licença da `FuturaStd-Book.otf` para redistribuição; se não for permitida, trocar por uma fonte OFL e atualizar `FontStyle.path` padrão em `include/UI/HudStyle.h`, `styles.ini` e o contrato (research R13)
- [X] T046 Revisar que nenhum `.cpp` inclui `<imgui.h>` e `"SKSEMenuFramework.h"` juntos (`grep` em `src/`) e que nenhuma função chamada no Present toca em `RE::TESForm`, inventário ou ator (research R3, R7)
- [ ] T047 Build `release` e `debug` finais sem avisos; rodar a [quickstart.md](quickstart.md) inteira (usuário) e marcar a spec como `**Status**: Implemented` em [spec.md](spec.md)

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: sem dependências.
- **Foundational (Phase 2)**: depende da Phase 1. O portão T017 bloqueia todas as histórias. T004, T010 e T013 mexem no `SKSE_PLUGIN_LOAD` de `src/plugin.cpp`: faça na ordem T004 → T010 → T013.
- **US1 (Phase 3)**: depende da Phase 2.
- **US2 (Phase 4)**: depende da US1 (a prévia e a aba editam o que o desenho de T022–T024 mostra).
- **US3 (Phase 5)**: depende da US1 (T025 escolhe os ícones; T040 troca essa escolha). Independente da US2.
- **Polish (Phase 6)**: depois das histórias desejadas. T042 precisa da US1; T045 pode rodar a qualquer momento.

### Dentro das fases

- T006 → T009 → T010. T007 e T008 em paralelo com T006.
- T011, T014, T016 em paralelo; T012 depende de T011 e T014 (chama `LoadFromStyle` e `InitBuiltins`); T015 depende de T014; T013 depende de T010 e T012; T017 depende de tudo da Phase 2, inclusive dos SVGs de T016.
- US1: T018 → T019 → T020 → T021 (mesmo arquivo `HudState.cpp`); T022 → T023 → T024 (mesmo arquivo `HudDrawer.cpp`); T025 depende de T021 e T024; T026 e T027 em paralelo com tudo da US1; T028 por último.
- US2: T029 → T030 → T031 → T032 (T030–T032 no mesmo arquivo); T033 em paralelo; T034 por último.
- US3: T035, T036 em paralelo; T037 depende de T035; T038 depende de T037; T039 depende de T036; T040 depende de T039; T041 por último.

### Parallel Opportunities

- Phase 1: T003 em paralelo com T001–T002.
- Phase 2: T006, T007, T008, T011, T014, T016 ao mesmo tempo (arquivos diferentes).
- US1: os recursos (T026, T027) enquanto o código de estado e desenho é feito.
- Depois da US1: US2 e US3 em paralelo, exceto `src/UI/HudState.cpp` (T029 e T038), que devem ser feitas uma de cada vez.

---

## Parallel Example: User Story 1

```text
Task: "T026 Copiar FuturaStd-Book.otf para mod resources/SKSE/Plugins/IntegratedBow/resources/fonts/"
Task: "T027 Criar mod resources/SKSE/Plugins/IntegratedBow/styles.ini com o arquivo padrão do contrato"
Task: "T018 Estado e visibilidade em src/UI/HudState.cpp"
```

## Parallel Example: User Story 3

```text
Task: "T035 Portar WheelerIconName para include/UI/WheelerIconName.h e src/UI/WheelerIconName.cpp"
Task: "T036 Portar IconDecodeWorker para include/UI/IconDecodeWorker.h e src/UI/IconDecodeWorker.cpp"
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Phase 1 (Setup) e Phase 2 (Foundational), até passar o portão T017 no jogo.
2. Phase 3 (US1): HUD com ícones padrão, contagem viva, visibilidade, fade.
3. **Parar e validar** (T028). A HUD já é útil com o `styles.ini` editado à mão.

### Incremental Delivery

1. Setup + Foundational → render próprio validado junto com o Magics.
2. US1 → MVP.
3. US2 → aba HUD com prévia; valida a personalização.
4. US3 → ícones por item e Wheeler.
5. Polish → posição padrão final, desempenho, README, licença da fonte.

---

## Notes

- Commits por tarefa ou por grupo lógico, na branch `005-bow-hud`.
- As tarefas **(usuário)** pedem o jogo: deixe a build `debug` por último antes delas.
- Nenhuma tarefa muda o comportamento do modo arco, do auto ataque ou da escolha de arco e flecha (FR-025): as únicas
  mudanças fora de `src/UI/` são chamadas novas em `src/Hooks.cpp` e `src/plugin.cpp` e o trampolim, que passa a ser
  reservado no carregamento do plugin (128 B) em vez de no `kDataLoaded` (64 B).

## Notas de implementação

Diferenças entre o código e o texto das tarefas acima. Os documentos de design ([data-model.md](data-model.md),
[contracts/hud-style-ini.md](contracts/hud-style-ini.md), [research.md](research.md), [plan.md](plan.md)) já foram
atualizados.

- **Formato das cores**: `0xAABBGGRR` (o `ImU32` do ImGui escrito em hex, como o Magics grava), não `0xAARRGGBB`. Não
  há conversão: o valor do ini vai direto para o ImGui.
- **Padrões de layout** ajustados depois de um mock em 1080p, para o elemento das flechas não cobrir o ícone do arco:
  `ArrowOffsetY -1.10`, `[Bow] IconSize 1.0`, `[Arrows] IconSize 0.75`, `[Arrows] IconOffsetY 0.35`,
  `[Number] OffsetY -0.38`.
- **Aba HUD** em `src/UI/HudTab.cpp` (`Hud::Tab::Draw`); `DrawHudTab` em `src/UI/UI_IntegratedBow.cpp` só chama essa
  função. "Apply changes" também chama `Hud::Style::Save()`.
- **Sem `fontDirty`**: `Font::RebuildIfNeeded` compara o caminho e o tamanho pedidos com os do atlas construído e
  reconstrói depois de 300 ms parados.
- **Desenho** na background draw list do contexto próprio da HUD, sem janela ImGui.
- **T017** (portão no jogo): não foi escrito código de teste temporário; a HUD completa já desenha. Validar no jogo com
  o Integrated Magics instalado.
- **T046**: nenhum `.cpp` inclui o ImGui e o `SKSEMenuFramework.h` juntos; o Present só lê `HudSnapshot`, o estilo e o
  cache de ícones (nenhum `RE::TESForm`, inventário ou ator). `IndexWheelerIcons` lê formas, mas roda no `kDataLoaded`.
- **Pedido depois da implementação**: opção `[General] ShowWithoutItems` (padrão `false`) para mostrar a HUD sem arco
  escolhido ou sem flecha (elementos vazios, número 0). Na aba HUD, os sliders viraram campos numéricos (`InputFloat` /
  `InputInt` com botões - / +), limitados às mesmas faixas.
