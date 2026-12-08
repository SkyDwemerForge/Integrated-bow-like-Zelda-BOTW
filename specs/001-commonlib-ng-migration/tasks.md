---

description: "Task list for the migration from CommonLibSSE (po3) to CommonLibSSE NG"
---

# Tasks: Migração da CommonLibSSE (po3) para a CommonLibSSE NG

**Input**: Design documents from `/specs/001-commonlib-ng-migration/`

**Prerequisites**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md),
[data-model.md](./data-model.md), [contracts/](./contracts/), [quickstart.md](./quickstart.md)

**Tests**: a spec não pede testes automatizados e o projeto não tem suíte de testes (research R9). As tarefas de
validação abaixo são **roteiros manuais** do [quickstart.md](./quickstart.md), não testes de código.

**Organization**: as tarefas estão agrupadas por user story, para que cada história possa ser implementada e validada
de forma independente.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: pode rodar em paralelo (arquivos diferentes, sem dependências pendentes)
- **[Story]**: história atendida (US1, US2, US3)
- Todos os caminhos são relativos à raiz do repositório `d:\repositorios\Integrated-bow-like-Zelda-BOTW`

## Path Conventions

Projeto único (plugin SKSE), reestruturado pelo autor em 2026-12-07 (FR-012, research R10):

- `include/`: headers próprios, por módulo (`State/`, `input/`, `config/`, `UI/`, `patchs/`, `persistence/`, `DIII/`),
  mais `PCH.h` e `Hooks.h`. São incluídos pela raiz: `#include "State/ChosenBow.h"`;
- `src/`: `.cpp` próprios, espelhando `include/`;
- `extern/`: terceiros (submódulo CommonLib, `Detours/` + `HookUtil.hpp`, `DIII/`, `SKSEMenuFramework/`);
- `cmake/`: `CollectFiles.cmake` (GLOB), `headerlist.cmake`, `sourcelist.cmake`, `detours.cmake`.

**Ambiente de build**: Developer Shell x64 do Visual Studio 18, com CMake e Ninja embutidos. O `Enter-VsDevShell`
sobrescreve `VCPKG_ROOT`, então é preciso restaurar `VCPKG_ROOT=D:\vcpkg` depois de entrar.

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: trocar o submódulo da CommonLib e atualizar as dependências do vcpkg

- [X] T001 Corrigir os `#include` do próprio header nos 17 `.cpp` que quebraram com a mudança dos headers para `include/`: `src/State/{ChosenBow,LoadoutRestore,SessionState}.cpp`, `src/UI/{Strings,UI_IntegratedBow}.cpp`, `src/config/Config.cpp`, `src/input/{EventFilter,HotkeyDetector,InputGate,InputHandler,InputState,ModeController,ReplayState,SyntheticInput}.cpp`, `src/patchs/{HiddenItemsPatch,SkipEquipController}.cpp` e `src/persistence/SaveBowDB.cpp`. Por exemplo, `"ChosenBow.h"` virou `"State/ChosenBow.h"`, na mesma convenção (`Input/`, `Config/`, `Patchs/`, `Persistence/`) já usada no resto do código. Feito em 2026-12-07 (research R10, P1).
- [X] T002 Remover o submódulo po3 `extern/CommonLibSSE`: rodar `git submodule deinit -f extern/CommonLibSSE`, depois `git rm -f extern/CommonLibSSE` e apagar a pasta `.git/modules/extern/CommonLibSSE`. Conferir que a entrada `[submodule "extern/CommonLibSSE"]` sumiu de `.gitmodules`.
- [X] T003 Adicionar o submódulo NG **no caminho que o `CMakeLists.txt` já espera**, com `git submodule add -b ng https://github.com/alandtse/CommonLibSSE-NG.git extern/CommonLibVR-ng`. Fazer checkout da tag `v19.0.0` (ou posterior) dentro de `extern/CommonLibVR-ng` e rodar `git submodule update --init --recursive`. Conferir que `.gitmodules` tem só a entrada `extern/CommonLibVR-ng` com `branch = ng` (research R1, R10 P3). Depende de T002.
- [X] T004 [P] Em `vcpkg-configuration.json`, trocar `default-registry.baseline` de `cc288af760054fa489574bd8e22d05aa8fa01e5c` (dez/2022) por `17662e6784…`. O hash completo sai de `git -C $env:VCPKG_ROOT rev-parse 17662e6784`. Esse baseline atende aos mínimos da NG 19: `directxtk ≥ 2025-10-27`, `directxmath ≥ 2025-04-03`, `xbyak ≥ 7.28`, `spdlog ≥ 1.16`, `rapidcsv ≥ 8.90` (research R3).
- [X] T005 [P] Em `vcpkg.json`:
  - adicionar `"xbyak"` e `"directxmath"` a `dependencies`;
  - remover `"rsm-binary-io"`, que era exclusivo da po3;
  - remover `imgui` (com suas features), que não é mais linkado no `CMakeLists.txt` nem incluído por nenhum arquivo;
  - alinhar `builtin-baseline` ao mesmo hash de T004.

  Manter `simpleini`, `nlohmann-json`, `fmt`, `spdlog`, `directxtk`, `rapidcsv` e `jsoncpp` (research R3).

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: fazer o projeto configurar e compilar sobre a NG. Sem isso, nenhuma história pode ser validada.

