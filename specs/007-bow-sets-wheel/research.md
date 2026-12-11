# Research: Conjuntos de arco e flecha com roda de troca rápida

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-11

Fontes: o código atual do Integrated Bow no branch `005-bow-hud` (specs 005 e 006 implementadas): `State/ChosenBow.cpp`,
`State/LoadoutRestore.cpp`, `State/SessionState.h`, `Persistence/SaveBowDB.cpp`, `plugin.cpp` (load/save),
`Input/ModeController.cpp` (entrada, saída, `ExitBowMode`, `ScheduleExitBowMode`), `Input/AutoAttackController.cpp`
(`BeginCancel`), `Input/EventFilter.cpp`, `Input/InputGate.cpp`, `Hooks.cpp` (`InventoryFrame`, ordem por frame),
`UI/Popup.cpp`, `UI/PopupInput.cpp`, `UI/HudLayout.h`, `UI/HudState.cpp`, `UI/HudDrawer.cpp`, `Config/Config.cpp`.

Não havia `NEEDS CLARIFICATION` no Technical Context: as três dúvidas da spec foram resolvidas em Clarifications. Os
itens abaixo são as decisões de projeto.

## R1. Onde vivem os conjuntos, e o arco escolhido de hoje como espelho do conjunto ativo (FR-001, FR-003, FR-007)

**Decisão**: um módulo novo `BowState::BowSets` (thread principal) guarda os 8 conjuntos e o índice do ativo. É a
**fonte da verdade**. O par que existe hoje (`IntegratedBowState::chosenBow` + `BowConfig::chosenBowFormID`,
`chosenBowUniqueID`, `preferredArrowFormID`) passa a ser só o **espelho do conjunto ativo**:

- trocar o conjunto ativo chama `ApplyActiveToMirror()`, que faz `ChooseBow` (ou `ClearChosenBow`) com a cópia do
  arco do conjunto e `SetPreferredArrow` com a flecha dele;
- editar o conjunto ativo (popup ou Quick Choose) edita o conjunto e o espelho;
- editar outro conjunto mexe só no conjunto.

**Por quê**: o modo arco (`EnterBowMode`), a HUD (`HudState::OnFrame`), o DIII (`SelectedBowCondition`,
`SelectedArrowCondition`), a restauração e o popup já leem o espelho. Mantê-lo dá FR-003 e FR-007 (marca e ícone só no
arco ativo) sem tocar nesses leitores. `ChooseBow` já move a marca do arco antigo para o novo.

**Cuidados**:

- `EnsureChosenBowInInventory()` limpa o espelho quando o arco sumiu do inventário. Isso **não** pode limpar o
  conjunto (Edge Case "Arco de um conjunto saiu do inventário"). Por isso o espelho nunca escreve de volta no conjunto,
  com uma exceção: quando `EnsureChosenBowInInventory` passa a usar outra cópia do **mesmo** arco, o `uniqueID` novo é
  copiado para o conjunto ativo (`BowSets::OnMirrorCopyChanged`).
- Com o espelho vazio e o conjunto ativo com arco (o arco voltou ao inventário), `OnKeyPressed` chama
  `BowSets::EnsureMirror()` antes de `EnsureChosenBowInInventory()`.
- **HUD com o arco ativo fora do inventário** (Edge Cases): hoje a HUD mostra o arco do espelho sem olhar o inventário.
  `HudState::OnFrame` passa a checar a disponibilidade do arco ativo (`IsBowCopyAvailable`) a cada 250 ms e em cada
  `TESContainerChangedEvent` do arco (o sink de contagem da HUD já existe), e trata o arco indisponível como "sem arco":
  a HUD some (salvo `ShowWithoutItems`) e volta quando o arco volta ao inventário.

**Alternativas consideradas**: trocar todos os leitores para lerem o conjunto ativo direto. Mais mudanças, mais risco
no modo arco, que a spec manda não mudar (FR-029).

## R2. Identidade da cópia exata do arco em conjuntos não ativos (FR-001, FR-006)

**Decisão**: cada conjunto guarda `bowFormID` + `bowUniqueID`, como o arco escolhido de hoje. Ao colocar um arco num
conjunto qualquer, o mod garante uma `ExtraUniqueID` na cópia (a mesma rotina de hoje, `ResolveUniqueID`, exposta como
`BowState::EnsureUniqueID(base, extra)`). Para ativar ou mostrar o conjunto, `FindLiveExtraByUniqueID` acha a cópia.

