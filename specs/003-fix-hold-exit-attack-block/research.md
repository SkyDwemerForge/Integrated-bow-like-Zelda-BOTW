# Research: ataque e block durante a saída do modo Hold

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-09

Leitura do código em `main` (`6e1c80e`) e do histórico (`c1a36a8`, `08f6e5e`, `a7e8ea8`). Cada item segue o formato
Decisão / Motivo / Alternativas.

## Fluxo atual (referência)

1. Hook de `PollInputDevices` ([Hooks.cpp](../../src/Hooks.cpp)): `ProcessSpecialEvents` → `FilterBowEvents` →
   `ProcessBowLogic` → `DrainBowDeferredEvents` → `FlushSyntheticInput` → jogo.
2. `ProcessSpecialEvents` ([ModeController.cpp](../../src/input/ModeController.cpp)) olha só os eventos de
   **pressionar** (`IsDown`). Com a opção ligada, se `InputGate::IsAttackEvent(ue)` e `IsInHoldAutoExitDelay()`, chama
   `CompleteExit()` e agenda `postExitAttack_` (pressionar em +100 ms, segurar 200 ms, soltar).
3. O evento que causou o cancelamento **não é removido**: chega ao jogo no mesmo quadro em que `CompleteExit` começa a
   reequipar a arma anterior.
4. `CompleteExit` → `ExitBowMode`: se o jogador não estava com a arma sacada ao entrar e não está em combate, guarda a
   arma (`pendingRestoreAfterSheathe`) e só reequipa no evento `WeaponSheathe`. Senão, reequipa na hora
   (`RestorePrevWeaponsAndAmmo`).
5. `PumpPostExitAttackTap` envia sempre `"Right Attack/Block"` (mouse, botão 0) pela fila sintética, sem olhar se a
   arma anterior já está na mão.

## R1. Por que o block não cancela o período de graça

**Decisão**: corrigir `InputGate::IsAttackEvent` para reconhecer `"Left Attack/Block"` e `"Right Attack/Block"`.

