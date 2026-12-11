# Feature Specification: Ataque e block durante a saída do modo Hold

**Feature Branch**: `003-fix-hold-exit-attack-block`

**Created**: 2026-12-09

**Status**: Draft

**Input**: User description: "Auto ataque no exit não funcionando e Não cancelando o modo hold com block. Ao clicar no
ataque o personagem encerra o modo hold, mas o auto ataque não esta acontecendo. Apertar o botão de block esta fazendo
ele realizar o bash com o arco ao invés de bloquear."

## Contexto

No modo **Hold** com **Auto Attack** ligado, o arco fica equipado enquanto a hotkey está pressionada. Ao soltar a
hotkey, o mod espera um **período de graça** (o "Sheathed delay" do menu) antes de sair do modo arco e devolver o
equipamento anterior. Com a opção **"Cancel hold exit delay on attack"** ligada, o jogador pode encurtar essa espera:
se apertar ataque durante o período de graça, o mod sai do modo arco na hora e, depois que a arma anterior volta, faz
o personagem **atacar com ela**, sem que o jogador precise clicar de novo ("o mesmo ataque que cancela também ataca").

Hoje há dois defeitos nesse fluxo, e a análise encontrou um terceiro, que impede o block de funcionar com magias:

1. **O ataque depois da saída não acontece.** Clicar em ataque durante o período de graça encerra o modo arco, mas o
   personagem não ataca com a arma que voltou; o jogador precisa clicar de novo.
2. **O block não cancela o período de graça.** Apertar block durante o período de graça não encerra o modo arco. O
   clique chega ao jogo com o arco ainda na mão, e o personagem faz o **bash com o arco** em vez de sair do modo arco e
   bloquear com o equipamento anterior (escudo, arma de duas mãos, etc.).
3. **Magias não voltam depois do modo arco.** Se o jogador estava com uma magia em uma das mãos (ou nas duas) ao
   entrar no modo arco, a magia não volta quando o modo arco termina, qualquer que seja a forma de saída. A mão fica
   vazia, e o jogador precisa equipar a magia de novo pelo menu.

**Causas prováveis (leitura do código em 2026-12-09)**, a confirmar no planejamento:

- O botão de block nunca é reconhecido como ataque: o nome do comando do botão esquerdo está escrito errado na regra
  que decide se um clique cancela o período de graça. Assim, só o botão direito (ataque) cancela; o block passa direto
  para o jogo com o arco equipado, e o jogo, com arco na mão, transforma block em bash. O erro existe desde a primeira
  versão da opção.
- O ataque automático depois da saída é enviado cedo demais: na versão original ele esperava 1 s e segurava o botão
  por 2 s; hoje espera 0,1 s e segura por 0,2 s. Nesse tempo a arma anterior ainda não foi reequipada (e, se o
  personagem estava com as armas guardadas antes de entrar no modo arco, a saída ainda as está guardando), então o
  jogo descarta o ataque. O ataque também é sempre enviado como ataque da mão direita, qualquer que tenha sido o botão.
- As magias não voltam porque, ao entrar no modo arco, o mod só registra o que vem do inventário. Uma magia não é um
  item de inventário, então a mão com magia é registrada como vazia. Até o commit `6411386` o mod registrava o objeto
  equipado em cada mão, inclusive magias; a troca para itens do inventário, feita para reconhecer a cópia exata de
  cada arma, deixou as magias de fora. O código de saída já prevê magias (por exemplo, não usa o Skip Equip Animation
  quando há magia), mas nunca as recebe.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Atacar durante o período de graça ataca com a arma anterior (Priority: P1)

O jogador está no modo Hold com Auto Attack, atira com o arco e solta a hotkey. Durante o período de graça, clica em
ataque. O personagem sai do modo arco na hora, volta para a arma corpo a corpo que usava antes e **ataca com ela**,
sem um segundo clique.

**Why this priority**: é o defeito relatado e o motivo de a opção existir: trocar do arco para o corpo a corpo num
único gesto, no meio do combate.

**Independent Test**: com uma espada equipada, a opção "Cancel hold exit delay on attack" ligada e um período de
graça de 1 s ou mais, segurar a hotkey, soltar e clicar em ataque logo em seguida: a espada volta e o personagem
desfere um ataque com ela.

**Acceptance Scenarios**:

1. **Given** modo Hold com Auto Attack, a opção ligada e uma espada como arma anterior, **When** o jogador solta a
   hotkey e clica em ataque durante o período de graça, **Then** o arco sai, a espada volta e o personagem faz um
   ataque com a espada sem novo clique.
2. **Given** o mesmo cenário, mas o jogador estava com as armas guardadas antes de entrar no modo arco e fora de
   combate, **When** clica em ataque durante o período de graça, **Then** a arma anterior volta pronta para uso e o
   personagem ataca com ela (o clique de ataque indica que ele quer lutar, não guardar a arma).
