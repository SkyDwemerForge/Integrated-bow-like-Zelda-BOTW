# Quickstart: validação no jogo

**Feature**: [spec.md](spec.md) | **Rastro**: [contracts/debug-trace.md](contracts/debug-trace.md) | **Research**:
[research.md](research.md)

## Pré-requisitos

- Build **debug** instalada por último no MO2 (a última build instalada é a que o jogo carrega).
- Mod **SkipEquipAnimation** instalado. Opção **"Skip equip animation on return to melee"** ligada; "Skip bow equip
  animation" no valor de costume (anotar qual).
- Modo **Hold** com Auto Attack (o caso mais usado), "S delay" no padrão.
- Inventário: espada de uma mão, espada de duas mãos, escudo, tocha, cajado, um pergaminho, e magias de uma mão
  (por exemplo Chamas e Fagulhas) e uma de duas mãos (por exemplo uma runa de mestre ou outra magia de duas mãos
  conhecida). `player.addspell` e `player.additem` no console servem.
- Log: `Documents\My Games\Skyrim Special Edition\SKSE\INTEGRATEDBOW.log`.

## Como testar uma linha da matriz

1. Equipar a combinação pelo menu e **sacar** (postura de combate).
2. Segurar a hotkey, atirar uma vez, soltar e deixar o período de graça acabar (**saída normal**).
3. Olhar cada mão durante o retorno: a animação de equipar tocou? Anotar `sim` / `não`.
4. Logo depois do retorno: atacar com a arma e/ou lançar a magia de cada mão uma vez. Funcionou no primeiro comando?
5. Repetir os passos 2 a 4 saindo por **ataque** durante o período de graça (botão de ataque da mão com arma, ou de
   conjurar se só houver magia).
6. Só nas linhas **1, 2, 3 e 12** (as combinações em que o block existe, FR-002): repetir os passos 2 a 4 saindo por
   **block** durante o período de graça.
7. No log, achar o trecho do retorno (`ExitBowMode`) e copiar: a linha `skip-return`, as linhas `skip-window`, as
   linhas `[Equip] restore` (para ver por onde o escudo e a tocha voltam, research R5), os `clip activate` com `Equip`
   no nome e a linha `skip-return done`.

Um clip de equipar **pulado** aparece como `clip activate` seguido do `clip deactivate` do mesmo nome um ou dois quadros
depois, com a janela aberta. Um clip que **tocou** dura centenas de milissegundos ou ativou com a janela fechada.

## Matriz

Colunas por mão: **Anim** (animação de equipar tocou: sim/não), **Item** (voltou o item certo: ok/errado), **Uso**
(atacou ou lançou no primeiro comando: ok/falhou). Uma tabela para "antes" (build da T009: rastro completo, comportamento
de hoje) e outra para "depois", com saída normal, por ataque e, nas linhas 1, 2, 3 e 12, por block. A tabela "antes" vai para a research como R8 (resultado), a "depois" para a seção de
validação do tasks.md.

| # | Direita | Esquerda | Grupo | Anim D | Anim E | Item D/E | Uso D/E | Clips de equipar (nomes) | Observação |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | espada 1M | vazio | controle | | | | | | |
| 2 | espada 1M | escudo | controle | | | | | | |
| 3 | espada 2M | (2M) | controle | | | | | | |
| 4 | espada 1M | espada 1M | controle | | | | | | |
| 5 | espada 1M | magia | **relatado** | | | | | | |
| 6 | magia | espada 1M | **relatado** | | | | | | |
| 7 | magia A | magia B | só magia | | | | | | |
| 8 | magia A | magia A | só magia | | | | | | |
| 9 | magia | vazio | só magia | | | | | | |
| 10 | vazio | magia | só magia | | | | | | |
| 11 | magia 2M | (2M) | só magia | | | | | | |
| 12 | magia | escudo | misto | | | | | | |
| 13 | magia | tocha | misto | | | | | | |
| 14 | cajado | magia | misto | | | | | | |
| 15 | pergaminho | espada 1M | pergaminho | | | | | | |
| 16 | espada 1M | pergaminho | pergaminho | | | | | | |

