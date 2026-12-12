# Contract: texto da opção no menu

A opção continua com a mesma chave no INI (`[Patches] SkipEquipReturnToMeleePatch`) e o mesmo rótulo. Só a dica muda,
para dizer que magias e pergaminhos também voltam sem animação, e para documentar o que não puder ser corrigido
(FR-011).

Os dois lugares mudam juntos: o texto padrão em `src/UI/UI_IntegratedBow.cpp` e a linha
`Item_SkipEquipReturnToMelee_Tip` em `mod resources/SKSE/Plugins/IntegratedBow_Strings.txt`.

## Texto quando tudo funciona (H1 confirmada, R2 sem limitação)

```text
Item_SkipEquipReturnToMelee_Tip=When enabled, the plugin will skip equip animations when restoring your previous weapons, spells and scrolls after exiting bow mode. Requires Skip Equip Animation.
```

## Texto com limitação (plano B do R3, ou clip de magia sem "Equip" no nome, R2)

```text
Item_SkipEquipReturnToMelee_Tip=When enabled, the plugin will skip equip animations when restoring your previous weapons and scrolls after exiting bow mode. Spells come back with their normal equip animation. Requires Skip Equip Animation.
```

Se a limitação valer só para parte das combinações, a frase do meio diz quais (por exemplo, "Two-handed spells come back
with their normal equip animation"). Nenhuma chave nova.
