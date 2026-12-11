# Feature Specification: Rework do auto ataque com entrega direta e confirmação pelo jogo

**Feature Branch**: `004-auto-attack-rework`

**Created**: 2026-12-10

**Status**: Implemented

**Input**: User description: "Rework da arquitetura do auto ataque do Integrated Bow. Hoje o auto ataque injeta
ButtonEvents sintéticos na fila global de input, sem retorno de se o jogo aceitou o comando. O rework: (1) entregar o
input sintético direto ao AttackBlockHandler; (2) monitorar o BGSAction resultante com hook no PerformAction;
(3) monitorar o grafo de animação em várias etapas: NotifyAnimationGraph, hkbClipGenerator (como no mod
SkipEquipAnimation) e o sink de BSAnimationGraphEvent já existente. O controlador vira uma máquina de estados guiada
por confirmação real do jogo, com rastro de log por etapa no build de debug. O caminho atual de injeção continua
disponível como fallback configurável."

## Contexto

Com **Auto Attack** ligado, o mod faz o personagem armar o arco sozinho enquanto a hotkey está pressionada e soltar a
flecha quando a hotkey é solta. Hoje isso é feito **fingindo cliques**: o mod cria eventos falsos do botão de ataque
(sempre como se fossem do mouse) e os coloca no início da fila de input do jogo, a cada frame, junto com o input real.

O jogo não diz se aceitou o clique falso. O mod só descobre que algo deu errado quando a flecha não aparece na corda,
e por isso precisa de várias compensações:

- reenviar o clique falso a cada frame com um tempo de "botão segurado" que cresce, porque o jogo só considera o botão
  pressionado se receber esse sinal sem parar;
- um vigia de 400 ms que, se a flecha não apareceu, solta e aperta o botão de novo, até 6 vezes;
- tempos fixos (espera, toque de 100 ms, limite de 3 s) para o ataque depois da saída do modo arco.

Essa forma de funcionar causa as falhas e inconsistências vistas até agora:

1. **O clique falso disputa com o clique real.** Soltar o mouse de verdade pode encerrar o arco armado pelo mod, e o
   contrário também.
2. **Tudo que lê o input vê o clique falso**: outros mods, menus, o mapeamento de controles e os próprios filtros do
   mod. A spec 003 mostrou isso: um nome de comando escrito errado num filtro mudou o resultado do jogo.
3. **O clique falso sempre finge ser o mouse**, mesmo quando o jogador está no controle.
4. **Não há retorno.** Sem saber se o jogo aceitou, o mod depende de tempos fixos e de tentativas, e não consegue dizer
   em qual etapa um comando falhou.

### Direção técnica escolhida (decisão do usuário em 2026-12-10)

O rework mantém o jogo decidindo **como** atacar, e dá ao mod uma forma de **ver** cada etapa do que o jogo fez com o
comando. São seis etapas, na ordem em que acontecem:

| Etapa | Peça do jogo | O que o mod passa a saber |
|---|---|---|
| 1. Entrega | Componente que interpreta os botões de ataque e block do jogador (`AttackBlockHandler`) | O comando foi entregue direto a ele, fora da fila global de input |
| 2. Aceite do comando | O mesmo componente | Se ele aceitou processar o comando |
| 3. Ação | A ação de combate que esse componente dispara no personagem (`BGSAction`, pela função que executa ações) | Nenhuma ação tentada, ação recusada pelo jogo, ou ação aceita (e qual) |
| 4. Evento de animação | Eventos que entram no grafo de animação do personagem (`NotifyAnimationGraph`) | Qual evento entrou, de onde veio (do mod ou de fora) e se o grafo o aceitou |
| 5. Clip | Animações que de fato começam e terminam de tocar (`hkbClipGenerator`) | Qual animação tocou de verdade, e quando terminou |
| 6. Anotação | Marcas emitidas pela animação (sink de `BSAnimationGraphEvent`, já existente: `arrowAttach`, `bowReset`, `EnableBumper`, `WeaponSheathe`) | Em que ponto da animação o personagem está |

