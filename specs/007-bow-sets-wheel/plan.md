# Implementation Plan: Conjuntos de arco e flecha com roda de troca rápida

**Branch**: `007-bow-sets-wheel` | **Date**: 2026-12-11 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/007-bow-sets-wheel/spec.md`

## Summary

O par único (arco escolhido + flecha preferida) vira uma lista de até 8 **conjuntos**, N visíveis (aba General, padrão
4), com um **conjunto ativo**:

- **Popup no inventário** (spec 006): mostra os N pares em anel; escolher e limpar agem no par clicado. O Quick Choose
  age no conjunto ativo.
- **Roda fora de menus**: segurar a hotkey do popup abre uma roda própria com N fatias; apontar com o mouse ou o
  analógico direito e soltar escolhe o conjunto ativo. O jogo não pausa; o movimento passa; câmera e ataques ficam com
  a roda.
- **Modo arco ativo**: abrir a roda cancela o disparo, sai do modo pelo caminho normal e restaura o equipamento.
- **Saves**: `SaveBows.json` versão 4 com os 8 conjuntos e o ativo; um save antigo vira o conjunto 1.

A abordagem mantém o arco escolhido de hoje como **espelho do conjunto ativo** (research R1): o modo arco, a HUD, o DIII
e a restauração continuam lendo o espelho. A restauração passa a desequipar o que o modo equipou de fato (R6), o que
torna segura a troca de conjunto enquanto a saída do modo termina. A disposição em anel é uma função pura comum ao
popup e à roda (R8). Detalhes em [research.md](research.md).

## Technical Context

**Language/Version**: C++23 (MSVC, Visual Studio 18), `cxx_std_23`.

**Primary Dependencies**: CommonLibSSE NG (`extern/CommonLibVR-ng`), SKSE64, Address Library, `imgui` + `nanosvg`
(spec 005), `simpleini`, `nlohmann/json`, `spdlog`, SKSE Menu Framework (opcional). Wheeler só para os ícones de botão
(opcional para a roda, FR-022). Nenhuma dependência nova.

**Storage**: `SaveBows.json` versão 4 ([contrato](contracts/savebows-json.md)); `IntegratedBow.ini` seção `[Sets]`
(mesmo contrato); `IntegratedBow_Styles.ini` seção `[Wheel]` e `ActiveColor` em `[Popup]`
([contrato](contracts/wheel-style-ini.md)).

**Testing**: sem testes automatizados (research R11). Lógica pura (`PlaceRing`, `HitRing`, `SliceAt`, leitura do JSON,
escolha do ativo ao reduzir N) sem tipos do jogo. Validação pela [quickstart.md](quickstart.md) na build debug, mais
build release e debug sem avisos.

**Target Platform**: Skyrim SE 1.5.97 e AE 1.6.x, uma DLL. VR não suportado.

**Project Type**: plugin SKSE (DLL nativa).

**Performance Goals**: fora do popup e da roda, nenhum custo novo por frame além de um teste de N em `BowSets::OnFrame`
e do resolvedor fora de menus. Com a roda ou o popup abertos, disponibilidade e quantidades dos N conjuntos são lidas ao
abrir e a cada 250 ms (R9). A roda abre no mesmo frame em que a hotkey completa (SC-001: troca em menos de 3 s).

**Constraints**: Present nunca toca em formulários, inventário ou ator (spec 005, R7). Nenhum hook novo. O modo arco, o
auto ataque e o auto draw não mudam (FR-029); a saída para a roda usa caminhos existentes (`BeginCancel`,
`ScheduleExitBowMode`). Nenhum atraso novo na hotkey de ativação fora de menus. A trava de FR-004a do popup e do Quick
Choose continua. `<imgui.h>` e `SKSEMenuFramework.h` nunca na mesma unidade de compilação (spec 005, R3).

**Scale/Scope**: 4 arquivos novos (`State/BowSets.h/.cpp`, `UI/Wheel.h/.cpp`, `UI/WheelInput.cpp`), mudanças em ~16
existentes, ~25 textos novos, 2 seções novas de ini.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

A constituição (`.specify/memory/constitution.md`) ainda é o modelo sem preenchimento: não há princípios nem portões
ratificados. **Resultado: PASS (sem portões aplicáveis)**, antes e depois do design.

Restrições herdadas das specs anteriores e respeitadas: uma DLL para SE e AE; headers em `include/`, código em `src/`;
`AsActorState()` em vez de cast; log verboso só na build debug (`BOW_DEBUG_LOG`); textos pelo `IntegratedBow::Strings`;
Present só desenha; lógica do jogo no thread principal (hook de PollInputDevices).

## Project Structure

### Documentation (this feature)

```text
specs/007-bow-sets-wheel/
├── spec.md
├── plan.md              # este arquivo
├── research.md          # Phase 0
├── data-model.md        # Phase 1
├── quickstart.md        # Phase 1
├── contracts/
│   ├── savebows-json.md     # SaveBows.json v4, [Sets] Count, aba General
│   ├── wheel-style-ini.md   # [Wheel], ActiveColor do [Popup], disposição em anel, aba HUD
│   └── wheel-input.md       # ordem por frame, abrir/filtrar/fechar a roda, ExitForWheel, escolher, popup
├── checklists/
│   └── requirements.md
└── tasks.md             # Phase 2 (/speckit-tasks)
```

### Source Code (repository root)

```text
include/State/ + src/State/
├── BowSets.h/.cpp         # NOVO: 8 conjuntos, ativo, espelho, disponibilidade, N, escolha pendente (R1, R2, R4, R6)
├── ChosenBow.h/.cpp       # + EnsureUniqueID(base, extra) público; EnsureChosenBowInInventory avisa troca de cópia
├── SessionState.h/.cpp    # + modeBow, modeAmmo
└── LoadoutRestore.cpp     # desequipa modeBow/modeAmmo em vez do espelho (R6)