**Motivo**: [InputGate.cpp:9](../../src/input/InputGate.cpp#L9) compara com `"Left Attack Attack/Block"`, que não é
um evento de usuário do jogo. O nome errado vem de `c1a36a8` e foi copiado nas refatorações seguintes. Como a
comparação nunca dá certo, o block passa direto para o jogo; com o arco ainda equipado, o jogo trata block como
**bash com o arco**. Isso explica exatamente o defeito relatado. O `FilterBowEvents` já grava `userEvent` de cada
botão no log da build debug, então o cenário 0 do [quickstart](quickstart.md) confirma o nome real antes da correção.

**Alternativas**: comparar pelo código do botão (mouse 1, gatilho esquerdo). Rejeitada: ignora o remapeamento de
controles do jogador, que o nome do evento de usuário já respeita.

## R2. Por que o ataque depois da saída não acontece

**Decisão**: o ataque depois da saída é enviado **quando o equipamento anterior estiver pronto** (R4), e não depois de
um tempo fixo.

**Motivo**: em `08f6e5e` os tempos eram 1000 ms até pressionar e 2000 ms até soltar. Na refatoração de entrada
(`a7e8ea8`) passaram para 100 ms e 200 ms ([InputTiming.h:9-11](../../include/input/InputTiming.h#L9-L11)). Em 100 ms
a arma anterior ainda está sendo equipada, ou, no caminho de guardar a arma, o personagem ainda está guardando o arco.
O jogo descarta o ataque nos dois casos. Um tempo fixo maior volta a funcionar em parte, mas falha quando a animação
de equipar é longa e atrasa à toa quando é curta (Skip Equip Animation).

**Alternativas**: restaurar 1000/2000 ms. Rejeitada pelos mesmos motivos e porque 2000 ms de botão segurado vira
**power attack**, não o ataque simples que a spec pede.

## R3. O clique que cancela não pode chegar ao jogo

**Decisão**: o evento que cancela o período de graça e todos os eventos seguintes **do mesmo botão físico** (mesmo
dispositivo e mesmo código) são removidos da lista de entrada até o jogador soltar o botão e a ação depois da saída
terminar. Enquanto a ação estiver esperando o equipamento ficar pronto, os eventos do **outro** botão de ataque/block
também são removidos. A ação no jogo passa a vir só dos eventos sintéticos (R5).

**Motivo**: FR-002 e FR-007. Hoje o clique original chega ao jogo com o arco na mão: no block, vira bash; no ataque,
pode disparar uma flecha ou se perder. Remover só o evento de pressionar não basta: os eventos de "segurando" e
"soltou" do mesmo botão continuariam chegando e o jogo poderia tratá-los como uma nova ação.

**Onde**: `ProcessSpecialEvents` hoje recebe `RE::InputEvent* const*` e não remove nada. A remoção fica no
`FilterBowEvents` ([EventFilter.cpp](../../src/input/EventFilter.cpp)), que já roda logo depois, já remove eventos
da lista e já calcula o código unificado do botão. Ele passa a consultar o estado de saída (data-model) além da
hotkey.

**Alternativas**: deixar o clique original passar e só atrasar o sintético. Rejeitada: é a causa do bash.

## R4. Quando o equipamento anterior está "pronto"

**Decisão**: a ação depois da saída é enviada no primeiro quadro em que, ao mesmo tempo:

1. as mãos têm o que `RestorePrevWeaponsAndAmmo` pediu (mesma regra de `IsHandReady` em
   [LoadoutRestore.cpp](../../src/State/LoadoutRestore.cpp), inclusive mão vazia para punhos);
2. `AsActorState()->GetWeaponState() == WEAPON_STATE::kDrawn`;
3. as variáveis do grafo de animação `IsEquipping` e `IsUnequipping` são `false`
   (`GetGraphVariableBool`).

Limite de espera de 3 s (o mesmo `waitEquipMax` que o mod já usa para esperar o arco); passado o limite, a ação é
descartada.

**Motivo**: os três sinais juntos cobrem a troca com a arma sacada (o jogo toca a animação de equipar), o caminho com
Skip Equip Animation (a troca é instantânea e os três ficam verdadeiros quase na hora) e magias (mãos levantadas
contam como `kDrawn`). Todos são lidos por quadro no `ProcessBowLogic`, que já roda a cada leitura de entrada.

**Correção após o primeiro teste (2026-12-10)**: no quadro da saída as mãos já informam a arma nova, o estado continua
`kDrawn` (o arco estava sacado) e `IsEquipping` ainda é `0`, porque a animação de equipar só começa alguns quadros
depois. A regra acima dava "pronto" em `t=0`, e o jogo descartava o ataque e o block enviados no meio da troca (log:
`wait t=0 rightOK=1 leftOK=1 weaponState=3 isEquipping=0` seguido de `ready t=0`). A regra passa a ser:

- nunca antes de `kPostExitMinSettleMs` (100 ms) depois da saída;
- "troca em andamento" = `weaponState != kDrawn` ou `IsEquipping` ou `IsUnequipping`; quando isso é visto, marca
  `sawSwap`;
- pronto = mãos certas, sem troca em andamento, e (`sawSwap` ou já passaram `kPostExitNoSwapSettleMs`, 350 ms). O
  segundo caso cobre trocas sem animação (Skip Equip Animation).

Os eventos de animação recebidos enquanto a ação espera passam a ir para o log, para ajustar a regra se preciso.

**Segundo ajuste (2026-12-10 17:25)**: o log mostrou dois problemas.

- **Atraso de ~400 ms**: o jogo começa a troca ~165 ms depois da saída e manda, no mesmo quadro, `BeginWeaponDraw`,
  `WeapEquip_Out` e `EnableBumper`; mas `IsEquipping` continua `1` por mais ~235 ms, e a regra esperava por ele.
  Agora `WeapEquip_Out` ou `EnableBumper`, com `weaponState == kDrawn` e as mãos certas, já valem como "pronto" (caminho
  rápido). A regra anterior continua como reserva, se esses eventos não chegarem.
- **Ataque nunca enviado com escudo**: o escudo não é arma da mão esquerda (volta pelos itens vestidos,
  `UpdateDeferredFinalize`), então `desiredLeft` era vazio e a mão com o escudo nunca batia (`leftOK=0` até o
  `timeout`). Mão esperada vazia agora aceita escudo ou tocha; só arma ou magia contam como "ainda não trocou". Para o
  block (`Mirror`), a ação também espera o escudo voltar (`pendingFinalizeExtras == false`).

**Terceiro ajuste (2026-12-10, revisão do log de 17:24)**: a causa do `timeout` não era escudo. A arma era o Iron
Greatsword (duas mãos), e o jogo informa arma de duas mãos nas **duas** mãos; com `desiredLeft` vazio, a mão esquerda
"segurando arma" nunca batia. Agora a mão esquerda esperada vazia também vale quando segura a mesma arma esperada na
direita. Nesse teste o usuário clicou de novo quatro vezes depois da saída, e todos os cliques foram engolidos até o
`timeout` (3 s): o atraso que ele sentiu "fora do modo hold". Regra nova para cliques novos depois da saída (pedido do
usuário: o mod só atrasa o clique que encerrou o modo arco):

- antes de o equipamento ficar pronto, um clique novo **substitui** a ação pendente (`rearm`; vale o último botão) e
  sai quando a arma estiver pronta, porque antes disso o jogo ainda agiria com o arco (o defeito original do bash);
- depois de a ação sair (`Pressed`), um clique novo do mesmo botão encerra a ação do mod (`superseded`) e vai direto
  para o jogo; outro botão já passava direto.

**Validação**: o log da build debug grava os três sinais por quadro enquanto espera (contrato
[debug-log.md](contracts/debug-log.md)). O cenário 1 do quickstart mede o tempo entre a arma aparecer na mão (primeira
linha `wait` com `rightOK=1 leftOK=1`) e o `press`; a diferença entre `ready` e `press` não serve, porque os dois são
definidos pelo próprio mod. Se
`IsEquipping` não existir no grafo do personagem (variável não encontrada, `GetGraphVariableBool` retorna `false`), a
condição 3 é ignorada e vale só 1 + 2.

**Alternativas**:

- Evento de animação `EnableBumper`: o mod já o usa para o arco, mas o handler atual marca "arco equipado" sem olhar a
  arma; usá-lo também para o corpo a corpo misturaria os dois estados. Fica como sinal só no log.
- Tempo fixo: ver R2.

## R5. Qual ação enviar e como

**Decisão**: a ação depois da saída repete o **botão** que cancelou, com o evento de usuário dele, pelo mesmo caminho
sintético do auto ataque (`ButtonEvent::Create` + `FlushSyntheticInput`). O dispositivo é sempre mouse, como no auto
ataque; o código do botão é o do evento original quando ele veio do mouse e, quando veio do controle, um código fixo
por evento (o jogo resolve a ação pelo evento de usuário, não pelo código; o auto ataque já envia
`"Right Attack/Block"` com o código 0 e funciona):

| Botão que cancelou | Forma | Sequência |
| --- | --- | --- |
| Ataque (`Right Attack/Block`) | **toque** | pressionar; "segurando" por quadro até ~100 ms; soltar. Mesmo se o jogador continuar segurando. |
| Block (`Left Attack/Block`) | **espelho** | pressionar; "segurando" por quadro enquanto o botão físico estiver pressionado (`Inputs().down`); soltar quando o jogador soltar. Se o jogador soltar o botão antes de o equipamento ficar pronto, nada é enviado: o toque só cancela o modo arco (decisão do usuário, 2026-12-10). |

**Motivo**:

- Ataque: a spec pede um ataque simples, igual ao de um clique, mesmo com o botão segurado (US1, cenário 3). 100 ms
  fica abaixo do limite de power attack do jogo (`fInitialPowerAttackDelay`, 0,3 s no vanilla).
- Block: a spec pede bloquear enquanto o botão estiver pressionado (FR-004). Como o evento é o do botão esquerdo, o
  jogo decide o resultado pelo equipamento: escudo e arma de duas mãos bloqueiam, duas armas atacam com a esquerda,
  magia na esquerda carrega e lança ao soltar (US3). O mod não precisa conhecer cada caso.
- Dispositivo mouse para os dois: é o que o auto ataque já usa com sucesso também para quem joga com controle. Os
  eventos sintéticos entram na lista depois do `FilterBowEvents`, então a remoção do R3 não os atinge.

**Alternativas**: espelho também no ataque. Rejeitada: segurar viraria power attack, contra a spec.

## R6. Saída por ataque ou block sempre volta com a arma sacada

**Decisão**: `CompleteExit` ganha um motivo de saída. Quando o motivo é ataque ou block, `ExitBowMode` usa sempre o
caminho de reequipar na hora (`RestorePrevWeaponsAndAmmo`) e nunca o de guardar a arma, mesmo que `wasCombatPosed`
seja falso e o jogador esteja fora de combate.

**Motivo**: FR-006. No caminho de guardar a arma, o ataque chegaria com o personagem guardando o arco, e a arma
anterior só voltaria guardada. Quem clica em ataque ou block quer lutar.

**Alternativas**: sacar a arma depois de reequipar no caminho de guardar. Rejeitada: duas animações seguidas (guardar
e sacar) atrasam a ação sem motivo.

## R7. Quando a ação pendente é descartada

**Decisão**: a ação pendente (e a remoção de eventos do R3) termina quando:

- a ação sintética termina (soltar enviado);
- passam 3 s sem o equipamento ficar pronto (R4);
- `InputGate::IsInputBlockedByMenus()` fica verdadeiro (menu, diálogo, derrubado, sentado, sangrando);
- o jogador volta a pressionar a hotkey (`OnKeyPressed`) ou `ForceImmediateExit` é chamado (transformação).

Ao descartar com o botão ainda pressionado, a remoção de eventos desse botão continua até ele ser solto, para o jogo
não receber "segurando" sem ter recebido "pressionar".

**Motivo**: FR-008 e os casos de borda da spec (arma vendida, menu aberto no meio).

## R8. Texto da opção no menu

**Decisão**: manter a chave do INI `CancelHoldExitDelayOnAttackPatch` e as chaves de texto
`Item_CancelHoldExitDelayOnAttackPatch(_Tip)`; mudar só o texto padrão em
[UI_IntegratedBow.cpp](../../src/UI/UI_IntegratedBow.cpp) e em
[IntegratedBow_Strings.txt](../../mod%20resources/SKSE/Plugins/IntegratedBow_Strings.txt):

- Rótulo: `Cancel hold exit delay on attack or block`
- Dica: `In Hold + Auto Attack, after releasing the hotkey there is a short grace period before exiting. If you
  attack or block during that grace period (without re-holding the hotkey), bow mode ends immediately and your
  previous weapon performs that attack or block as soon as it is ready.`

**Motivo**: FR-010 e a premissa da spec de não criar opção nova nem mudar a chave salva.

## R9. Testes

**Decisão**: sem testes automatizados; validação pelo [quickstart](quickstart.md) na build debug, mesma abordagem das
specs 001 e 002.

**Motivo**: o projeto não tem infraestrutura de teste fora do jogo; todo o comportamento depende de animações e
estado do personagem.

## R10. Magias no equipamento anterior (US4)

**Causa**: `EnterBowMode` ([ModeController.cpp:466-470](../../src/input/ModeController.cpp#L466-L470)) registra cada
mão com `GetEquippedEntryData(hand)`, que só devolve entradas do inventário. Magia não é item de inventário, então a
mão com magia fica registrada como vazia (`prevRight/prevLeft.base = nullptr`). O commit `6411386` trocou
`GetEquippedObject(hand)` por `GetEquippedEntryData(hand)` para guardar a `ExtraDataList` da cópia exata de cada arma,
e as magias ficaram de fora. `RestorePrevWeaponsAndAmmo` já tem um teste `hasSpell()` (desliga o Skip Equip Return
quando há magia, commit `2491878`), mas ele nunca é verdadeiro.

**Decisão — captura**: em `EnterBowMode`, para cada mão, quando `GetEquippedEntryData(hand)` não devolve nada,
consultar `GetEquippedObject(hand)`; se for magia (`Is(RE::FormType::Spell)`), registrar a magia como `base` daquela
mão, com `extra = nullptr`. `SpellItem` deriva de `MagicItem`, que deriva de `TESBoundObject`, então cabe no
`ChosenInstance` atual sem mudar estruturas; `prevRightFormID/prevLeftFormID` também funcionam.

**Decisão — devolução**: em `RestorePrevWeaponsAndAmmo`
([LoadoutRestore.cpp](../../src/State/LoadoutRestore.cpp)):

1. Para uma mão cuja `base` é magia, pular a resolução de `ExtraDataList` (`ResolveLiveExtra`,
   `FindAnyInstanceExtraForBase`), que só vale para itens de inventário.
2. Tirar o arco da mão quando **nenhuma** mão recebe item de inventário (antes: quando nenhuma mão tinha `base`).
   Assim, com só magias, o arco sai antes de as magias voltarem.
3. Equipar primeiro os itens de inventário, como hoje, e depois as magias, com
   `ActorEquipManager::EquipSpell(player, spell, slot)`, só se `player->HasSpell(spell)`:
   - magia de uma mão (slot da magia = "qualquer mão", `BGSDefaultObjectManager::kEitherHandEquip`): `slot` =
     `kRightHandEquip` ou `kLeftHandEquip`, conforme a mão registrada;
   - magia de duas mãos (ritual; slot da magia diferente de "qualquer mão"): uma única chamada com
     `spell->GetEquipSlot()`, mesmo que as duas mãos a tenham registrado.
4. Logar cada magia devolvida ou ignorada (`not-known`) (contrato debug-log).

**Motivo**: muda o mínimo. As estruturas, o caminho de reequipar por `FormID` e as três saídas (`ExitBowMode`, o
evento `WeaponSheathe`, o timer de embainhar) continuam passando pela mesma função, então todas devolvem magias. A
regra de "pronto" do R4 já funciona com magia: `GetEquippedObject(hand)` devolve a `SpellItem`, e mãos levantadas
contam como `kDrawn`.

**Pergaminhos**: são itens de inventário (`ScrollItem`, `FormType::Scroll`), já vêm por `GetEquippedEntryData` e
continuam pelo caminho atual de `EquipObject`. Nenhuma mudança.

**Alternativas**:

- Voltar a registrar só com `GetEquippedObject`. Rejeitada: perde a cópia exata da arma, que é o motivo da troca.
- Campos separados para magias em `IntegratedBowState`. Rejeitada: `ChosenInstance` já comporta a magia, e o código de
  devolução já testa `Is(Spell)` na `base`.

**Validação**: cenário 10 do quickstart (todas as formas de saída, magia em cada mão, duas mãos, ritual, só magias).
