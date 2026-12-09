# Quickstart: validar que ativar o arco não dispara outros mods

**Feature**: [spec.md](spec.md) | **Contracts**: [item-unique-id.md](contracts/item-unique-id.md),
[debug-log.md](contracts/debug-log.md)

## Pré-requisitos

- Build **debug** instalada no MO2 (`D:\ModdingSkyrim\MO2\mods\INTEGRATEDBOW\SKSE\Plugins`). Compile a debug por último
  ou copie `build\debug\INTEGRATEDBOW.dll` e `.pdb` para lá; o Ninja não copia se não houve recompilação.
- Mod **Perk Point Book** ativo, com o livro "Ancient Text" no inventário.
- O save afetado de 2026-12-08 (arco "Long Bow" escolhido com `uniqueID=1`). Guarde uma cópia **antes** de testar,
  porque o cenário 2 reescreve a marca.
- Log: `C:\Users\igora\OneDrive\Documentos\My Games\Skyrim Special Edition\SKSE\INTEGRATEDBOW.log`.

## Cenário 0: confirmar a causa (antes da correção)

Com a build debug que só tem o diagnóstico (antes de mudar como a marca é criada):

1. Carregar o save afetado.
2. No log, achar o bloco `[UniqueID] dump begin reason=load`.
3. **Esperado**: uma linha para "Ancient Text" e outra para "Long Bow" com o **mesmo** `uid`, e `duplicates` ≥ 1. Anotar
   o `owner` que o jogo deu ao livro: ele define o dono das marcas novas (research R2).
4. Se o livro e o arco **não** compartilharem o número, parar e reabrir a investigação: a causa é outra.

## Cenário 1: arco novo, nenhum outro mod reage (US1, SC-001)

1. Em um save sem arco escolhido, escolher um arco: equipar um arco segurando a hotkey.
2. Ativar e desativar o modo arco 20 vezes.
3. **Esperado**: "How many perk points?" nunca aparece. No log, `[UniqueID] chosen bow ... action=created` com
   `owner` igual ao do livro e `uid` diferente de todos os outros; `duplicates=0` em todos os `dump`.

## Cenário 2: save afetado é reparado sozinho (US2, SC-002)

1. Carregar a cópia do save afetado.
2. Sem fazer mais nada, ativar o modo arco.
3. **Esperado**: a janela não abre. O log tem `[UniqueID] chosen bow ... action=repaired ... old_uid=1 reason=owner0`
   (ou `duplicate`), e o `dump reason=enter` seguinte tem `duplicates=0`.
4. Abrir o inventário: o mesmo "Long Bow" continua marcado como escolhido (ícone do DIII, se instalado).
5. Salvar, carregar esse novo save e ativar de novo: `action=reused`, sem janela.

## Cenário 3: cópia certa entre duas iguais (US3, SC-003)

1. Ter duas cópias do mesmo arco, uma melhorada na forja.
2. Escolher a melhorada; salvar, sair do jogo, abrir e carregar. Repetir 5 vezes.
3. **Esperado**: o modo arco equipa a cópia melhorada nos 5 ciclos.

## Cenário 4: SE 1.5.97 (SC-005)

Repetir os cenários 1 e 3 no Skyrim SE 1.5.97 com a **mesma** DLL.

## Cenário 5: release não grava diagnóstico

Compilar a release, instalar e repetir o cenário 1: o resultado é o mesmo, e o log não tem linhas `[UniqueID]` nem
`[Equip]`.