**⚠️ CRITICAL**: nenhuma user story começa antes desta fase terminar

- [X] T006 Completar o `CMakeLists.txt` reestruturado. O autor já fez `add_subdirectory(extern/CommonLibVR-ng)`, o include do `CommonLibSSE.cmake`, `add_commonlibsse_plugin`, a coleta por GLOB, `ENABLE_SKYRIM_VR OFF`/`BUILD_TESTS OFF` e a remoção de `SKYRIM_SUPPORT_AE`, `imgui` e `xinput`, e **tudo isso deve ser mantido** (research R2, R10). Falta:
  - ✅ (2026-12-07) definir explicitamente `set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)` e `set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)` ao lado do `ENABLE_SKYRIM_VR OFF` existente;
  - ✅ (2026-12-07) trocar `add_commonlibsse_plugin(${PROJECT_NAME} SOURCES ${headers} ${sources})` por `add_commonlibsse_plugin(${PROJECT_NAME} NAME "INTEGRATEDBOW" AUTHOR "LoliManiaco" USE_ADDRESS_LIBRARY SOURCES ${headers} ${sources})`, porque sem `AUTHOR` o autor declarado ficaria vazio (data-model §1, R10 P5);
  - ✅ (2026-12-07) remover a linha `target_compile_definitions(${PROJECT_NAME} PRIVATE "$<$<CONFIG:Debug>:MAGIC_DEBUG_LOGGING>")` e o comentário "spec 010", que vieram de outro projeto e não são usados aqui (R10 P6). Opcional: se quiser log de debug só na config Debug, trocar o `#define DEBUG` fixo de `include/PCH.h` por `"$<$<CONFIG:Debug>:DEBUG>"`, mas isso muda o comportamento da Release e precisa ser decidido pelo autor;
  - ✅ (2026-12-07) corrigir os textos dos `set(... CACHE BOOL "...")` que citam "CommonLibVR" (só a descrição).
- [X] T007 Num Developer Shell x64 do VS 18 com `VCPKG_ROOT=D:\vcpkg`, rodar `cmake --preset release` e depois `cmake --preset debug` até os dois configures passarem sem erros. Requer rede, por causa do FetchContent de `commonlib-shared` e `hde64`. Antes de rodar, apagar `build/release` e `build/debug`, que ficaram com cache e `vcpkg_installed` do baseline antigo. Corrigir problemas de vcpkg/CMake em `CMakeLists.txt`, `vcpkg.json` e `vcpkg-configuration.json`. Depende de T003–T006.
- [X] T008 [P] Adotar `extern/Detours/HookUtil.hpp` (que já tem os tipos da NG: `REL::RelocationID`/`REL::VariantID` + `REL::VariantOffset`) e **apagar `src/HookUtil.hpp`**, a cópia antiga da po3. Hoje ela sombreia a versão de `extern/` no `#include "HookUtil.hpp"` de `src/Hooks.cpp` e inclui `"Detours/detours.hpp"`, que não resolve mais (research R4, R10 P2). Em `extern/Detours/HookUtil.hpp`, trocar "Integrated Magic" por "Integrated Bow" na mensagem de `EnsureHookSpace` e ajustar o comentário que cita `SKSEPluginLoad`/`include/Hooks.h`. Confirmar que `Hooks::Install_Hooks` (em `src/Hooks.cpp`) chama `SKSE::AllocTrampoline(64)` **antes** de instalar os hooks, porque o `EnsureHookSpace` exige trampolim já reservado.
- [X] T009 [P] Em `src/plugin.cpp`:
  - remover o bloco inteiro `#ifdef SKYRIM_SUPPORT_AE ... SKSEPluginVersion = ... #else ... SKSEPlugin_Query ... #endif` (linhas ~245–268). A declaração agora vem do `add_commonlibsse_plugin` (contrato [skse-plugin-exports.md](./contracts/skse-plugin-exports.md)), e não pode sobrar nenhum `SKSEPlugin_Query`/`SKSEPlugin_Version` escrito à mão;
  - trocar `SKSEPluginLoad(const SKSE::LoadInterface* skse)` por `SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* skse)`.
