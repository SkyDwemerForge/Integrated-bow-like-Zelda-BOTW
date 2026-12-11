# Research: Nova escolha de arco e flecha (popup com hover, fallback e Quick Choose)

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-11

Fontes: o código atual do Integrated Bow (`main` + spec 005 em `005-bow-hud`) e o Integrated Magics
(`D:\repositorios\Integrated-Magics`): `Adapters/Inbound/HoveredForm.cpp`, `Adapters/Inbound/EquipEventAdapter.cpp`,
`Application/HudController.cpp`, `Application/InputController.cpp`, `Input/MagicMenuHold.cpp`,
`Input/QuickBindResolver.cpp`, `Input/InputFilter.cpp` (`FilterMouseForPopup`), `UI/Popupdrawer.cpp`,
`Config/Config.cpp` (`_loadInput`), e a spec 008 do Magics (`specs/008-fix-magic-menu-hotkey-leak`).

## R1. Ler o item em hover no inventário (FR-001, FR-003)

**Decisão**: ler na hora em que é preciso (abrir o popup ou resolver um Quick Choose), no thread principal, nesta
ordem:

1. **Lista nativa**: `RE::InventoryMenu` → `GetRuntimeData().itemList` → `ItemList::GetSelectedItem()` →
   `item->data.objDesc` (`InventoryEntryData*`). Dá o objeto base **e** a linha exata (cada cópia melhorada ou
   encantada é uma linha com as próprias `extraLists`), então o arco escolhido sai com a cópia certa, como no método
   antigo, que recebia o `ExtraDataList*` do equipar.
2. **Caminho GFx** (para interfaces que trocam a lista nativa): `selectedEntry.formId` em
   `_root.Menu_mc.inventoryLists.itemList`, depois `_root.Menu_mc.itemList`, como o Magics faz no menu de magias. Dá só
   o objeto base; a cópia é escolhida como em R3.
3. **Fallback**: último equipado (R2).

"Hover não pode ser lido" = o menu não está aberto, `itemList` nulo, `updatePending`, `selectedIndex` inválido, `objDesc`
nulo, **e** os caminhos GFx sem `formId`. Se o hover é lido e o item não é aceito (uma espada), vale o hover e nada muda
(FR-003): o fallback não entra.

**Por quê**: o Magics lê o hover a cada frame no Present; aqui o Present não toca em formulários do jogo (spec 005, R7).
Ler sob demanda, no hook de PollInputDevices que já roda no thread principal, evita trabalho por frame e congela o item
no momento em que o popup abre (edge case da spec). A lista nativa resolve a cópia exata; o Magics não precisa disso
porque magias não têm cópias.

**Alternativas**: ler a cada frame no Present como o Magics (rejeitada: quebra R7 da spec 005); só GFx (rejeitada: não
identifica a cópia, e o `formId` não existe nas entradas da interface padrão).

## R2. Último arco e última flecha equipados (FR-002)

**Decisão**: um sink de `RE::TESEquipEvent` (registrado no `kDataLoaded`, junto do sink de container da HUD) guarda,
para o jogador e só quando `equipped == true`:

- **Arco ou besta**: `baseObject` + `uniqueID` do evento.
- **Flecha ou virote**: `baseObject`.

Equipes feitos pelo próprio mod (entrar e sair do modo arco, restaurar o equipamento) não contam: o sink ignora o evento
quando `BowState::IsUsingBow()` ou `IsEquipingBow()` ou durante a restauração. Os valores ficam em atômicos até o jogo
fechar. Ao usar, o item MUST estar no inventário (FR-004): a cópia é achada pelo `uniqueID`, com o mesmo código que já
carrega o arco escolhido de um save (`LoadChosenBow(bow, uniqueID)` → `ResolveLiveExtra`).

**Por quê**: é o `EquipSink::GetLastEquippedMagicFormID` do Magics, mais o `uniqueID` para a cópia exata. O evento já
traz o `uniqueID`, então não precisa de hook novo.

**Alternativas**: ler o arco equipado agora (rejeitada: o jogador pode ter desequipado; e o modo arco troca o arco na
mão); hook no equipar (rejeitada: o hook de equipar já existe, mas o evento é mais simples e não roda dentro do equipar).

## R3. Aplicar uma escolha (FR-009 a FR-011, FR-017, FR-018, FR-028)

**Decisão**: um único ponto de entrada no thread principal, `BowState::Choose` (nome final no código), com três
operações:

- `ChooseBow(weap, extra)`: chama a lógica de `SetChosenBow` **sem o toggle**. Hoje `SetChosenBow` limpa a escolha
  quando o arco já é o escolhido (era o "desescolher" do método antigo). A spec quer o contrário: escolher de novo o
  mesmo arco não muda nada. Com o método antigo removido (FR-026), o toggle sai e o mesmo arco vira no-op.
