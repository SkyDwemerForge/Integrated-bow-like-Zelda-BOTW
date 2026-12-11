# Quickstart: validar os conjuntos e a roda

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md)

## Pré-requisitos

- Build `release` e `debug` sem avisos (Developer PowerShell for VS 18):

  ```powershell
  cmake --preset release; cmake --build build/release
  cmake --preset debug;   cmake --build build/debug
  ```

  O MO2 usa a **última** build feita. Para ver os logs `[Sets]`, `[Wheel]` e `[Popup]`, faça a build `debug` por último.
- `mod resources/` copiado para a pasta do mod no MO2, incluindo `IntegratedBow.ini` (com `[Sets]`) e
  `IntegratedBow_Styles.ini` (com `[Wheel]`).
- Wheeler instalado (ícones de botão). Um teste roda sem ele (cenário 20).
- Um save com: dois arcos, duas cópias do mesmo arco (uma melhorada), uma besta, flechas de dois tipos e virotes.
- Um save feito com a versão anterior do mod, com arco escolhido e flecha preferida (cenário 17).
- Testar com teclado e mouse e com controle.

Hotkeys padrão: popup `H` / `RB + LB`; ativação `V`.

## Cenários

| # | Passos | Resultado esperado | Cobre |
| --- | --- | --- | --- |
| 1 | Inventário, cursor num arco, `H` | Popup com 4 pares em anel (1 no alto, horário), o ativo com o anel `ActiveColor`, números 1–4 | FR-009, FR-010 |
| 2 | No popup, clique no arco do par 3; cursor numa flecha, reabrir, clique na flecha do par 2 | Só o par 3 ganha o arco e só o par 2 a flecha; nada é equipado; o "(chosen)"/ícone do DIII não muda (ativo é o 1) | FR-011, FR-007 |
| 3 | Clique direito no arco do par 3 | Só esse círculo limpa | FR-011 |
| 4 | Colocar o mesmo arco nos pares 1 e 2 | Os dois aceitam | FR-006 |
| 5 | Quick Choose (`V`) num arco com o popup fechado | O arco vai para o conjunto ativo; mensagem e som de hoje | FR-012 |
| 6 | Modo arco ativo, inventário aberto (modo segurar, soltar `V` no menu), popup, clicar | Nada muda; dica de sair do modo arco | FR-012a |
| 7 | Fora de menus, modo inativo: segurar `H` | A roda abre com 4 fatias, o ativo marcado; o jogo **não** pausa nem fica lento; dá para andar com WASD | FR-013, FR-014, FR-016, FR-020 |
| 8 | Com a roda aberta: mover o mouse, clicar, tentar atacar | A câmera não gira; o personagem não ataca; a fatia apontada acende | FR-020, SC-006 |
| 9 | Apontar o par 2 e soltar `H`; ativar o modo arco | Roda fecha; HUD mostra o par 2 na hora; nada equipado até `V`; `V` equipa o arco e a flecha do par 2 | FR-015, FR-017, FR-018, SC-002 |
| 10 | Segurar `H` e soltar sem mexer o mouse | Roda fecha, nada muda | FR-015 |
| 11 | Apontar um par vazio (ou só com flecha) e soltar | Roda fecha, nada muda (fatia apagada) | FR-017 |
| 12 | Par com arco e sem flecha: escolher e ativar o modo | Modo usa a flecha equipada | US2-4 |
| 13 | Roda aberta: `Esc`; reabrir e abrir o console (`~`) | `Esc` fecha sem abrir o diário; o console fecha a roda; nada muda | FR-019 |
| 14 | Controle: segurar `RB + LB`, apontar com o analógico direito, soltar o analógico, soltar `LB` | A fatia continua apontada depois de soltar o analógico; soltar `LB` escolhe; `Y` cancela; o analógico esquerdo anda | FR-014, FR-015 |
| 15 | Modo arco ativo (em combate e fora): segurar `H`; puxando o arco: segurar `H` | Sai do modo, armas de antes voltam (fora de combate depois de guardar o arco), a roda abre; puxando, a flecha **não** sai | FR-023, FR-025, SC-003 |
| 16 | Modo ativo fora de combate: segurar `H`, escolher outro par **antes** de o arco terminar de ser guardado; depois `V` | Armas de antes voltam e o arco antigo não fica equipado; `V` equipa o arco novo (log `[Sets] pending` se a escolha esperou) | FR-023, R6 |
| 17 | Logo após apertar `V` (arco ainda sendo equipado), segurar `H` | O modo não fica ativo; o equipamento volta; a roda abre | FR-024 |
| 17b | Modo apertar (e depois auto draw desligado): ativar o modo, puxar o arco segurando o clique, segurar `H`, soltar o clique com a roda aberta | A flecha **não** sai, nem ao abrir a roda nem ao soltar o clique; o equipamento volta | FR-025 |
| 18 | Modo segurar: segurar `V`, segurar `H`, fechar a roda com `V` ainda apertado | O modo não volta até soltar `V` | FR-026 |
| 19 | Aba General: número 6; abrir popup e roda | 6 pares; montar o 5 e o 6; voltar a 4: somem; voltar a 6: reaparecem iguais | FR-002, FR-005, US4 |
| 20 | Ativo = 6, reduzir para 4 | Ativo vira o primeiro visível com arco (ou o 1); HUD mostra esse par | FR-005 |
| 21 | Número 1; segurar `H` | Roda com uma fatia, sem o número do conjunto; o popup do inventário fica igual ao da spec 006 (sem número) | US4-5 |
| 22 | Salvar, sair, carregar | Conjuntos, ativo e número iguais; `SaveBows.json` com `"version": 4`, `sets` com 8 e `active` | FR-004, FR-027, SC-005 |
| 23 | Carregar o save da versão anterior | Par antigo no conjunto 1, ativo; outros vazios | FR-008, SC-004 |
| 24 | Vender o arco do par 2; abrir a roda; comprar de volta | Fatia 2 apagada e não escolhível; volta a ser escolhível depois de comprar. Se o 2 era o ativo: a HUD some em até 250 ms e `V` não faz nada até o arco voltar; ao comprar, a HUD volta | Edge Cases |
| 25 | Popup e ativação iguais (`H`/`H`) fora de menus; depois ativação `V` e popup `Shift + V` | `H` abre a roda e não ativa o modo; `Shift + V` abre a roda sem ativar o modo | Edge Cases, §2 |
| 26 | Sem o Wheeler | A roda funciona; dicas em texto | FR-022 |
| 27 | `[Sets] Count = 12` no ini à mão | Carrega como 8, uma linha de log | FR-027 |
| 28 | Aba HUD, seção Wheel: mudar escala, deslocamento e cores | A prévia acompanha; valores salvos no `IntegratedBow_Styles.ini` | FR-021 |
| 29 | Integrated Magics junto: abrir a roda e a do Magics | Uma não abre nem fecha a outra | Edge Cases |