- `uniqueID == 0` (arco que só existe no container base do ator, sem `ExtraDataList`): vale qualquer cópia do mesmo
  `formID`, como `LoadChosenBow` faz hoje.
- **Disponível** = o `formID` está no inventário e, com `uniqueID != 0`, a cópia com esse ID existe. Uma cópia
  indisponível deixa a fatia da roda apagada e não escolhível (Edge Cases).

**Por quê**: o mesmo mecanismo já validado para o arco escolhido (spec 006) e para saves antigos.

## R3. Gravação no save: `SaveBows.json` versão 4 (FR-004, FR-008)

**Decisão**: continua o `SaveBows.json` por save (a chave é o nome do `.ess`). A entrada de cada save passa a ser:

```json
{ "bow": 1234, "bowUniqueID": 5, "arrow": 4321,
  "sets": [ { "bow": 1234, "bowUniqueID": 5, "arrow": 4321 }, { "bow": 0, "bowUniqueID": 0, "arrow": 0 }, ... ],
  "active": 0 }
```

- `sets` tem sempre 8 entradas na escrita (conjuntos além de N também são gravados, FR-005).
- `bow`, `bowUniqueID`, `arrow` no nível de cima continuam sendo escritos com o conjunto ativo. Custa nada e deixa um
  save novo carregar com o par ativo na versão anterior do mod (não é exigido: a spec não garante volta).
- Leitura: com `sets`, usa `sets` e `active` (fora de `0..7` vira 0; listas menores completam com vazios, maiores são
  cortadas). Sem `sets` (versão 3 ou anterior), o par de cima vira o conjunto 1, ativo (FR-008).
- `"version": 4` no arquivo.

Detalhes em [contracts/savebows-json.md](contracts/savebows-json.md).

**Alternativas consideradas**: o cosave do SKSE. Seria uma migração de armazenamento inteira, fora do escopo; o JSON
por save já funciona e já trata apagar saves.

## R4. Número de conjuntos (N) e conjunto ativo fora de N (FR-002, FR-005, FR-027)

**Decisão**: `BowConfig::setCount` (atomic, `1..8`, padrão 4) no `IntegratedBow.ini`, seção nova `[Sets]`, chave
`Count`. A aba General ganha um controle de 1 a 8. Valor fora da faixa no ini é trazido para o limite mais próximo e o
log registra uma vez.

A aba roda na thread do SKSE Menu Framework; os conjuntos são da thread principal. A aba só grava o número. A cada
frame, `BowSets::OnFrame()` compara o número com o último visto; quando muda e o ativo ficou além de N, o ativo passa a
ser o primeiro conjunto visível com arco (ou o 1) e o espelho é refeito (FR-005). O mesmo teste roda no load.

## R5. Abrir a roda com o modo arco ativo: saída e restore (FR-023 a FR-026)

**Decisão**: a hotkey do popup, fora de menus com o modo arco ativo (ou entrando, ou com a saída agendada), chama
`BowModeController::ExitForWheel()`:

1. `AutoAttackController::BeginCancel()`: o mesmo cancelamento sem disparo de um ataque durante o modo segurar
   (spec 004, FR-016). Um arco puxado solta a corda sem flecha sair (FR-025). **Puxada manual** (modo apertar ou
   smart, ou auto draw desligado: o jogador segura o botão de ataque): `BeginCancel` não age, porque o auto ataque não
   está no controle. Nesse caso, com o estado de ataque do jogador em `kBowDraw`, `kBowAttached` ou `kBowDrawn`, o mod
   manda uma soltura **suprimida** pelo `AttackDelivery` (`AttackPhase::Release`, `AttackOrigin::Cancel`,
   `suppressRelease = true`, o mesmo comando que `BeginCancel` usa) e marca os botões de ataque físicos como
   **consumidos** na roda: a soltura deles não chega ao jogo (sai de `passRelease`), senão a flecha sairia ao soltar.
2. `CancelPostExitAction("wheel")`.
3. Modo ativo e sem saída agendada: `ScheduleExitBowMode(!IsBowEquipped(), 0)`, a mesma saída do modo apertar. Saída já
   agendada (atraso do modo segurar): o atraso cai para 0. Com o arco ainda sendo equipado (entrada), a saída espera o
   equipar terminar (no máximo `waitEquipMax`, 3 s) e então restaura. É a "interrupção" de FR-024: o modo não chega a
   ficar ativo para o jogador, e o equipamento volta.