- [X] T010 Em `src/Hooks.cpp:164`, trocar `Hook::stl::write_call<PollInputDevicesHook>(RELOCATION_ID(67315, 68617), 0x7B)` por `Hook::stl::write_call<PollInputDevicesHook>(RELOCATION_ID(67315, 68617), REL::VariantOffset(0x7B, 0x7B, 0x81))`. Os valores vêm do código NG anterior ao commit `efe7c07`. Conferir que `EquipObjectHook` (`RELOCATION_ID(37938, 38894)`), `UnequipObjectHook` (`RELOCATION_ID(37945, 38901)`) e `PlayerAnimGraphProcessEventHook` (`RE::VTABLE_PlayerCharacter[2]`) compilam sem mudança. Depende de T008.
- [X] T011 Compilar com `cmake --build build/release` e depois `cmake --build build/debug`, e corrigir os erros de compilação que restarem por diferenças de API entre po3 e NG 19 em `src/**`, como assinaturas `RE::` regeneradas e includes. Regras:
  - **não** introduzir `#ifdef`/`#if` de edição (`SKYRIM_SUPPORT_AE`, `ENABLE_SKYRIM_*`);
  - para diferenças entre edições, usar `REL::RelocationID`/`REL::VariantID`/`REL::VariantOffset`/`REL::Relocate` ou os acessores de runtime da NG (`AsActorState()`, `GetActorRuntimeData()` etc.);
  - registrar cada correção não prevista no research R4 como nota no final deste arquivo.

  Depende de T007–T010.

**Checkpoint**: `cmake --build build/release` e depois `cmake --build build/debug` geram `INTEGRATEDBOW.dll` sem erros
(SC-007).

---

## Phase 3: User Story 1 - Jogador AE continua com o mod funcionando igual (Priority: P1) 🎯 MVP

**Goal**: no AE, qualquer versão 1.6.x (antes e depois da 1.6.629), todas as funcionalidades se comportam como na
versão po3, e os saves antigos mantêm as escolhas (FR-004, FR-005, FR-006).

**Independent Test**: [quickstart.md](./quickstart.md), cenários 3 e 4, com a DLL release num AE atualizado e um save
criado pela versão po3.

### Implementation for User Story 1

