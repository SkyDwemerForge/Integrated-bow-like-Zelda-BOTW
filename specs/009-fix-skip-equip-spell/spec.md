# Feature Specification: Skip Equip Animation no retorno também quando há magia nas mãos

**Feature Branch**: `009-fix-skip-equip-spell`

**Created**: 2026-12-11

**Status**: Draft

**Input**: User description: "Skip Equip Animation on return não funcionando quando usando spell. Vamos investigar todos
os casos como esta com espada na esquerda e magia na direita para ver quais casos o skip equip animation não esta
funcionando e então corrigir"

## Contexto

A opção **"Skip equip animation on return to melee"** (requer o mod Skip Equip Animation) promete que, quando o modo
arco termina e o equipamento anterior volta, o personagem **não** toca a animação de sacar/equipar: a arma (ou o que
estava nas mãos) aparece pronta na hora, e o jogador pode atacar sem esperar.

Com as mãos só com armas, escudo ou nada, isso funciona. Quando **uma das mãos tinha uma magia** antes de entrar no modo
arco (o caso relatado: espada na mão esquerda e magia na mão direita), a animação de equipar volta a tocar no retorno,
como se a opção estivesse desligada.

Uma leitura inicial do comportamento atual mostra que isso não é um acaso: hoje o mod **desliga a opção de propósito**
sempre que qualquer mão tinha magia, pergaminho ou grito registrado no momento de entrar no modo arco. A desativação vale
para o retorno inteiro, inclusive para a mão que tinha arma. Não há registro de por que essa exclusão foi feita: pode
ter sido uma precaução, ou um problema real (por exemplo, a magia voltar mas não poder ser lançada). Por isso a correção
começa por uma investigação caso a caso, e só depois muda o comportamento.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Saber exatamente em quais combinações o skip falha (Priority: P1)

Antes de corrigir, o desenvolvedor percorre uma **matriz de combinações** do que estava nas mãos ao entrar no modo arco
(mão direita × mão esquerda, incluindo magias de uma mão, magia de duas mãos, cajado, pergaminho, escudo, tocha, arma de
duas mãos e mão vazia) e registra, para cada uma, com a opção ligada: se a animação de equipar tocou ou não em cada mão,
se o equipamento certo voltou para cada mão, e se a magia pode ser lançada logo depois. O resultado diz quais casos
falham, quais funcionam, e se a exclusão atual das magias protege contra algum problema real.

**Why this priority**: é o que o usuário pediu primeiro ("investigar todos os casos"). Sem a matriz, a correção pode
consertar o caso relatado e quebrar outro, ou remover uma proteção que existia por um motivo.

**Independent Test**: com o mod Skip Equip Animation instalado e a opção ligada, para cada linha da matriz equipar a
combinação, sacar as armas, entrar no modo arco, sair, e anotar o resultado de cada mão. A matriz fica preenchida e
anexada à feature, sem nenhuma mudança de código.

**Acceptance Scenarios**:

1. **Given** a matriz de combinações definida em FR-001, **When** cada combinação é testada no estado atual do mod,
   **Then** cada linha registra, por mão, "animação tocou / não tocou", "equipamento certo / errado" e, para magias,
   "lançável / não lançável".
2. **Given** a matriz preenchida, **When** ela é revisada, **Then** fica claro se a exclusão atual das magias evita algum
   problema real (e qual), ou se é só uma precaução que pode ser removida.

---

### User Story 2 - Espada numa mão e magia na outra voltam sem animação de equipar (Priority: P1)

O jogador está com uma arma de uma mão numa mão e uma magia na outra (nos dois sentidos: espada na esquerda e magia na
direita, ou o contrário), com a opção ligada. Ele entra no modo arco, atira, e o modo arco termina. A arma e a magia
voltam para as mesmas mãos **sem** a animação de equipar, e o jogador pode atacar com a arma e lançar a magia
imediatamente.

**Why this priority**: é o caso relatado e o mais comum para quem joga de spellsword. Corrigido sozinho, já entrega o
valor principal da feature.

**Independent Test**: com espada na mão esquerda e uma magia de destruição na mão direita, armas sacadas, opção ligada:
entrar no modo arco, atirar, deixar o modo terminar. Nenhuma animação de equipar toca; atacar com a espada e lançar a
magia funciona no primeiro comando. Repetir com as mãos trocadas. Repetir 10 vezes cada lado.

**Acceptance Scenarios**:

1. **Given** espada na mão esquerda, magia na mão direita, armas sacadas e a opção ligada, **When** o modo arco termina
   normalmente, **Then** a espada volta para a esquerda e a magia para a direita sem animação de equipar em nenhuma das
   mãos.
