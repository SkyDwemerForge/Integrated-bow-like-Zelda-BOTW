# Data Model: Recarga da besta só ao segurar a hotkey de novo

**Feature**: [spec.md](spec.md) | **Research**: [research.md](research.md)

Nada é salvo no save nem no INI. Tudo vive na memória do `AutoAttackController` (spec 004) e só vale dentro de uma
entrada no modo arco.

## Escopo da regra (FR-001)

`InCrossbowScope()` é verdadeiro quando, no quadro:

- `BowModeController::Mode().holdMode` (Hold, ou Smart promovido a Hold);
- `IsAutoDrawEnabled()`;
- `BowState::IsUsingBow()`;
- a arma da mão direita é uma besta (`TESObjectWEAP::IsCrossbow()`).

Fora disso, o controle se comporta como na spec 004.

## Campos novos no AutoAttackController

| Campo | Tipo | Significado |
| --- | --- | --- |
| `reloadDeferred_` | bool | O último disparo foi interrompido depois de `arrowRelease`: a besta está sem virote e a recarga fica para a próxima vez que a hotkey for segurada |
| `interruptSent_` | bool | Já mandou `kCrossbowInterruptEvent` neste disparo (uma vez por disparo) |
| `interruptAccepted_` | bool | O grafo aceitou a interrupção deste disparo. Decide entre `reload-deferred` e a recarga do jogo (`gameReloading_`) |
| `holdStartFrame_` | uint64 | Quadro em que a hotkey foi segurada (`Idle -> WaitingBow why=hotkey`), para a linha `reload start` (FR-011) |
| `reloadCommandId_` | uint32 | Id do comando do `reloadStart` em andamento, para ligar o clip ao evento |
| `reloadClipSeen_` | bool | O clip que começou no quadro do `reloadStart` aceito já foi visto |
| `reloadClipName_` | FixedText | Nome do clip que começou no quadro do `reloadStart` aceito; o `Deactivate` com esse nome é o fim da recarga |
| `gameReloading_` | bool | `Releasing` com besta e `arrowAttach` já visto sem interrupção **aceita** (não mandada ou recusada): o jogo está recarregando dentro do clip de disparo (R4, plano B do R3). Volta a falso ao sair de `Releasing` |

Sinais novos em `FrameSignals`:

| Sinal | Origem |
| --- | --- |
| `arrowRelease` | anotação `arrowRelease` |
| `reloadClipStarted` / `reloadClipEnded` | `Clip Activate` marcado com `src=mod` e o id do comando do `reloadStart` (o `RecordClip` grava o id quando o clip ativa dentro do `DeliveryScope`, research R2), e o `Deactivate` desse mesmo clip |
| `graphAccepted` (por comando) | `GraphNotify` com `src=mod(<id>)` e `accepted=1` |

## Estados

O estado novo é `Reloading`. Os outros são os da spec 004.

```text
Drawn --hotkey solta--> Releasing
Releasing (besta, no escopo) --arrowRelease--> manda interrupção; interruptSent_ = 1; interruptAccepted_ = resultado
Releasing --interruptAccepted_ e attackState == kNone--> Idle  [reloadDeferred_ = 1, why=reload-deferred]
          (checado ANTES da regra de fired, que também aceitaria kNone)
Releasing --arrowAttach antes da interrupção--> segue como hoje (recarga do jogo, R4); gameReloading_ = 1
Releasing --interrupção recusada--> segue como hoje; trace why=interrupt-refused; arrowAttach liga gameReloading_

Idle --hotkey segurada--> WaitingBow  [holdStartFrame_ = quadro atual]
WaitingBow --besta pronta e reloadDeferred_, reloadStart aceito--> Reloading  [trace reload start]
WaitingBow --besta pronta e reloadDeferred_, reloadStart recusado--> Arming  [reloadDeferred_ = 0, why=reload-refused;
          o jogo arma sem recarga visível; não passa por Reloading]
WaitingBow --besta pronta e sem reloadDeferred_--> Arming (como hoje)

Reloading --fim do clip de recarga, ou attackState == kNone depois de arrowAttach--> reloadDeferred_ = 0; hotkey segurada? Arming : Idle
Reloading --ataque/block real--> Cancelling (BeginCancel, como hoje)
Reloading --limite de segurança (kReloadSafetyLimitMs = 3000)--> Idle; trace safety-limit
```

Regras:

- Em `Reloading` o mod não entrega nenhum botão ao `AttackBlockHandler`: não há Press pendente, então soltar a hotkey
  no meio não dispara nada (US2, cenário 3).
- `Reloading` conta como "recarregando" para o período de graça (R5). `Releasing` com besta depois de `arrowAttach`
  também.
- `IsControlling()` é verdadeiro em `Reloading`, então as observações continuam sendo gravadas na release (filtro da
  spec 004).

## Descarte (FR-008, research R7)

`reloadDeferred_ = 0` em: `LeaveToIdle` por cancelamento, reset ou limite; `BeginCancel`; `RequestReset`; besta fora da
mão direita; `BowState::IsUsingBow()` falso. Em `Idle` com `reloadDeferred_` e o modo arco ainda ativo, o controle só
espera a hotkey ou o fim do modo arco.

## Período de graça (BowModeController)

| Campo/método | Mudança |
| --- | --- |
| `IsExitDelayReady(dt)` | só soma `dt` a `exit_.delayTimer` quando `!AutoAttackController::Get().IsCrossbowReloading()` |
| `AutoAttackController::IsCrossbowReloading()` | novo: `state_ == Reloading`, ou `Releasing` com besta depois de `arrowAttach` |

`IsInHoldAutoExitDelay()` continua igual: enquanto o contador está parado, o período de graça continua ativo, e ataque
ou block real continuam encerrando o modo arco na hora (FR-010).