- `ClearChosenBow()`: já existe (tira a marca, zera o config, grava).
- `SetPreferredArrow(ammo)` e `SetPreferredArrow(nullptr)` para limpar: já existem.

Depois de mudar o arco, a lista do inventário é atualizada no lugar: `InventoryMenu::GetRuntimeData().itemList->Update(player)`,
pela fila de tarefas do SKSE no mesmo thread. Isso redesenha o nome com ou sem "(chosen)" e reavalia as condições do
DIII (FR-029). Se a atualização falhar, a marca aparece ao reabrir o menu, que já reconstrói a lista.

Nada é equipado nem desequipado: a escolha nunca passa pelo `ActorEquipManager`.

**Trava do modo arco (FR-004a)**: o inventário pode abrir com o modo arco ativo (no modo segurar, a hotkey solta com o
menu aberto é tratada por `ApplyReleaseHeldOverMenu`). A saída do modo desequipa `chosenBow.base`/`extra`
(`LoadoutRestore.cpp`) e o `ModeController` usa `chosenBow` durante o modo. Trocar ou limpar o arco nesse estado faria
a saída desequipar o arco errado, ou nenhum. O método antigo evitava isso com `!IsUsingBow() && !IsEquipingBow()` no
`EquipObjectHook`. A mesma condição vira `BowState::CanChangeChoice()` e trava as três operações (arco e munição, para
seguir o método antigo) no popup e no Quick Choose. O popup mostra uma dica (`Popup_Hint_BowModeActive`); o Quick
Choose não faz nada, sem mensagem nem som.

**Atualização da lista**: `RefreshInventoryListIfOpen()` roda depois de qualquer mudança no arco, inclusive a limpeza
(`ClearChosenBow` retornando `true`), para a marca sair na hora (FR-029).

**Por quê**: mantém uma regra só para os três caminhos (popup, Quick Choose, carregar save) e reaproveita a marca no
nome, o DIII e o `SaveBowDB` sem mudar nenhum deles.

**Alternativas**: escolher chamando o equipar com a hotkey "segurada" artificialmente (rejeitada: equipa de verdade em
alguns casos e é o caminho que a spec remove).

## R4. Desenho e interação do popup (FR-005 a FR-016)

**Decisão**:

- **Estado e interação no thread principal**; o Present só desenha (spec 005, R7). Um módulo novo, `Popup`, guarda:
  aberto ou fechado, item considerado (congelado ao abrir), posição do cursor, elemento sob o cursor e a última
  mensagem do Quick Choose. Publica um `PopupSnapshot` junto do `HudSnapshot`.
- **Cursor próprio**, como no Magics: deltas de `MouseMoveEvent` e do analógico esquerdo (zona morta 0,15, ganho 12 px
  por frame) movem um cursor desenhado pelo popup; o mouse do jogo não aparece. O cursor começa no centro do popup.
- **Geometria**: os elementos usam `Hud::Layout` com o estilo da HUD, centrados na tela, com escala e deslocamento
  próprios (`[Popup]` no `styles.ini`, ver [contracts/popup-style-ini.md](contracts/popup-style-ini.md)). O tamanho da
  tela vem do último Present (um atômico escrito pelo Present e lido pelo thread principal).
- **Acerto do cursor**: função pura nova em `HudLayout.h`: círculo pela distância ao centro; cantos arredondados pelo
  retângulo arredondado; polígono por ponto-no-polígono. Onde os dois elementos se sobrepõem, vale o da flecha, que é
  desenhado por cima.
- **Destaque**: o elemento que aceita o item considerado recebe um anel de destaque; com o cursor em cima, um
  preenchimento leve. Um elemento que não aceita não muda de cor.
- **Menu escondido**, como no Magics: ao abrir, `_root.Menu_mc._visible = false` no filme do `InventoryMenu`; ao
  fechar, `true`. O popup fica legível e o jogador não vê a lista mudar por baixo.
- **Dicas de ação** embaixo do popup: escolher, limpar, fechar, com o nome do item considerado. Ícones SVG de botão
  do Wheeler (dependência do mod), lidos de `SKSE/Plugins/wheeler/resources/key/` (ver [contracts/popup-input.md](contracts/popup-input.md)). Teclado e
  mouse, Xbox ou PlayStation: sempre o da chave `[General] ButtonIcons` (revisto em 2026-12-11; antes, o último
  dispositivo usado).
- O popup é desenhado mesmo com a HUD escondida pelos menus (a HUD some com o inventário aberto; o popup só existe com
  ele aberto).

