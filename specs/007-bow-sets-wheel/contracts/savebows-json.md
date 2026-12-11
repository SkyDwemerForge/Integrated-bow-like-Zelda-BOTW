# Contract: `SaveBows.json` versão 4 e `[Sets]` do `IntegratedBow.ini`

**Requisitos**: FR-001 a FR-005, FR-008, FR-027 | **Research**: R3, R4

## `SaveBows.json`

Arquivo: `Data/SKSE/Plugins/SaveBows.json` (ao lado da DLL). Uma entrada por save, com o nome do `.ess` sem extensão,
em minúsculas, como hoje.

### Escrita (versão 4)

```json
{
  "version": 4,
  "saves": {
    "save 12 - lydia  whiterun  01.23.45": {
      "bow": 77345, "bowUniqueID": 5, "arrow": 79712,
      "sets": [
        { "bow": 77345, "bowUniqueID": 5, "arrow": 79712 },
        { "bow": 81234, "bowUniqueID": 0, "arrow": 0 },
        { "bow": 0, "bowUniqueID": 0, "arrow": 0 },
        { "bow": 0, "bowUniqueID": 0, "arrow": 0 },
        { "bow": 0, "bowUniqueID": 0, "arrow": 0 },
        { "bow": 0, "bowUniqueID": 0, "arrow": 0 },
        { "bow": 0, "bowUniqueID": 0, "arrow": 0 },
        { "bow": 0, "bowUniqueID": 0, "arrow": 0 }
      ],
      "active": 0
    }
  }
}
```

| Chave | Tipo | Regra |
| --- | --- | --- |
| `sets` | array de 8 objetos | Sempre 8 na escrita, inclusive os além de `N` (FR-005) |
| `sets[i].bow` | uint (FormID de runtime) | `0` = sem arco |
| `sets[i].bowUniqueID` | uint 0..65535 | `0` = qualquer cópia |
| `sets[i].arrow` | uint (FormID de runtime) | `0` = sem flecha |
| `active` | uint 0..7 | Índice do conjunto ativo |
| `bow`, `bowUniqueID`, `arrow` | como na versão 3 | Cópia do conjunto ativo, para a versão anterior do mod |

### Leitura

| Entrada | Resultado |
| --- | --- |
| Com `sets` (array) | Conjuntos lidos na ordem; faltando, vazios; além de 8, ignorados. Campos ausentes ou não numéricos = 0 |
| `active` ausente ou fora de `0..7` | `0` |
| Sem `sets` (versão 3, objeto com `bow`/`bowUniqueID`/`arrow`) | Conjunto 1 = o par; os outros vazios; `active = 0` (FR-008) |
| Número puro (versão 1) | Conjunto 1 = `{bow: número}`; `active = 0` |
| Save sem entrada | Tudo vazio, `active = 0` |

Depois de ler: um arco cujo `formID` não existe mais (mod removido) é limpo **só no espelho**, não no conjunto; a fatia
aparece indisponível. Se o arquivo não pôde ser lido (`_loadOK == false`), nada é gravado, como hoje.

## `[Sets]` em `IntegratedBow.ini`

```ini
[Sets]
; Quantos conjuntos de arco e flecha aparecem no popup do inventário e na roda (1 a 8).
Count = 4
```

| Chave | Tipo | Faixa | Padrão |
| --- | --- | --- | --- |
| `Count` | int | `1 .. 8` (fora da faixa: o limite mais próximo, com uma linha de log) | `4` |

Seção ausente ou valor não inteiro: `4`. A aba General grava a chave ao aplicar.

## Aba General

Uma linha nova, depois do modo e do auto draw: "Number of sets" (`General_SetCount_Label`), controle inteiro de 1 a 8,
com a dica `General_SetCount_Tip` ("Sets beyond this number are kept and come back if you raise it."). Mudar o valor
marca a configuração como alterada, como os outros campos.
