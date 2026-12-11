# Contract: linhas novas do rastro (build debug)

Mesmo formato e mesmo arquivo de
[specs/004-auto-attack-rework/contracts/debug-trace.md](../../004-auto-attack-rework/contracts/debug-trace.md). Na
build release nada disso é compilado (FR-011). Os campos entre `<>` são obrigatórios, porque o
[quickstart](../quickstart.md) depende deles.

## Envio de evento de grafo

```text
[Trace] f=<n> cmd=<id> graph '<evento>' why=<crossbow-interrupt|crossbow-reload> result=<1|0>
```

Logo depois, o hook de grafo da spec 004 grava a mesma coisa vista do jogo:
`notify '<evento>' -> <1|0> src=mod(<id>)`.

## Transições novas

```text
[Trace] f=<n> auto Releasing -> Idle why=reload-deferred
[Trace] f=<n> auto WaitingBow -> Reloading why=reload-on-hold
[Trace] f=<n> auto Reloading -> Arming why=reloaded
[Trace] f=<n> auto Reloading -> Idle why=reloaded-hotkey-up
[Trace] f=<n> auto WaitingBow -> Arming why=reload-refused
```

`reload-refused` sai de `WaitingBow`: com o `reloadStart` recusado, o controle não entra em `Reloading`.

## Recarga adiada

```text
[Trace] f=<n> reload deferred=<0|1> why=<interrupted|no-ammo|arrowAttach-first|interrupt-refused|reload-refused|cancel|reset|safety-limit|exit|weapon-changed|done>
[Trace] f=<n> reload start cmd=<id> holdFrame=<quadro em que a hotkey foi segurada>
```

Uma linha `deferred` a cada mudança de `reloadDeferred_`, e também quando o disparo termina sem adiar (`deferred=0` com
o motivo). A linha `start` sai quando o `reloadStart` é aceito e liga a recarga ao segurar da hotkey que a pediu
(FR-011).

## Período de graça

```text
[Trace] f=<n> grace hold reason=<reloading|game-reload> timerMs=<n>
[Trace] f=<n> grace resume timerMs=<n>
```

`hold` no primeiro quadro em que o contador para, `resume` no primeiro quadro em que volta a andar.