4. `suppressUntilReleased` da hotkey de ativação: segurar a ativação no modo segurar não reativa o modo (FR-026).

A saída segue `ExitBowMode(ExitReason::Normal)`: fora de combate guarda a arma e restaura depois do sheathe; em combate
restaura na hora. É "o mesmo restore de uma saída normal" (FR-023).

**A roda abre no mesmo frame**, sem esperar a restauração terminar (ela pode levar a animação de guardar a arma). Para
que trocar de conjunto nesse meio-tempo não desequipe o arco errado, a restauração deixa de ler o espelho e passa a ler
o que o modo **equipou de fato** (R6). A spec (FR-023) foi ajustada com essa precisão.

**Alternativas consideradas**:

- Esperar a restauração terminar antes de abrir a roda: a roda demoraria até a animação de guardar acabar, com o
  jogador segurando a hotkey e nada na tela.
- `ForceImmediateExit()`: não devolve o equipamento (é a saída da transformação em lobisomem).
- `CompleteExit(ExitReason::AttackOrBlock)`: restaura sem guardar a arma, diferente de uma saída normal.

## R6. A restauração usa o arco e a flecha que o modo equipou (segurança da troca, FR-012a, FR-023)

**Decisão**: `IntegratedBowState` ganha `modeBow` (`ChosenInstance`) e `modeAmmo` (`TESAmmo*`), gravados em
`EnterBowMode` no momento do `EquipObject`. `RestorePrevWeaponsAndAmmo` usa `modeBow` para desequipar o arco (hoje usa
`chosenBow`) e `modeAmmo` para desequipar a flecha preferida (hoje usa `GetPreferredArrow()`), e limpa os dois no fim.

**Por quê**: a spec 006 trava a troca (FR-004a) porque a saída desequipa o arco do espelho. Com a roda, a troca pode
acontecer entre o pedido de saída e o restore. Ler o que foi equipado elimina o problema na raiz. A trava de FR-004a
continua no popup e no Quick Choose (FR-012a), sem mudança.

**Trava da roda**: a escolha na roda só é aplicada quando `!IsUsingBow() && !IsEquipingBow()`. Se o jogador soltar a
hotkey antes disso (a saída ainda esperando o equipar), o conjunto escolhido fica **pendente** e é aplicado no primeiro
frame em que a condição vale (FR-017). A saída termina em no máximo `waitEquipMax` (3 s) mais a animação de guardar,
então não há descarte por tempo. Uma escolha nova na roda substitui a pendente; load e novo jogo a limpam.

## R7. Entrada da roda fora de menus (FR-013 a FR-020)

**Decisão**: um filtro próprio, `Wheel::FilterEvents`, no hook de PollInputDevices, **antes** de
`ProcessSpecialEvents`/`FilterBowEvents`, com a roda aberta:

| Entrada | Com a roda aberta |
| --- | --- |
| Movimento do mouse | removido; move o ponteiro virtual da roda |
| Analógico direito | removido; aponta a roda |
| Analógico esquerdo, WASD, pular, correr, agachar e qualquer outra tecla | passa para o jogo |
| Botões do mouse, gatilhos (LT/RT), botões de ataque e bloqueio | removidos (o personagem não ataca) |
| Teclas da hotkey do popup | removidas; soltar uma tecla do combo que abriu a roda escolhe e fecha |
| Teclas da hotkey de ativação | removidas |
| `Esc` / `Y` (Triângulo) | removidos; fecham a roda sem escolher (Esc não abre o diário) |

**Soltar teclas**: uma tecla cujo **aperto** chegou ao jogo antes de a roda abrir (por exemplo a primeira tecla de um
combo de 2, ou um ataque já segurado) tem a **soltura** repassada ao jogo, para o jogo não ficar com ela presa. O
filtro guarda, ao abrir, quais códigos já estavam apertados.

**Ponteiro**: o mouse soma o deslocamento num vetor (limitado ao raio do anel); o analógico direito, fora da zona morta
de 0,25, põe o vetor na direção dele. Analógico de volta ao centro mantém a última fatia (soltar a hotkey depois ainda
escolhe). A fatia é o setor angular do vetor, com o conjunto 1 no alto, em sentido horário; dentro da zona central
(35% do raio interno) não há fatia (FR-015: soltar no centro não muda nada).

