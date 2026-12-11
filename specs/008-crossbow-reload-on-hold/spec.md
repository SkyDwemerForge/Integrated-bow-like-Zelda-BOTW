# Feature Specification: Recarga da besta só ao segurar a hotkey de novo (Hold + Auto Attack)

**Feature Branch**: `008-crossbow-reload-on-hold`

**Created**: 2026-12-11

**Status**: Draft

**Input**: User description: "Período de graça do crossbow encerrando durante a animação de recarga. Fazer a animação
de recarga do crossbow só acontecer quando re segurar a hotkey em caso de hold + auto. O problema é que ao soltar a
tecla no modo hold para ele disparar com o crossbow, ele inicia a animação de recarregar e o periodo de graça tambem
inicia. O periodo de graça termina antes da animação de terminar. Isso pode confundir o jogador. O melhor é algum tipo
de hook que pare a ação de equipar a flecha do crossbow quando esta no modo hold + auto ataque. Dai o modo hold + auto
ataque dispara a ação de equipar a flecha quando a hotkey é segurada."

## Contexto

No modo **Hold** com **Auto Attack**, o jogador segura a hotkey, o personagem arma a arma de longo alcance sozinho e,
quando a hotkey é solta, o disparo sai. Depois do disparo começa o **período de graça** (opção "S delay", padrão 1 s):
se o jogador segurar a hotkey de novo antes do fim, continua no modo arco e arma de novo; se não, o modo arco termina
e o equipamento anterior volta. Um ataque ou block real durante o período de graça encerra o modo arco na hora
(specs 003 e 004).

Com um **arco**, isso funciona bem: o disparo é rápido e o período de graça começa com o personagem livre.

Com uma **besta**, o jogo emenda no disparo uma **animação de recarga** (o personagem coloca um novo virote). Essa
animação começa no mesmo momento em que o período de graça começa, e dura mais que ele com o valor padrão. Resultado:

1. O período de graça termina **no meio da recarga**. O modo arco sai enquanto o personagem ainda está recarregando, e
   a troca de equipamento corta a animação.
2. O jogador vê o personagem recarregando e entende que ainda está no modo arco, mas o tempo para continuar já acabou.
3. Aumentar o "S delay" para cobrir a recarga deixa a saída lenta também para o arco, e para quem quer sair rápido.

### Direção escolhida (decisão do usuário em 2026-12-11)

No modo Hold com Auto Attack, a recarga da besta **não acontece sozinha depois do disparo**. Ela é adiada e só
acontece quando o jogador **segura a hotkey de novo**: segurar a hotkey passa a significar "recarregar e armar". Assim,
depois do disparo o personagem fica livre durante o período de graça, e o que o jogador vê bate com o estado do mod.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Disparar com a besta sem recarga durante o período de graça (Priority: P1)

O jogador está no modo Hold com Auto Attack e uma besta. Ele solta a hotkey, o virote sai, e o personagem **não**
começa a recarregar. O período de graça corre com o personagem parado, com a besta descarregada. Se o jogador não
fizer nada, o período de graça termina e o modo arco sai normalmente, sem cortar nenhuma animação de recarga.

**Why this priority**: é a correção do problema relatado. Sozinha já remove a confusão: o período de graça nunca
termina no meio de uma recarga, porque a recarga não começa.

**Independent Test**: com uma besta, virotes e o "S delay" padrão, entrar no modo Hold com Auto Attack, armar, soltar
a hotkey e não tocar em nada. O virote sai, nenhuma animação de recarga começa, e o modo arco termina quando o período
de graça acaba, com o equipamento anterior voltando. Repetir 20 vezes.

**Acceptance Scenarios**:

1. **Given** modo Hold com Auto Attack, besta equipada pelo mod e um virote armado, **When** o jogador solta a hotkey,
   **Then** o virote é disparado uma única vez e a animação de recarga não começa.
2. **Given** o disparo do cenário 1, **When** o período de graça termina sem a hotkey ser segurada de novo, **Then** o
   modo arco termina e o equipamento anterior volta, sem nenhuma animação de recarga cortada no meio.
3. **Given** o disparo do cenário 1, **When** o jogador aperta o ataque ou o block real durante o período de graça,
   **Then** o modo arco termina na hora e a ação do botão acontece com o equipamento que volta, como nas specs 003 e
   004, sem esperar nenhuma recarga.

---

### User Story 2 - Segurar a hotkey de novo recarrega e arma (Priority: P1)

Durante o período de graça depois de um disparo com a besta, o jogador segura a hotkey de novo. O personagem faz a
animação de recarga **nesse momento** e, ao terminar, arma a besta, como no primeiro disparo. Soltar a hotkey dispara de
novo, e o ciclo se repete.

