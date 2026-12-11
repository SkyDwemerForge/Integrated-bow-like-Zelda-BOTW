# Implementation Plan: Nova escolha de arco e flecha (popup com hover, fallback e Quick Choose)

**Branch**: `006-bow-selection-rework` | **Date**: 2026-12-11 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/006-bow-selection-rework/spec.md`

## Summary

O jogador passa a escolher o arco e a flecha do modo arco pelo inventário, sem equipar nada:

- **Popup**: uma hotkey abre, no centro da tela, um popup com o formato da HUD (círculo do arco e círculo da flecha).
  Clique esquerdo escolhe o item em hover no círculo que o aceita; clique direito limpa. No controle, A/B e Y.
- **Fallback**: se o hover não pode ser lido, vale o último arco ou a última flecha equipada.
- **Quick Choose**: a hotkey de ativação do modo arco, no inventário, escolhe o item em hover direto, com mensagem e som.
- **Hotkeys**: as duas hotkeys passam a ter um combo de teclado e um de controle, como no Integrated Magics. A hotkey de
  ativação antiga volta ao padrão.
- **Método antigo**: segurar a hotkey ao equipar deixa de escolher.

A abordagem porta peças validadas do Integrated Magics (leitura do hover com fallback, popup com cursor próprio, retenção
de 0,3 s das teclas no menu, resolvedor de hotkeys que se contêm, combos separados no ini) para a estrutura deste repo:
toda a lógica no thread principal, no hook de PollInputDevices que já existe, e o Present da spec 005 só desenha. A
lista nativa do inventário (`ItemList::GetSelectedItem`) dá a cópia exata do arco. Detalhes em
[research.md](research.md).

## Technical Context

**Language/Version**: C++23 (MSVC, Visual Studio 18), `cxx_std_23`.

**Primary Dependencies**: CommonLibSSE NG (`extern/CommonLibVR-ng`), SKSE64, Address Library, `imgui` + `nanosvg` da
spec 005, `simpleini`, `spdlog`, SKSE Menu Framework (opcional). Dependência nova de jogo: o Wheeler, de onde vêm os ícones de botão
do popup.

**Storage**: `Data/SKSE/Plugins/IntegratedBow.ini` (seções `[ActivationInput]`, `[PopupInput]`,
[contrato](contracts/config-ini.md)); `IntegratedBow/styles.ini` (seção `[Popup]`,
[contrato](contracts/popup-style-ini.md)); SVGs de botão lidos do Wheeler, em `wheeler/resources/key/`. Escolha de arco e
flecha: inalterada (`BowConfig` + `SaveBowDB`).

**Testing**: sem testes automatizados (research R12). Lógica pura em headers sem tipos do jogo. Validação pela
[quickstart.md](quickstart.md) na build debug, mais build release e debug sem avisos.

**Target Platform**: Skyrim SE 1.5.97 e AE 1.6.x, uma DLL. VR não suportado.

**Project Type**: plugin SKSE (DLL nativa).

**Performance Goals**: o hover é lido só ao abrir o popup e no Quick Choose, não por frame. Uma tecla que não completa
hotkey chega ao menu em ≤ 0,3 s (SC-004). Nenhum custo novo fora do inventário além de checar o segundo combo.

**Constraints**: Present nunca toca em formulários, inventário ou ator (spec 005, R7). Nenhum hook novo. Nenhuma mudança
no modo arco, no auto ataque e no auto draw (FR-030). Botões do popup no controle conforme a spec (A/B), diferentes do
Magics (research R5). Com o modo arco ativo ou em transição, nada muda a escolha (FR-004a), porque a saída do modo
desequipa o arco escolhido (`LoadoutRestore.cpp`).

**Scale/Scope**: 7 arquivos novos (`HotkeyCombo.h`, `Popup`, `PopupInput`, `InventoryMenuHold`,
`HotkeyOwnerResolver`, `ConsideredItem`, `LastEquipped`), mudanças em ~10 existentes, 9 SVGs de botão copiados do Magics, ~30 textos novos.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

A constituição (`.specify/memory/constitution.md`) ainda é o modelo sem preenchimento: não há princípios nem portões
ratificados. **Resultado: PASS (sem portões aplicáveis)**, antes e depois do design.

Restrições herdadas das specs anteriores e respeitadas: uma DLL para SE e AE; headers em `include/`, código em `src/`;
`AsActorState()` em vez de cast; log verboso só na build debug (`BOW_DEBUG_LOG`); textos pelo `IntegratedBow::Strings`;
Present só desenha; `<imgui.h>` e `SKSEMenuFramework.h` nunca na mesma unidade de compilação (spec 005, R3).

## Project Structure

### Documentation (this feature)

```text
specs/006-bow-selection-rework/
├── spec.md
├── plan.md              # este arquivo
├── research.md          # Phase 0
├── data-model.md        # Phase 1
├── quickstart.md        # Phase 1
├── contracts/
│   ├── config-ini.md        # [ActivationInput], [PopupInput], conversão, aba Controls
│   ├── popup-style-ini.md   # [Popup] do styles.ini, seção Popup da aba HUD
│   └── popup-input.md       # filtro do popup, retenção, resolvedor, Quick Choose
├── checklists/
│   └── requirements.md
└── tasks.md             # Phase 2 (/speckit-tasks)
```

### Source Code (repository root)

```text
include/input/
├── HotkeyDetector.h       # HotkeyConfig → HotkeyBinding {kb, gp}; ComboDown aceita qualquer um dos dois
├── HotkeyCombo.h          # NOVO, puro: ComboDown, ComboSameKeys, ComboStrictSubset, validação kb/gp, índice↔unificado
├── InventoryMenuHold.h    # NOVO: porte do MagicMenuHold (fila, saída, destinos), janela 0,3 s
├── HotkeyOwnerResolver.h  # NOVO, puro: dois donos (Popup, Activation), porte do ResolveQuickBind
└── InputHandler.h         # SetBindings(activation, popup) no lugar de SetCombo; captura com filtro de dispositivo