3. **Given** o mesmo cenário, **When** o jogador clica em ataque durante o período de graça e **segura** o botão,
   **Then** o resultado é o mesmo de um clique: um único ataque com a arma anterior, sem ataque repetido nem ataque
   travado.
4. **Given** a opção desligada, **When** o jogador clica em ataque durante o período de graça, **Then** o
   comportamento atual se mantém: o período de graça corre até o fim e só então o modo arco termina.

---

### User Story 2 - Block durante o período de graça sai do modo arco e bloqueia (Priority: P1)

Durante o período de graça, o jogador aperta block. O personagem sai do modo arco na hora, volta para o equipamento
anterior e **bloqueia** com ele enquanto o botão de block estiver pressionado. Nunca faz o bash com o arco.

**Why this priority**: também é o defeito relatado. O bash com o arco no lugar do block deixa o jogador indefeso
justamente quando ele quis se defender.

**Independent Test**: com espada e escudo equipados, a opção ligada e um período de graça de 1 s ou mais, segurar a
hotkey, soltar e segurar block logo em seguida: o arco sai, espada e escudo voltam e o personagem levanta o escudo;
nenhum bash com o arco acontece.

**Acceptance Scenarios**:

1. **Given** modo Hold com Auto Attack, a opção ligada e espada e escudo como equipamento anterior, **When** o jogador
   solta a hotkey e segura block durante o período de graça, **Then** o modo arco termina, espada e escudo voltam e o
   personagem bloqueia com o escudo enquanto o botão estiver pressionado.
2. **Given** o mesmo cenário com uma arma de duas mãos como equipamento anterior, **When** o jogador segura block,
   **Then** o personagem bloqueia com a arma de duas mãos.
3. **Given** o mesmo cenário, **When** o jogador solta o botão de block antes de o equipamento anterior estar pronto,
   **Then** o modo arco termina e nada mais acontece: um toque rápido no botão de block só cancela o modo arco
   (decisão do usuário em 2026-12-10). O personagem não bloqueia nem fica preso bloqueando.
4. **Given** o período de graça em andamento, **When** o jogador aperta block, **Then** em nenhum momento o personagem
   faz o bash com o arco.

---

### User Story 3 - O botão usado decide a ação feita depois da saída (Priority: P2)

O botão que o jogador usou para cancelar o período de graça é o botão cuja ação o personagem faz com o equipamento
que volta, seguindo as regras normais do jogo para esse botão e esse equipamento. Ataque (mão direita) ataca com a mão
direita; o botão de block (mão esquerda) faz o que o jogo faz com a mão esquerda: bloqueia com escudo ou arma de duas
mãos, ataca com a arma da mão esquerda quando há duas armas, ou lança a magia da mão esquerda.

**Why this priority**: amplia os dois casos acima para todas as combinações de equipamento e controle. Os casos mais
comuns já estão cobertos pelas US1 e US2.

**Independent Test**: repetir o teste da US2 com duas espadas (uma em cada mão) como equipamento anterior: o botão de
block **segurado** faz o ataque com a espada da mão esquerda quando o botão é solto. O caso da magia (cenário 2)
depende da US4.

**Acceptance Scenarios**:

1. **Given** duas armas de uma mão como equipamento anterior, **When** o jogador segura o botão de block durante o
   período de graça, **Then** o personagem ataca com a arma da mão esquerda.
2. **Given** uma magia na mão esquerda como equipamento anterior, **When** o jogador segura o botão de block durante o
   período de graça, **Then** o personagem prepara e lança a magia da mão esquerda como faria normalmente.
3. **Given** um controle (gamepad), **When** o jogador usa os gatilhos de ataque ou block durante o período de graça,
   **Then** o comportamento é o mesmo do mouse.

---

### User Story 4 - Magias equipadas voltam depois do modo arco (Priority: P2)

O jogador está com uma magia em uma das mãos (por exemplo, espada na direita e magia de cura na esquerda) ou com
magias nas duas mãos. Ele entra no modo arco, atira e sai. Ao sair, por qualquer caminho, cada mão volta a ter o que
tinha antes, inclusive as magias.

**Why this priority**: sem isso, o block com magia da US3 não tem como funcionar, e todo jogador que combina magia e
arco perde a magia a cada uso do modo arco. Fica em P2 porque o defeito não está ligado ao período de graça e afeta
menos jogadores que os defeitos das US1 e US2.

**Independent Test**: com espada na direita e uma magia na esquerda, entrar e sair do modo arco nos modos Hold, Toggle
e Smart: nos três, a espada e a magia voltam para as mesmas mãos.

**Acceptance Scenarios**:

1. **Given** espada na mão direita e magia na esquerda, **When** o jogador entra e sai do modo arco (fim do período de
   graça no Hold, segundo toque no Toggle, ou embainhar), **Then** a espada volta para a direita e a magia para a
   esquerda.
2. **Given** magias diferentes nas duas mãos, ou a mesma magia nas duas, **When** o modo arco termina, **Then** cada
   mão volta com a sua magia.
3. **Given** magia na direita e escudo na esquerda, **When** o modo arco termina, **Then** a magia volta para a direita
   e o escudo para a esquerda.
4. **Given** uma magia de duas mãos (ritual) equipada, **When** o modo arco termina, **Then** a magia volta ocupando as
   duas mãos.
5. **Given** um pergaminho (scroll) em uma das mãos, **When** o modo arco termina, **Then** o comportamento é o de
   hoje (pergaminhos são itens do inventário e já são tratados como as armas).

---

### Edge Cases

- O jogador volta a segurar a hotkey durante o período de graça: isso continua mantendo o modo arco (o período de
  graça é cancelado sem sair), como hoje; ataque e block depois disso seguem o comportamento normal do modo arco.
- O jogador aperta ataque e block ao mesmo tempo durante o período de graça: o modo arco termina uma única vez, e a
  ação feita é a do primeiro botão recebido.
- O jogador clica várias vezes seguidas durante o período de graça: o modo arco termina uma única vez e é feita uma
  única ação depois da saída; cliques posteriores, já com a arma anterior na mão, são tratados normalmente pelo jogo.
- O equipamento anterior era "mãos vazias" (punhos): o ataque depois da saída é um soco; o block levanta os punhos.
- O equipamento anterior não volta (por exemplo, a arma foi vendida ou largada enquanto o modo arco estava ativo): o
  mod não envia ataque nem block para o vazio de forma que o personagem fique preso em uma animação.
- O personagem entra em um menu, em diálogo ou é derrubado entre o clique e o momento de atacar: a ação pendente é
  descartada.
- O equipamento anterior demora mais que o normal para voltar (animação de equipar longa, mods de animação): a ação é
  feita assim que ele estiver pronto, com um limite de espera razoável (ver Assumptions) depois do qual é descartada.
- Modo Hold **sem** Auto Attack, ou modos Toggle e Smart: não há período de graça desse tipo, e o comportamento não
  muda.
- A opção "Skip Equip Animation" ligada ou desligada: os dois casos funcionam.
- O jogador deixa de conhecer a magia enquanto o modo arco está ativo (por exemplo, um mod a remove): a mão fica vazia,
  sem erro e sem travar a saída.
- Só magias nas mãos (nenhuma arma) antes do modo arco: ao sair, o arco é tirado da mão e as magias voltam; o arco não
  pode ficar equipado.
- O defeito acontece igualmente no **Skyrim SE 1.5.97** e no **AE**; a correção vale para as duas edições.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Com a opção "Cancel hold exit delay on attack" ligada, apertar **ataque ou block** durante o período de
  graça do modo Hold com Auto Attack MUST encerrar o modo arco imediatamente, tanto no mouse quanto no controle.
- **FR-002**: O clique que cancela o período de graça MUST NOT ser executado pelo jogo com o arco ainda equipado: o
  personagem nunca faz o bash com o arco nem dispara uma flecha por causa desse clique.
- **FR-003**: Depois de encerrar o modo arco por ataque, o mod MUST fazer o personagem executar **um** ataque com o
  equipamento anterior, sem novo clique, assim que esse equipamento estiver pronto para uso.
- **FR-004**: Depois de encerrar o modo arco por block, se o jogador ainda estiver segurando o botão quando o
  equipamento anterior ficar pronto, o mod MUST fazer o personagem executar a ação do botão de block
  com o equipamento anterior assim que ele estiver pronto e mantê-la **enquanto o jogador ainda segurar o botão**;
  soltar o botão MUST encerrar a ação. Se o botão já tiver sido solto antes disso (um toque), o mod MUST NOT executar
  nenhuma ação: o toque só cancela o modo arco.
- **FR-005**: A ação feita depois da saída MUST ser a do mesmo botão que o jogador apertou (mão direita para ataque,
  mão esquerda para block), com o resultado que o jogo normalmente daria para esse botão e esse equipamento.
- **FR-006**: Quando a saída é causada por ataque ou block, a arma anterior MUST voltar pronta para uso, mesmo que o
  personagem estivesse com as armas guardadas antes de entrar no modo arco.
- **FR-007**: Cada cancelamento MUST gerar no máximo uma saída do modo arco e uma ação depois da saída, mesmo com
  cliques repetidos ou simultâneos.
- **FR-008**: Uma ação pendente MUST ser descartada se o equipamento anterior não ficar pronto dentro do limite de
  espera, ou se um menu, diálogo ou estado que bloqueia entrada (derrubado, sentado, sangrando) acontecer antes dela.
