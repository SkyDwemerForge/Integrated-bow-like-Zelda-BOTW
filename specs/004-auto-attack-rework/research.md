# Research: rework do auto ataque com entrega direta e confirmação pelo jogo

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-10

Leitura do código na branch `003-fix-hold-exit-attack-block` (trabalho da 003 ainda não commitado), dos headers do
CommonLibSSE NG em `extern/CommonLibVR-ng/include/RE` e do mod SkipEquipAnimation (`D:\repositorios\SkipEquipAnimation`,
`src/hook.cpp`). Cada item segue o formato Decisão / Motivo / Alternativas. Itens marcados **[verificar no cenário 0]**
são premissas que o primeiro passo da implementação (US1, só observação) confirma no jogo antes de qualquer mudança de
comportamento. Itens marcados **[verificar no cenário 1]** dependem da entrega direta e são confirmados na primeira
validação da US2. Todos foram confirmados (cenário 0 e cenário 1, 2026-12-10); o detour da T020 (plano B) é a decisão
em vigor da R5.

## Fluxo atual (referência)

1. Hook de `PollInputDevices` ([Hooks.cpp](../../src/Hooks.cpp)): `UpdateBowInputState` → `HandleCaptureEvents` →
   `ProcessSpecialEvents` → `FilterBowEvents` → `ProcessBowLogic` → `DrainBowDeferredEvents` → `FlushSyntheticInput`
   → despacho original do jogo.
2. Auto ataque ([ModeController.cpp](../../src/input/ModeController.cpp)): `StartAutoAttackDraw` coloca um
   `ButtonEvent` "Right Attack/Block" (mouse, idCode 0, valor 1) na fila sintética; `PumpAttackHold` reenvia a cada
   quadro com `heldSecs` crescente; um vigia de 400 ms (`attackHold_.watchdogAtMs`) solta e aperta de novo até 6 vezes
   se `arrowAttach` não chegar; `StopAutoAttackDraw` envia o soltar (valor 0).
3. Ação depois da saída (spec 003): `PumpPostExitAction` espera o equipamento anterior (`IsPostExitEquipmentReady`) e
   envia toque (`Tap`) ou espelho do botão (`Mirror`) por `SendPostExitButton`, também pela fila sintética.
4. Anotações: `PlayerAnimGraphProcessEventHook` (vfunc 1 de `VTABLE_PlayerCharacter[2]`) chama `HandleAnimEvent` →
   `OnAnimEvent` (`EnableBumper`, `WeaponSheathe`, `bowReset`, `arrowAttach`).
5. Replay (spec 002): `ReplayState` reenvia pela fila sintética os eventos **reais** do jogador retidos enquanto a
   hotkey exclusiva é decidida.

## R1. Ponto de entrega: `AttackBlockHandler`

**Decisão**: o mod entrega seus comandos chamando `CanProcess` e depois `ProcessButton` do
`PlayerControls::GetSingleton()->attackBlockHandler`, com `&PlayerControls::data` como `PlayerControlsData`. O evento
é um `ButtonEvent` do próprio mod, criado uma vez por mão com `ButtonEvent::Create` e reaproveitado (valor e
`heldDownSecs` reescritos a cada entrega). Ele nunca entra na fila de input, e por isso ninguém mais o libera.

**Motivo**: é o componente que transforma o botão em ação de combate e aplica as regras do jogo (stamina, flechas,
power attack): FR-001 e FR-003. `PlayerInputHandler::ProcessButton` do CommonLib já usa `REL::RelocateVirtual` com
`VersionShift`, então o índice certo do vfunc (0x04 no SE e AE 1.6, 0x06 no AE 1.7.99+) é resolvido sem código por
edição. Os campos do handler (`heldLeft`, `heldRight`, `heldTimeMs`) têm acessores versionados
(`GetStateData`, `GetRuntimeData`), úteis só para o log.

**Dispositivo do evento**: mantém mouse (idCode 0 para "Right Attack/Block", 1 para "Left Attack/Block"), como hoje. O
handler resolve pelo `userEvent`. **Confirmado no cenário 1 (2026-12-10)**: o mesmo comando, entregue direto, funciona
com o jogador no controle (9 de 9 entradas no controle armaram e dispararam).

**Alternativas**: chamar a ação direto (`TESActionData` + `Process`), rejeitada na spec (perde as regras vanilla e a
compatibilidade com quem altera o handler); fila global, removida pela FR-018.

