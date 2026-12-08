# Research: Migração da CommonLibSSE (po3) para a CommonLibSSE NG

**Feature**: [spec.md](./spec.md) | **Plan**: [plan.md](./plan.md) | **Date**: 2026-12-07

Fontes consultadas:

- Código atual do plugin, com o submódulo po3 em `extern/CommonLibSSE` (commit `f430a01a`, 19/03/2026).
- Diff do commit `efe7c07`, que migrou o projeto de NG para po3. Ele mostra o que a NG exigia e foi desfeito.
- Clone raso da NG atual (`alandtse/CommonLibSSE-NG`, branch `ng`, release **19.0.0** de 05/12/2026), usado só para
  leitura.
- `D:\vcpkg` (HEAD `17662e6784`, 01/05/2026), para conferir as versões disponíveis das dependências.

---

## R1. Qual fork da NG usar

- **Decision**: `alandtse/CommonLibSSE-NG` (o antigo `alandtse/CommonLibVR` foi renomeado), branch `ng`, como submódulo
  git em `extern/CommonLibVR-ng`, caminho que o `CMakeLists.txt` reestruturado pelo autor já usa (R10). O commit
  fixado deve ser o da tag `v19.0.0` ou um posterior.
- **Rationale**: é o fork mantido ativamente (release 19.0.0 de 05/12/2026) e o mesmo que o projeto já usou antes do
  `efe7c07`. Ele suporta SE, AE (antes e depois do 1.6.629) e VR num único binário. O fork original
  (`CharmedBaryon/CommonLibSSE-NG`) está parado, e o próprio README do alandtse diz que as versões antigas "não são
  mantidas".
- **Alternatives considered**:
  - CharmedBaryon/CommonLibSSE-NG: rejeitado por estar desatualizado em relação às versões recentes do AE.
  - Pacote vcpkg / prebuilt da NG (`cmake/Prebuilt.cmake`): rejeitado por ora. O projeto já usa submódulo para a
    CommonLib e o fluxo do `.vscode/tasks.json` depende disso. Fica como melhoria futura.

## R2. Integração no CMake

- **Decision**: manter o `add_subdirectory` do submódulo e trocar o `add_library(... SHARED ...)` manual por
  `add_commonlibsse_plugin(${PROJECT_NAME} NAME INTEGRATEDBOW AUTHOR "LoliManiaco" USE_ADDRESS_LIBRARY SOURCES ...)`.
  Antes do `add_subdirectory`, definir:
  - `ENABLE_SKYRIM_SE=ON`, `ENABLE_SKYRIM_AE=ON`, `ENABLE_SKYRIM_VR=OFF`;
  - `BUILD_TESTS=OFF`, para não exigir Catch2.

  Remover `add_compile_definitions(SKYRIM_SUPPORT_AE)` e o link manual com `CommonLibSSE::CommonLibSSE`, que o helper
  já faz.
- **Rationale**: `add_commonlibsse_plugin` gera `SKSEPlugin_Version` (lido pelo SKSE do AE) **e** `SKSEPlugin_Query`
  (exigido pelo SKSE 2.0.x do SE). Isso atende a FR-007 e FR-009 sem código condicional. Com `USE_ADDRESS_LIBRARY` e
  sem `STRUCT_DEPENDENT`, a declaração fica `VersionIndependence::AddressLibrary` +
  `StructCompatibility::Independent`. O "independent" está correto porque a NG resolve os dois layouts do AE em runtime.
  A versão vem de `project(INTEGRATEDBOW VERSION 1.5)` → `1.5.0.0`, igual à declaração atual. Era assim que o projeto
  estava antes do `efe7c07`.
- **Alternatives considered**: manter `add_library` e escrever `SKSEPluginInfo(...)` à mão no `plugin.cpp`. Funciona,
  mas duplica o que o helper já faz e abre espaço para erro (por exemplo, esquecer a `Query` do SE).