**Por quê**: é o desenho do Magics, adaptado à regra deste repo de não tocar no jogo dentro do Present.

**Alternativas**: entrada do ImGui por WndProc (rejeitada: o contexto da HUD é `NoMouse`, e o cursor do jogo dentro do
menu não é o do Windows); clique resolvido no Present e passado como intenção, como no Magics (rejeitada: o acerto é
geometria pura e pode rodar no thread principal, sem fila de intenções).

## R5. Entradas com o popup aberto (FR-012, FR-014, FR-015)

**Decisão**: com o inventário e o popup abertos, um filtro no PollInputDevices tira da lista **todos** os eventos de
mouse, analógico e botão, e traduz:

| Evento | Ação |
| --- | --- |
| Movimento do mouse, analógico esquerdo | move o cursor |
| Botão esquerdo do mouse; controle **A** (Cruz no PlayStation) | escolher no elemento sob o cursor |
| Botão direito do mouse; controle **B** (Círculo no PlayStation) | limpar o elemento sob o cursor |
| Esc; controle **Y** (Triângulo no PlayStation) | fechar o popup |
| Combo do popup (teclado ou controle) completo | fechar o popup |

Solturas (`value == 0`) de teclas que não são do popup passam para o menu, para ele não ficar com uma tecla "presa" que
foi apertada antes de o popup abrir. O botão Y para fechar vem do Magics e está na FR-012 da spec: é o equivalente
do Esc no controle, já que B limpa.

**Diferença do Magics**: o Magics escolhe com o **X** do Xbox (Quadrado no PlayStation). A spec, na clarificação, pede
"X para adicionar e O para remover", lido como Cruz e Círculo do PlayStation, que são **A** e **B** no Xbox. Fica uma
constante em `PopupInput`, fácil de trocar se o autor quiser o botão do Magics. Como a clarificação usa os nomes do
PlayStation, A/B segue a spec.

**Por quê**: tirar tudo garante FR-015 (o menu não reage a nada do popup), e Esc não fecha o inventário junto com o
popup.

## R6. Teclas da hotkey no inventário: reter e reenviar (FR-019, FR-021)

**Decisão**: portar o `MagicMenuHold` do Magics (contrato da spec 008 do Magics, §2–§3) como `InventoryMenuHold`, ativo
com o inventário aberto e o popup fechado, sem janela do SKSE Menu Framework e sem captura de tecla na aba Controls:

- Um aperto novo de uma tecla que pertence a algum combo dono (ativação e popup, cada um com teclado e controle) é
  retido numa fila.
- Quando um combo dono fica completo, as teclas dele são consumidas: aperto, repetição e soltura nunca chegam ao menu.
- Uma tecla retida vai para o menu quando passam **0,3 s** ou quando é solta, o que vier primeiro, na ordem de chegada.
- O reenvio usa o `SyntheticInput` que o mod já tem, com o **dispositivo real** do evento (o replay atual do mod
  sempre usa `kMouse`; o do menu precisa do dispositivo certo, como o `RetainedEvent` do Magics).
- O filtro roda antes de `FlushSyntheticInput`, então um evento reenviado não é retido de novo.
- A roda do mouse nunca é retida (regra da spec 003 do Magics).
- Ao fechar o inventário, a fila é descartada.

**Por quê**: é o código validado em jogo pelo Magics para o mesmo problema, com a mesma janela de 0,3 s pedida pela
spec.

**Alternativas**: reaproveitar o `FilterBowEvents` de fora dos menus (rejeitada: a janela é outra, o replay usa o
dispositivo errado e ele está acoplado ao modo arco).

## R7. Qual hotkey vale no inventário (FR-017, FR-020)

**Decisão**: um resolvedor com dois donos, `Popup` e `Activation`, portado do `ResolveQuickBind` do Magics:

- A cada frame, um dono está "completo" se o combo de teclado **ou** o de controle está todo apertado.
- Entre donos completos no mesmo frame, vale o de combo mais longo no mesmo dispositivo; se iguais, vale o `Popup`.
- Um dono cujo combo está contido num combo mais longo do outro (mesmo dispositivo) espera até 0,3 s ou a soltura; se o
  mais longo completar antes, o mais curto é descartado.
- `Popup` completo: abre ou fecha o popup. `Activation` completo com o popup fechado: Quick Choose.
- Fora do inventário, o resolvedor não roda: o `HotkeyDetector` segue como hoje para o modo arco, e o combo do popup
  não faz nada.

**Por quê**: mesma regra da spec 008 do Magics (FR-013 de lá), reduzida a dois donos.

## R8. Hotkeys com combos separados (FR-022 a FR-024, FR-030)