- [X] T012 [P] [US1] Em `src/input/InputGate.cpp:15` (`IsPlayerStateBlockingInput`), trocar `auto const* st = static_cast<RE::ActorState const*>(player);` por `auto const* st = player->AsActorState();`. Se `st` vier nulo, retornar `false`. O resto da lógica (KnockState, SitSleepState, BleedingOut, Unconscious, `actorState2.talkingToPlayer`) fica igual. Motivo: a base `ActorState` fica em `0xB8` antes do AE 1.6.629 e em `0xC0` depois (research R4).
- [X] T013 [P] [US1] Em `src/input/ModeController.cpp:618` (`BowModeController::IsWeaponDrawn`), trocar `return actor && actor->IsWeaponDrawn();` por `if (!actor) return false; auto const* st = actor->AsActorState(); return st && st->IsWeaponDrawn();`. Revisar com `grep` todo `src/**` atrás de outras chamadas a métodos de `ActorState` (`IsWeaponDrawn`, `GetKnockState`, `GetSitSleepState`, `IsBleedingOut`, `IsUnconscious`, `GetAttackState`, `GetWeaponState`, `IsSneaking`) feitas direto num `Actor*`/`PlayerCharacter*`, e passar todas por `AsActorState()`.
- [X] T014 [P] [US1] Em `src/input/SyntheticInput.cpp`, nas funções `MakeAttackButtonEvent` (~linha 30) e `MakeGenericButtonEvent` (~linha 48), trocar o bloco `RE::malloc(sizeof(RE::ButtonEvent))` + `std::memset` + escrita manual da vtable `RE::VTABLE_ButtonEvent[0]` + `ev->next = nullptr` + `ev->Init(...)` por:
  - `return RE::ButtonEvent::Create(RE::INPUT_DEVICE::kMouse, GetAttackUserEvent(), kAttackMouseIdCode, value, heldSecs);` em `MakeAttackButtonEvent`;
  - `return RE::ButtonEvent::Create(dev, userEvent, idCode, value, heldSecs);` em `MakeGenericButtonEvent`.

  Atenção à ordem dos argumentos: `Create(device, userEvent, idCode, value, heldSecs)`. Motivo: na NG, `sizeof(ButtonEvent)` é o tamanho de compilação, e `Create` aloca o tamanho real de runtime (research R4). Os eventos são enfileirados por `EnqueueSyntheticAttack` e encadeados na lista de input por `FlushSyntheticInput`, ambos em `src/input/SyntheticInput.cpp`. Nenhum ponto do código os libera, e isso não muda com o `Create` (observação: possível vazamento já existente, fora do escopo).
- [X] T015 [US1] Em `src/plugin.cpp`, logo depois de `InitializeLogger();` dentro de `SKSE_PLUGIN_LOAD`, gravar a edição detectada (FR-007, research R6). A linha é `spdlog::info("[INTEGRATEDBOW] Runtime {} ({})", REL::Module::get().version().string(), REL::Module::IsAE() ? "AE" : "SE");`. Depende de T009.
- [X] T016 [US1] Compilar a release (`cmake --preset release` + `cmake --build build/release`) e confirmar os exports com `dumpbin /exports build/release/INTEGRATEDBOW.dll`. Devem aparecer exatamente `SKSEPlugin_Load`, `SKSEPlugin_Query` e `SKSEPlugin_Version` ([quickstart cenário 2](./quickstart.md), contrato [skse-plugin-exports.md](./contracts/skse-plugin-exports.md)). Depende de T011–T015.
- [ ] T017 [US1] Validação manual no AE, seguindo o [quickstart, cenário 3](./quickstart.md), passos 3.1–3.10:
  - antes, guardar uma cópia do `SaveBows.json`;
  - confirmar que o arquivo continua no formato `{ bow: uint32, bowUniqueID: uint16, arrow: uint32 }` por save, sem conversão (data-model §3);
  - registrar o resultado de cada passo numa seção "Validação" no final deste arquivo.

  Depende de T016.
- [ ] T018 [US1] Validação manual do DIII, seguindo o [quickstart, cenário 4](./quickstart.md):
  - o log deve mostrar `[DIII] RegisterCondition bow=true arrow=true` e os ícones devem aparecer;
  - se o DIII travar ou não reconhecer as condições, suspeitar de ABI do jsoncpp (risco do plan) e fixar `jsoncpp` com `overrides` em `vcpkg.json` na versão usada pelo DIII;
  - testar também sem o DIII instalado: nenhum erro.

  Depende de T016.

**Checkpoint**: o AE funciona igual à versão po3 → MVP entregável para a base atual de jogadores.

---

## Phase 4: User Story 2 - Jogador SE usa o mesmo arquivo do mod (Priority: P2)

**Goal**: a **mesma** DLL do US1 funciona por completo no SE 1.5.97, e o VR é recusado de forma limpa (FR-002, FR-003,
FR-008).

**Independent Test**: [quickstart.md](./quickstart.md), cenário 5 (e o 6, se houver VR disponível), copiando a DLL
release sem recompilar.

### Implementation for User Story 2

- [X] T019 [US2] Em `src/plugin.cpp`, no **início** de `SKSE_PLUGIN_LOAD`, antes de `SKSE::Init(skse)`, adicionar a guarda de VR (FR-003, research R5, contrato [skse-plugin-exports.md](./contracts/skse-plugin-exports.md)):

  ```cpp
  if (const auto ver = skse->RuntimeVersion(); ver < REL::Version{1, 5, 0, 0}) {
      InitializeLogger();
      spdlog::critical("[INTEGRATEDBOW] Skyrim VR (runtime {}) is not supported; plugin will not load", ver.string());
      return false;
  }
  ```

  Não chamar `SKSE::Init` nem instalar hooks nesse caminho. Confirmar que `InitializeLogger()` (que usa `SKSE::log::log_directory()`) não depende de `SKSE::Init`. Depende de T015.
