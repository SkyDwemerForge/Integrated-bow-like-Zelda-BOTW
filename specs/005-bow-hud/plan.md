# Implementation Plan: HUD do arco com ícone e contador de flechas

**Branch**: `005-bow-hud` | **Date**: 2026-12-11 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/005-bow-hud/spec.md`

## Summary

Uma HUD na tela mostra o arco escolhido para o modo arco num elemento grande e, num elemento menor sobreposto em cima,
o ícone da flecha que o modo arco vai usar com a quantidade dela. A HUD lê ícones SVG do disco (único do mod →
Wheeler → padrão do tipo), tem forma, posição, tamanhos, cores e fonte configuráveis num `styles.ini` próprio e na aba
HUD do menu (com prévia ao vivo), e regras de visibilidade como as do Integrated Magics.

A abordagem técnica copia a HUD do Integrated Magics, já validada em jogo: um contexto ImGui próprio (ImGui real pelo
vcpkg, bindings DX11 e Win32), criado por um hook no init do D3D e desenhado por um hook no Present, com `nanosvg` para
os SVGs. Os hooks da HUD e a leitura do estilo ficam no carregamento do plugin (`SKSE_PLUGIN_LOAD`), como no Magics, porque o
init do D3D acontece antes do `kDataLoaded`, onde o mod instala os outros hooks. O estado (arco, flecha, contagem,
visibilidade) é calculado no thread principal, no hook de PollInputDevices
que o mod já tem, e passado ao Present por snapshot. Detalhes e alternativas em [research.md](research.md).

## Technical Context

**Language/Version**: C++23 (MSVC, Visual Studio 18), `cxx_std_23` como hoje.

**Primary Dependencies**: CommonLibSSE NG (submódulo `extern/CommonLibVR-ng`), SKSE64, Address Library. Novas:
`imgui` 1.89.1 pelo vcpkg com `dx11-binding`, `win32-binding`, `freetype` (R3); `nanosvg` header-only em
`extern/nanosvg/` (R4). Existentes e usadas: `simpleini` (styles.ini), `spdlog`, SKSE Menu Framework (opcional, aba HUD).

**Storage**: `Data/SKSE/Plugins/IntegratedBow/styles.ini` (estilo); SVGs e fonte em
`Data/SKSE/Plugins/IntegratedBow/resources/`. Contratos em [contracts/](contracts/).

**Testing**: sem testes automatizados (R15). Lógica pura isolada em headers sem tipos do jogo. Validação pela
[quickstart.md](quickstart.md), na build debug, mais build release e debug sem avisos.

**Target Platform**: Skyrim SE 1.5.97 e AE 1.6.x, uma DLL só (spec 001). VR não suportado (o plugin já recusa).

**Project Type**: plugin SKSE (DLL nativa).

**Performance Goals**: ≤ 1 FPS de perda média com a HUD visível (SC-004); contagem certa em ≤ 0,5 s (SC-002); nenhuma
leitura de disco no thread de render depois do init, salvo pela thread de decodificação.

**Constraints**: Present nunca toca em `TESForm`, inventário ou ator (R7). Atlas de fonte e texturas mudam só fora de
`NewFrame ... Render`. `<imgui.h>` e `SKSEMenuFramework.h` nunca na mesma unidade de compilação (R3). Convivência com o
Integrated Magics nos mesmos pontos de hook (R1). Nenhuma mudança no comportamento do modo arco (FR-025).

**Scale/Scope**: ~10 arquivos novos em `include/UI/` e `src/UI/`, 2 hooks novos, 1 sink de evento novo, aba HUD do
menu preenchida, 4 SVGs, 1 fonte, 1 ini novo, ~40 textos novos em `IntegratedBow_Strings.txt`.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

A constituição (`.specify/memory/constitution.md`) ainda é o modelo sem preenchimento: não há princípios nem portões
ratificados. **Resultado: PASS (sem portões aplicáveis)**, antes e depois do design.

Restrições herdadas das specs anteriores e respeitadas: uma DLL para SE e AE; headers em `include/`, código em `src/`,
includes a partir da raiz; `AsActorState()` em vez de cast; log verboso só na build debug (`BOW_DEBUG_LOG`); textos do
menu pelo `IntegratedBow::Strings`.

## Project Structure

### Documentation (this feature)

```text
specs/005-bow-hud/
├── spec.md
├── plan.md              # este arquivo
├── research.md          # Phase 0
├── data-model.md        # Phase 1
├── quickstart.md        # Phase 1
├── contracts/
│   ├── hud-style-ini.md # formato do styles.ini e pastas
│   └── hud-icons.md     # ordem e nomes dos ícones
├── checklists/
│   └── requirements.md
└── tasks.md             # Phase 2 (/speckit-tasks)
```

### Source Code (repository root)

```text
include/UI/
├── HudStyle.h           # HudStyle, ElementStyle, NumberStyle... (sem ImGui); Snapshot()/Edit()
├── HudSnapshot.h        # HudSnapshot + publicar/ler sob mutex
├── HudLayout.h          # funções puras: âncora, centros, faixa do ícone e do número, ajuste e formato do número
├── HudIcons.h           # cache de ícones, padrões, fila por item, recolorir
├── HudRender.h          # Install() dos hooks de D3D init e Present
├── HudDrawer.h          # desenha os dois elementos (ImGui real)
├── HudFont.h            # atlas de fonte, reconstrução pendente
├── HudState.h           # OnFrame() no thread principal: visibilidade, arco, flecha, contagem
├── SvgDecode.h          # porte do Magics
├── IconDecodeWorker.h   # porte do Magics
└── WheelerIconName.h    # porte do Magics