## R2. Momento da entrega

**Decisão**: todos os comandos do quadro são entregues em `ProcessBowLogic`, dentro do hook de `PollInputDevices`,
**antes** de chamar o despacho original. A ordem no quadro fica: filtrar eventos reais → entregar comandos do mod →
despacho dos eventos reais.

**Motivo**: o hook roda na thread principal, no mesmo ponto em que o jogo processa input. Entregar antes do despacho
mantém a ordem de hoje (a fila sintética ia na frente dos eventos reais) e garante que o comando e a confirmação
síncrona (R5) acontecem no mesmo quadro.

**Alternativas**: entregar depois do despacho. Rejeitada: inverte a ordem em relação aos eventos reais que sobram, sem
ganho.

## R3. Condições checadas antes de entregar (FR-002)

**Decisão**: antes de cada entrega, nesta ordem; a primeira que falhar vira o motivo de "não entregue":

| Checagem | Motivo no log | Tipo |
|---|---|---|
| `PlayerControls`, handler ou jogador nulos | `handler-unavailable` | permanente |
| `!attackBlockHandler->IsInputEventHandlingEnabled()` | `handler-disabled` | permanente |
| `!ControlMap::GetSingleton()->IsFightingControlsEnabled()` | `fighting-disabled` | permanente |
| `InputGate::IsInputBlockedByMenus()` (já existe) | `menu` | permanente |
| `UI::GetSingleton()->GameIsPaused()` | `paused` | permanente |
| `!attackBlockHandler->CanProcess(ev)` | `cannot-process` | permanente |

**Motivo**: o `PlayerControls` só repassa eventos aos handlers quando os controles de combate estão ligados e não há
menu bloqueando; a chamada direta pula esse filtro, e a FR-002 exige repeti-lo. "Permanente" quer dizer "não passa
sozinho": não gera nova tentativa (FR-014).

**Alternativas**: confiar no `CanProcess`. Rejeitada: ele só olha o evento, não o estado dos controles.

## R4. Sinal de botão segurado (FR-004)

**Decisão**: enquanto o arco estiver armado pelo mod, a entrega repete o comando "segurar" a cada quadro (valor 1,
`heldDownSecs` crescente), pelo caminho direto. Um soltar só é entregue para disparar (hotkey solta) ou dentro do
escopo de cancelamento (R6).

**Motivo**: o input real gera um evento de segurar por quadro, e o handler mede o tempo por ele (`heldTimeMs`,
decisão de power attack). Sem esse sinal, o comportamento do handler com o arco armado não está documentado. Esta feature **não** verifica se o
sinal é dispensável: o bombeamento continua, e testar a retirada dele (por exemplo, observando
`UpdateHeldStateActive`) fica para uma feature separada.

**Alternativas**: chamar só `SetHeldStateActive(true)`. Rejeitada por agora: depende de um detalhe interno não
verificado.

## R5. Observação da ação (`BGSAction`)

**Decisão (em vigor desde o cenário 0)**: detour na função de executar ação `RELOCATION_ID(40551, 41557)` (a usada por
mods como TDM), instalado com `Hook::stl::write_detour`. O thunk chama o original sempre, depois registra, só se
`source` for o jogador: a ação (`action`, mapeada para nome pelas entradas `kActionRightAttack`, `kActionRightRelease`,
`kActionLeftAttack`, `kActionLeftRelease`, `kActionRightPowerAttack`, `kActionLeftPowerAttack`, `kActionDualAttack` do
`BGSDefaultObjectManager`, ou o FormID quando for outra), o retorno (`bool`), `animEvent` e `result` (de
`ActionOutput`). Para outros atores o thunk só compara um ponteiro e sai (FR-011).

**Ligação com o comando (FR-006)**: um escopo de entrega (`DeliveryScope`, RAII) guarda o id do comando enquanto
`ProcessButton` roda. A ação vista dentro do escopo é `in-scope`. Sem escopo, uma ação do jogador do tipo esperado
pelo último comando ainda pendente, vista até o fim do quadro seguinte, é `linked-late`; qualquer outra é `unlinked`
(input real ou outro sistema). Um comando cujo escopo termina sem ação e sem ação `linked-late` até o fim do quadro
seguinte fica com resultado "nenhuma ação tentada".

