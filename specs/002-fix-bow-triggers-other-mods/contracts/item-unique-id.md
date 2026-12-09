# Contract: marcas de identificação de item no inventário do jogador

**Partes**: INTEGRATEDBOW ↔ o jogo (inventário e máquina de scripts) ↔ scripts de item de outros mods (ex.: Perk Point
Book).

## O que o INTEGRATEDBOW garante

1. **Unicidade**: toda `ExtraUniqueID` que o mod cria ou mantém na cópia escolhida tem um número que não
   existe em nenhum outro item do inventário do jogador.
2. **Origem do número**: o número vem sempre de `InventoryChanges::GetNextUniqueID()` do inventário do jogador, o
   mesmo contador do jogo. O mod nunca escolhe números por conta própria.
3. **Dono preenchido**: o dono segue a convenção do jogo (research R1/R2). O mod nunca cria marcas com dono 0.
4. **Escopo**: o mod só cria, reutiliza ou substitui a marca da **cópia escolhida** do arco. Marcas de outros itens nunca
   são lidas para escrita, movidas ou removidas.
5. **Reutilização**: uma marca válida que já existe na cópia escolhida (dada pelo jogo ou pelo próprio mod) é mantida.
6. **Reparo**: uma marca legada (dono 0 ou número repetido) na cópia escolhida é regravada com dono e número novos na mesma
   `ExtraDataList`.
7. **Equipamento**: entrar e sair do modo arco só equipa e desequipa o arco escolhido, as flechas e o equipamento
   anterior do jogador (e desequipa os itens do `HiddenEquipped.json`, quando o patch está ligado).

## O que o INTEGRATEDBOW espera do jogo

- `GetNextUniqueID` devolve um número ainda não usado no inventário e avança o contador, inclusive em saves antigos.
- A marca gravada na `ExtraDataList` é salva e restaurada com o item.

## Como verificar

- Build debug: o log lista as marcas do inventário ao carregar e ao entrar no modo arco
  ([debug-log.md](debug-log.md)). Nenhum número aparece duas vezes (`duplicates=0`).
- No jogo: com o livro do Perk Point Book no inventário, ativar e desativar o modo arco não abre
  "How many perk points?" ([quickstart.md](../quickstart.md)).
