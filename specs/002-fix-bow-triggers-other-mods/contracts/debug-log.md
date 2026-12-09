# Contract: linhas de diagnóstico no log (build debug)

Todas as linhas abaixo saem só na build debug (`BOW_DEBUG_LOG`, ligado por `INTEGRATEDBOW_DEBUG`) no arquivo
`Documents\My Games\Skyrim Special Edition\SKSE\INTEGRATEDBOW.log`. A release não grava nenhuma delas. O texto exato pode
variar; os campos entre `<>` são obrigatórios, porque o [quickstart](../quickstart.md) depende deles.

## Lista de marcas do inventário (FR-007, SC-004)

Ao carregar o save e ao entrar no modo arco:

```text
[UniqueID] dump begin reason=<load|enter> count=<n>
[UniqueID] item form=<FormID hex> name='<nome>' owner=<FormID hex> uid=<número>
...
[UniqueID] dump end duplicates=<quantidade de números usados por mais de uma cópia>
```

Uma linha `item` por `ExtraDataList` com `ExtraUniqueID` no inventário do jogador. `duplicates=0` é o resultado
esperado depois da correção.

## Marca da cópia escolhida

```text
[UniqueID] chosen bow form=<FormID hex> action=<created|reused|repaired> owner=<FormID hex> uid=<número> [old_owner=<hex> old_uid=<n> reason=<owner0|duplicate>]
```

Os campos `old_*` e `reason` aparecem só em `repaired`.

## Itens equipados e desequipados pelo mod

```text
[Equip] <enter|exit|restore> equip|unequip form=<FormID hex> name='<nome>' extra=<ponteiro> uid=<número ou 0>
```

Uma linha por chamada a `EquipObject`/`UnequipObject` feita pelo modo arco.