**Resultado do cenário 0 (2026-12-10, AE 1.7.104)**:
- (a) **Não**: as ações de ataque do jogador **não** passam pelo vfunc `TESActionData::Process` (vfunc 0x05 de
  `VTABLE_TESActionData[0]`), que era a decisão original. Com ataques de arco e de espada, o vfunc só viu 4 ações
  `0x000489F1` recusadas, durante o golpe da espada. Na segunda rodada, com o vfunc e o detour instalados juntos, o
  detour viu essas mesmas 4 e todas as outras: `RightAttack` (`anim=bowAttackStart` no arco, `attackStart` na
  espada), `RightRelease` (`attackRelease`), `RightPowerAttack`, `WeapEquip`, `Unequip`, viradas e passos. O vfunc é
  chamado dentro da função do detour, então foi removido (T020).
- As ações do input real aparecem como `src=real`: rodam **dentro** do repasse dos eventos de input
  (`PollInputDevices`), na mesma thread e de forma síncrona. É um bom sinal para (b).
- (b) **Confirmado no cenário 1 (2026-12-10)**: com a entrega direta, toda ação do mod acontece dentro do
  `ProcessButton` (`link=in-scope`); nenhuma `linked-late`.

**Motivo**: é a função que executa a ação para qualquer origem (input, IA, scripts, outros mods), e o cenário 0
mostrou que ela vê todas as ações do jogador. Um detour reescreve o início da função, mas é o mesmo mecanismo já usado
pelo mod em `EquipObject`/`UnequipObject`. Como os outros detours, falha ao carregar se a Address Library não tiver o
id (spec, Assumptions).

**Alternativas**: hook de vtable em `TESActionData::Process` (a decisão original, porque só troca um ponteiro).
Rejeitada pelo cenário 0: não vê as ações de ataque.

## R6. Cancelar o disparo sem soltar a flecha (FR-016)

**Decisão**: o cancelamento entrega ao handler o comando "soltar" dentro de um escopo de supressão
(`DeliveryScope` com `suppressRelease = true`). No hook de ação (detour da R5), uma ação `ActionRightRelease` (ou
`ActionLeftRelease`) do jogador vista **dentro desse escopo** não chama o original: o thunk devolve `false` e registra
`suppressed`. Em seguida o mod pede a saída do modo arco; a troca de arma interrompe a animação de arco armado.

**Motivo**: o handler precisa receber o soltar para limpar o próprio estado (`heldRight`, `heldStateActive`); se não
receber, o próximo clique real com a arma anterior começa com o handler achando que o botão ainda está segurado. Mas o
soltar vira `ActionRightRelease`, que dispara a flecha. Bloquear só essa ação, só dentro do escopo do comando de
cancelamento do próprio mod, limpa o handler e impede o disparo. Fora desse escopo o hook nunca muda o resultado
(FR-010).

**Alternativas**:
- Escrever direto em `heldRight`/`heldStateActive` do handler. Rejeitada: grava estado interno do jogo, sem garantia
  de que é todo o estado que o soltar limpa.
- Entregar o soltar depois que o arco sair da mão. Rejeitada: o soltar chegaria com a arma anterior na mão e poderia
  virar uma ação dela.
- Não entregar o soltar. Rejeitada pelo motivo acima.

**Impacto na spec**: a FR-010 recebeu a exceção explícita para esse soltar (ver plan.md, Complexity Tracking).

**Menu (cenário 2, 2026-12-11)**: com o arco armado, abrir um menu leva a `Idle`, mas a entrega do soltar é recusada
pela própria checagem de menu da R3 (`result=not-delivered reason=menu`), e o handler ficava "segurando". Junto disso,
a soltura da hotkey durante o menu era descartada (comportamento anterior, da `main`). 1ª correção: o soltar ficava
devido e saía com supressão ao fechar o menu (`auto owed-release`), e a soltura da hotkey valia ao fechar
(`mode release-over-menu`). O teste mostrou que o soltar com supressão limpa o handler, mas **não desfaz a animação de
arco armado**: o arco ficava armado até a troca de arma da saída. Decisão final: o menu **pausa** o controle (nada é
entregue, os limites de segurança não contam o tempo do menu), e ao fechar ele segue com a hotkey como estiver; solta
durante o menu, dispara ao fechar. O `owed-release` ficou para as saídas que ainda limpam o handler com um menu aberto
(carregar save pelo menu, troca de modo). O `release-over-menu` continua valendo.

## R7. Observação dos eventos do grafo (`NotifyAnimationGraph`)