As etapas 4 e 5 já são observadas no mod **SkipEquipAnimation** (`D:\repositorios\SkipEquipAnimation`, arquivo
`src/hook.cpp`), pelos mesmos pontos do jogo. A lógica de observação pode ser reaproveitada de lá. Os dois mods
precisam funcionar juntos, porque observam os mesmos pontos.

## Clarifications

### Session 2026-12-10

- Q: Enquanto o Auto Attack mantém o arco armado (hotkey segurada), o que acontece quando o jogador aperta o botão de
  ataque ou block real? → A: Apertar o botão da mão direita ou da esquerda encerra o modo arco Hold na hora, mesmo com
  a flecha armada, e cancela o disparo que estava sendo carregado. Depois o mod executa o ataque ou o block conforme o
  equipamento que volta, como no cancelamento do período de graça da spec 003.
- Q: Essa regra deve depender de alguma opção do menu? → A: Não. A opção "Cancel hold exit delay on attack" (patch da
  spec 003) é removida. Encerrar o modo arco com o botão da mão direita ou da esquerda passa a ser o comportamento
  padrão e único do modo Hold com Auto Attack, tanto no período de graça quanto durante o carregamento do disparo.
- Q: O caminho atual de entrega (clique falso na fila global) continua disponível como plano B? → A: Não. O caminho
  atual é removido, sem opção no INI. O vigia e as novas tentativas são refeitos para serem determinísticos: decididos
  pelo que o mod observa no grafo de animação e no estado do personagem, não por tempos fixos.
- Q: Quantas vezes o mod pode tentar de novo um comando recusado por motivo passageiro? → A: Uma nova tentativa a cada
  mudança de estado observada que mostre que o motivo passou, sem limite de contagem. Só o limite de segurança de tempo
  encerra a espera.
- Q: Como o jogador fica sabendo que o Auto Attack foi desligado porque uma peça do novo caminho não instalou? → A: Só
  no menu do mod: a opção Auto Attack aparece desativada, com o motivo na dica. Nenhuma notificação na tela. O motivo
  também vai para o log. *(Substituída em 2026-12-11: a FR-019 foi removida, ver abaixo.)*
- Q: Algum mod de combate entra obrigatoriamente nos testes de aceite? → A: Nenhum. A matriz fica em SE, AE e com e sem
  o SkipEquipAnimation. Incompatibilidades com mods de combate são tratadas como defeito quando aparecerem, usando o
  rastro da build debug.

### Session 2026-12-11

- Q: O mod precisa detectar e mostrar no menu que o Auto Attack ficou indisponível porque uma peça do novo caminho não
  instalou (FR-019, cenário 7)? → A: Não. É improvável acontecer, e a checagem foi removida: sem estado
  `Unavailable`, sem opção desativada no menu, sem `[Debug] SimulateUnavailablePiece`. As checagens feitas a cada
  entrega (handler nulo, controles desligados, menu) continuam.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Rastro de cada comando pelas etapas do jogo (Priority: P1)

O desenvolvedor, com a build debug, usa o arco com Auto Attack e lê no log, para cada comando de ataque, por quais
etapas ele passou e onde parou. O log também mostra os comandos vindos do input real e os eventos de animação vindos de
fora do mod (equipar, guardar a arma, scripts, outros mods). Nesta etapa o mod **só observa**: o comportamento do jogo
não muda.

**Why this priority**: é a base de todo o resto. Antes de trocar o caminho de entrega, é preciso confirmar no jogo
quais ações e eventos cada comando gera, em SE e em AE. Também é a menor entrega com valor sozinha: só ela já ajuda a
diagnosticar os defeitos atuais, como o bash com o arco da spec 003.