src/UI/
├── HudStyle.cpp         # ler/gravar styles.ini (simpleini), padrões, validação
├── HudIcons.cpp         # inclui a implementação do nanosvg; texturas D3D11
├── HudRender.cpp        # thunks de D3D init e Present; contexto ImGui próprio
├── HudDrawer.cpp
├── HudFont.cpp
├── HudState.cpp         # + sink de TESContainerChangedEvent
├── IconDecodeWorker.cpp
├── WheelerIconName.cpp
├── HudTab.cpp           # aba HUD (ImGuiMCP): controles, editor de polígono, Restore defaults, carimbo da prévia
└── UI_IntegratedBow.cpp # DrawHudTab chama Hud::Tab::Draw; Apply changes também grava styles.ini

src/Hooks.cpp            # sem AllocTrampoline (vai para o plugin load); log de uso; Hud::OnFrame no PollInputDevices
src/plugin.cpp           # SKSE_PLUGIN_LOAD: AllocTrampoline(128), HudStyle::Load(), HudRender::Install()
                         # kDataLoaded: índice do Wheeler, sink do container

extern/nanosvg/          # nanosvg.h, nanosvgrast.h (zlib)

mod resources/SKSE/Plugins/
├── IntegratedBow_Strings.txt        # textos da aba HUD
└── IntegratedBow/
    ├── styles.ini
    └── resources/
        ├── fonts/FuturaStd-Book.otf
        └── icons/{bow,crossbow,arrow,bolt}.svg, unique/

vcpkg.json               # + imgui 1.89.1 (override)
CMakeLists.txt           # + find_package(imgui), link imgui::imgui, include extern/nanosvg
```

**Structure Decision**: Projeto único, mesma organização de hoje. Os arquivos da HUD ficam em `include/UI/` e
`src/UI/` com prefixo `Hud`, ao lado do menu. `cmake/sourcelist.cmake` já coleta `src/**/*.cpp`, então não precisa de
lista nova; só os caminhos de `extern/` entram no `CMakeLists.txt`.

## Fases de implementação (para /speckit-tasks)

1. **Base de build**: `imgui` no vcpkg e CMake, `nanosvg` em `extern/`, trampolim 128. Build release e debug limpas.
2. **Render vazio**: `HudRender` com os dois hooks e contexto ImGui próprio; desenha um círculo fixo de teste. Validar
   junto com o Magics (R1).
3. **Estilo**: `HudStyle` com padrões, leitura e gravação do `styles.ini` e validação por chave
   ([contract](contracts/hud-style-ini.md)).
4. **Estado** (US1): `HudState::OnFrame` no PollInputDevices, sink de container, snapshot, regras R8/R9.
5. **Ícones** (US1 → US3): ícones padrão no init; depois único/Wheeler sob demanda pelo worker
   ([contract](contracts/hud-icons.md)).
6. **Desenho** (US1): `HudLayout` + `HudDrawer` (formas, anel, ícone, número com ajuste), fonte, fade.
7. **Aba HUD** (US2): todos os campos, editor de polígono enxuto, prévia ao vivo, Restore defaults, textos.
8. **Recursos**: 4 SVGs originais, fonte, `styles.ini` padrão, textos.
9. **Validação**: [quickstart.md](quickstart.md) inteira; fixar `OffsetX/OffsetY` padrão (R14); atualizar o README
   (dependência nova nenhuma para o jogador; seção sobre ícones e `styles.ini`).

US1 (fases 1–6 com ícones padrão) é o MVP. US2 e US3 dependem dela e são independentes entre si.

## Riscos

| Risco | Efeito | Mitigação |
| --- | --- | --- |
| Hooks de D3D/Present encadeados com o Magics em ordem inesperada | HUD de um dos mods some ou pisca | Thunks sempre chamam o original primeiro; cenário 12 da quickstart; `SetCurrentContext` no início de cada thunk |
| Outro overlay (ENB, ReShade, Community Shaders) mexe no render target antes do Present | HUD fora do lugar ou invisível | Mesmo ponto do Magics, que convive com eles; tamanho da tela lido do RTV a cada quadro |
| `HUD Menu` visível não cobre todas as cenas (R8 item 5) | HUD aparece numa cutscene | Cenário 11; adicionar menus à lista se aparecerem |
| Licença da fonte Futura (R13) | Problema ao publicar | Confirmar antes do release ou trocar por fonte OFL (só o arquivo padrão muda) |
| Duas cópias do ImGui no processo (Magics, Menu Framework, este) | Conflito de símbolos | Linkagem estática por DLL; namespaces separados; Magics já prova a convivência |
| Corrida entre aba HUD e Present no estilo | Valores misturados num quadro | `HudStyle` só por cópia sob mutex |

## Complexity Tracking

Sem violações de constituição a justificar.