**Decisão**: hook do vfunc 0x01 de `VTABLE_PlayerCharacter[3]` (`IAnimationGraphManagerHolder`), como no
SkipEquipAnimation (validado lá no commit `d242488`). O thunk chama o original sempre e registra evento, retorno e
origem: `mod(<cmd>)` se dentro de um `DeliveryScope`, `real` se dentro da execução de uma ação do jogador (R5) fora de
escopo, e `external` nos outros casos (equipar, guardar arma, scripts, outros mods).

**Motivo**: complementa a R5. Mostra eventos que não passam por ação e se o grafo aceitou cada um (FR-007). Como é a
vtable do `PlayerCharacter`, só o jogador passa por ali.

**Alternativas**: nenhuma melhor; é o ponto de entrada do grafo para o holder.

## R8. Observação dos clips (`hkbClipGenerator`)

**Decisão**: hooks de `Activate` (0x04) e `Deactivate` (0x07) de `VTABLE_hkbClipGenerator[0]`. **Não** fazer hook de
`Update` (0x05). O ator vem do contexto como no SkipEquipAnimation (`BShkbAnimationGraph` em `character - 0xC0`,
campo `holder`). Para outros atores o thunk sai logo depois de comparar o ponteiro.

**Motivo**: a FR-008 pede começo e fim de cada animação; isso é `Activate` e `Deactivate`. `Update` roda para todo clip
de todo ator a cada quadro e seria o maior custo do mod (FR-011, SC-008). O fim de um clip de equipar é um sinal de
mudança de estado (R11). Clips acelerados pelo SkipEquipAnimation passam por `Activate` e `Deactivate` normalmente
(lá o `Update` é que é encurtado), então um clip que termina quase na hora é tratado como terminado, não como
interrompido.

**Convivência com o SkipEquipAnimation**: os dois mods trocam os mesmos slots de vtable (`write_vfunc` guarda o
ponteiro anterior). Qualquer ordem de carga funciona desde que cada thunk sempre chame o anterior, o que os dois fazem
(FR-010).

**Alternativas**: observar `Update` para medir progresso do clip. Rejeitada pelo custo; o progresso vem do estado de
ataque e das anotações.

## R9. Anotações (sink existente)

**Decisão**: o sink atual continua; `HandleAnimEvent` passa a gravar a anotação na fila de observações (R10) além de
chamar `OnAnimEvent`. Duplicatas da mesma anotação no mesmo quadro (as duas câmeras) contam uma vez (FR-009).

**Motivo**: o sink já recebe só o jogador e já é usado. A deduplicação por (tag, quadro) é suficiente para o controle;
o rastro da build debug mostra as duas linhas com a origem, para diagnóstico.

## R10. Threads e fila de observações

**Decisão**: os observadores (R5, R7, R8, R9) não mexem no estado do controle. Cada um grava uma entrada numa fila de
observações (`ObservationQueue`, protegida por mutex, capacidade fixa com descarte do mais antigo e contador de
descartes no log). O controle lê a fila uma vez por quadro em `ProcessBowLogic`, dentro do hook de input. A ligação com
o comando (escopo) é lida no momento da observação por variáveis `thread_local`.

**Resultado do cenário 0 (2026-12-10, AE 1.7.104)**: não existe uma thread principal fixa. O trabalho de cada quadro,
o hook de input incluído, roda numa de 6 threads de um grupo, que muda quase a cada quadro (323 trocas em 379 quadros
com observações). Dentro de um quadro, as observações saem quase sempre da mesma thread do hook de input (em 28 dos 379
quadros houve duas threads, na virada de quadro). Por isso:
- `main=` no rastro passa a significar "a thread que rodou o hook de input deste quadro", e cada linha traz `tid=`;
- a fila com mutex é necessária (escritores em várias threads), como já previsto;
- o controle continua correto: `ProcessBowLogic` roda um quadro de cada vez (nunca em paralelo consigo mesmo), mesmo
  mudando de thread entre quadros. Nada do controle pode depender de `thread_local` entre quadros;
- as ações do input real rodam na mesma thread e dentro do repasse do input (R5), então o `DeliveryScope` por
  `thread_local` deve ligar as ações da entrega direta (R5b, cenário 1).

**Motivo**: `Activate`/`Deactivate` de clips e os eventos de grafo podem rodar em outra thread (o SkipEquipAnimation
registra `mainThread=` no rastro justamente por isso). Centralizar a leitura em `ProcessBowLogic` evita corrida no
controle.