**Independent Test**: com a build debug e o caminho de entrega de hoje (ainda não trocado nesta etapa), entrar no modo
arco com Auto Attack, armar,
soltar a flecha e sair. O log mostra, para o armar e para o soltar, o comando enviado, a ação escolhida pelo jogo, o
evento que entrou no grafo, as animações que tocaram e as anotações emitidas, todos ligados ao mesmo comando. Clicar
com o mouse real fora do modo arco gera o mesmo rastro, marcado como input real.

**Acceptance Scenarios**:

1. **Given** a build debug, **When** o mod arma o arco pelo Auto Attack, **Then** o log mostra, em ordem e marcadas
   como vindas do mod, a ação de ataque escolhida pelo jogo, o evento de animação que ela gerou, a animação de armar
   que tocou e a anotação de flecha na corda.
2. **Given** a build debug, **When** o jogador ataca com o mouse ou o controle reais, **Then** o log mostra as mesmas
   etapas, marcadas como input real.
3. **Given** a build debug, **When** um evento de animação chega ao personagem sem passar por uma ação (equipar,
   guardar a arma, script), **Then** o log mostra o evento marcado como externo, com o resultado do grafo.
4. **Given** a build debug, **When** o mod envia um comando que o jogo descarta (por exemplo, sem flechas), **Then** o
   log mostra em qual etapa o comando parou e por quê.
5. **Given** a build release, **When** o jogador usa o mod, **Then** nada desse rastro é gravado.

---

### User Story 2 - Auto Attack arma o arco de forma confiável (Priority: P1)

O jogador segura a hotkey com Auto Attack ligado. Assim que o jogo permite, o personagem arma o arco, uma única vez, e
mantém o arco armado até a hotkey ser solta, quando a flecha sai. Isso funciona igual no mouse e no controle, e o
personagem nunca fica num estado diferente do que o mod acredita.

**Why this priority**: é o comportamento central do Auto Attack e a fonte das falhas relatadas. Depende da US1 para
saber quais confirmações usar.

**Independent Test**: com a build debug, entrar e sair do modo arco com Auto Attack 50 vezes, alternando mouse e
controle, incluindo entradas logo após trocar de arma. Em todas, o arco arma uma vez, a
flecha sai ao soltar a hotkey, toda nova tentativa no log vem depois de uma mudança de estado observada, e o log não
mostra divergência entre o estado do mod e o do jogo.

**Acceptance Scenarios**:

1. **Given** modo arco com Auto Attack e flechas no inventário, **When** o arco termina de ser equipado, **Then** o
   personagem começa a armar o arco sem esperar um tempo fixo, assim que o jogo aceita o comando.
2. **Given** o arco armado pelo mod, **When** o jogador solta a hotkey, **Then** a flecha é disparada uma única vez.
3. **Given** o arco armado pelo mod, **When** o jogador aperta o botão de ataque ou block real, **Then** nenhuma flecha
   é disparada e o modo arco termina, como descrito na US3.
4. **Given** o jogo recusa o comando de armar por um motivo passageiro (o arco ainda está terminando de ser equipado),
   **When** o motivo deixa de existir, **Then** o mod arma o arco, sem soltar e apertar o botão várias vezes.
5. **Given** o jogo recusa o comando por um motivo que não passa sozinho (sem flechas, controles de combate desligados
   por script, menu aberto), **When** o mod recebe a recusa, **Then** o mod não insiste, e o log diz o motivo.
6. **Given** o arco armado pelo mod, **When** algo de fora interrompe a animação (stagger, ser derrubado, guardar a
   arma), **Then** o mod percebe pela animação e volta para um estado coerente, sem deixar o arco "preso" armado nem
   achar que está armado quando não está.

---

### User Story 3 - Ataque ou block real sai do modo arco, inclusive com o arco armado (Priority: P2)