- [X] T020 [P] [US2] Auditar `src/**` atrás de `REL::Relocation`, `RELOCATION_ID` ou `REL::ID` em **escopo de namespace ou como `static` global**, ou seja, qualquer coisa resolvida na carga da DLL antes do `SKSEPlugin_Load`. Converter cada ocorrência para resolução tardia (variável local ou `static` local de função) e registrar o resultado no final deste arquivo. O research R4 só encontrou relocations locais; esta tarefa confirma isso (risco do plan: travar no VR antes da guarda).
- [X] T021 [P] [US2] Revisar `src/patchs/HiddenItemsPatch.cpp`, `src/patchs/SkipEquipController.cpp`, `src/State/ChosenBow.cpp` e `src/State/LoadoutRestore.cpp` atrás de acessos diretos a membros de `RE::Actor`/`RE::PlayerCharacter`/`RE::TESObjectREFR` cujo layout muda entre SE e AE. Exemplos: `currentProcess`, `race`, `selectedSpells`, `selectedPower`, `equippedShout`, `boolBits`, `playerFlags`. Na NG, esses campos só devem ser acessados via `GetActorRuntimeData()`/`GetPlayerRuntimeData()`. Corrigir o que encontrar sem usar `#ifdef` (FR-008).
- [ ] T022 [US2] Recompilar a release e fazer a validação manual no SE 1.5.97 com a **mesma** DLL, sem recompilar entre a cópia para o AE e para o SE, seguindo o [quickstart, cenário 5](./quickstart.md):
  - o log `IntegratedBoW.log` mostra `Runtime 1.5.97 (SE)`;
  - os passos 3.2–3.10 se comportam igual ao AE;
  - o `skse64.log` lista o plugin como carregado.

  Registrar o resultado na seção "Validação". Depende de T019–T021 e de T016.
- [ ] T023 [US2] (Opcional, só se houver Skyrim VR disponível) Validação manual do [quickstart, cenário 6](./quickstart.md): o jogo inicia sem travar, `My Games/Skyrim VR/SKSE/IntegratedBoW.log` contém a linha de recusa e o `skse64_vr.log` mostra falha de carregamento. Depende de T019, T020.

**Checkpoint**: um único arquivo atende SE e AE; o VR é recusado sem crash.

---

## Phase 5: User Story 3 - Desenvolvedor compila uma única vez (Priority: P3)

**Goal**: o fluxo de desenvolvimento (VS Code, presets, README) reflete a NG, e um clone limpo compila sem passos extras
(FR-010, FR-011, SC-004, SC-006).

**Independent Test**: [quickstart.md](./quickstart.md), cenários 1 e 2, num clone limpo.

### Implementation for User Story 3

- [X] T024 [P] [US3] Em `.vscode/tasks.json`, na task `Bootstrap: submodules`, trocar o comando por `if (!(Test-Path extern/CommonLibSSE-NG)) { git submodule add -b ng https://github.com/alandtse/CommonLibSSE-NG.git extern/CommonLibSSE-NG }; git submodule update --init --recursive`.
- [X] T025 [P] [US3] Em `.vscode/c_cpp_properties.json`, deixar os `includePath` como: `${workspaceFolder}/include`, `${workspaceFolder}/extern/CommonLibVR-ng/include`, `${workspaceFolder}/extern/Detours`, `${workspaceFolder}/extern/DIII`, `${workspaceFolder}/extern/SKSEMenuFramework` e os dois caminhos de `build/release/vcpkg_installed/...` que já existem. Remover `${workspaceFolder}/src` e `${workspaceFolder}/extern/CommonLibSSE/include`. Trocar `cppStandard` de `c++17` para `c++23`. Manter `compileCommands` apontando para `build/release/compile_commands.json` (research R8, R10 P7).
- [X] T026 [P] [US3] Atualizar `README.md` (FR-011):
  - trocar a menção a "CommonLibSSE NG (CharmedBaryon)" pelo fork `alandtse/CommonLibSSE-NG` (branch `ng`);
  - adicionar uma seção "Supported runtimes": Skyrim SE 1.5.97 e AE 1.6.x num único DLL; Skyrim VR **não** suportado;
  - listar o pré-requisito Address Library for SKSE Plugins;
  - avisar que o primeiro `cmake --preset` precisa de rede (FetchContent de `commonlib-shared`/`hde64`);
  - incluir o passo `git submodule update --init --recursive`;
  - descrever a organização `include/` (headers próprios, incluídos pela raiz), `src/` (`.cpp`) e `extern/` (terceiros), e que arquivos novos são pegos automaticamente pelo GLOB depois de reconfigurar (FR-011, FR-012);
  - documentar o build pelo Developer Shell do VS 18 e o cuidado com o `VCPKG_ROOT`.
