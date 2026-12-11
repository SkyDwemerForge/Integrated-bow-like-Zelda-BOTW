# Contract: linhas de diagnóstico no log (build debug)

Só na build debug (`BOW_DEBUG_LOG`), em `Documents\My Games\Skyrim Special Edition\SKSE\INTEGRATEDBOW.log`. O texto
exato pode variar; os campos entre `<>` são obrigatórios, porque o [quickstart](../quickstart.md) depende deles.

## Eventos de entrada (já existe)

```text
[EventFilter] ShouldFilterBow: unifiedCode=<n> rawIdCode=<n> userEvent=<nome> value=<v> heldSecs=<s> ...
```

Sai para todo botão de mouse, teclado e controle, inclusive fora da hotkey. O cenário 0 usa esta linha para confirmar
o nome do evento do block.

## Cancelamento do período de graça (FR-011)

```text
[GraceCancel] start button=<Right|Left> shape=<Tap|Mirror> device=<mouse|gamepad> idCode=<n> userEvent=<nome> desiredRight=<FormID hex|none> desiredLeft=<FormID hex|none>
[GraceCancel] exit reason=AttackOrBlock path=<immediate>
```

## Espera pelo equipamento (R4)

Uma linha por quadro enquanto espera, no máximo a cada 100 ms:

```text
[GraceCancel] wait t=<ms desde start> rightOK=<0|1> leftOK=<0|1> weaponState=<n> isEquipping=<0|1|?> isUnequipping=<0|1|?> sawSwap=<0|1>
```

`?` = variável não encontrada no grafo.

## Ação e fim

```text
[GraceCancel] ready t=<ms desde start>
[GraceCancel] press button=<Right|Left> shape=<Tap|Mirror>
[GraceCancel] release held=<ms>
[GraceCancel] rearm button=<Right|Left> shape=<Tap|Mirror> t=<ms desde start>
[GraceCancel] superseded held=<ms>
[GraceCancel] discard reason=<timeout|blocked|hotkey|force|released> stage=<WaitingReady|Pressed>
[GraceCancel] anim tag=<evento de animação> t=<ms desde start> stage=<WaitingReady|Pressed>
[GraceCancel] swallow device=<mouse|gamepad> idCode=<n> userEvent=<nome> value=<v> stage=<...>
[GraceCancel] idle
```

`swallow` registra cada evento removido pelo R3.

## Equipamento anterior com magias (FR-015, research R10)

Ao entrar no modo arco, uma linha por mão:

```text
[Equip] enter capture hand=<right|left> kind=<item|spell|empty> form=<FormID hex|none> name='<nome>'
```

Ao sair, para cada magia (as linhas `[Equip] restore equip|unequip ...` dos itens de inventário continuam como hoje):

```text
[Equip] restore spell hand=<right|left|both> form=<FormID hex> name='<nome>' result=<equipped|not-known>
```
