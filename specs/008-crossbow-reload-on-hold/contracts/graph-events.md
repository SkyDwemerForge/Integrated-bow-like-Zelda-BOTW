# Contract: eventos de grafo que o mod manda para a besta

Complementa [specs/004-auto-attack-rework/contracts/attack-pipeline.md](../../004-auto-attack-rework/contracts/attack-pipeline.md).
As garantias G1 a G8 de lá continuam valendo. Este contrato acrescenta G9 a G12.

## API

```cpp
namespace BowInput::AttackDelivery {
    // Manda a_event ao grafo do jogador dentro de um DeliveryScope com um id de comando novo (o hook de
    // NotifyAnimationGraph grava src=mod(<id>)). Devolve o id e se o grafo aceitou. Só na thread principal
    // (ProcessBowLogic). Não passa pelo AttackBlockHandler nem pela fila global de input (G1).
    struct GraphCommand { std::uint32_t id = 0; bool accepted = false; };
    GraphCommand SendGraphEvent(RE::PlayerCharacter* player, std::string_view a_event, std::string_view a_why);
}
```

Constantes em `include/input/InputTiming.h`:

```cpp
inline constexpr std::string_view kCrossbowInterruptEvent = "<escolhido no cenário 0>";  // research R3
inline constexpr std::string_view kCrossbowReloadEvent = "reloadStart";                  // research R2
inline constexpr std::uint64_t kReloadSafetyLimitMs = 3000;
```

O `RecordClip` de `src/input/EngineObservers.cpp` também grava o clip ativado enquanto um `DeliveryScope` está aberto
na mesma thread, com `src=mod` e o id do comando. É assim que o controle reconhece o clip de recarga (research R2).

## Garantias

- **G9 — Só no escopo.** O mod só manda `kCrossbowInterruptEvent` e `kCrossbowReloadEvent` com `InCrossbowScope()`
  verdadeiro (data-model). Fora disso nenhum evento de grafo novo sai do mod (FR-002, US3).
- **G10 — O virote sai antes.** `kCrossbowInterruptEvent` só sai depois da anotação `arrowRelease` do disparo que o
  próprio mod entregou, e no máximo uma vez por disparo (FR-003, research R4). Se `arrowAttach` já tiver saído, ele não
  é mandado.
- **G11 — Uma recarga por disparo.** `kCrossbowReloadEvent` sai no máximo uma vez por `reloadDeferred_` verdadeiro, e
  só com a besta sacada e pronta (`IsBowReady`). Soltar e segurar a hotkey durante a recarga não manda outra (FR-007).
- **G12 — O período de graça espera a recarga.** Enquanto `IsCrossbowReloading()` for verdadeiro, `exit_.delayTimer`
  não anda. Ataque ou block real continuam saindo na hora (FR-009, FR-010).

## Quem chama

| Chamador | Evento | Quando |
| --- | --- | --- |
| `AutoAttackController::UpdateReleasing` | `kCrossbowInterruptEvent` | primeiro quadro com `arrowRelease`, besta no escopo, `!interruptSent_`, sem `arrowAttach` |
| `AutoAttackController::UpdateWaitingBow` | `kCrossbowReloadEvent` | besta pronta e `reloadDeferred_` |