- [X] T027 [US3] Rodar a checagem de código por edição do [quickstart, cenário 2](./quickstart.md): `git grep -nE "SKYRIM_SUPPORT_AE|ENABLE_SKYRIM_|EXCLUSIVE_SKYRIM|RUNTIME_SSE_LATEST|SKSEPlugin_Query" -- src include`. O resultado deve ser vazio (SC-006); o `CMakeLists.txt` fica de fora porque nele os `ENABLE_SKYRIM_*` são esperados. Se aparecer algo, corrigir no arquivo indicado sem reintroduzir lógica por edição em tempo de compilação. Depende de T009, T011.
- [X] T028 [US3] Verificar o layout exigido por FR-012/SC-007:
  - `find src -name '*.h' -o -name '*.hpp'` deve vir vazio (só sobra algo se `src/HookUtil.hpp` não foi apagado no T008);
  - `find include -name '*.cpp'` deve vir vazio;
  - nenhum arquivo de terceiros em `include/` ou `src/`, nem arquivo próprio em `extern/`;
  - `git grep -nE '#include "[A-Za-z_]+\.h"' -- src include` deve listar só includes da raiz ou de terceiros: `"PCH.h"`, `"Hooks.h"`, `"DIII_API.h"`, `"SKSEMenuFramework.h"`, `"HookUtil.hpp"`, `"detours.hpp"`, mais `"HotkeyDetector.h"` em `include/input/HotkeyRuntime.h`, que é o mesmo diretório. Qualquer outro header próprio deve usar o caminho pela raiz (`"Módulo/Arquivo.h"`).

  Depende de T008.
- [ ] T029 [US3] Fazer o build limpo do [quickstart, cenário 1](./quickstart.md):
  - clonar o repositório numa pasta temporária fora do workspace;
  - rodar `git submodule update --init --recursive`, `cmake --preset release`, `cmake --build build/release`, `cmake --preset debug` e `cmake --build build/debug`, **nessa ordem** (release e depois debug).

  Os dois presets devem gerar um único `INTEGRATEDBOW.dll` cada. Com `SKYRIM_MODS_FOLDER` definido, a DLL deve ser copiada para `<mods>/INTEGRATEDBOW/SKSE/Plugins/`. Antes, fazer commit local das mudanças para que o clone as contenha. Depende de T024–T027.

**Checkpoint**: o repositório está pronto para outros desenvolvedores, com uma única build para todas as edições
suportadas.

---

## Phase 6: Polish & Cross-Cutting Concerns

**Purpose**: estabilidade, limpeza e fechamento

- [ ] T030 Fazer a sessão de estabilidade do [quickstart, cenário 7](./quickstart.md): 30 minutos no AE e 30 no SE, usando o modo arco com frequência. Zero CTDs atribuíveis ao `INTEGRATEDBOW` (SC-005). Registrar o resultado na seção "Validação".
- [X] T031 [P] Remover `build/` antigo gerado com a po3 (`build/debug`, `build/release`) para não mascarar erros de cache, e confirmar que `.gitignore` continua ignorando `build/` e `install/`.
- [X] T032 [P] Atualizar `specs/001-commonlib-ng-migration/checklists/requirements.md`, ou criar uma nota em `specs/001-commonlib-ng-migration/tasks.md`, com o mapeamento FR → tarefa → resultado da validação (FR-001…FR-011, SC-001…SC-006).
- [X] T033 Revisar o diff completo (`git diff main...HEAD -- src include CMakeLists.txt vcpkg.json vcpkg-configuration.json .gitmodules .vscode README.md`). Confirmar que nenhuma funcionalidade foi removida e que não sobrou código morto da po3, como includes, `REL::ID` sem uso e comentários sobre `SKYRIM_SUPPORT_AE`.

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: T002 → T003. T004 e T005 rodam em paralelo com T002/T003.
- **Foundational (Phase 2)**: depende da Phase 1. Ordem: T006 → T007; T008 e T009 em paralelo; T010 depois de T008; T011
  depois de tudo. **Bloqueia todas as histórias.**