## Cenário 1 — Matriz "antes" (US1, FR-001 a FR-003, SC-001)

Com a build debug da T009 (fase 2 do tasks): rastro completo, comportamento de hoje (o teste `hasSpell()` ainda está
lá e aparece como `why=spell-excluded`). Preencher a matriz inteira.

**Esperado pela research**: linhas 1 a 4 sem animação; linhas 5 a 16 com animação nas duas mãos (o teste `hasSpell()`
desliga a janela; nas linhas 15 e 16 por causa do pergaminho). Anotar também os **nomes dos clips de equipar de magia**
e o tempo entre `ExitBowMode` e o primeiro `clip activate` de equipar (R2). Anotar por onde o escudo e a tocha voltam
(linhas `[Equip] restore`: no retorno, no finalize ou nos dois) e se algum clip de equipar ativa durante o finalize
(R5). Se alguma linha de magia **já tiver
problema de uso** (ataque ou magia recusados) com o comportamento de hoje, anotar: é um problema à parte do skip.

## Cenário 2 — Portão: H1 com o teste removido (research R1, R2)

Com a build de teste da T015 (sem o teste `hasSpell()`; não é entregue antes da conclusão, FR-003), repetir as linhas
5 a 16.

Critérios por linha:

1. **Uso**: arma e magia funcionam no primeiro comando, nas duas saídas. `skip-return done` mostra `iR`/`iL` = 9 na mão
   com magia e diferente de 9 na mão com arma.
2. **Janela**: nenhum `clip activate` de equipar entre o `skip-window close` e o `skip-return done`. Se houver → aplicar
   o R4 e repetir.
3. **Nome**: os clips de equipar de magia têm `Equip` no nome e são pulados. Se não → limitação do SkipEquipAnimation
   (R2), dica do menu com limitação.

Se o critério 1 falhar em alguma linha, **parar**: aplicar o plano B (R3) e repetir este cenário. Anotar o resultado na
research.

## Cenário 3 — Matriz "depois" (US2, US3, SC-002, SC-003, SC-005)

Com a build final, preencher a matriz inteira de novo.

**Esperado**: linhas 5 e 6 sem animação nas duas mãos, 10 de 10 retornos cada (SC-002). Linhas 7 a 16 sem animação,
ou com a limitação documentada na dica (SC-005). **Uso** ok em 100% das linhas (SC-003).

## Cenário 4 — Sem regressão (US4, FR-008 a FR-010, SC-004)

1. Linhas 1 a 4 e 12, 13: o resultado "depois" é igual ou melhor que o "antes" nas mãos com arma e escudo (nenhuma
   animação de equipar a mais, item certo, uso ok; FR-009). O escudo não fica invisível em mais casos que antes
   (problema conhecido tratado à parte: anotar se aparecer, comparando com a matriz "antes").
2. Opção **desligada**, linhas 5 e 6: a animação de equipar toca normalmente nas duas mãos.
3. Logo depois de um retorno da linha 5, trocar a espada por outra pelo menu de favoritos: a troca toca a animação
   normal (a janela não vazou, FR-010). No log, o `skip-window close` veio antes da troca.
4. Linha 5 com as armas **guardadas** antes de entrar no modo arco: o equipamento volta guardado, nada fica sacado.
5. Linha 5 no modo **Toggle**: mesmo resultado do modo Hold.
6. Linha 5, entrar no modo arco de novo logo depois do retorno: a entrada se comporta como a opção "Skip bow equip
   animation" manda, nada além.
7. Linha 5, **magia esquecida**: entrar no modo arco, abrir o console e digitar `player.removespell <FormID da magia>`,
   fechar e deixar o modo arco sair. A mão da magia fica vazia, a mão com a espada volta sem animação de equipar, e o
   rastro mostra `skip-return done` sem `timeout=1`. Devolver a magia com `player.addspell` depois.

## Cenário 5 — Sem o SkipEquipAnimation (caso de borda)

Desativar o SkipEquipAnimation no MO2, opção ligada, linhas 1 e 5: as animações tocam normalmente, nada quebra, arma e
magia funcionam.

## Build

`cmake --build` dos presets release e debug sem erros nem avisos novos. Fazer a **debug por último** antes de testar.