No modo Hold com Auto Attack, apertar o botão de ataque (mão direita) ou de block (mão esquerda) real encerra o modo
arco na hora, sempre: não há opção para desligar. Isso vale no período de graça (spec 003) e também **com a hotkey
ainda segurada e a flecha armada**: o
disparo que estava sendo carregado é cancelado, sem soltar a flecha. Depois o mod executa, com o equipamento que volta,
a ação do botão apertado (ataque ou block, conforme as regras da spec 003). As duas situações usam o mesmo caminho de
entrega e a mesma confirmação: o mod espera o equipamento anterior estar pronto pelo estado real do jogo, envia a ação
uma vez e sabe se ela entrou.

**Why this priority**: permite trocar do arco para o corpo a corpo num só gesto, a qualquer momento do modo arco
(decisão do usuário em 2026-12-10). Também tira os tempos fixos do fluxo que mais falha por enviar a ação cedo demais.
Fica em P2 porque depende das US1 e US2, e porque a spec 003 já corrige o período de graça com o caminho de hoje.

**Independent Test**: com espada e escudo como equipamento anterior, segurar a hotkey até o arco armar e, ainda
segurando, clicar em ataque: nenhuma flecha sai, a espada volta e o personagem ataca. Repetir com block: o escudo
levanta. Repetir os testes de aceite da spec 003 (SC-001, SC-002, SC-003 e SC-005 de lá) com o novo caminho: os
resultados são iguais ou melhores, e o log mostra a ação depois da saída sendo aceita pelo jogo em vez de enviada às cegas.

**Acceptance Scenarios**:

1. **Given** modo Hold com Auto Attack, hotkey segurada e flecha armada, **When** o jogador aperta o ataque real,
   **Then** o modo arco termina, nenhuma flecha é disparada, a arma anterior volta e o personagem ataca com ela uma
   vez.
2. **Given** o mesmo cenário, **When** o jogador aperta o block real, **Then** o modo arco termina sem disparo e o
   personagem executa a ação do botão de block com o equipamento que volta, pelas regras da spec 003 (bloqueia
   enquanto o botão estiver segurado; um toque só cancela o modo arco).
3. **Given** o mesmo cenário, mas com o arco ainda sendo equipado ou começando a armar, **When** o jogador aperta
   ataque ou block real, **Then** o resultado é o mesmo dos cenários 1 e 2.
4. **Given** o modo arco encerrado por um clique com a hotkey ainda segurada, **When** o jogador continua segurando a
   hotkey, **Then** o modo arco não volta sozinho: é preciso soltar a hotkey e apertá-la de novo.
5. **Given** o cancelamento do período de graça por ataque (spec 003), **When** a arma anterior fica pronta, **Then** o
   mod envia o ataque uma vez e o log mostra que o jogo o aceitou.
6. **Given** qualquer um dos cenários acima, **When** o jogo recusa a ação por um motivo passageiro, **Then** o mod
   tenta de novo até o limite de espera da spec 003 e então desiste, com o motivo no log.
7. **Given** qualquer um dos cenários acima, **When** acontece um menu, diálogo ou estado que bloqueia o input,
   **Then** a ação é descartada, como a spec 003 exige.

---

### Edge Cases

- **Sem flechas**: o comando de armar é recusado ou não gera ação. O mod não fica tentando, e o jogo mostra a
  mensagem normal de falta de flechas, se o jogo a mostraria para um clique real.
- **Besta**: armar e recarregar seguem as regras do jogo para a besta. A recarga não é confundida com um comando
  recusado.
- **Controles de combate desligados por script** (cenas, alguns diálogos e missões): o mod não entrega comandos,
  mesmo que o modo arco esteja ativo, porque a entrega direta pula as verificações que o jogo faz no input real.
- **Menu aberto ou jogo pausado** durante o arco armado: o Auto Attack pausa junto com o jogo. Nada é entregue nem
  cancelado enquanto o menu estiver aberto. Ao fechar, ele continua com a hotkey como ela estiver: ainda segurada, o
  arco segue armado e soltar dispara; solta durante o menu, dispara ao fechar, como uma soltura normal. (Decidido no
  teste do cenário 2 em 2026-12-11: cancelar deixava o arco armado sem nada pressionado até a saída do modo arco.)
