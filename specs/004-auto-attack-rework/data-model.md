# Data model: rework do auto ataque

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Research**: [research.md](research.md)

Tudo aqui vive em memória durante a sessão de jogo. Nada novo é salvo em save ou INI. Ao carregar um save, todos os
estados voltam ao inicial (spec, Edge Cases).

## AttackCommand

Um pedido do mod ao `AttackBlockHandler` (R1).

| Campo | Tipo | Regras |
|---|---|---|
| `id` | `uint32` | crescente na sessão; nunca 0 (0 = "sem comando") |
| `hand` | `Right` \| `Left` | `Right` usa "Right Attack/Block"; `Left` usa "Left Attack/Block" |
| `phase` | `Press` \| `Hold` \| `Release` | `Hold` só depois de um `Press` entregue da mesma mão |
| `origin` | `AutoDraw` \| `PostExit` \| `Cancel` | `Cancel` só para o soltar do cancelamento (R6) |
| `suppressRelease` | `bool` | verdadeiro só em `origin = Cancel` |
| `frame` | `uint64` | quadro da entrega (contador do mod, um por chamada do hook de input) |
| `delivery` | `DeliveryOutcome` | ver abaixo |
| `action` | `ActionResult` | preenchido pelo observador de ação (R5) |

`Hold` não gera linha de rastro por quadro (só a primeira e a última), para não inundar o log.

### DeliveryOutcome

`Delivered` ou `NotDelivered(reason)`, com `reason` ∈ `handler-unavailable`, `handler-disabled`, `fighting-disabled`,
`menu`, `paused`, `cannot-process`. Todos são permanentes (R3).

## ActionResult

| Campo | Tipo | Regras |
|---|---|---|
| `kind` | `None` \| `Refused` \| `Accepted` | `None` = nenhuma ação tentada até o fim do quadro seguinte (R5) |
| `action` | nome ou FormID | `RightAttack`, `RightRelease`, `LeftAttack`, `LeftRelease`, `RightPowerAttack`, `LeftPowerAttack`, `DualAttack`, ou `0x<FormID>` |
| `animEvent` | texto | o `ActionOutput::animEvent` escolhido; vazio se `None` |
| `link` | `InScope` \| `LinkedLate` \| `Unlinked` | `Unlinked` nunca é atribuído a um comando, só ao rastro |
| `suppressed` | `bool` | verdadeiro só para o soltar de um comando `Cancel` (R6) |

## Observation

Entrada da `ObservationQueue` (R10). Escrita por qualquer thread, lida uma vez por quadro na thread principal.

| Variante | Campos |
|---|---|
| `Action` | `ActionResult`, `commandId` (0 se `Unlinked`), origem `mod`\|`real`\|`other` |
| `GraphNotify` | `event`, `accepted`, origem `mod(<id>)`\|`real`\|`external` |
| `Clip` | `name`, `phase` (`Activate`\|`Deactivate`) |
| `Annotation` | `tag`, `duplicate` (mesmo tag no mesmo quadro) |

Campos comuns: `frame`, `threadIsMain` (só para o rastro). Capacidade fixa (256). Se cheia, descarta a mais antiga e
incrementa `dropped`, que vai para o rastro no próximo quadro.

## AutoAttackState

Estado do `AutoAttackController` (R11). Uma instância, só no modo Hold com Auto Attack.

| Estado | Significado |
|---|---|
| `Idle` | o mod não está controlando o arco |
| `WaitingBow` | modo arco ativo, arco ainda não pronto para armar |
| `Arming` | `Press` entregue, esperando confirmação de armado |
| `Blocked` | comando recusado por motivo passageiro; espera um sinal de mudança de estado |
| `Drawn` | arco armado confirmado; `Hold` a cada quadro |
| `Releasing` | `Release` entregue (hotkey solta); esperando o disparo |
| `Cancelling` | `Cancel` entregue (clique real, FR-016); esperando a saída do modo arco |

