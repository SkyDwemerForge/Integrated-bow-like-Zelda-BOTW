# Contract: rastro de diagnóstico (build debug)

Só na build debug (`BOW_DEBUG_LOG`), em `Documents\My Games\Skyrim Special Edition\SKSE\INTEGRATEDBOW.log`. Na build
release nada disso é compilado (FR-020). O texto exato pode variar; os campos entre `<>` são obrigatórios, porque o
[quickstart](../quickstart.md) depende deles. Uma linha por etapa (FR-020).

Campos comuns: `f=<quadro do mod>`; `cmd=<id>` quando há comando ligado; `main=<0|1>` (1 = a thread que rodou o hook
de input deste quadro; o jogo muda essa thread quase a cada quadro, research R10); `tid=<id da thread>` nas linhas de
observação.

## Entrega (etapas 1 e 2)

```text
[Trace] f=<n> cmd=<id> deliver hand=<R|L> phase=<Press|Hold|Release> origin=<AutoDraw|PostExit|Cancel> suppress=<0|1> result=<delivered|not-delivered> reason=<motivo|->
```

`Hold` só registra a primeira e a última entrega de uma sequência (`phase=Hold first` / `phase=Hold last n=<quadros>`).

## Ação (etapa 3)

```text
[Trace] f=<n> cmd=<id|-> action <RightAttack|RightRelease|...|0xFORMID> -> <accepted|refused|suppressed> anim=<evento|-> link=<in-scope|linked-late|unlinked> src=<mod|real|other> main=<0|1> tid=<n>
[Trace] f=<n> cmd=<id> action none
```

`action none` sai no fim do quadro seguinte à entrega, quando nenhuma ação foi ligada ao comando.

## Grafo (etapa 4)

```text
[Trace] f=<n> notify '<evento>' -> <1|0> src=<mod(<id>)|real|external> main=<0|1> tid=<n>
```

## Clips (etapa 5)

```text
[Trace] f=<n> clip <activate|deactivate> '<animationName>' main=<0|1> tid=<n>
```

## Anotações (etapa 6)

```text
[Trace] f=<n> anno '<tag>' dup=<0|1> tid=<n>
```

## Controle

```text
[Trace] f=<n> auto <EstadoAntes> -> <EstadoDepois> why=<sinal ou motivo>
[Trace] f=<n> auto retry cmd=<id> signal=<clip-end|anno|notify|weapon-state|attack-state|equipping|game-hold-end> n=<tentativas>
[Trace] f=<n> auto safety-limit state=<Estado> ms=<tempo no estado> attackState=<n> weaponState=<n>
[Trace] f=<n> auto interrupted cause=<attack-state-none|sheathe|bow-gone>
[Trace] f=<n> auto owed-release
[Trace] f=<n> auto paused state=<Estado>
[Trace] f=<n> auto resumed state=<Estado> pausedMs=<n> hotkey=<0|1>
[Trace] f=<n> mode release-over-menu
[Trace] f=<n> cancel source=<R|L> device=<mouse|gamepad> while=<Drawn|Arming|Blocked|WaitingBow|Grace>
[Trace] f=<n> queue dropped=<n>
```

## Linhas que continuam

As linhas `[GraceCancel] ...` e `[Equip] ...` da spec 003 ([contrato](../../003-fix-hold-exit-attack-block/contracts/debug-log.md))
continuam. `[GraceCancel] press|release` passam a trazer `cmd=<id>`, para ligar ao rastro.
