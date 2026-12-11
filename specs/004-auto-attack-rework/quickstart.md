# Quickstart: validar o rework do auto ataque

**Feature**: [spec.md](spec.md) | **Contracts**: [attack-pipeline.md](contracts/attack-pipeline.md),
[debug-trace.md](contracts/debug-trace.md), [menu-ini.md](contracts/menu-ini.md) | **Data model**:
[data-model.md](data-model.md)

## Pré-requisitos

- Build **debug** instalada no MO2 (`D:\ModdingSkyrim\MO2\mods\INTEGRATEDBOW\SKSE\Plugins`). Compile a debug por último
  ou copie `build\debug\INTEGRATEDBOW.dll` e `.pdb` para lá; o Ninja não copia se não houve recompilação.
- No menu do mod: modo **Hold**, **Auto draw arrow** ligado, **Sheathed delay** de **1,5 s**.
- Arco escolhido e flechas; no inventário: espada de uma mão, escudo, arma de duas mãos, uma besta com virotes.
- Mouse e um controle conectados.
- Log: `C:\Users\igora\OneDrive\Documentos\My Games\Skyrim Special Edition\SKSE\INTEGRATEDBOW.log`. Filtrar por
  `[Trace]`.

"Armar" = segurar a hotkey até a flecha estar na corda. "Atirar" = armar e soltar a hotkey.

## Cenário 0: só observação (portão da US1, antes de trocar a entrega)

Com a observação instalada e a entrega **de hoje** (fila sintética):

1. Atirar 5 vezes com o mouse e 5 com o controle.
2. **Esperado**: para cada armar e cada disparo, o rastro mostra `action RightAttack`/`RightRelease -> accepted`,
   `notify` do evento escolhido, `clip activate` de uma animação de arco e `anno 'arrowAttach'`.
3. Fora do modo arco, atacar com a espada usando o mouse real.
4. **Esperado**: `action RightAttack ... src=real` e os `notify`/`clip` correspondentes.
5. Guardar e sacar a arma.
6. **Esperado**: `notify` marcados `src=external`.

**Respostas que o cenário 0 precisa dar** (anotar na research antes de seguir):

| Pergunta | Onde olhar | Se a resposta for "não" |
|---|---|---|
| As ações do input real passam pelo `TESActionData::Process`? (R5a) | passo 4 | trocar o hook de ação pelo plano B (detour), sem mudar o resto |
| A ação acontece dentro da entrega? (R5b) | **respondida no cenário 1** (T036), com a entrega direta: `link=in-scope` | manter `linked-late` como caminho normal e revisar a janela |
| Nomes reais de `animEvent` do arco | passo 2 | – (só registrar) |
| Clips e eventos de grafo fora da thread principal? (R10) | campo `main=` | – (a fila já cobre os dois casos) |
| O comando com dispositivo mouse funciona com o jogador no controle? (R1) | **respondida no cenário 1** (T036), metade do controle | usar o dispositivo do último input real |

## Cenário 1: Auto Attack confiável (US2; SC-001, SC-002, SC-004)

1. Atirar 25 vezes com o mouse e 25 com o controle. Em 10 delas, entrar no modo arco logo depois de trocar de arma.
   Em 6 delas (3 no mouse, 3 no controle), usar a **besta** como arma escolhida.
2. **Esperado**: o arco arma nas 50 (aceita-se 1 falha), uma flecha ou virote por disparo, nenhum disparo depois do fim
   do modo arco. Com a besta, a recarga termina sem `auto interrupted` e sem recusa.
3. No rastro: toda linha `auto retry` vem logo depois de um sinal; nenhuma `auto safety-limit`.
4. **SC-004**: para cada armar e cada disparo, anotar a diferença em quadros (`f=`) entre a observação que confirma
   (`action ... accepted`, `anno`, mudança de estado) e a linha `auto <antes> -> <depois>`. **Esperado**: 0 ou 1 em
   todas.
5. Registrar, nas entradas com besta, os estados e anotações da recarga (research R11, "Besta").

## Cenário 2: falhas provocadas (SC-003)

Duas vezes cada:

| Provocação | Esperado no rastro |
|---|---|
| sem flechas (ou virotes equipados com o arco) | `auto WaitingBow -> Idle why=no-ammo`, sem `deliver`; nenhuma nova tentativa até soltar a hotkey |
| controles de combate desligados (console: `DisablePlayerControls`) | `deliver ... not-delivered reason=fighting-disabled` |
| abrir o menu com o arco armado | `auto paused state=Drawn`, nenhum `deliver` durante o menu, `auto resumed state=Drawn` ao fechar. Hotkey ainda segurada: o arco segue armado e soltar dispara (`Drawn -> Releasing`). Hotkey solta durante o menu: `mode release-over-menu` e `Drawn -> Releasing` no mesmo quadro ao fechar; a flecha sai e o modo arco sai depois do delay |
| levar stagger com o arco armado | `auto interrupted cause=...`; nenhum `deliver ... Release` sem supressão |
| trocar de arma pelo favorito com o arco armado | `auto interrupted cause=bow-gone` |

Passos extras (uma vez cada; não contam para o SC-003):

| Situação | Esperado |
|---|---|
| trocar a câmera (1ª ↔ 3ª pessoa) com o arco armado | o arco continua armado; nenhum `auto interrupted`; soltar a hotkey dispara uma vez |
| salvar com o arco armado e carregar esse save | depois de carregar, `auto` em `Idle`, nenhum comando pendente; segurar a hotkey arma normalmente |
| montar a cavalo e tentar armar | o jogo decide; se recusar, `auto` não fica preso (sem `safety-limit` repetido) |

## Cenário 3: clique real com o arco armado (US3; SC-006)

Com espada e escudo como equipamento anterior:

1. Armar e, com a hotkey ainda segurada, clicar em ataque. Repetir 10 vezes.
2. **Esperado**: nenhuma flecha sai; o modo arco termina; a espada volta e ataca. No rastro: `cancel source=R`,
   `deliver ... origin=Cancel suppress=1`, `action RightRelease -> suppressed`, depois `[GraceCancel] press ... cmd=<id>`
   e `action RightAttack -> accepted` (com arma corpo a corpo ela vem no primeiro `phase=Hold origin=PostExit`, não no
   Press). Block: `LeftAttack -> accepted anim=blockStart`, depois `LeftRelease -> accepted anim=blockStop`.
3. Repetir 10 vezes com block: o escudo levanta enquanto o botão estiver segurado; um toque só cancela.
4. Ainda segurando a hotkey depois do cancelamento: o modo arco **não** volta. Soltar e apertar de novo: volta.
5. Clicar em ataque enquanto o arco ainda está sendo equipado: mesmo resultado do passo 2.
6. Com o arco armado, soltar a hotkey e clicar em ataque **ao mesmo tempo** (5 vezes). **Esperado**: o clique vence
   sempre que os dois chegam no mesmo quadro: no rastro, `cancel` aparece antes de qualquer `deliver ... Release`
   sem supressão, e nenhuma flecha sai nesses casos.

## Cenário 4: período de graça (US3; SC-005)

Repetir os cenários 1 a 6 do [quickstart da spec 003](../003-fix-hold-exit-attack-block/quickstart.md), sem o passo de
ligar a opção (ela não existe mais). **Esperado**: resultados iguais ou melhores que os da 003; as linhas
`[GraceCancel] press` trazem `cmd=` e uma `action ... accepted` correspondente.

## Cenário 5: SkipEquipAnimation e edições do jogo (SC-007)

Repetir os cenários 1 e 3 em quatro combinações: SE 1.5.97 e AE, cada um com e sem o SkipEquipAnimation (com o Skip
Equip Animation dele ligado). **Esperado**: mesmos resultados nas quatro; com o SkipEquipAnimation, os clips de
equipar aparecem como `activate` seguido de `deactivate` curto, sem `auto interrupted`.

## Cenário 6: INI antigo (FR-023)

1. Fechar o jogo, colocar `CancelHoldExitDelayOnAttackPatch=false` em `[Patches]` no `IntegratedBow.ini`.
2. Abrir o jogo e repetir o cenário 3, passo 1. **Esperado**: o cancelamento acontece (a chave é ignorada).
3. Mudar qualquer opção no menu (para gravar o INI). **Esperado**: a chave sumiu do arquivo.
4. **Esperado no menu**: a opção "Cancel hold exit delay on attack" não aparece.

## Cenário 8: desempenho (SC-008)

Build **release**, sem e com o rework, mesma cena de combate com pelo menos 10 personagens lutando por 2 minutos.
Medir FPS médio e mínimo com a ferramenta de sempre. **Esperado**: sem diferença mensurável. O log da release não
tem linhas `[Trace]`.