- **O jogo adia a ação**: se o componente de ataque guardar o comando para um frame seguinte (por exemplo, quando outra
  animação ainda está terminando), a ação ainda é ligada ao comando do mod dentro de uma janela curta. Fora dessa
  janela, ela é tratada como não ligada a nenhum comando do mod.
- **Ações de outros personagens**: os pontos de observação de ações e de animações valem para todos os personagens do
  jogo. Só o que é do jogador entra no rastro e na lógica do mod.
- **Duas câmeras**: o personagem tem uma animação em primeira pessoa e outra em terceira. Uma anotação repetida pelas
  duas conta como uma só.
- **Troca de câmera com o arco armado**: o estado do mod continua coerente.
- **SkipEquipAnimation instalado**: os dois mods observam os mesmos pontos do jogo. Nenhum dos dois pode impedir que o
  outro receba a chamada. As animações de equipar aceleradas pelo SkipEquipAnimation (que terminam quase na hora)
  não podem ser confundidas com animações interrompidas.
- **Mods de combate** que alteram o componente de ataque do jogo: no novo caminho, o comando do mod passa por eles
  como um clique passaria. Não há caminho alternativo: uma incompatibilidade aparece no rastro da build debug e é
  tratada como defeito.
- **Montado, nadando, em sneak, transformado (lobisomem, lorde vampiro), em killmove, sentado ou sangrando**: o jogo
  decide se aceita; o mod respeita a recusa e não fica preso esperando.
- **Stagger ou ser derrubado com o arco armado**: o mod percebe pela animação que o arco não está mais armado.
- **Ataque e block reais ao mesmo tempo com o arco armado**: o modo arco termina uma vez, e a ação feita é a do
  primeiro botão recebido, como no período de graça (spec 003).
- **Clique real no mesmo frame em que a hotkey é solta**: o clique vence. O modo arco termina sem disparo, e o mod
  executa a ação do botão.
- **Carregar um save com o arco armado ou no meio da saída**: o estado do mod recomeça do zero, sem comandos pendentes.
- **Uma peça do novo caminho não fica pronta**: não é tratado (clarificação de 2026-12-11, FR-019 removida). Se o
  componente de ataque do jogo faltar, cada entrega volta `not-delivered reason=handler-unavailable` e o controle não
  arma; se faltar um ponto de observação, o limite de segurança encerra a espera. Uma versão do jogo sem o endereço
  necessário na Address Library continua impedindo o mod de carregar, como hoje com todos os hooks (ver Assumptions).
- **Edições do jogo**: tudo vale igualmente no Skyrim SE 1.5.97 e no AE 1.6.x, com a mesma DLL (spec 001).

## Requirements *(mandatory)*

### Functional Requirements

Entrega (FR-001 a FR-004):

- **FR-001**: No novo caminho, o mod MUST entregar seus comandos de ataque direto ao componente do jogo que interpreta
  os botões de ataque e block do jogador, sem colocá-los na fila global de input. Outros mods, menus, o mapeamento de
  controles e os filtros do próprio mod MUST NOT ver esses comandos como input.
- **FR-002**: Antes de entregar um comando, o mod MUST verificar as mesmas condições que o jogo verifica para o input
  real e que a entrega direta pularia: controles de combate ligados, nenhum menu que bloqueie o input, jogo não
  pausado. Se alguma condição falhar, o comando MUST NOT ser entregue, e o motivo MUST ir para o log da build debug.
- **FR-003**: As regras do jogo para ataque (stamina, flechas, decisão entre ataque normal e power attack, perks)
  MUST continuar sendo aplicadas pelo jogo. O mod MUST NOT reimplementá-las.
