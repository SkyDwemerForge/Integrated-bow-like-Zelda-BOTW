# Data Model: Ativar o arco não pode disparar outros mods

**Feature**: [spec.md](spec.md) | **Research**: [research.md](research.md)

## Entidades

### Marca de identificação de item (`RE::ExtraUniqueID`)

Dado do jogo, guardado na `ExtraDataList` de uma cópia de item no inventário.

| Campo | Tipo | Regra |
| --- | --- | --- |
| `baseID` (dono) | FormID | MUST seguir a convenção do jogo observada em R1 (esperado: `0x00000014`, o jogador). Dono 0 = marca legada criada pelo mod antigo. |
| `uniqueID` (número) | `uint16` | MUST vir de `InventoryChanges::GetNextUniqueID()` do inventário do jogador. 0 = sem marca. |

**Invariante (SC-004)**: no inventário do jogador, nenhum número se repete entre duas cópias de item, de qualquer tipo e
qualquer dono (o contador do jogo é um só por inventário).

### Arco escolhido (`BowState::IntegratedBowState::chosenBow`)

| Campo | Tipo | Regra |
| --- | --- | --- |
| `base` | `TESBoundObject*` | O tipo de arco. Nulo = nenhum arco escolhido. |
| `extra` | `ExtraDataList*` | A cópia escolhida. Pode ser nula enquanto o arco só existe no contêiner base (R7). O reparo MUST manter o mesmo ponteiro (a condição do DIII compara por ele). |

### Persistência do arco escolhido

| Onde | Campos | Observação |
| --- | --- | --- |
| `IntegratedBow.ini` (`BowConfig`) | `chosenBowFormID`, `chosenBowUniqueID` | Passa a guardar o número dado pelo contador do inventário. Atualizado e salvo no reparo. |
| `SaveBowDB` (JSON por save) | `bow`, `bowUniqueID` | Sem mudança de formato. O novo número é gravado no próximo save pelo fluxo existente. |
| Save do jogo | a `ExtraUniqueID` na `ExtraDataList` do arco | O jogo grava e restaura a marca junto com o item. |

O formato de nenhum desses arquivos muda. Só muda o **significado** do número: antes era "n-ésima cópia deste arco";
agora é "marca única no inventário do jogador". Valores antigos continuam legíveis e são reparados (R4).

## Estados da marca da cópia escolhida

```text
            escolher arco / carregar save
                      │
                      ▼
   ┌──────────── sem ExtraDataList ────────────┐   (arco só no contêiner base, R7)
   │  equipa sem marca; o jogo cria a entrada  │
   └───────────────────┬───────────────────────┘
                       ▼
                 sem marca ──── criar (R2) ─────────────┐
                       │                                 ▼
   marca existente ────┤                          marca válida ◄── reutilizar (FR-003)
                       │                                 ▲
                       └─ dono 0 ou nº repetido ─► marca legada ── reparar (R4): regravar no lugar
```

| Transição | Gatilho | Efeito persistido |
| --- | --- | --- |
| sem marca → válida | primeira resolução da cópia escolhida | `chosenBowUniqueID` = novo número; ini salvo |
| legada → válida | qualquer resolução (`LoadChosenBow`, `EnsureChosenBowInInventory`, `SetChosenBow`) | marca regravada (dono e número novos); `chosenBowUniqueID` = novo número; ini salvo |
| válida → válida | qualquer resolução | nenhum |

## Validação

- Uma marca é **válida** se dono ≠ 0 **e** o número não aparece em outra cópia do inventário do jogador, seja qual for o dono.
- O reparo nunca altera a marca de **outro** item: só a da cópia escolhida.
- Se `GetNextUniqueID` falhar (inventário do jogador indisponível), nenhuma marca é criada e o arco continua utilizável
  sem marca, como em R7. A tentativa se repete na próxima resolução.