**Alternativas**: tratar tudo direto no thunk. Rejeitada: o controle vive em `ProcessBowLogic`.

## R11. Máquina de estados e novas tentativas (FR-012 a FR-015)

**Decisão**: o Auto Attack vira um controlador próprio (`AutoAttackController`), com os estados do
[data-model](data-model.md). Transições só por observação. Recusas:

| Resultado observado | Classificação | O que o controle faz |
|---|---|---|
| não entregue (R3) | permanente | não tenta de novo; espera o jogador (hotkey) |
| nenhuma ação tentada, e o grafo indica troca de arma (`IsEquipping`/`IsUnequipping`), arma não sacada ou clip de equipar ativo | passageiro | espera um sinal de mudança de estado |
| sem munição que a arma aceite: `GetCurrentAmmo()` nulo, ou virote com arco, ou flecha com besta (cenário 1, 2026-12-10: o jogo devolve `RightAttack -> refused`, não "nenhuma ação", e nenhum sinal faz passar) | permanente | checado antes do Press: não entrega nada, `auto WaitingBow -> Idle why=no-ammo`; se aparecer depois do Press, recusa ou nenhuma ação também viram `no-ammo` |
| ação recusada (a função de ação devolveu `false`) | passageiro | espera um sinal de mudança de estado |
| ação aceita | sucesso | avança de estado |

**Sinais de mudança de estado** (cada um libera uma nova tentativa, sem limite de contagem): fim de clip
(`Deactivate`), anotação, evento de grafo aceito, mudança de `GetWeaponState()`, mudança de `GetAttackState()`, troca
de `IsEquipping`/`IsUnequipping` de 1 para 0, e o fim de um estado em que o jogo segura o personagem (`game-hold-end`:
stagger, recuo, derrubado ou kill move). Sem sinal, não há nova tentativa.

**Ação depois da saída** (cenário 3, 2026-12-11): com arma corpo a corpo ou mãos vazias, o handler não chama o
`RightAttack` no Press; ele sai no primeiro evento Hold (`attackStart`, `AttackStartH2HRight`). Com o arco, sai no
Press. O block com escudo é `LeftAttack` (`blockStart`) e termina com `LeftRelease` (`blockStop`), às vezes no Press,
às vezes no primeiro Hold. Por isso um Press da ação depois da saída sem ação ligada ("nenhuma ação") conta como feito;
só `refused` volta a esperar um sinal.

**Jogo segurando o personagem** (cenário 2, 2026-12-11): durante um stagger, o `RightAttack` é recusado, e um stagger
grande passou de 1 s sem nenhum evento observado, o que disparava o limite de segurança e travava o rearmar até soltar
a hotkey. Enquanto `IsStaggered()`, `recoil`, `GetKnockState() != kNormal` ou `IsInKillMove()` valerem, o limite de
armar não corre; o fim desse estado é o sinal `game-hold-end`.

**Limite de segurança (FR-013)**: 1000 ms sem confirmação para armar (`kArmSafetyLimitMs`, em `WaitingBow`, `Arming`
e `Blocked`) e 3000 ms para a ação depois da saída (o `kPostExitReadyTimeoutMs` que já existe). O disparo
(`Releasing`) tem seu próprio limite, `kReleaseSafetyLimitMs = 3000`, porque a recarga da besta faz parte do disparo e
passa de 1 s. Em `WaitingBow`, o tempo recomeça a cada sinal de mudança de estado: sacar o arco depois de uma troca de
arma pode passar de 1 s sem defeito, e o limite só pega a espera parada. Enquanto o jogo estiver sacando
(`kWantToDraw`/`kDrawing`) ou equipando, o limite de `WaitingBow` também não corre: ativar o arco durante a animação
de equipar o escudo (2026-12-11) deixou a arma em `kDrawing` por 2,7 s sem nenhum evento, e o arco só ficou pronto
depois. Atingir o limite leva a `Idle`, registra
`[Trace] auto safety-limit` com o último estado observado, e é tratado como defeito.

**Confirmações usadas**:
- armar aceito: `ActionRightAttack` aceito; armado: `GetAttackState()` em `kBowAttached` ou `kBowDrawn`, ou anotação
  `arrowAttach`;