**Why this priority**: sem isso, a US1 deixaria a besta descarregada e o segundo disparo sairia sem recarga visível ou
não sairia. As duas histórias juntas formam a entrega mínima.

**Independent Test**: com uma besta e virotes, entrar no modo Hold com Auto Attack e fazer 10 disparos seguidos,
segurando a hotkey de novo dentro do período de graça a cada vez. Em todos, a recarga acontece depois de segurar a
hotkey, a besta arma depois da recarga, e cada soltar dispara um virote.

**Acceptance Scenarios**:

1. **Given** um disparo com a besta no modo Hold com Auto Attack e o período de graça correndo, **When** o jogador
   segura a hotkey de novo, **Then** o período de graça é cancelado, o personagem faz a animação de recarga e, em
   seguida, arma a besta.
2. **Given** a recarga do cenário 1 terminada e a hotkey ainda segurada, **When** o jogador solta a hotkey, **Then**
   um virote é disparado, a recarga não começa sozinha, e um novo período de graça começa.
3. **Given** a recarga do cenário 1 em andamento, **When** o jogador solta a hotkey antes de ela terminar, **Then** a
   recarga termina, nenhum virote é disparado, e o período de graça só começa a contar depois que a recarga termina.
4. **Given** a recarga do cenário 1 em andamento, **When** o jogador aperta o ataque ou o block real, **Then** o modo
   arco termina na hora, sem disparo, como na spec 004 (US3).

---

### User Story 3 - Os outros modos e o arco continuam iguais (Priority: P2)

Tudo o que não é "besta no modo Hold com Auto Attack" continua como hoje: o arco em qualquer modo, a besta no modo
Toggle, a besta no modo Hold sem Auto Attack, e a besta usada fora do modo arco do mod.

**Why this priority**: garante que a mudança fica restrita ao caso que tem o problema. Fica em P2 porque é uma
verificação de não regressão, não uma entrega nova.

**Independent Test**: repetir um ciclo de disparo em cada combinação (arco ou besta; Hold com ou sem Auto Attack;
Toggle; besta equipada pelo jogador fora do modo arco) e comparar com a build anterior: só a besta no modo Hold com
Auto Attack muda.

**Acceptance Scenarios**:

1. **Given** um arco no modo Hold com Auto Attack, **When** o jogador dispara, **Then** o comportamento é igual ao da
   build anterior.
2. **Given** uma besta no modo Toggle, ou no modo Hold sem Auto Attack, **When** o jogador dispara, **Then** a
   recarga acontece sozinha logo depois do disparo, como no jogo sem o mod.
3. **Given** uma besta equipada pelo jogador fora do modo arco do mod, **When** ele dispara, **Then** a recarga
   acontece como no jogo sem o mod.

---

### Edge Cases

- **Último virote**: o disparo gasta o último virote. Não há recarga a adiar. Segurar a hotkey de novo no período de
  graça segue o comportamento atual sem munição (o mod não insiste, spec 004).
- **Recarga adiada e o modo arco termina**: o período de graça acaba (ou um ataque ou block real o encerra) com a
  recarga ainda adiada. A recarga adiada é descartada; na próxima entrada no modo arco, a besta se comporta como o jogo
  faz ao equipar uma besta.
- **Troca de besta ou de munição durante o período de graça** (popup, Quick Choose, roda de conjuntos da spec 007): a
  recarga adiada é descartada junto com a saída do modo arco que a troca já causa hoje.
- **Algo de fora interrompe** (stagger, ser derrubado, guardar a arma, menu, diálogo, morte): a recarga adiada é
  descartada e o mod volta a um estado coerente, como na spec 004 (FR-015 de lá).
- **Período de graça zero** ("S delay" = 0): o modo arco sai logo depois do disparo, sem recarga; não há janela para
  segurar a hotkey de novo.
- **Hotkey segurada de novo muito cedo**, antes de o disparo terminar: a recarga começa assim que o jogo permitir, uma
  única vez.
- **Outros mods que mudam a besta ou a recarga** (animações de recarga diferentes, recarga mais rápida): o adiamento
  vale para a recarga que o jogo tocaria, qualquer que seja a animação usada.
- **SkipEquipAnimation instalado**: os dois mods funcionam juntos, como exigido na spec 004.

## Requirements *(mandatory)*

### Functional Requirements

Escopo:

- **FR-001**: As regras desta spec MUST valer só quando as três condições forem verdadeiras: modo arco ativo no modo
  Hold (incluindo o Smart promovido a Hold), Auto Attack ligado, e uma besta como arma do modo arco.