- **FR-009**: Com a opção desligada, ou fora do período de graça, o comportamento de ataque e block MUST continuar
  exatamente como hoje.
- **FR-010**: O texto da opção e sua dica no menu MUST deixar claro que **ataque e block** cancelam o período de graça
  e que o personagem executa a ação com a arma anterior.
- **FR-011**: Na build debug, o log MUST registrar o cancelamento (botão e dispositivo), a saída do modo arco, o
  momento em que o equipamento anterior ficou pronto e a ação enviada ou descartada, com o motivo.
- **FR-012**: A correção MUST valer igualmente no Skyrim SE 1.5.97 e no AE 1.6.x, com a mesma DLL (como exige a spec
  001).
- **FR-013**: Ao entrar no modo arco, o mod MUST registrar, para cada mão, a magia equipada nela, além das armas,
  escudos e pergaminhos que já registra.
- **FR-014**: Ao sair do modo arco, por qualquer caminho, o mod MUST devolver cada magia registrada à mesma mão (ou às
  duas, no caso de magia de duas mãos), desde que o jogador ainda conheça a magia, e MUST tirar o arco da mão mesmo
  quando o equipamento anterior era só de magias.
- **FR-015**: Na build debug, o log MUST registrar o que foi capturado em cada mão ao entrar (arma, magia, pergaminho
  ou vazia) e cada magia devolvida ou ignorada ao sair, com o motivo.

### Key Entities

- **Período de graça**: intervalo entre soltar a hotkey no modo Hold com Auto Attack e a saída automática do modo
  arco. Sua duração é o "Sheathed delay" configurado no menu.
- **Cancelamento por ataque ou block**: o primeiro clique de ataque ou block recebido durante o período de graça, com
  a opção ligada. Guarda qual botão foi usado e se ele continua pressionado.
- **Ação depois da saída**: o ataque ou block que o mod faz o personagem executar com o equipamento anterior, uma única
  vez por cancelamento, quando esse equipamento fica pronto.
- **Equipamento anterior**: o que cada mão tinha ao entrar no modo arco: arma, escudo, pergaminho, magia ou nada
  (punhos). É o que volta ao sair e o que a ação depois da saída usa.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Em 20 cancelamentos por ataque com espada como arma anterior, o personagem ataca com a espada sem novo
  clique em pelo menos 19, e em nenhum deles ataca mais de uma vez.
- **SC-002**: Em 20 cancelamentos por block com espada e escudo, o personagem levanta o escudo em pelo menos 19, e o
  bash com o arco acontece 0 vezes.
- **SC-003**: O ataque ou block depois da saída começa em até 1 s depois de o equipamento anterior aparecer na mão do
  personagem, para que o jogador sinta que o próprio clique causou a ação.
- **SC-004**: Com a opção desligada, 10 cliques de ataque e 10 de block durante o período de graça produzem o mesmo
  resultado da versão atual (nenhuma regressão).
- **SC-005**: Os resultados de SC-001 a SC-004 se repetem com mouse e com controle, e no SE 1.5.97 e no AE com a mesma
  DLL.
- **SC-006**: Em 10 entradas e saídas do modo arco com espada na direita e magia na esquerda, distribuídas entre os
  modos Hold, Toggle, Smart e o cancelamento por ataque, a espada e a magia voltam às mãos certas nas 10.

## Assumptions

- As causas descritas no Contexto (nome do comando de block escrito errado e ataque depois da saída enviado antes de a
  arma voltar) são as explicações dos defeitos; o planejamento MUST confirmá-las com a build debug antes de
  implementar a correção.
- O block passa a cancelar o período de graça sob a **mesma** opção "Cancel hold exit delay on attack"; não é criada
  uma opção separada para o block, e o nome salvo da opção no INI não muda.
- "Pronto para uso" significa o momento em que o jogo já aceita ataque ou block com o equipamento anterior (fim da
  animação de equipar ou de sacar a arma). O limite de espera para descartar uma ação pendente é de cerca de 3 s, o
  mesmo que o mod já usa para esperar o arco ser equipado.
- O defeito acontece no período de graça. Apertar block **com a hotkey pressionada** (modo arco ativo) continua
  seguindo as regras do jogo para o arco, incluindo o bash; isso está fora do escopo.
- Os modos Toggle e Smart (quando não promovido a Hold) não têm esse período de graça e ficam fora do escopo das US1 a
  US3. A US4 vale para todos os modos, porque a perda da magia acontece em qualquer saída.
- Gritos (shouts) e poderes não ocupam as mãos e não são afetados pelo modo arco; ficam fora do escopo.
- Ao longo destes documentos, "a opção" é a "Cancel hold exit delay on attack", que passa a se chamar "Cancel hold exit
  delay on attack or block" com esta correção (FR-010). O nome salvo no INI não muda.
