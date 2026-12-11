# Research: Recarga da besta só ao segurar a hotkey de novo

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-11

Fonte principal: o rastro `[Trace]` da build debug gravado em 2026-12-11 18:54 (`INTEGRATEDBOW.log`, quadros 4558 a
4810), com a "Enhanced Silver Crossbow", virotes de aço e "S delay" = 2,0 s, no modo Hold com Auto Attack.

## R1. Como o jogo faz a recarga depois do disparo

**Achado** (rastro, quadros 4612 a 4676):

| Quadro | Tempo desde o soltar | O que aconteceu |
| --- | --- | --- |
| 4612 | 0 ms | `RightRelease` aceito, evento `attackRelease`, clip `CrossBow_Release.hkx` começa, anotação `BowRelease` |
| 4616 | +133 ms | anotação `arrowRelease`: o virote sai |
| 4628 | +533 ms | anotação `arrowAttach`: o novo virote aparece na besta |
| 4670 | +2000 ms | período de graça (2,0 s) acaba: `ExitBowMode`, troca de arma |
| 4672 | | `auto Releasing -> Idle why=fired` (só porque a troca de arma tirou a besta) |
| 4676 | +2133 ms | `CrossBow_Release.hkx` termina, cortado pela troca de arma |

**Decisão**: a recarga depois do disparo **não é um evento nem uma ação** do jogo. Ela é a parte final do mesmo clip
de disparo (`CrossBow_Release.hkx`), que dura mais de 2,1 s. Entre o soltar e o fim do clip, nenhum evento entra no
grafo e nenhuma ação é executada. Por isso a recarga não pode ser impedida bloqueando um evento ou uma ação no hook de
observação: ela só pode ser **interrompida** depois que o virote sai (`arrowRelease`).

**Consequência para a spec**: o "algum tipo de hook que pare a ação de equipar a flecha" da descrição vira "interromper
o clip de disparo logo depois de `arrowRelease`". A janela útil é de cerca de 400 ms (entre `arrowRelease` e
`arrowAttach`).

## R2. Como o jogo faz a recarga sozinha

**Achado** (quadros 4558 a 4560 e 4800 a 4802): ao equipar a besta, o jogo executa a ação `0x0200590D` (do
`Dawnguard.esm`, id local `0x00590D`), que manda o evento `reloadStart` ao grafo. O grafo aceita (`-> 1`), o clip
`CrossBow_Reload.hkx` começa, a anotação `reload` sai, e `arrowAttach` sai quando a recarga termina (aqui, cortada pela
animação de equipar dois quadros depois). Logo em seguida o jogo manda `reloadStart` de novo e o grafo recusa (`-> 0`).

**Decisão**: para recarregar quando a hotkey é segurada de novo, o mod manda o evento de grafo `reloadStart` ao jogador,
o mesmo que a ação do jogo manda. A recarga termina quando o clip que começou com esse evento termina (`Deactivate`)
ou quando o estado de ataque volta a `kNone` depois de `arrowAttach`, o que vier primeiro.

**Correção pelo teste de 2026-12-11 20:00**: `arrowAttach` sai no **meio** da recarga, não no fim. No log, `reloadStart`
em f=2409, `arrowAttach` em f=2429 (+0,7 s), anotação `attackStop` em f=2483 e fim do clip em f=2490 (+2,7 s). Terminar a
recarga em `arrowAttach` fazia o jogo recusar o ataque (`crossbowAttackStart -> 0`), e o controle parava no `Blocked`
até o limite de segurança. `arrowAttach` sozinho não termina mais a recarga.

**Como reconhecer o clip**: no rastro, o clip de recarga ativa **dentro** da chamada a `NotifyAnimationGraph`, na mesma
thread (quadro 4558: `clip activate 'CrossBow_Reload.hkx'` e `notify 'reloadStart'` com o mesmo `tid=16348`, e o clip
entra na fila antes do notify). Como o `DeliveryScope` é `thread_local`, o `RecordClip` marca o clip ativado com o
escopo aberto com `src=mod` e o id do comando. O controle reconhece o clip pelo id, sem depender da ordem das
observações no quadro nem de outros clips que ativem no mesmo quadro (`IdleHeld`, por exemplo). Se algum grafo ativar o
clip só num quadro seguinte, fora do escopo, nenhum clip é marcado e o fim fica com `arrowAttach` ou com o limite de
segurança.