2. **Given** o retorno do cenário 1, **When** o jogador lança a magia e ataca com a espada logo em seguida, **Then** as
   duas ações funcionam no primeiro comando, sem precisar reequipar nada pelo menu.
3. **Given** a combinação invertida (magia na esquerda, arma na direita), **When** o modo arco termina, **Then** o
   resultado é o mesmo dos cenários 1 e 2.
4. **Given** a combinação do cenário 1, **When** o modo arco termina por um ataque durante o período de graça (com arma
   e magia nas mãos não há block), **Then** o retorno também acontece sem animação de equipar, e o ataque que encerrou o
   modo continua funcionando como hoje (specs 003 e 004).

---

### User Story 3 - Mãos só com magia também voltam sem animação de equipar (Priority: P2)

O jogador que usa só magia (uma magia em cada mão, a mesma magia nas duas, uma magia numa mão e a outra vazia, ou uma
magia de duas mãos) entra no modo arco e sai. Com a opção ligada, as magias voltam para as mesmas mãos sem animação de
equipar e podem ser lançadas na hora.

**Why this priority**: completa a correção para os outros casos com magia. É menos comum que o caso misto e depende do
que a investigação (US1) mostrar sobre o mod Skip Equip Animation pular ou não a animação de equipar magias.

**Independent Test**: para cada combinação só de magias da matriz, com a opção ligada, entrar e sair do modo arco e
verificar que nenhuma animação de equipar toca e que as magias são lançáveis na hora.

**Acceptance Scenarios**:

1. **Given** uma magia diferente em cada mão e a opção ligada, **When** o modo arco termina, **Then** cada magia volta
   para a sua mão, sem animação de equipar, e as duas podem ser lançadas.
2. **Given** uma magia de duas mãos e a opção ligada, **When** o modo arco termina, **Then** a magia volta ocupando as
   duas mãos, sem animação de equipar, e pode ser lançada.
3. **Given** uma magia numa mão e a outra vazia, **When** o modo arco termina, **Then** a magia volta para a sua mão, a
   outra fica vazia, e o arco não fica equipado.

---

### User Story 4 - Nada muda para quem não usa magia ou deixa a opção desligada (Priority: P2)

O jogador com só armas, escudo, tocha ou mãos vazias continua com o retorno sem animação exatamente como hoje. Com a
opção desligada, o retorno toca a animação de equipar normalmente, com ou sem magia.

**Why this priority**: a correção não pode regredir os casos que já funcionam.

**Independent Test**: repetir as linhas da matriz sem magia com a opção ligada e comparar com o resultado registrado na
US1; repetir o caso relatado com a opção desligada e verificar que a animação toca.

**Acceptance Scenarios**:

1. **Given** espada e escudo e a opção ligada, **When** o modo arco termina, **Then** o resultado é igual ou melhor que
   o registrado na matriz antes da correção: nenhuma animação de equipar a mais, item certo e uso no primeiro comando.
2. **Given** espada e magia e a opção **desligada**, **When** o modo arco termina, **Then** a animação de equipar toca
   como no jogo sem o mod.

---

### Edge Cases

- **Mod Skip Equip Animation não instalado**: a opção ligada não tem efeito; o retorno toca as animações normais e nada
  quebra (comportamento atual mantido).
- **O mod Skip Equip Animation não pula a animação de equipar magias**: se a investigação mostrar isso, a mão com arma
  ainda deve voltar sem animação, e a mão com magia volta com a animação que o jogo tocar, mas sempre lançável. Essa
  limitação fica documentada na dica da opção.
- **Magia esquecida ou removida durante o modo arco**: a mão dessa magia fica vazia (comportamento atual), e a outra
  mão volta sem animação de equipar.
- **Pergaminho numa mão**: o pergaminho é um item de inventário e entra na matriz como caso próprio; ele deve voltar
  como a arma volta.
- **Cajado numa mão**: é uma arma, não uma magia; entra na matriz como controle e não deve mudar.
- **Escudo ou tocha junto com magia**: o escudo e a tocha voltam depois das armas; eles também não devem tocar animação
  de equipar quando a opção está ligada, nem ficar invisíveis em mais casos que antes da correção (o escudo invisível
  já conhecido é tratado à parte).
- **Retorno com as armas guardadas** (o personagem não estava em postura de combate): o equipamento volta guardado, sem
  animação visível; o skip não deve deixar a arma ou a magia sacada indevidamente.
- **Entrar no modo arco de novo logo depois do retorno**: o skip do retorno não pode "vazar" e afetar a próxima entrada
  além do que a opção "Skip bow equip animation" já faz.
