# Contract: linhas novas do rastro (build debug)

Mesmo formato e mesmo arquivo de
[specs/004-auto-attack-rework/contracts/debug-trace.md](../../004-auto-attack-rework/contracts/debug-trace.md)
(`BOW_TRACE`, `Documents\My Games\Skyrim Special Edition\SKSE\INTEGRATEDBOW.log`). Na build release nada disso é
compilado. Os campos entre `<>` são obrigatórios, porque a [matriz do quickstart](../quickstart.md#matriz) é preenchida
a partir deles. As linhas `clip activate|deactivate` da spec 004 continuam sendo a prova de que um clip de equipar
tocou ou foi pulado.

## Decisão do retorno

```text
[Trace] f=<n> skip-return enabled=<0|1> why=<option-off|spell-excluded|on> R=<HandKind> L=<HandKind>
```

Uma linha no começo de `RestorePrevWeaponsAndAmmo`. `HandKind` conforme o [data-model](../data-model.md). O rastro entra
**antes** da remoção do teste `hasSpell()` (fase 2 do tasks), para que a matriz "antes" também o tenha: nela aparece
`why=spell-excluded`. Depois da remoção, só `option-off` e `on`.

## Janela do skip

```text
[Trace] f=<n> skip-window open why=<return|finalize|bow-enter> cap=<ms>
[Trace] f=<n> skip-window close why=<timer|return-done|cap|cancel> openMs=<tempo aberta>
```

Uma linha a cada vez que `InstantEquipAnim` muda de valor pelo mod. `return-done` só existe se o R4 for aplicado.
`finalize` só existe se o R5 for aplicado. `cancel` é defesa: hoje nada no código chama `SkipEquipController::Cancel()`,
então a linha não deve aparecer; se aparecer, algo novo passou a cancelar a janela. `bow-enter` é a janela da opção
"Skip bow equip animation" (só registrada, não muda).

## Fim do retorno

```text
[Trace] f=<n> skip-return done ms=<desde a decisão> R=<form|empty> L=<form|empty> iR=<iRightHandType> iL=<iLeftHandType> weaponState=<n> sawSwap=<0|1>[ timeout=1]
```

Uma linha quando a **regra de fim do retorno** do [data-model](../data-model.md) é satisfeita (a mesma de "pronto" da
spec 003: no mínimo 100 ms, mãos com o item esperado, sem troca em andamento, e troca já vista ou 350 ms), ou no limite
de 2 s com `R`/`L` mostrando o que está de fato na mão e `timeout=1` no fim da linha. `sawSwap` mostra se a troca foi
vista ou se valeu o caso sem animação. Ler o grafo antes desse ponto não vale: no quadro da saída as mãos já informam o
item novo e o grafo ainda não se atualizou (research R4).

`iR`/`iL` são lidos do grafo (`-1` se a variável não existir): com magia na mão, o valor esperado é 9
(SkipEquipAnimation, `kGraphMagic`). É a prova de H1 (research R1).

## Plano B (só se aplicado, R3)

```text
[Trace] f=<n> skip-return spells-deferred R=<form|-> L=<form|->
[Trace] f=<n> skip-return spells-equipped R=<form|-> L=<form|-> why=<window-closed|reset>
```

## Itens de uma mão guardados pelo jogo (R10)

```text
[Trace] f=<n> enter last1h=<form|empty>,<form|empty>
```

Na entrada do modo arco, logo depois das linhas `[Equip] enter capture`: o `PlayerCharacter::lastOneHandItems` do jogo.
O mesmo valor sai no fim das linhas `skip-return enabled=…` (`last1h=`, antes de o retorno zerá-lo) e
`skip-return done …` (`last1h=`, depois da troca).