src/input/
├── HotkeyDetector.cpp     # combos de teclado e controle
├── EventFilter.cpp        # tecla da hotkey = em qualquer um dos dois combos
├── InventoryMenuHold.cpp  # NOVO
├── HotkeyOwnerResolver.cpp# NOVO
├── InputHandler.cpp       # bindings, captura por dispositivo
└── ReplayState.cpp        # reenvio com o dispositivo do evento (usado pela retenção do menu)

include/State/ + src/State/
├── ChosenBow.h/.cpp       # SetChosenBow sem toggle (ChooseBow); helper de refresh da lista do inventário
├── ConsideredItem.h/.cpp  # NOVO: lista nativa → GFx → último equipado (R1)
└── LastEquipped.h/.cpp    # NOVO: sink de TESEquipEvent (R2)

include/UI/ + src/UI/
├── Popup.h/.cpp           # NOVO: PopupState, OnFrame, abrir/fechar, escolher/limpar, esconder o menu, Quick Choose, toast
├── PopupInput.h/.cpp      # NOVO: filtro de eventos com o popup aberto (contrato §1)
├── HudSnapshot.h          # + PopupSnapshot; tamanho da tela do último Present
├── HudLayout.h            # + PlacePopup, HitElement (círculo, arredondado, polígono)
├── HudStyle.h/.cpp        # + PopupStyle ([Popup])
├── HudIcons.h/.cpp        # + ícones de botão (teclado, Xbox, PlayStation)
├── HudDrawer.cpp          # + desenho do popup, cursor, dicas e toast
├── HudRender.cpp          # publica o tamanho da tela
├── HudTab.cpp             # + seção Popup e prévia
└── UI_IntegratedBow.cpp   # aba Controls: duas seções × (teclado, controle), aviso de conflito

src/Hooks.cpp              # EquipObjectHook sem o método antigo; PollInputDevices chama popup/retenção/resolvedor
src/config/Config.cpp      # ComboConfig activation/popup; [ActivationInput], [PopupInput]; apaga ScanCode1..3
src/plugin.cpp             # SetBindings no início; registra o sink de TESEquipEvent no kDataLoaded

mod resources/SKSE/Plugins/
├── IntegratedBow.ini                  # seções novas, sem ScanCode1..3
├── IntegratedBow_Strings.txt          # Controls, Popup (dicas), Quick Choose, aviso de conflito
└── IntegratedBow/
    └── styles.ini                     # + [Popup]
# ícones de botão: do Wheeler, em SKSE/Plugins/wheeler/resources/key/ (não vêm com o mod)
```

**Structure Decision**: Projeto único, mesma organização de hoje. O que é de entrada fica em `input/`, o que é estado
do jogo em `State/`, o que é desenho e popup em `UI/`. `cmake/sourcelist.cmake` já coleta `src/**/*.cpp`.

## Fases de implementação (para /speckit-tasks)

1. **Combos separados** (US4, base de tudo): `HotkeyCombo.h`, `ComboConfig` no config com as seções novas e a
   conversão (FR-022c), `HotkeyBinding` no `HotkeyDetector` e no `EventFilter`, aba Controls com 2 × 2 combos, captura
   por dispositivo, aviso de conflito. Validar que o modo arco ativa pelo teclado e pelo controle como antes
   (quickstart 14–16, 21).
2. **Escolha sem equipar** (base de US1/US3): `ChooseBow` sem toggle, limpar arco e flecha, refresh da lista do
   inventário; `ConsideredItem` (lista nativa → GFx) e `LastEquipped`.
3. **Retenção e resolvedor no inventário** (US3): `InventoryMenuHold`, `HotkeyOwnerResolver`, reenvio com o dispositivo
   certo; Quick Choose com mensagem e som. Quickstart 9–12.
4. **Popup** (US1, US2): `Popup`, `PopupInput`, `PopupSnapshot`, `PlacePopup`/`HitElement`, desenho (elementos,
   destaque, cursor, dicas, ícones de botão), esconder/mostrar o inventário, `[Popup]` no estilo. Quickstart 1–8, 17–18.
5. **Fim do método antigo** (US5): tirar os ramos do `EquipObjectHook`. Quickstart 19–20.
6. **Aba HUD e textos**: seção Popup com prévia, `IntegratedBow_Strings.txt`, ini e styles distribuídos, README.
   Quickstart 22–25.

## Riscos

| Risco | Mitigação |
| --- | --- |
| A lista nativa não existe com alguma interface de inventário | Caminho GFx e, por fim, último equipado (R1); log `source=` na build debug |
| `ItemList::Update` com o menu aberto não atualiza "(chosen)" ou o ícone do DIII | FR-029 aceita ao reabrir; validar no quickstart 2 |
| Esconder `_root.Menu_mc` falha com outra interface | O popup tem fundo escurecido (`BackdropColor`) e funciona com o menu visível |
| Botões do controle diferentes do Magics confundem quem usa os dois mods | Constantes em `PopupInput`; a clarificação da spec pede Cruz/Círculo (A/B no Xbox) (research R5) |
| Trocar o arco com o modo arco ativo faz a saída desequipar o arco errado | Trava `BowState::CanChangeChoice()` no popup e no Quick Choose (FR-004a, research R3); quickstart 26 |
| Jogador com hotkey personalizada perde a configuração | Decisão da spec (FR-022c); log uma vez; anotar nas notas da versão |

## Complexity Tracking

Sem violações de constituição a justificar.