**Alternativas**:

- Executar a ação `Dawnguard.esm:0x00590D` como o jogo faz, para que as condições da ação também valham. Rejeitada por
  ora: exige montar um `TESActionData` fora do caminho do `AttackBlockHandler`, e o resultado visível (o evento
  `reloadStart`) é o mesmo. Fica como plano B se o cenário 0 mostrar que o evento direto não basta.
- Reconhecer o fim pelo nome do clip (`CrossBow_Reload.hkx`). Rejeitada: mods de animação podem trocar o arquivo.
- Pegar o primeiro clip ativado no mesmo quadro do notify. Rejeitada: o clip entra na fila antes do notify, e outros
  clips podem ativar no mesmo quadro.

## R3. Qual evento interrompe o disparo depois de `arrowRelease`

**Desconhecido**: o rastro não tem nenhum caso de disparo de besta interrompido sem troca de arma. É preciso saber qual
evento de grafo tira o personagem de `CrossBow_Release.hkx` para a besta sacada em repouso, sem guardar a arma, e com o
estado de ataque do ator voltando para `kNone`.

**Decisão**: o cenário 0 do [quickstart.md](quickstart.md) testa no jogo, pelo console (`player.sae <evento>`), estes
candidatos, nesta ordem:

1. `attackStop`
2. `IdleStop`
3. `IdleForceDefaultState`

O primeiro que cumprir os quatro critérios abaixo é o escolhido e fica fixo no código (`kCrossbowInterruptEvent`):

- o clip de disparo para (o personagem não continua a recarga);
- a besta continua sacada (sem `WeaponSheathe`, `GetWeaponState()` em `kDrawn`);
- `GetAttackState()` volta para `kNone` em até 3 quadros;
- logo depois, `player.sae reloadStart` toca a recarga completa e `crossbowAttackStart` arma de novo.

**Resultado do cenário 0** (2026-12-11, `INTEGRATEDBOW.log` das 19:48): **`attackStop` escolhido**; o usuário
confirmou no jogo que funcionou, e `IdleStop` e `IdleForceDefaultState` não foram testados.

| Disparo | Soltar | `arrowRelease` | `arrowAttach` | `attackStop` (console) | Depois |
| --- | --- | --- | --- | --- | --- |
| 1 (mod) | f=3910 | f=3914 | f=3926 | f=4019, `-> 1 src=external` | anotação `attackStop` em f=4036, `auto Releasing -> Idle why=fired` em f=4037 (estado de ataque em `kNone` um quadro depois), `CrossBow_Release.hkx` desativa em f=4044, sem `WeaponSheathe` |
| 2 (real) | f=4709 | f=4713 | f=4725 | f=4799, `-> 1 src=external` | anotação `attackStop` em f=4819, `CrossBow_Release.hkx` desativa em f=4827, sem `WeaponSheathe` |

Os dois testes foram **depois** de `arrowAttach` (o console abriu com a recarga já em andamento). Pela regra do cenário
0, isso vale só como indício para o ponto que o código usa (logo depois de `arrowRelease`); a confirmação definitiva é
o T015. O log também não tem um `reloadStart` mandado pelo console: o quarto critério fica para o T019.

O mesmo log mostra a FR-009 da build parcial funcionando: `grace hold reason=game-reload timerMs=599` em f=3928 e
`grace resume timerMs=599` em f=4038, quando a recarga acabou.

**Plano B** (nenhum candidato serve): a feature fica só com a FR-009, ou seja, o período de graça espera a recarga do
jogo terminar, e a recarga continua sozinha depois do disparo. Isso muda a US1 e a US2 da spec, então o usuário
precisa aprovar antes de seguir (portão da fase 2 no [plan.md](plan.md)).