**Hotkeys parecidas fora de menus** (Edge Cases): o resolvedor da spec 006 (`ResolveOwners`) passa a rodar também fora
de menus, só para decidir a roda. A ativação continua no `HotkeyDetector` de hoje (sem nenhum atraso novo, FR-029). No
frame em que a roda abre, o detector recebe `blocked = true` e a ativação ganha `suppressUntilReleased`; com os dois
combos iguais, vale a roda. Quando a ativação é a mais longa (popup `H`, ativação `Shift + H`), o resolvedor faz a roda
esperar até 0,3 s pela ativação, como no inventário.

**Por quê** separado do `PopupInput`: o popup consome tudo e usa cursor de tela; a roda deixa o movimento passar e usa
ponteiro relativo.

## R8. Disposição em anel, comum à roda e ao popup (FR-009, FR-010, FR-014, FR-021)

**Decisão**: uma função pura nova em `HudLayout.h`, `PlaceRing(style, ringScale, offsetX, offsetY, n, screenW,
screenH)`, devolve o centro, o raio do anel e um `Placement` (centro do arco, centro da flecha, raios) por conjunto.

- O par (arco + flecha) usa a geometria da HUD (`arrowOffsetX/Y`), escalada pela escala do popup ou da roda.
- Posição do conjunto `i`: ângulo `-90° + i·360°/n` (o 1 no alto, sentido horário).
- Raio do anel: o menor que separa pares vizinhos com folga de 15%: `R = max(extent, 1.15·extent / (2·sin(π/n)))`,
  onde `extent` é a diagonal da caixa do par. Com `n = 1`, `R = 0` e o par fica no centro (igual ao popup de hoje).
- Popup: `HitRing` devolve `(conjunto, elemento)` sob o cursor, testando a flecha antes do arco (como `HitElement`).
- Roda: `SliceAt(vetor, n, zonaMorta)` devolve o conjunto do setor.

As dicas do popup ficam embaixo do anel; as da roda também. O centro da roda mostra o nome do arco e da flecha da fatia
apontada.

## R9. O que a roda e o popup desenham: `SetsSnapshot` (FR-009, FR-014)

**Decisão**: o Present não toca em formulários (spec 005, R7). O thread principal publica um `SetsSnapshot` com até 8
`SetView` (ícone e tipo do arco, ícone, tipo e quantidade da flecha, disponível, vazio, nomes) **só enquanto o popup ou
a roda estão abertos ou em prévia**. Ícones vêm da mesma resolução da HUD (`ResolveIcon`, com cache por `formID`);
quantidades e disponibilidade são lidas ao abrir e a cada 250 ms (o mesmo ritmo da contagem da HUD).

**Por quê**: oito buscas no inventário por frame seriam desperdício; a HUD já usa 250 ms como rede de segurança.

## R10. Estilo da roda: seção `[Wheel]` (FR-021, FR-022)

**Decisão**: `IntegratedBow_Styles.ini` ganha `[Wheel]` com `Scale`, `OffsetX`, `OffsetY`, `HighlightColor`,
`HoverFillColor`, `BackdropColor`, como `[Popup]`, mais `ActiveColor` (o anel que marca o conjunto ativo), que também
entra em `[Popup]`. A aba HUD ganha a seção "Roda" com prévia, como a do popup. Sem o Wheeler, as dicas ficam em texto,
como no popup (spec 006). Detalhes em [contracts/wheel-style-ini.md](contracts/wheel-style-ini.md).

**Padrões**: `Scale = 1.2` (a roda mostra até 8 pares: o 1,6 do popup ficaria grande demais com 8),
`BackdropColor = 0x40000000` (mais claro que o popup: o jogo continua correndo atrás da roda).

## R11. Testes

**Decisão**: como nas specs 005 e 006, sem testes automatizados (não há projeto de testes no repo). A lógica nova pura
(`PlaceRing`, `HitRing`, `SliceAt`, a leitura do JSON v3/v4, a escolha do ativo ao reduzir N) fica em headers ou
funções sem tipos do jogo, prontas para teste. A validação é a [quickstart.md](quickstart.md) na build debug, com os logs
`[Sets]` e `[Wheel]`.