**Decisão**:

- **Config**: `BowConfig` ganha `struct ComboConfig { std::atomic<int> kb[3]; std::atomic<int> gp[3]; }` para
  `activation` e `popup`. No `IntegratedBow.ini`, seções `[ActivationInput]` e `[PopupInput]` com as mesmas chaves do
  Magics: `KeyboardScanCode1..3` e `GamepadButton1..3`. Ver [contracts/config-ini.md](contracts/config-ini.md).
- **Códigos**: teclado guarda o scan code (0–255) ou o mouse como hoje (`256 + botão`, 256–265). Controle guarda o
  índice do botão (0–15, a mesma tabela de `GamepadIdToIndex`), como o Magics. Por dentro, o controle vira o código
  unificado `266 + índice`, então o `InputState` não muda.
- **Validação (FR-022a)**: ao ler o ini e ao capturar, um código de controle num campo de teclado (ou o contrário) vira
  `-1`. A captura da aba Controls ganha um filtro de dispositivo: o campo de teclado só aceita evento de teclado ou
  mouse; o de controle só de controle.
- **Detecção fora dos menus**: o `HotkeyDetector` recebe os dois combos; o combo está "apertado" se o de teclado **ou**
  o de controle está todo apertado. O teste de exclusividade (`RequireExclusiveHotkeyPatch`) olha só o combo que
  completou. O `EventFilter` considera uma tecla do combo se ela está em qualquer um dos dois.
- **Conversão (FR-022c)**: as chaves antigas `[Input] ScanCode1..3` não são lidas. Se existirem, o `Load` registra uma
  linha no log e o `Save` as apaga (como já faz com chaves velhas de `[Patches]`).
- **Aviso de conflito (FR-024)**: a aba Controls compara o combo do popup com o de ativação, por dispositivo, como
  conjuntos (a ordem das teclas não importa), e mostra um aviso.

**Padrões** (pedidos pela spec nas Assumptions):

| Combo | Padrão | Motivo |
| --- | --- | --- |
| Ativação, teclado | `V` (47) | o mesmo de hoje |
| Ativação, controle | vazio | o padrão de hoje também não tem tecla de controle; um botão de jogo como padrão colidiria com o mapa do jogador |
| Popup, teclado | `H` (35) | o mesmo padrão do popup do Magics, que fica em outro menu; `H` não tem função no inventário |
| Popup, controle | `RB + LB` (9, 8) | o mesmo do Magics; um toque só em LB ou RB chega ao menu em até 0,3 s (R6) |

## R9. Confirmação do Quick Choose (FR-018a)

**Decisão**: uma mensagem curta desenhada pelo próprio mod, no alto da tela e centrada (FR-018a), por 2 s com fade, mais o som
`UIMenuOK` por `RE::PlaySound`. O texto vem do `IntegratedBow_Strings.txt` (`QuickChoose_Bow = Arco escolhido: {}`,
`QuickChoose_Arrow = Flecha preferida: {}`), com o nome do item.

**Por quê**: o `RE::DebugNotification` do jogo aparece na HUD do jogo, que fica atrás do inventário; a mensagem poderia
só aparecer depois de fechar o menu. O overlay do mod já desenha por cima dos menus.

**Alternativas**: `DebugNotification` (rejeitada pelo motivo acima).

## R10. Remover o método antigo (FR-026, FR-027)

**Decisão**: no `EquipObjectHook` (`src/Hooks.cpp`), sai o ramo que chama `SetChosenBow` quando a hotkey está segurada
e o ramo equivalente da flecha. O resto do hook (sair do modo arco ao equipar uma arma que não é arco) fica. O toggle de
`SetChosenBow` sai (R3). Nada muda no `SaveBowDB` nem no formato do save: arco e flecha de versões anteriores continuam
valendo.

## R11. Convivência com o Integrated Magics

O Magics só retém teclas e abre o popup no menu de magias; este mod, só no inventário. Os dois desenham com contextos
ImGui próprios no mesmo Present (spec 005, R1). Com os padrões iguais (`H`, `RB + LB`), cada popup só abre no seu menu.
Nenhum hook novo é preciso: o filtro e o resolvedor rodam no hook de PollInputDevices que já existe.

## R12. Testes

Como na spec 005: sem testes automatizados no repo. A lógica pura (resolvedor de donos, retenção do menu, acerto do
cursor, validação de combos) fica em headers sem tipos do jogo, para poder ganhar testes depois. Validação pela
[quickstart.md](quickstart.md), na build debug (os logs `[Popup]`, `[MenuHold]` e `[QuickChoose]` mostram cada decisão),
mais build release e debug sem avisos.
