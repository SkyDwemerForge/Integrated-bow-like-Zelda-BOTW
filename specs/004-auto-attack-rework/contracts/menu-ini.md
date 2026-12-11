# Contract: menu do mod e INI

O que o jogador vê e o que fica salvo. Tudo o que não está aqui continua como hoje.

## INI (`IntegratedBow.ini`)

| Seção / chave | Antes | Depois |
|---|---|---|
| `[Patches] CancelHoldExitDelayOnAttackPatch` | lida e gravada | **removida**: ignorada na leitura (qualquer valor, sem erro); apagada do arquivo no próximo `Save` (FR-023, research R13) |
| `[Input] AutoDrawEnabled` | lida e gravada | sem mudança |

Não há chave para escolher o caminho de entrega (clarificação 3).

## Menu do mod

| Item | Antes | Depois |
|---|---|---|
| "Cancel hold exit delay on attack" e dica | checkbox na seção de patches | **removido** (FR-023) |
| "Auto draw arrow" (`Item_AutoDrawEnabled`) | checkbox | sem mudança |

## Textos (`IntegratedBow_Strings.txt` e padrão no código)

| Chave | Mudança |
|---|---|
| chaves da opção "Cancel hold exit delay on attack" (rótulo e dica) | removidas |
| dica do modo Hold, se citar a opção removida | atualizada para dizer que ataque ou block encerra o modo arco a qualquer momento com Auto Attack |