- **FR-002**: Fora do escopo da FR-001, a recarga da besta MUST acontecer como no jogo sem o mod (US3).

Adiar a recarga:

- **FR-003**: No escopo da FR-001, depois de um disparo, o mod MUST impedir que a recarga da besta comece sozinha.
  O disparo em si (virote lançado, munição gasta, dano) MUST NOT mudar.
- **FR-004**: Enquanto a recarga estiver adiada, o personagem MUST ficar livre para as ações do período de graça:
  segurar a hotkey de novo, ou atacar e bloquear com o botão real (specs 003 e 004).
- **FR-005**: O mod MUST guardar que a recarga está adiada até ela ser feita (FR-006) ou descartada (FR-008).

Fazer a recarga ao segurar a hotkey:

- **FR-006**: Com a recarga adiada, quando o jogador segura a hotkey de novo no período de graça, o mod MUST fazer o
  personagem recarregar a besta, com a animação de recarga do jogo, e MUST armar a besta só depois que a recarga
  terminar.
- **FR-007**: A recarga da FR-006 MUST acontecer uma única vez por disparo, mesmo que a hotkey seja solta e segurada
  várias vezes durante ela.
- **FR-008**: A recarga adiada MUST ser descartada quando o modo arco terminar por qualquer motivo, quando a besta ou
  a munição do modo arco mudarem, ou quando algo de fora interromper o personagem (Edge Cases).

Período de graça:

- **FR-009**: No escopo da FR-001, o período de graça MUST NOT terminar enquanto uma animação de recarga estiver
  tocando. Se a hotkey for solta durante a recarga da FR-006, o período de graça MUST começar a contar só quando a
  recarga terminar.
- **FR-010**: Um ataque ou block real MUST continuar encerrando o modo arco na hora, inclusive com a recarga adiada ou
  em andamento, pelas regras das specs 003 e 004.

Diagnóstico:

- **FR-011**: Na build debug, o log MUST mostrar quando uma recarga é adiada, quando ela é feita (e por qual hotkey
  segurada), quando é descartada (e por quê) e quando o período de graça espera uma recarga. Na build release, nada
  disso é gravado.
- **FR-012**: A mudança MUST funcionar em Skyrim SE e AE, e junto com o SkipEquipAnimation.

### Key Entities

- **Recarga adiada**: marca, ligada ao modo arco atual e à besta em uso, de que o último disparo não foi seguido da
  recarga. Criada no disparo (FR-003), consumida ao segurar a hotkey de novo (FR-006), descartada nos casos da FR-008.
- **Período de graça**: janela depois do disparo no modo Hold com Auto Attack, com duração dada pelo "S delay". Passa
  a respeitar uma recarga em andamento (FR-009).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Em 20 disparos com a besta no modo Hold com Auto Attack, com o "S delay" padrão e sem segurar a hotkey
  de novo, nenhum período de graça termina com uma animação de recarga tocando (0 de 20).
- **SC-002**: Em 10 disparos seguidos com a besta, segurando a hotkey de novo no período de graça, 10 de 10 recarregam
  depois de segurar a hotkey e disparam um virote ao soltar.
- **SC-003**: Em 10 tentativas de ataque ou block real durante o período de graça depois de um disparo com a besta,
  10 de 10 saem do modo arco e executam a ação sem esperar uma recarga.
- **SC-004**: Nas combinações da US3, o comportamento é igual ao da build anterior em 100% dos testes.
- **SC-005**: Um jogador que dispara com a besta no modo Hold com Auto Attack consegue dizer, só olhando o personagem,
  se ainda pode continuar no modo arco: nenhuma animação visível depois do disparo sugere que o modo continua quando
  ele já terminou.

## Assumptions

- A recarga adiada não sobrevive à saída do modo arco: ao entrar de novo, a besta se comporta como o jogo faz ao
  equipar uma besta. O mod não mantém um estado "descarregada" entre entradas.
- O "S delay" continua sendo uma opção só, igual para arco e besta. Não há opção nova no menu nem no INI, e não há
  como desligar o adiamento: ele passa a ser o comportamento padrão da besta no modo Hold com Auto Attack.
- O caminho de entrega e de confirmação do Auto Attack da spec 004 é reaproveitado para mandar a recarga e saber quando
  ela termina; nenhum tempo fixo é usado para isso.
- A munição gasta e o dano do disparo são decididos pelo jogo e não mudam.
- O modo Toggle e o modo Hold sem Auto Attack ficam fora do escopo: neles não há período de graça com armar automático,
  e a recarga sozinha não confunde o jogador.