- **US1 (Phase 3)**: depende da Phase 2.
- **US2 (Phase 4)**: depende da Phase 2. T019 usa o logger e a estrutura do `Load` deixados por T015, então na prática
  vem depois do US1. A validação T022 reaproveita a DLL de T016.
- **US3 (Phase 5)**: depende da Phase 2. T024–T026 podem começar logo depois de T006; T027/T029 exigem o código final.
- **Polish (Phase 6)**: depende das histórias desejadas.

### User Story Dependencies

- **US1 (P1)**: independente depois da Phase 2.
- **US2 (P2)**: depende de T015 (US1) no mesmo arquivo `src/plugin.cpp`. As demais tarefas (T020, T021) são
  independentes.
- **US3 (P3)**: independente para docs/ferramentas; a validação final (T029) depende do código de US1/US2 estar
  commitado.

### Within Each User Story

- Mudanças de código → build release → validação manual in-game.
- Tarefas no mesmo arquivo são sequenciais (`src/plugin.cpp`: T009 → T015 → T019).

### Parallel Opportunities

- Phase 1: T004 ∥ T005 (e ambos ∥ T002/T003).
- Phase 2: T008 ∥ T009.
- US1: T012 ∥ T013 ∥ T014 (arquivos diferentes).
- US2: T020 ∥ T021.
- US3: T024 ∥ T025 ∥ T026.
- Polish: T031 ∥ T032.

---

## Parallel Example: User Story 1

```text
# Correções dependentes de layout, em arquivos diferentes, todas juntas:
Task: "T012 AsActorState() em src/input/InputGate.cpp"
Task: "T013 AsActorState()->IsWeaponDrawn() em src/input/ModeController.cpp"
Task: "T014 RE::ButtonEvent::Create em src/input/SyntheticInput.cpp"
```

## Parallel Example: User Story 3

```text
Task: "T024 Bootstrap do submódulo NG em .vscode/tasks.json"
Task: "T025 includePath da NG em .vscode/c_cpp_properties.json"
Task: "T026 Fork, edições suportadas e pré-requisitos em README.md"
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Phase 1 (Setup) → Phase 2 (Foundational): o projeto compila sobre a NG.
2. Phase 3 (US1): correções de layout + log da edição + validação no AE.
3. **PARAR e VALIDAR**: o AE se comporta igual à versão po3 → é possível lançar para a base atual.

### Incremental Delivery

1. Setup + Foundational → build NG funcionando.
2. US1 → AE validado (MVP).
3. US2 → a mesma DLL validada no SE, VR recusado → lançar como "SE + AE".
4. US3 → README e ferramentas atualizados, clone limpo validado.
5. Polish → estabilidade e revisão final.

---

## Notes

- [P] = arquivos diferentes, sem dependências pendentes.
- Sem testes automatizados: as validações são manuais e devem ter o resultado registrado na seção "Validação" abaixo.
- Commit sugerido ao fim de cada fase, no padrão do projeto (`type(scope): :gitmoji: mensagem`).
- Não reintroduzir `#ifdef` de edição. Diferenças entre SE e AE são resolvidas em runtime pelas abstrações da NG.

## Validação