- **FR-004**: Enquanto o jogo precisar do sinal de botão segurado para manter o arco armado, o mod MUST mantê-lo pelo
  mesmo caminho direto, a cada frame, sem passar pela fila global.

Observação (FR-005 a FR-011):

- **FR-005**: O mod MUST observar cada ação de combate do jogador disparada pelo jogo e classificar o resultado de cada
  comando do mod em: nenhuma ação tentada, ação recusada pelo jogo, ou ação aceita (com o nome da ação e o evento de
  animação escolhido).
- **FR-006**: O mod MUST ligar cada ação observada ao comando que a causou, sem depender de tempo, quando a ação
  acontece durante a entrega do comando. Quando o jogo adia a ação (ver Edge Cases), o mod MUST ligá-la dentro de uma
  janela curta, ou marcá-la como não ligada.
- **FR-007**: O mod MUST observar cada evento que entra no grafo de animação do jogador, com a origem (comando do mod,
  input real ou externo) e se o grafo o aceitou.
- **FR-008**: O mod MUST observar quais animações do jogador começam e terminam de tocar, ignorando as dos outros
  personagens.
- **FR-009**: O mod MUST continuar observando as anotações emitidas pela animação do jogador, contando uma só vez as
  repetidas pelas duas câmeras.
- **FR-010**: Os pontos de observação MUST NOT mudar o resultado do jogo: cada um MUST sempre chamar o que o jogo (ou
  outro mod antes dele) chamaria e devolver o mesmo resultado. Isso MUST valer também quando o SkipEquipAnimation
  observa os mesmos pontos. Única exceção: o soltar que o próprio mod entrega para cancelar o disparo (FR-016) MUST
  NOT chegar à animação, para que nenhuma flecha saia; o componente de ataque ainda o recebe, para não ficar com o
  botão "segurado".
- **FR-011**: A observação MUST ter custo imperceptível: o trabalho feito para ações e animações de outros personagens
  MUST se limitar a descartá-las.

Controle (FR-012 a FR-017, FR-022 e FR-023):

- **FR-012**: O Auto Attack MUST ser controlado por estados explícitos (por exemplo: parado, armando, armado,
  soltando), e cada mudança de estado MUST acontecer por uma confirmação observada do jogo (ação aceita, animação
  tocando, anotação emitida), não pela passagem de um tempo fixo.
- **FR-013**: O vigia do Auto Attack MUST ser determinístico: ele acompanha o comando pelas etapas observadas e decide
  pelo estado do grafo de animação e do personagem, não por tempo. Tempos fixos MUST existir só como limite de
  segurança, para desistir de um comando que nunca foi confirmado. Num fluxo normal esse limite MUST NOT ser atingido.
  Quando for, o mod MUST voltar a um estado coerente e registrar no log o estado observado e o motivo, como defeito a
  investigar.
- **FR-014**: Quando um comando for recusado, o mod MUST decidir pelo motivo: um motivo passageiro (equipar em
  andamento, grafo ainda em outra animação) MUST levar a uma nova tentativa a cada mudança de estado observada que
  mostre que o motivo passou (por exemplo, a animação de equipar terminou), não a cada frame nem
  depois de um tempo fixo. Não há limite de contagem: recusas em cadeia (equipar e depois outra animação) geram uma tentativa
  por mudança, e só o limite de segurança da FR-013 encerra a espera. Sem mudança de estado observada, o mod MUST NOT
  tentar de novo. Motivos que não passam sozinhos (sem flechas, controles desligados, menu aberto) MUST NOT levar a novas
  tentativas.
- **FR-015**: O mod MUST detectar pela animação quando algo de fora interrompe o arco armado (stagger, ser derrubado,
  guardar a arma, trocar de arma) e atualizar o próprio estado, sem enviar o soltar a um arco que já não está armado.