- disparo: `ActionRightRelease` aceito e `kBowReleased`/`bowReset`;
- nomes vistos no cenário 0: `RightAttack` com `anim=bowAttackStart` (arco) ou `attackStart` (espada);
  `RightRelease` com `anim=attackRelease`; anotações do arco `bowDrawStart`, `arrowAttach`, `arrowRelease`, `bowReset`;
- ruído esperado, que **não** é recusa do comando: com o botão segurado, o handler tenta `RightPowerAttack` e o jogo
  recusa com o arco (visto no mesmo quadro do `arrowAttach`); `RightRelease` recusado depois de um ataque de espada
  sem carga. O controle só olha a ação do tipo esperado pela fase do comando (`Press` → `RightAttack`, `Release` →
  `RightRelease`);
- interrupção (FR-015): sem soltar do mod, `GetAttackState()` volta a `kNone`, ou chega `WeaponSheathe`, ou a arma
  da mão direita deixa de ser o arco. O controle vai para `Idle` sem entregar soltar.

**Besta**: usa os mesmos estados de arco (`kBowDraw` a `kBowFollowThrough`) e a mesma ação de ataque, mas a recarga
acrescenta animações e anotações depois do disparo. **Confirmado no cenário 1 (2026-12-10)**: 12 entradas com besta,
recarga sem recusa e sem interrupção; o disparo (`fired`) é confirmado 60 a 84 quadros depois do soltar aceito, por isso
`Releasing` tem o limite próprio de 3000 ms. O controle trata a recarga como parte de `Releasing` (espera o fim
dela para ir a `Idle`), nunca como recusa nem como interrupção.

**Alternativas**: manter o vigia por tempo com contagem. Rejeitada pela spec (clarificação 3).

## R12. O que sai do código (FR-018)

**Decisão**:
- `MakeAttackButtonEvent` e `DispatchAttackButtonEvent` são apagados; `PumpAttackHold`, o vigia
  (`attackHold_.watchdogAtMs`, `retryCount`) e `kAutoDrawWatchdogMs` também.
- `SendPostExitButton` passa a entregar pelo `AttackDelivery`.
- `SyntheticInput` fica só para o **replay** da spec 002, que reenvia eventos reais retidos do jogador. Não é um
  comando do mod, então não está no escopo da FR-018. Fica registrado em [contracts/attack-pipeline.md](contracts/attack-pipeline.md)
  (garantia G1).

**Alternativas**: mover o replay para o handler também. Rejeitada: o replay cobre qualquer tecla da combinação, não só
ataque, e mudar isso é outra feature.

## R13. Remoção da opção "Cancel hold exit delay on attack" (FR-023)

**Decisão**: remover o campo `cancelHoldExitDelayOnAttackPatch` do `BowConfig`, o checkbox e a dica do menu, as
chaves de texto em `IntegratedBow_Strings.txt`, e a leitura no `Load`. No `Save`, que reabre o INI existente antes de
gravar, apagar a chave (`ini.Delete("Patches", "CancelHoldExitDelayOnAttackPatch")`), para que ela suma do arquivo
sem erro. A condição em `ProcessSpecialEvents` passa a ser "modo Hold com Auto Attack".

**Motivo**: FR-023. Apagar no `Save` evita que o valor antigo fique no arquivo dando a impressão de que ainda conta.

## R14. Peça que não instala (FR-019, removida)

**Decisão (2026-12-11)**: não há checagem de disponibilidade. A versão anterior guardava, por peça (handler, ação,
grafo, clips), se ela estava pronta, deixava o Auto Attack indisponível no menu e tinha a chave de debug
`[Debug] SimulateUnavailablePiece` para testar (cenário 7). O usuário decidiu remover: falha improvável, e o custo
(estado `Unavailable`, menu, textos, chave de debug, cenário de teste) não compensa.

**O que sobra**: as checagens de cada entrega (R3) continuam, então um `attackBlockHandler` nulo dá
`not-delivered reason=handler-unavailable` e o controle não arma. Um ponto de observação que não instale deixa as
confirmações sem chegar, e o limite de segurança encerra a espera. A linha `[EngineObservers] installed ...` no log
diz se os slots de vtable tinham função. Um id que não existe na Address Library continua fatal na carga, como para
todos os hooks do mod.

## R15. Testes

**Decisão**: sem testes automatizados, como nas specs anteriores (não há harness que rode o jogo). A validação é o
[quickstart.md](quickstart.md) na build debug, com o rastro do [contrato](contracts/debug-trace.md). Compilar release
e debug sem erros e sem avisos novos é o portão de compilação.
