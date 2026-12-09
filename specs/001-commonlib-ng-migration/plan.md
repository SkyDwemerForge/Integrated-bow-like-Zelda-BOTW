# Implementation Plan: Migração da CommonLibSSE (po3) para a CommonLibSSE NG

**Branch**: `001-commonlib-ng-migration` (diretório da spec; branch git atual: `8-custom-icon-for-the-chosen-bow`) |
**Date**: 2026-12-07 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `/specs/001-commonlib-ng-migration/spec.md`

## Summary

Hoje o plugin é compilado sobre a po3 e só funciona no AE mais recente. A migração troca o submódulo po3 pela
**CommonLibSSE NG** (fork `alandtse/CommonLibSSE-NG`, branch `ng`, v19.0.0), com SE e AE habilitados e VR desabilitado,
para gerar **uma única DLL** para SE 1.5.97 e AE 1.6.x.

**Ponto de partida (2026-12-07)**: o autor já reestruturou o repositório. Headers próprios estão em `include/`, `.cpp`
em `src/`, e terceiros (Detours, DIII API, SKSE Menu Framework) em `extern/`. O `CMakeLists.txt` já foi reescrito para
a NG: aponta para `extern/CommonLibVR-ng`, usa `add_commonlibsse_plugin`, coleta os arquivos por GLOB
(`cmake/CollectFiles.cmake`) e desliga VR e testes. O `HookUtil.hpp` com os tipos da NG já existe em `extern/Detours/`.
Ver [research.md §R10](./research.md#r10-estado-da-reestruturação-2026-12-07).

A abordagem técnica (detalhada em [research.md](./research.md)):

1. **CMake** (já em grande parte feito pelo autor):
   - `add_commonlibsse_plugin`, que gera `SKSEPlugin_Version` e `SKSEPlugin_Query` e assim remove o `#ifdef` de edição;
     falta passar `NAME`/`AUTHOR`/`USE_ADDRESS_LIBRARY`;
   - `ENABLE_SKYRIM_VR=OFF` e `BUILD_TESTS=OFF` (feito).
2. **vcpkg**: atualizar o baseline de dez/2022 para mai/2026 e adicionar `xbyak` e `directxmath`, que a NG 19 exige.
   **Bloqueante mesmo sem a NG**: o baseline atual instala o `fmt` 9.1.0, que não compila no MSVC do VS 18.
3. **Código**, em pontos dependentes de layout ou edição:
   - `HookUtil`: adotar a versão de `extern/Detours/HookUtil.hpp`, que já aceita `RelocationID`/`VariantID` +
     `VariantOffset`, e apagar a cópia antiga `src/HookUtil.hpp`;
   - `AsActorState()` no lugar de `static_cast`;
   - `ButtonEvent::Create` no lugar de `malloc(sizeof)` + `memset`.
4. **VR**: recusa limpa no `Load`, antes do `Init`, mais o log da edição detectada.
5. **Ferramentas e docs**: `.gitmodules`, `.vscode/*` e README.

## Technical Context

**Language/Version**: C++23 (MSVC do Visual Studio 18 Community, `/permissive- /Zc:preprocessor`). CMake e Ninja são os
embutidos no VS, e o build roda num Developer Shell x64 com `VCPKG_ROOT=D:\vcpkg`.

**Primary Dependencies**:

- CommonLibSSE NG 19.0.0 (submódulo em `extern/CommonLibVR-ng`), que traz `commonlib-shared` (REX) via FetchContent;
- vcpkg: spdlog, fmt, nlohmann-json, jsoncpp, simpleini, rapidcsv, directxtk, directxmath, xbyak. O `imgui` continua
  no `vcpkg.json`, mas não é mais linkado nem usado diretamente (a UI usa o wrapper do SKSE Menu Framework), então pode
  ser removido;
- Microsoft Detours e `HookUtil.hpp` (vendorizados em `extern/Detours`);
- headers de terceiros em `extern/DIII/DIII_API.h` e `extern/SKSEMenuFramework/SKSEMenuFramework.h`.

**Storage**: arquivos locais: `SaveBows.json` (preferências por save) e INI de configuração, ambos ao lado da DLL.
Formato inalterado.

**Testing**: sem suíte automatizada. A validação usa build limpo, `dumpbin /exports` e um roteiro manual in-game no
SE e no AE ([quickstart.md](./quickstart.md)).

**Target Platform**: Windows x64. Skyrim SE 1.5.97 e AE 1.6.x via SKSE64 + Address Library. Skyrim VR é recusado.

**Project Type**: plugin nativo (DLL) para SKSE64.

**Performance Goals**: nenhum custo perceptível. Os hooks de input continuam no mesmo caminho; a resolução de
endereço por edição acontece uma vez, na instalação dos hooks.

**Constraints**:

- binário único para SE e AE;
- zero blocos `#ifdef` de edição no código do plugin;
- compatibilidade binária com o DIII (jsoncpp) e o SKSE Menu Framework;
- o primeiro configure exige rede.

**Scale/Scope**: ~45 arquivos-fonte próprios (25 headers em `include/`, 19 `.cpp` em `src/`). Mudanças de código
previstas em 6 arquivos (`Hooks.cpp`, `InputGate.cpp`, `ModeController.cpp`, `SyntheticInput.cpp`, `plugin.cpp` e a
remoção de `src/HookUtil.hpp`), revisão de mais 4 (T021) e correções pontuais apontadas pelo compilador. A isso se somam
build, docs e ferramentas.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

`.specify/memory/constitution.md` ainda é o template sem preencher: não há princípios ratificados nem gates a
aplicar.

| Gate | Status |
| --- | --- |
| Princípios da constituição | **N/A**: constituição não definida |
| Clarificações pendentes na spec | **PASS**: nenhum `[NEEDS CLARIFICATION]` (VR resolvido em 2026-12-07) |
| Unknowns no Technical Context | **PASS**: todos resolvidos em [research.md](./research.md) |

**Pós-design (Phase 1)**: reavaliado e sem mudanças. Nenhuma violação a justificar.
**Recomendação**: rodar `/speckit-constitution` para ratificar os princípios do projeto antes das próximas features.

## Project Structure

### Documentation (this feature)

```text
specs/001-commonlib-ng-migration/
├── plan.md                         # Este arquivo
├── research.md                     # Phase 0: decisões R1–R9
├── data-model.md                   # Phase 1: entidades preservadas + edição em runtime
├── quickstart.md                   # Phase 1: roteiro de validação
├── contracts/
│   ├── skse-plugin-exports.md      # Exports e comportamento do Load
│   └── external-integrations.md    # DIII, Menu Framework, arquivos
├── checklists/requirements.md      # Checklist de qualidade da spec
└── tasks.md                        # Phase 2 (/speckit-tasks, ainda não criado)
```

### Source Code (repository root)

Layout reestruturado pelo autor e arquivos tocados por esta feature. Legenda: ✓ já feito na reestruturação, ✱ alterar,
\+ novo, − remover.

```text
.gitmodules                          ✱ po3 → NG (extern/CommonLibVR-ng)
CMakeLists.txt                       ✓ NG, add_commonlibsse_plugin, GLOB de include/ e src/, VR/testes off
                                     ✱ NAME/AUTHOR/USE_ADDRESS_LIBRARY, ENABLE_SKYRIM_SE/AE, sobra MAGIC_DEBUG_LOGGING
cmake/
├── CollectFiles.cmake               ✓ GLOB_RECURSE CONFIGURE_DEPENDS
├── headerlist.cmake                 ✓ include/**/*.h
├── sourcelist.cmake                 ✓ src/**/*.cpp + extern/Detours/*.cpp
└── detours.cmake                    ✓ extern/Detours/*.cpp sem PCH, DETOURS_INTERNAL
vcpkg.json                           ✱ + xbyak, + directxmath, − rsm-binary-io, (− imgui), baseline
vcpkg-configuration.json             ✱ baseline 2022 → 2026 (fmt 9.1.0 não compila no VS 18)
README.md                            ✱ fork NG, edições suportadas, layout include/src/extern, rede no 1º configure
.vscode/tasks.json                   ✱ bootstrap do submódulo NG
.vscode/c_cpp_properties.json        ✱ include/, extern/*, NG; remove src/ e po3
extern/                              # terceiros (FR-012)
├── CommonLibSSE/                    − submódulo po3
├── CommonLibVR-ng/                  + submódulo NG (alandtse/CommonLibSSE-NG, branch ng, ≥ v19.0.0)
├── Detours/                         ✓ detours*.cpp/.hpp + HookUtil.hpp (versão NG)
├── DIII/DIII_API.h                  ✓
└── SKSEMenuFramework/SKSEMenuFramework.h  ✓ (versão atualizada)
include/                             # headers próprios (FR-012)
├── PCH.h, Hooks.h                   ✓
└── DIII/ State/ UI/ config/ input/ patchs/ persistence/   ✓
src/                                 # .cpp próprios (FR-012)
├── HookUtil.hpp                     − cópia antiga (po3) que sombreia extern/Detours/HookUtil.hpp
├── plugin.cpp                       ✱ remove #ifdef/Query/Version; SKSE_PLUGIN_LOAD; guarda VR; log da edição
├── Hooks.cpp                        ✱ PollInputDevices com VariantOffset(0x7B, 0x7B, 0x81)
├── input/InputGate.cpp              ✱ AsActorState()
├── input/ModeController.cpp         ✱ AsActorState()->IsWeaponDrawn()
├── input/SyntheticInput.cpp         ✱ ButtonEvent::Create
└── 17 .cpp                          ✓ include do próprio header corrigido para "Módulo/Arquivo.h" (2026-12-07)
```

**Structure Decision**: o projeto é um único plugin SKSE com a separação `include/` (headers próprios), `src/`
(implementação) e `extern/` (terceiros), definida pelo autor e exigida por FR-012. Headers próprios são incluídos por
caminho relativo à raiz `include/` (`"State/ChosenBow.h"`). A troca da biblioteca acontece no submódulo em `extern/` e
na integração com o CMake. O código é ajustado só onde o layout ou o endereço varia entre edições (inventário em
[research.md §R4](./research.md#r4-apis-que-mudam-entre-po3-e-ng-inventário)).

## Ordem de implementação sugerida

1. **Build primeiro**: submódulo, baseline do vcpkg e o restante do CMake, até o configure passar (`cmake --preset
   release`, depois `debug`), num Developer Shell x64 do VS 18 com `VCPKG_ROOT` apontando para `D:\vcpkg`.
2. **Compilar e corrigir**: aplicar o inventário do R4 e corrigir o que mais o compilador apontar.
3. **Entry point**: `plugin.cpp` (guarda VR, log da edição, `SKSE_PLUGIN_LOAD`).
4. **Ferramentas e docs**: `.vscode`, README.
5. **Validação**: [quickstart.md](./quickstart.md), cenários 1–7.

## Riscos

| Risco | Mitigação |
| --- | --- |
| A atualização do baseline muda o jsoncpp e quebra a ABI com o DIII | Quickstart, cenário 4. Se quebrar, fixar o jsoncpp com `overrides` na versão usada pelo DIII |
| A NG 19 tem assinaturas `RE::` diferentes da po3 em pontos não mapeados | A compilação acusa. Corrigir de forma pontual, sem `#ifdef` de edição |
| Offset `0x7B` do PollInputDevices errado no SE | Valor confirmado no código NG pré-`efe7c07`. O quickstart 3.3/3.4 no SE valida |
| Relocation estática resolvida na carga da DLL no VR, travando antes da guarda | O R4 não encontrou nenhuma. Revisar na implementação e no quickstart, cenário 6 |
| Configure sem rede falha (FetchContent) | Documentar no README |
| `Enter-VsDevShell` sobrescreve `VCPKG_ROOT` com o vcpkg embutido no VS | Restaurar `VCPKG_ROOT=D:\vcpkg` depois de entrar no Developer Shell, ou configurar pelo próprio VS / CMake Tools |
| GLOB (`CONFIGURE_DEPENDS`) não pega arquivo novo até reconfigurar | Comportamento esperado do CMake. Reconfigurar após adicionar arquivos |
| `extern/Detours/HookUtil.hpp` veio de outro projeto (mensagens "Integrated Magic", `EnsureHookSpace` exige trampolim reservado antes) | `Hooks::Install_Hooks` já faz `SKSE::AllocTrampoline(64)` antes dos hooks. Ajustar o texto das mensagens para "Integrated Bow" |

## Complexity Tracking

Sem violações da constituição a justificar.