- **FR-016**: No modo Hold com Auto Attack, apertar o botão de ataque ou block real em qualquer momento do modo arco,
  inclusive com a hotkey segurada e a flecha armada, MUST encerrar o modo arco na hora e cancelar o disparo em
  carregamento: o jogo MUST NOT receber esse clique com o arco na mão, e nenhuma flecha MUST ser disparada por ele.
  Depois da saída, o mod MUST executar a ação do botão apertado com o equipamento que volta, pelas regras da spec 003
  (FR-003 a FR-008 de lá).
- **FR-017**: As ações depois da saída do modo arco (as da FR-016 e as do período de graça da spec 003) MUST usar o
  mesmo caminho de entrega, a mesma confirmação e a mesma regra de novas tentativas, e esperar o equipamento anterior
  pelo estado real do jogo.
- **FR-022**: Depois de um modo arco encerrado por clique com a hotkey ainda segurada, o modo arco MUST NOT voltar até
  o jogador soltar a hotkey e apertá-la de novo.
- **FR-023**: Não há opção para desligar a regra da FR-016. A opção
  "Cancel hold exit delay on attack" (spec 003) MUST ser removida do menu do jogo e o mod MUST NOT gravá-la no INI. Um
  INI antigo que ainda tenha essa opção, ligada ou desligada, MUST ser aceito sem erro, e o valor MUST ser ignorado.

Compatibilidade e diagnóstico (FR-018 a FR-021):

- **FR-018**: O caminho atual de entrega (comandos falsos na fila global de input) MUST ser removido. O mod MUST NOT
  colocar comandos de ataque ou block na fila global de input, e não há opção para voltar a ele.
- **FR-019**: *(Removida em 2026-12-11.)* O mod não detecta nem mostra no menu uma peça do novo caminho que não
  instalou; ver Edge Cases e a clarificação de 2026-12-11.
- **FR-020**: Na build debug, o mod MUST registrar uma linha por etapa de cada comando (frame, origem, etapa,
  resultado e motivo) e os eventos externos que afetam o arco, de forma que uma falha possa ser localizada só pelo
  log. Na build release, nada disso MUST ser gravado.
- **FR-021**: Tudo MUST valer igualmente no Skyrim SE 1.5.97 e no AE 1.6.x, com a mesma DLL (spec 001).

### Key Entities

- **Auto Attack**: a opção "Auto draw arrow" do menu do mod (`AutoDrawEnabled` no INI). Nesta spec, os dois nomes
  são a mesma coisa.
- **Comando de ataque**: um pedido do mod ao jogo: qual mão, se é apertar, manter ou soltar, e de onde veio (Auto
  Attack, ação depois da saída ou cancelamento do disparo). Cada comando tem um resultado por etapa.
- **Resultado da ação**: o que o jogo fez com o comando na etapa de ação: nenhuma ação tentada, ação recusada ou ação
  aceita, com o nome da ação e o evento de animação escolhido.
- **Rastro**: a sequência de etapas observadas de um comando, ligadas entre si, mais os eventos externos que afetam o
  arco. Existe só na build debug.
- **Estado do Auto Attack**: em que ponto do ciclo o mod acredita que o arco está (parado, armando, armado, soltando),
  sempre conferido com o que o jogo mostra.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Em 50 entradas no modo arco com Auto Attack (25 no mouse e 25 no controle), o arco arma em pelo menos
  49, nenhuma flecha sai duas vezes e o arco nunca fica armado depois do fim do modo arco.
- **SC-002**: Nessas 50 entradas, toda nova tentativa no log aparece logo depois de uma mudança de estado observada
  (nenhuma tentativa sem mudança de estado, contra até 6 tentativas por tempo na versão anterior ao rework), e o limite
  de segurança da FR-013 não é atingido nenhuma vez.
- **SC-003**: Em 10 falhas provocadas (sem flechas, controles desligados por script, menu aberto no meio, stagger com o
  arco armado, troca de arma no meio), o log da build debug mostra em todas a etapa onde o comando parou e o motivo.