- **Nota**: a NG baixa a `commonlib-shared` (REX) via `FetchContent` quando ela não vem do vcpkg. Com
  `SKSE_SUPPORT_PATCH_SAFETY=ON` (o padrão), também baixa o `hde64` do MinHook. Por isso o **primeiro configure precisa
  de rede**, o que deve constar no README.

## R3. Dependências do vcpkg e baseline

- **Decision**:
  - Atualizar o `default-registry.baseline` em `vcpkg-configuration.json` para um commit recente do vcpkg. A referência
    é o `17662e6784` (01/05/2026) do `D:\vcpkg` local, que já atende todos os mínimos. Alinhar o `builtin-baseline` do
    `vcpkg.json` ao mesmo commit.
  - Em `vcpkg.json`, adicionar `xbyak` e `directxmath` e remover `rsm-binary-io`, que era dependência exclusiva da po3.
- **Rationale**: o baseline atual (`cc288af760`) é de **19/12/2022** e instala `directxtk 2022-10-17` e `xbyak 6.60`. A
  NG 19 exige `directxtk ≥ 2025-10-27`, `directxmath ≥ 2025-04-03`, `xbyak ≥ 7.28`, `spdlog ≥ 1.16` e
  `rapidcsv ≥ 8.90`. No baseline local estão `directxtk 2026-03-31`, `directxmath 2026-03-12`, `xbyak 7.28`,
  `spdlog 1.17.0`, `rapidcsv 8.92` e `fmt 12.1.0`. Os mínimos declarados no `vcpkg.json` da NG não valem quando ela é
  consumida por `add_subdirectory`: só o manifesto do projeto conta, então o baseline precisa ser atualizado nele.
- **Evidência adicional (2026-12-07)**: o baseline atual **não compila no MSVC do VS 18**, nem com a po3. Ao rodar
  `cmake --preset release`, o vcpkg falha ao construir `fmt:x64-windows-static-md@9.1.0` com
  `error C2653: 'stdext': não é um nome de classe ou de namespace` (`fmt/format.h:490`, uso de
  `stdext::checked_array_iterator`, removido do MSVC novo). Por isso a atualização do baseline é pré-requisito do build
  e não só da NG.
- **Risco**: subir o baseline também atualiza `spdlog`, `fmt`, `nlohmann-json`, `jsoncpp`, `simpleini` e `imgui`. O
  plugin usa `fmt::format` (HookUtil, Hooks), e a NG aceita spdlog com fmt externo, então isso continua valendo. A UI usa
  o wrapper `ImGui::` do SKSE Menu Framework, não a imgui diretamente, então o risco é baixo. Mesmo assim, a primeira
  compilação deve revisar os avisos.
- **Alternatives considered**: usar overrides só das quatro portas exigidas. Rejeitado: mistura versões de 2022 com as
  de 2026 e é mais difícil de manter.

## R4. APIs que mudam entre po3 e NG (inventário)

Inventário feito por grep no código e confirmado pelo diff do `efe7c07` e pelos headers da NG 19:

| Local | Hoje (po3, AE-only) | NG (SE+AE em runtime) | Motivo |
| --- | --- | --- | --- |
| `HookUtil.hpp`: `write_call` / `write_jmp` / `write_detour*` / `write_vfunc` | [src/HookUtil.hpp](../../src/HookUtil.hpp): `REL::ID` + `std::ptrdiff_t` | **Já existe** em [extern/Detours/HookUtil.hpp](../../extern/Detours/HookUtil.hpp): `REL::RelocationID` / `REL::VariantID` + `REL::VariantOffset`, com `EnsureHookSpace` | Na NG, `RELOCATION_ID(se, ae)` gera um `REL::RelocationID`, não um `REL::ID`. A cópia antiga em `src/` precisa ser apagada: o `#include "HookUtil.hpp"` de `src/Hooks.cpp` procura primeiro na pasta do `.cpp` e pega a versão po3, cujo `#include "Detours/detours.hpp"` não resolve mais. Ainda é preciso trocar o texto "Integrated Magic" das mensagens por "Integrated Bow". |
| [src/Hooks.cpp:164](../../src/Hooks.cpp#L164) PollInputDevices | `RELOCATION_ID(67315, 68617)`, offset fixo `0x7B` | mesmos IDs + `REL::VariantOffset(0x7B, 0x7B, 0x81)` | O offset dentro da função pode variar por edição. O valor SE/AE `0x7B` foi confirmado no código pré-`efe7c07`, e o `0x81` do VR fica só como documentação. |
| [src/Hooks.cpp:71](../../src/Hooks.cpp#L71), [:112](../../src/Hooks.cpp#L112) Equip/Unequip | `RELOCATION_ID(37938, 38894)`, `RELOCATION_ID(37945, 38901)` | inalterado (a macro existe na NG em `SKSE/Impl/PCH.h`) | Só muda o tipo aceito pelo `HookUtil`. |
| [src/Hooks.cpp:185](../../src/Hooks.cpp#L185) vtable `PlayerCharacter[2]` | `REL::Relocation{RE::VTABLE_PlayerCharacter[2]}` | inalterado | Na NG, `VTABLE_*` é um `std::array<REL::VariantID>`, que o construtor de `Relocation` aceita. |
| [src/input/InputGate.cpp:15](../../src/input/InputGate.cpp#L15) | `static_cast<RE::ActorState const*>(player)` | `player->AsActorState()` | **Crítico.** O offset da base `ActorState` em `Actor` é `0xB8` antes do AE 1.6.629 e `0xC0` depois (`RUNTIME_CAST_ACCESSOR_VERSIONED`). O `static_cast` usa o layout de compilação e leria memória errada em parte das versões. |
| [src/input/ModeController.cpp:620](../../src/input/ModeController.cpp#L620) | `actor->IsWeaponDrawn()` (método herdado de `ActorState`) | `actor->AsActorState()->IsWeaponDrawn()` | Mesmo motivo: o `this` ajustado para `ActorState` precisa do offset de runtime. |
| [src/input/SyntheticInput.cpp:30-62](../../src/input/SyntheticInput.cpp#L30-L62) | `RE::malloc(sizeof(ButtonEvent))` + `memset` + vtable manual + `Init` | `RE::ButtonEvent::Create(dev, userEvent, idCode, value, heldSecs)` | **Crítico.** Na NG, `sizeof(ButtonEvent)` é o tamanho de compilação, que difere do tamanho real em runtime. `Create` usa `malloc_runtime` com o tamanho correto. |
| [src/plugin.cpp:245-268](../../src/plugin.cpp#L245-L268) | `#ifdef SKYRIM_SUPPORT_AE` → `SKSEPluginVersion` / `#else SKSEPlugin_Query` | removido (gerado pelo `add_commonlibsse_plugin`) | FR-009. |
| [src/plugin.cpp:270](../../src/plugin.cpp#L270) | `SKSEPluginLoad(...)` | `SKSE_PLUGIN_LOAD(...)` | `SKSEPluginLoad` está marcado como DEPRECATED na NG 19. |
| `src/State/*`, `src/DIII/*` (`GetInventory`, `extraLists`, `ExtraUniqueID`, `BSExtraData::Create<T>`, `ExtraTextDisplayData`, `GetEquippedEntryData`, `DrawWeaponMagicHands`, `GetInventoryChanges`) | — | existem na NG com a mesma forma | Validar na compilação. Nenhuma diferença foi encontrada nos headers. |

- **Decision**: corrigir exatamente esses pontos. Depois, deixar o compilador apontar qualquer diferença restante de
  assinatura entre po3 e NG, já que a NG 19 traz `RE::` regenerado.
- **Alternatives considered**: reverter os arquivos para a versão pré-`efe7c07`. Rejeitado: isso perderia as features
  feitas depois (ExtraUniqueID, DIII, combo unificado de hotkeys, menu no padrão Integrated Magic).

## R5. Recusa limpa no Skyrim VR (FR-003)

- **Decision**: no início de `SKSE_PLUGIN_LOAD`, **antes** de `SKSE::Init`:
  1. ler `a_skse->RuntimeVersion()`, que lê direto da interface do SKSE e não depende de `Init`;
  2. se a versão for `< 1.5.0` (o VR é `1.4.15`), inicializar o logger, gravar
     `"Skyrim VR (runtime X) is not supported; plugin will not load"` e retornar `false`.

  O `SKSE::log::log_directory()` da NG resolve `My Games/Skyrim VR/SKSE` sozinho (detecta `openvr_api.dll`), então o
  log vai para o lugar certo mesmo com o VR desabilitado na lib.
- **Rationale**: com `ENABLE_SKYRIM_VR=OFF`, `REL::Module::IsVR()` é sempre `false`. Sem a guarda, o plugin tentaria
  carregar o Address Library de SE/AE no VR e a NG chamaria `report_and_fail`, o que trava o jogo. A `Query` gerada pelo
  `SKSEPluginInfo` sempre retorna `true`, então a recusa precisa estar no `Load`, e um `Load` que retorna `false` é
  tratado pelo SKSE como falha limpa. É preciso confirmar que nenhum `REL::Relocation` estático de escopo de namespace é
  resolvido na carga da DLL. O inventário de R4 só encontrou relocations locais de função.
- **Alternatives considered**:
  - Habilitar o VR na lib e recusar via `REL::Module::IsVR()`: rejeitado porque puxa OpenVR e aumenta o binário por
    algo que não será suportado.
  - Escrever uma `SKSEPlugin_Query` própria que recuse o VR: rejeitado porque conflita com a `Query` gerada pelo helper.

## R6. Log da edição detectada (FR-007)

- **Decision**: depois de `SKSE::Init`, gravar no log
  `"[INTEGRATEDBOW] Runtime {version} ({SE|AE})"` usando `REL::Module::get().version()` e `REL::Module::IsAE()`.
- **Rationale**: ajuda no suporte (identifica rapidamente a edição do jogador) e é verificável pelo quickstart.

## R7. Compatibilidade de dados e integrações

- **Preferências por save** (`SaveBows.json`, ao lado da DLL): o formato é nlohmann-json, com `bow`/`bowUniqueID`/
  `arrow` por save. Não depende da CommonLib → **sem mudança** (FR-005).
- **INI de configuração**: chaves `[Input] ScanCode1..3`, `[Patches] ...`, também independentes da CommonLib → sem
  mudança.
- **DIII** (`include/DIII_API.h`): a ABI entre DLLs usa `RE::InventoryEntryData*` (layout igual em SE/AE),
  `RE::FormType` (enum) e `Json::Value` (jsoncpp, que não depende da CommonLib). As condições `integratedBowSelected` e
  `integratedArrowSelected` continuam iguais (FR-006). **Risco**: o jsoncpp do plugin e o do DIII precisam ter layout
  compatível. Isso já é verdade hoje e não muda com a migração, mas a atualização do baseline (R3) muda a versão do
  jsoncpp. Validar com o DIII instalado (quickstart, cenário 4).
- **SKSE Menu Framework** (`include/SKSEMenuFramework.h`): usa apenas `RE::InputEvent*` por ponteiro → sem impacto.

## R8. Ferramentas e documentação do repositório

- **Decision**:
  - Atualizar `.vscode/tasks.json` (bootstrap do submódulo NG) e `.vscode/c_cpp_properties.json`. Neste último, os
    include paths passam a ser `include/`, `extern/CommonLibVR-ng/include`, `extern/Detours`, `extern/DIII` e
    `extern/SKSEMenuFramework`; saem `src/` e `extern/CommonLibSSE/include`.
  - No README, trocar a menção ao CharmedBaryon pelo fork alandtse e listar as edições suportadas (SE 1.5.97, AE
    1.6.x; VR não), o pré-requisito Address Library e a necessidade de rede no primeiro configure (FR-011).
  - Remover corretamente o submódulo po3: `git submodule deinit`, `git rm` e limpeza de `.git/modules/extern/CommonLibSSE`.

## R10. Estado da reestruturação (2026-12-07)

O autor reorganizou o repositório antes da migração. Fiz uma verificação arquivo a arquivo, comparando com o `HEAD`
(`2ce4d1e`) e ignorando diferenças de quebra de linha (CRLF/LF).

**Correto:**

- os 25 headers próprios foram movidos de `src/**` para `include/**` com conteúdo **idêntico**, incluindo `PCH.h`,
  `Hooks.h` e `DIII/Selected*Condition.h`;
- `DIII_API.h` → `extern/DIII/` (idêntico);
- os 5 `.cpp` do Detours e o `detver.hpp` → `extern/Detours/` (idênticos);
- o `detours.hpp` ganhou um `#undef GetObject`;
- o `SKSEMenuFramework.h` foi substituído por uma versão mais nova. Os 31 símbolos que o projeto usa dele continuam
  existindo;
- o CMake coleta `include/**/*.h` e `src/**/*.cpp` por GLOB, e as propriedades do Detours (sem PCH,
  `DETOURS_INTERNAL`) apontam para `extern/Detours`;
- a remoção de `imgui::imgui` e `xinput.lib` do link está correta: nenhum arquivo usa XInput ou imgui diretamente.

**Problemas encontrados:**

| # | Problema | Situação |
| --- | --- | --- |
| P1 | 17 `.cpp` incluíam o próprio header pelo nome solto (`#include "ChosenBow.h"`). Com o header em `include/State/`, ele não é mais encontrado, porque nem `include/` nem `src/` contêm o arquivo na raiz | **Corrigido em 2026-12-07** para `"State/ChosenBow.h"`, `"Input/…"`, `"Config/…"`, `"Patchs/…"`, `"UI/…"` e `"Persistence/…"`, seguindo a convenção já usada no resto do código |
| P2 | `src/HookUtil.hpp` (versão po3) ficou duplicado e sombreia `extern/Detours/HookUtil.hpp` (versão NG) | Pendente: apagar o de `src/` (T008) |
| P3 | O `CMakeLists.txt` aponta para `extern/CommonLibVR-ng`, que não existe. `.gitmodules` e o disco ainda têm só a po3 em `extern/CommonLibSSE` | Pendente: T002/T003 |
| P4 | O baseline do vcpkg (dez/2022) não compila no MSVC do VS 18 (`fmt` 9.1.0) | Pendente: T004 (ver R3) |
| P5 | `add_commonlibsse_plugin` está sem `NAME`/`AUTHOR`/`USE_ADDRESS_LIBRARY`: o autor ficaria vazio (hoje é "LoliManiaco") | Pendente: T006 |
| P6 | `target_compile_definitions(... MAGIC_DEBUG_LOGGING)` e o comentário "spec 010" vieram de outro projeto e não são usados aqui. O projeto usa `#define DEBUG`/`BOW_DEBUG_LOG` no `PCH.h` | Pendente: T006 (remover ou adaptar) |
| P7 | `.vscode/c_cpp_properties.json` e `.vscode/tasks.json` ainda apontam para `src/` e a po3 | Pendente: T024/T025 |
| P8 | Os arquivos movidos aparecem no git como apagados + não rastreados | Informativo: depois do `git add -A`, o git detecta como renomeação |

**Conclusão**: a separação `include/` / `src/` / `extern/` está correta e completa. O build ainda **não pode ser
verificado**, porque P3 e P4 impedem o configure. Os dois são tarefas da própria migração.

## R9. Estratégia de teste

- **Decision**: o projeto não tem testes automatizados. A validação é feita por:
  1. compilação limpa nos presets `debug` e `release`;
  2. inspeção dos exports da DLL (`dumpbin /exports`: `SKSEPlugin_Version`, `SKSEPlugin_Query`, `SKSEPlugin_Load`);
  3. roteiro manual in-game no SE 1.5.97 e no AE 1.6.x.

  O roteiro está em [quickstart.md](./quickstart.md).
- **Alternatives considered**: os testes unitários da NG com o executável do jogo carregado. Rejeitado por ora porque
  exige os executáveis do SE e do AE no ambiente de build e não faz parte do escopo da spec.