include/input/ + src/input/
├── ModeController.h/.cpp  # EnterBowMode grava modeBow/modeAmmo; ExitForWheel(); OnKeyPressed chama EnsureMirror
└── InputHandler.cpp       # HotkeyDetector recebe blocked || Wheel::IsOpen()

include/UI/ + src/UI/
├── Wheel.h/.cpp           # NOVO: WheelState, abrir/fechar/escolher, OnFrame, prévia, SetsSnapshot
├── WheelInput.cpp         # NOVO: filtro de eventos com a roda aberta (contrato wheel-input.md §3)
├── Popup.h/.cpp           # par sob o cursor (conjunto, elemento); ações por conjunto; Quick Choose no ativo
├── HudSnapshot.h          # + SetView, SetsSnapshot, WheelSnapshot; PopupSnapshot com hoveredSet
├── HudLayout.h            # + PlaceRing, HitRing, SliceAt
├── HudStyle.h/.cpp        # + WheelStyle ([Wheel]); PopupStyle.activeColor
├── HudState.cpp           # ResolveIcon reutilizável (cache por formID); HUD some com o arco ativo fora do inventário
├── HudDrawer.cpp          # DrawPair; DrawPopup em anel; DrawWheel
├── HudRender.cpp          # chama DrawWheel
├── HudTab.cpp             # seção Wheel com prévia; ActiveColor no popup
└── UI_IntegratedBow.cpp   # aba General: número de conjuntos

src/persistence/SaveBowDB.cpp + include/persistence/SaveBowDB.h   # SaveBowPrefs com sets/active; JSON v4; leitura v1–v3
src/config/Config.cpp + include/config/Config.h                   # setCount, [Sets] Count
src/Hooks.cpp              # WheelFrame (contrato §1); BowSets::OnFrame e Wheel::OnFrame
src/plugin.cpp             # load/save/new game pelo BowSets

mod resources/SKSE/Plugins/
├── IntegratedBow.ini                  # + [Sets] Count = 4
├── IntegratedBow_Styles.ini           # + [Wheel]; ActiveColor em [Popup]
└── IntegratedBow_Strings.txt          # aba General, seção Wheel, dicas da roda, nomes dos conjuntos
```

**Structure Decision**: Projeto único, mesma organização de hoje. Estado do jogo em `State/`, entrada e modo arco em
`input/`, roda, popup e desenho em `UI/`. `cmake/sourcelist.cmake` já coleta `src/**/*.cpp`.

## Fases de implementação (para /speckit-tasks)

1. **Base: conjuntos e gravação** (US1, US5): `BowSet`/`BowSets` com espelho (R1, R2); `SaveBowPrefs` v4 com leitura
   v1–v3 (R3); load/save/new game no `plugin.cpp`; `[Sets] Count` e o controle na aba General (R4). Validar que o modo
   arco e a HUD funcionam como antes com um save antigo (quickstart 22, 23).
2. **Restauração segura** (base de US3): `modeBow`/`modeAmmo` em `EnterBowMode` e `RestorePrevWeaponsAndAmmo` (R6).
   Validar que entrar e sair do modo continua igual (regressão das specs 003/004).
3. **Anel e popup por conjunto** (US1): `PlaceRing`/`HitRing`, `SetsSnapshot`, `DrawPair`, popup em anel com ações por
   conjunto, Quick Choose no ativo, `ActiveColor`. Quickstart 1–6.
4. **Roda** (US2): `Wheel`, `WheelInput`, `WheelFrame` no hook, `SliceAt`, `DrawWheel`, `WheelSnapshot`, `[Wheel]`,
   `HotkeyDetector` bloqueado com a roda aberta. Quickstart 7–14, 25, 26.
5. **Sair do modo pela roda** (US3): `ExitForWheel`, escolha pendente. Quickstart 15–18.
6. **N variável** (US4): `BowSets::OnFrame` com N mudando, ativo fora de N. Quickstart 19–21, 27.
7. **Aba HUD, textos e distribuição**: seção Wheel com prévia, `IntegratedBow_Strings.txt`, inis distribuídos, README.
   Quickstart 24, 28, 29.

## Riscos

| Risco | Mitigação |
| --- | --- |
| Primeira tecla de um combo de 2 chega ao jogo antes de a roda abrir (por exemplo `LB` do padrão `RB + LB`) | A soltura dela passa ao jogo (`passRelease`), para nada ficar preso; o README recomenda combos com modificador. A retenção de 0,3 s do inventário não é usada fora de menus para não atrasar ações do jogo |
| `EnsureChosenBowInInventory` limpa o espelho e apagaria o conjunto | O espelho nunca escreve de volta no conjunto, só o `uniqueID` da mesma arma (R1) |
| Trocar de conjunto durante a saída desequipa o arco errado | Restauração lê `modeBow`/`modeAmmo` (R6); escolha na roda fica pendente até o modo ficar inativo |
| `BeginCancel` com o arco puxado solta uma flecha | É o mesmo caminho do cancelamento por ataque da spec 004, validado; quickstart 15 confere |
| Oito pares grandes não cabem na tela | Escala própria da roda (`1.2`) e do popup; raio do anel calculado; prévia na aba HUD |
| Roda e popup do Integrated Magics juntos | Hotkeys separadas; cada filtro só age com a sua janela aberta (quickstart 29) |

## Complexity Tracking

Sem violações de constituição a justificar.