- **SC-004**: Em todas as 50 entradas de SC-001, o estado do mod e o estado do arco no jogo nunca ficam diferentes por
  mais de um frame depois de uma confirmação do jogo.
- **SC-005**: O ataque depois da saída do modo arco (spec 003) atinge resultados iguais ou melhores que os de SC-001,
  SC-002, SC-003 e SC-005 da spec 003. O SC-004 de lá (opção desligada) deixa de valer, porque a opção é removida.
- **SC-006**: Em 20 cliques reais com a hotkey segurada e a flecha armada (10 de ataque e 10 de block, com espada e
  escudo como equipamento anterior), nenhuma flecha é disparada nos 20, o modo arco termina nos 20, e o personagem
  ataca ou levanta o escudo em pelo menos 19.
- **SC-007**: Os resultados de SC-001 a SC-006 se repetem no SE 1.5.97 e no AE, com a mesma DLL, com e sem o
  SkipEquipAnimation instalado.
- **SC-008**: Em combate com pelo menos 10 personagens lutando, a build release não tem queda de FPS mensurável em
  relação à versão anterior ao rework.

## Assumptions

- A ordem de entrega segue as prioridades: primeiro a observação sozinha (US1), com o caminho de entrega de hoje, para
  confirmar no jogo os nomes das ações e dos eventos e se as ações acontecem durante a entrega ou adiadas. Só depois o
  novo caminho de entrega (US2) é ligado e o caminho de hoje é apagado.
- Os pontos do jogo citados no Contexto existem e funcionam como descrito em SE e AE. A US1 MUST confirmar isso antes
  da US2: a função que executa as ações, o vfunc 0x01 de `VTABLE_PlayerCharacter[3]` (já validado no SkipEquipAnimation,
  commit `d242488`) e os vfuncs 0x04 (`Activate`) e 0x07 (`Deactivate`) de `hkbClipGenerator`. O `Update` (0x05)
  não é observado, por custo (plan, research R8).
- Um endereço ausente na Address Library continua fatal na carga do mod, como hoje para todos os hooks: é o
  comportamento do CommonLib, e as edições suportadas (spec 001) têm todos os endereços usados.
- O limite de segurança para armar o arco é de cerca de 1 s sem confirmação. Para as ações depois da saída, vale o
  limite de cerca de 3 s da spec 003.
- O block depois da saída é enviado pelo mod, imitando o botão que o jogador segura (spec 003, formato "Mirror"). Como
  a fila global deixa de ser usada (FR-018), ele passa pelo mesmo caminho de entrega e pela mesma confirmação que o
  ataque.
- A spec 003 é concluída antes, com o caminho de hoje. Este rework migra o fluxo dela (US3), mantém as regras de ataque
  e block depois da saída e muda apenas o que as clarificações de 2026-12-10 definem (opção removida, clique com o
  arco armado).
- Nenhum mod de combate faz parte da matriz de testes de aceite (SC-007). Compatibilidade com eles é tratada caso a caso,
  quando um problema for relatado.
- O SkipEquipAnimation é a referência para a observação de animações. O código pode ser adaptado, mas os dois mods
  continuam independentes: nenhum precisa do outro instalado.
- Mudar as regras de quando o Auto Attack arma ou solta está fora do escopo. A única regra nova de comportamento é a
  da US3 (clique real de ataque ou block encerra o modo arco mesmo com o arco armado). Ela substitui a premissa da spec
  003 de que block com a hotkey segurada continua fazendo o bash com o arco.
- Com a remoção da opção (FR-023), os FR-009 e FR-010 da spec 003 (comportamento com a opção desligada e texto da
  opção no menu) deixam de valer a partir deste rework.
- A regra da US3 vale só no modo Hold **com** Auto Attack. No Hold sem Auto Attack, o botão de ataque é o que arma o
  arco, então ele não pode encerrar o modo arco. Os modos Toggle e Smart (quando não promovido a Hold) não mudam.
