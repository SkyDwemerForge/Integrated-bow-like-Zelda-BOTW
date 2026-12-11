# Contract: entrega e observação dos comandos de ataque

Garantias internas entre o controle do mod (`AutoAttackController`, `PostExitActionState`), a entrega
(`AttackDelivery`) e os observadores. O [quickstart](../quickstart.md) verifica cada uma pelo
[rastro](debug-trace.md).

## G1. Nenhum comando do mod na fila global

O mod nunca coloca comandos de ataque ou block na fila de input do jogo. Todo comando passa por
`AttackDelivery::Deliver`, que chama o `AttackBlockHandler` direto (research R1). A fila sintética continua existindo
só para o replay da spec 002, que reenvia eventos **reais** do jogador retidos enquanto a hotkey exclusiva é decidida.

## G2. Entrega só com os controles liberados

`Deliver` só chama o handler se todas as checagens da research R3 passarem. Se uma falhar, o comando termina como
`NotDelivered(reason)` e o handler não é chamado.

## G3. Uma entrega, um escopo

Cada chamada a `ProcessButton` do mod roda dentro de um `DeliveryScope` com o id do comando. Escopos não se aninham:
uma entrega dentro de outra é um erro de programação, registrado no rastro, e a interna é recusada como
`cannot-process`.

## G4. Observadores não mudam o resultado

Os hooks de `TESActionData::Process`, `NotifyAnimationGraph` e `hkbClipGenerator::Activate/Deactivate` sempre chamam a
função anterior da cadeia (o jogo ou outro mod, como o SkipEquipAnimation) com os mesmos argumentos e devolvem o mesmo
resultado.

**Única exceção** (research R6): uma ação `RightRelease` ou `LeftRelease` do jogador, vista dentro de um
`DeliveryScope` com `suppressRelease = true`, não chama a função anterior e devolve `false`. Isso só acontece para o
soltar que o próprio mod entrega para cancelar o disparo.

## G5. Observação barata para outros atores

Nos hooks de ação e de clip, a primeira coisa feita é comparar o ator com o jogador. Para outros atores, o thunk só
chama a função anterior e sai, sem alocar nem travar mutex.

## G6. Controle só na thread principal

Observadores só escrevem na `ObservationQueue`. O estado de `AutoAttackController` e `PostExitActionState` só muda
dentro de `ProcessBowLogic`, na thread principal, ao ler a fila uma vez por quadro.

## G7. Toda nova tentativa tem um sinal

Um comando recusado por motivo passageiro só é entregue de novo depois de um sinal de mudança de estado observado
(research R11). Recusa permanente nunca gera nova tentativa.

## G8. Nada fica preso

Todo estado diferente de `Idle` termina por confirmação, por recusa permanente, por interrupção
observada ou pelo limite de segurança. Ao sair do controle por um caminho que não é o disparo, o handler recebe o
soltar com supressão (G4), para não ficar com o botão "segurado".