Campos: `state`, `commandId` atual, `enteredAtMs` (para o limite de segurança), `lastRefusal` (motivo),
`retries` (só para o rastro; não há limite de contagem).

### Transições

| De | Evento observado | Para | Ação do controle |
|---|---|---|---|
| `Idle` | modo arco Hold com Auto Attack ativo e hotkey segurada | `WaitingBow` | – |
| `WaitingBow` | arco na mão direita e `GetWeaponState() == kDrawn` | `Arming` | entrega `Press` |
| `Arming` | `RightAttack` aceito e (`kBowAttached`/`kBowDrawn` ou `arrowAttach`) | `Drawn` | começa `Hold` por quadro |
| `Arming` | recusa passageira (R11) | `Blocked` | – |
| `Arming` | recusa permanente | `Idle` | – |
| `Blocked` | sinal de mudança de estado | `Arming` | entrega `Press` de novo |
| `Drawn` | hotkey solta | `Releasing` | entrega `Release` |
| `Drawn` | interrupção (R11: `kNone`, `WeaponSheathe`, arco fora da mão) | `Idle` | nenhuma entrega |
| `Releasing` | `RightRelease` aceito e (`kBowReleased` ou `bowReset`) | `Idle` | – |
| `Drawn`, `Arming`, `Blocked`, `WaitingBow` | clique real de ataque ou block (FR-016) | `Cancelling` | entrega `Release` com `suppressRelease` se houve `Press`; pede a saída com motivo `AttackOrBlock` |
| `Cancelling` | saída do modo arco concluída | `Idle` | a ação depois da saída segue no `PostExitActionState` |
| qualquer, exceto `Idle` | limite de segurança | `Idle` | registra `safety-limit` |
| qualquer | menu que bloqueia o input | o mesmo (pausado) | nada é entregue; o tempo do menu não conta no limite de segurança; ao fechar, segue com a hotkey como estiver |
| qualquer | carregar save, troca de modo | `Idle` | `Release` com `suppressRelease` se houver `Press` pendente; se um menu recusar esse soltar, ele sai ao fechar o menu |

Regra: o soltar só é entregue sem supressão no estado `Releasing`. Nos outros caminhos de saída (`Cancelling`, carregar
save, troca de modo), o soltar vai com `suppressRelease` para limpar o handler sem disparar.

## PostExitActionState (spec 003, migrado)

Mantém os campos e os estágios da 003 (`Idle`, `WaitingReady`, `Pressed`, `Draining`; forma `Tap`\|`Mirror`; botão
`Left`\|`Right`; dispositivo e código de origem). Mudanças:

- origem do cancelamento: período de graça **ou** arco ativo (FR-016), sempre ligado (FR-023);
- "pronto" continua sendo `IsPostExitEquipmentReady`; a entrega passa a ser por `AttackDelivery`, e cada `Press`
  espera `ActionResult`. Recusa passageira volta para `WaitingReady` e espera um sinal de mudança de estado (R11), em
  vez de reenviar por tempo;
- `kPostExitTapMs` continua definindo a duração do toque (é a forma do gesto, não uma espera por confirmação).

## Relações

```text
AutoAttackController ──entrega──▶ AttackDelivery ──ProcessButton──▶ AttackBlockHandler (jogo)
        ▲                               │ DeliveryScope(commandId, suppressRelease)
        │                               ▼
        │                     TESActionData::Process hook ──┐
        │                     NotifyAnimationGraph hook ────┤
        │                     hkbClipGenerator hooks ───────┼──▶ ObservationQueue ──(1x por quadro)──┐
        │                     anotação (sink existente) ────┘                                         │
        └──────────────────────────────── observações + GetAttackState/GetWeaponState ◀───────────────┘
PostExitActionState ──entrega──▶ AttackDelivery (mesmo caminho)
BowTrace (debug) ◀── todas as entregas e observações
```