**Alternativas rejeitadas**:

- Parar o tempo do clip (`hkbClipGenerator`) no começo da recarga e soltar ao segurar a hotkey: o personagem ficaria
  congelado na pose do disparo durante o período de graça, e o resto do grafo continuaria andando.
- Escrever direto no estado de ataque do ator: não para a animação, e o jogo e o grafo ficariam discordando.

## R4. Quando mandar a interrupção

**Decisão**: no primeiro quadro em que o controle vê a anotação `arrowRelease` do disparo que ele mesmo entregou
(estado `Releasing`, arma na mão direita é besta, modo Hold com Auto Attack). Não antes: até `arrowRelease` o virote
ainda não saiu (FR-003).

As anotações chegam pela fila de observações e são lidas na thread principal no `ProcessBowLogic` (spec 004, G6). O
atraso é de no máximo um quadro, bem dentro da janela de cerca de 400 ms do R1.

Se `arrowAttach` chegar antes de a interrupção ser mandada (quadro muito longo, menu), a interrupção não é mandada: a
recarga do jogo segue como hoje, nada fica adiado, e a FR-009 segura o período de graça até ela terminar.

## R5. Como o período de graça espera uma recarga (FR-009)

**Decisão**: o contador do período de graça (`exit_.delayTimer`) não anda enquanto o `AutoAttackController` disser que
a besta está recarregando, nos dois casos:

- a recarga do mod (estado novo `Reloading`, R6);
- a recarga do jogo ainda dentro do clip de disparo (estado `Releasing` com besta, depois de `arrowAttach`), o que só
  acontece no caso de borda do R4 ou no plano B do R3.

O contador volta a andar no quadro em que a recarga termina. Nada muda para o arco: o `Releasing` do arco não conta como
recarga.

**Alternativa rejeitada**: aumentar o "S delay" quando a arma for besta. Continua cortando a recarga se ela for mais
lenta (mods de animação), e atrasa a saída sem necessidade quando não há recarga.

## R6. Onde fica o controle da recarga

**Decisão**: dentro do `AutoAttackController` (spec 004), com um estado novo `Reloading` e uma marca
`reloadDeferred_`. É ele quem entrega o soltar, vê `arrowRelease` e decide quando armar; um módulo separado teria que
repetir as mesmas observações e combinar com ele quem manda no quadro.

O envio dos eventos de grafo (`kCrossbowInterruptEvent` e `reloadStart`) ganha uma função própria em `AttackDelivery`,
`SendGraphEvent`, que abre um `DeliveryScope` com um id de comando novo. Assim o hook de `NotifyAnimationGraph` marca o
evento como `src=mod(<id>)` e o rastro liga o evento ao comando, como já faz com os botões.

## R7. Quando a recarga adiada é descartada (FR-008)

**Decisão**: `reloadDeferred_` volta a falso quando:

- o controle vai para `Idle` por qualquer motivo que não seja "disparo interrompido, esperando a hotkey" (cancelamento
  por ataque ou block, reset, limite de segurança);
- o `BowState` deixa de estar em uso (fim do modo arco, inclusive pela troca pelo popup, Quick Choose ou roda da
  spec 007, que já saem do modo arco);
- a mão direita deixa de segurar uma besta.

Ao equipar a besta de novo, o próprio jogo recarrega (R2), então nada precisa ser guardado entre entradas (spec,
Assumptions).

## R8. Sem munição depois do disparo

**Decisão**: se o disparo gastou o último virote, `reloadDeferred_` fica falso: não há o que recarregar. Segurar a
hotkey de novo segue o caminho de hoje (`HasUsableAmmo` falso, `WaitingBow -> Idle why=no-ammo`, visto no quadro 4810
do rastro).

## R9. Testes

**Decisão**: como nas specs 003 a 007, sem testes automatizados: o comportamento depende do grafo de animação do jogo.
A validação é feita no jogo com a build debug, pelo [quickstart.md](quickstart.md) e pelas linhas de
[contracts/debug-trace.md](contracts/debug-trace.md). Build release e debug sem erros é o portão de compilação.