- 2026-12-07: `src/HookUtil.hpp` removido pelo autor. Rastros do outro projeto removidos (mensagem "Integrated Magic" e comentário em `extern/Detours/HookUtil.hpp`; `MAGIC_DEBUG_LOGGING` e o comentário "spec 010" no `CMakeLists.txt`). `NAME`/`AUTHOR "LoliManiaco"`/`USE_ADDRESS_LIBRARY` adicionados ao `add_commonlibsse_plugin`. `.vscode/c_cpp_properties.json` corrigido (include/ + extern/*, NG, c++23, caminho estável do directxtk). Pendente em T006: `ENABLE_SKYRIM_SE/AE` explícitos e as descrições do cache.

### /speckit-implement: 2026-12-07

**Build (T007, T011, SC-007)**: Developer Shell x64 do VS 18 (MSVC 19.52), vcpkg baseline `17662e67` (fmt 12.1.0,
directxtk 2026-03-31, directxmath 2026-03-12, xbyak 7.28, jsoncpp 1.9.6), CommonLibSSE NG v19.0.0 (`645723cf`).
`cmake --preset release` + build → **OK, 0 erros, 0 warnings no código do plugin**. `cmake --preset debug` + build → **OK,
0 erros, 0 warnings**.

**Correções não previstas no research R4 (T011)**:

1. `vcpkg.json`: o `spdlog` precisa da feature `wchar`. A `commonlib-shared` (REX `LOG.cpp`) registra logs com
   `std::wstring_view` e dava `error C2665: 'spdlog::logger::log'` sem ela.
2. `src/UI/UI_IntegratedBow.cpp:36`: o `SKSEMenuFramework.h` atualizado mudou `GetContentRegionAvail(ImVec2*)` para
   `ImVec2 GetContentRegionAvail()`. Erro de assinatura, não da NG.
3. `include/input/HotkeyRuntime.h`: `"HotkeyDetector.h"` → `"Input/HotkeyDetector.h"` (FR-012).

**Exports (T016)**: `dumpbin /exports` → exatamente `SKSEPlugin_Load`, `SKSEPlugin_Query` e `SKSEPlugin_Version`. A
declaração na DLL tem nome `INTEGRATEDBOW`, versão `0x01050000` (1.5.0.0) e autor `LoliManiaco`.

**Auditorias**:

- T020: nenhuma relocation nem `BSFixedString` em escopo de namespace (todos locais de função ou dentro de `Install()`).
- T021: os campos acessados diretamente (`InventoryEntryData::extraLists/object`, `InventoryChanges::entryList`,
  `ExtraUniqueID::uniqueID`, `ExtraTextDisplayData::displayName`, `BSExtraData::next`) têm layout fixo na NG. Nenhuma
  mudança necessária.
- T027: `grep` de código por edição em `src/` e `include/` → vazio.
- T028: nenhum header em `src/`, nenhum `.cpp` em `include/`. Includes soltos só de `PCH.h`, `Hooks.h` e terceiros
  (`DIII_API.h`, `SKSEMenuFramework.h`, `HookUtil.hpp`).

**Rastreabilidade (T032)**:

| Req. | Tarefas | Resultado |
| --- | --- | --- |
| FR-001 | T002, T003, T006 | ✅ po3 removida, NG v19.0.0 em `extern/CommonLibVR-ng` |
| FR-002 | T006, T011, T022 | ✅ DLL única compilada; ⏳ validação no SE (T022) |
| FR-003 | T019, T020, T023 | ✅ guarda no `Load` antes do `Init`; ⏳ teste no VR (T023, opcional) |
| FR-004 | T012–T014, T017, T022 | ✅ código; ⏳ validação in-game |
| FR-005 | T017 | ⏳ in-game (formato do `SaveBows.json` não foi tocado) |
| FR-006 | T018 | ⏳ in-game com o DIII |
| FR-007 | T006, T015, T016 | ✅ declaração conferida na DLL + log da edição |
| FR-008 | T008, T010, T012–T014, T021 | ✅ |
| FR-009 | T009, T027 | ✅ |
| FR-010 | T006, T007, T029 | ✅ presets e cópia para o MO2; ⏳ clone limpo (T029, depende de commit) |
| FR-011 | T026 | ✅ README |
| FR-012 / SC-007 | T001, T028, T011 | ✅ |
| SC-001, SC-003, SC-005 | T017, T018, T022, T030 | ⏳ in-game |
| SC-002 | T011 | ✅ 1 DLL (antes 1 por edição) |
| SC-004 | T029 | ⏳ |
| SC-006 | T027 | ✅ |

**Pendente (exige o jogo ou ação do autor)**: T017, T018, T022, T023 (opcional), T029 (precisa de commit antes do clone)
e T030.

<!-- Preenchido durante /speckit-implement: resultado de T016–T018, T022, T023, T027–T030 e notas de T011/T020. -->