- **Modo Hold e modo Toggle**: os dois modos de entrada passam pelo mesmo retorno e devem dar o mesmo resultado.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A investigação MUST cobrir, no mínimo, estas combinações do que estava nas mãos ao entrar no modo arco
  (direita / esquerda): arma de uma mão / vazio; arma / escudo; arma de duas mãos; arma / arma; arma / magia; magia /
  arma; magia / magia (diferentes); magia / magia (a mesma); magia / vazio; vazio / magia; magia de duas mãos; magia /
  escudo; magia / tocha; cajado / magia; pergaminho / arma; arma / pergaminho.
- **FR-002**: Para cada combinação de FR-001, a investigação MUST registrar, por mão: se a animação de equipar tocou,
  se o equipamento certo voltou, e (para magias) se a magia pode ser lançada logo depois; testado com as armas sacadas,
  com saída normal, com saída por ataque e, nas combinações em que o block existe (arma de uma mão / vazio, arma /
  escudo, arma de duas mãos, magia / escudo), com saída por block.
- **FR-003**: A investigação MUST concluir se a exclusão atual das magias evita algum problema real e registrar qual,
  antes de a mudança ser dada como pronta. A build que remove a exclusão para testar essa pergunta é só de teste: ela
  não é entregue enquanto a conclusão não estiver registrada.
- **FR-004**: Com a opção ligada, o mod MUST devolver as armas, escudos, tochas e pergaminhos sem animação de equipar
  mesmo quando a outra mão tinha uma magia.
- **FR-005**: Com a opção ligada, o mod MUST devolver as magias sem animação de equipar, sempre que o mod Skip Equip
  Animation for capaz de pular a animação de equipar magias (resultado da investigação).
- **FR-006**: Depois de qualquer retorno com a opção ligada, toda magia que voltou MUST poder ser lançada no primeiro
  comando, e toda arma que voltou MUST poder atacar no primeiro comando.
- **FR-007**: O retorno MUST continuar devolvendo cada item para a mesma mão de onde saiu, e nunca deixar o arco
  equipado, como hoje.
- **FR-008**: Com a opção desligada, o retorno MUST continuar tocando as animações de equipar normais, em todos os
  casos.
- **FR-009**: Os casos que já funcionam (sem magia) MUST não piorar com a correção: o resultado depois é igual ao de
  antes ou melhor (menos animação de equipar), e nunca tem mais animação, item errado ou uso que falha.
- **FR-010**: O efeito do skip MUST terminar depois do retorno e não afetar equipamentos trocados pelo jogador depois
  dele (por exemplo, pelo menu de favoritos).
- **FR-011**: Se alguma combinação não puder ser corrigida (limitação do mod Skip Equip Animation ou do jogo), ela MUST
  ficar documentada na dica da opção no menu do mod.

### Key Entities

- **Combinação de mãos**: o que estava na mão direita e na esquerda ao entrar no modo arco (tipo: arma de uma mão, arma
  de duas mãos, escudo, tocha, cajado, pergaminho, magia de uma mão, magia de duas mãos, vazio).
- **Resultado do retorno (por mão)**: animação de equipar tocou ou não; item certo ou errado; magia lançável ou não.
- **Matriz de investigação**: o conjunto das combinações com o seu resultado antes e depois da correção.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 100% das combinações de FR-001 têm o resultado registrado antes da correção, e de novo depois dela.
- **SC-002**: No caso relatado (espada numa mão, magia na outra, nos dois sentidos), 10 de 10 retornos com a opção ligada
  acontecem sem animação de equipar em nenhuma das mãos.
- **SC-003**: Em 100% dos retornos testados, as magias que voltaram são lançáveis e as armas atacam no primeiro comando.
- **SC-004**: Nenhuma combinação sem magia piora entre a matriz de antes e a de depois da correção (nenhuma animação de
  equipar a mais, nenhum item errado, nenhum uso que falha).
- **SC-005**: Toda combinação que ainda tocar a animação de equipar com a opção ligada depois da correção tem o motivo
  documentado na dica da opção.

## Assumptions

- O jogador tem o mod Skip Equip Animation instalado quando a opção está ligada; sem ele, a opção não tem efeito.
- "Magia" nesta feature são as magias equipadas nas mãos (uma mão ou duas mãos). Gritos e poderes não ocupam as mãos e
  ficam fora da matriz.
- Pergaminhos são itens de inventário e devem se comportar como armas no retorno, mesmo que hoje sejam tratados como
  magia pela exclusão atual.
- Os testes são feitos com a build de debug, que registra no log o que foi capturado ao entrar e o que foi devolvido em
  cada mão.
- A opção de entrada "Skip bow equip animation" (ao entrar no modo arco) fica fora do escopo, exceto para garantir que
  não regride.
- O problema conhecido do escudo invisível depois de sair com o arco armado é tratado à parte; esta feature só garante
  que não o piora.
