# Feature Specification: Ativar o arco não pode disparar outros mods

**Feature Branch**: `002-fix-bow-triggers-other-mods`

**Created**: 2026-12-08

**Status**: Draft

**Input**: User description: "Quando eu ativei o arco, outro mod foi ativado, Perk Point Book. Não sei porque isso acontece.
Apertar a hotkey sem um arco selecionado não ativa o mod."

## Contexto

Ao ativar o modo arco pela hotkey, o jogo abriu a janela "How many perk points?" do mod **Perk Point Book**
(Inigo's Perk Point Giver). Esse mod reage quando o seu livro ("Ancient Text"), que fica no inventário do jogador, é
equipado (lido). Apertar a hotkey **sem** um arco escolhido não abre a janela, porque nesse caso o INTEGRATEDBOW não
equipa nada.

**Causa provável (investigação de 2026-12-08)**: para reconhecer o arco escolhido entre várias cópias do mesmo arco, o
INTEGRATEDBOW dá a ele uma **marca de identificação de item**. O jogo usa essa mesma marca para saber a qual script de
item entregar avisos como "este item foi equipado". O mod escolhe o número da marca olhando apenas as cópias do próprio
arco (por isso o primeiro arco recebe o número 1) e sem registrar o dono, enquanto o jogo numera as marcas considerando
**todo o inventário**. O livro do Perk Point Book, que tem script e já estava no inventário, quase certamente usa o
mesmo número. Quando o mod equipa o arco, o aviso "equipado" chega ao script do livro, e a janela abre.

Evidência no log da sessão de 2026-12-08 22:14: o arco escolhido ("Long Bow") foi carregado com a marca `uniqueID=1`, e
a ativação às 22:14:55 não deixou passar nenhum evento de teclado ou mouse para o jogo, o que descarta a hotkey como
gatilho.

O problema não é exclusivo do Perk Point Book: **qualquer** item com script no inventário do jogador pode receber
avisos que pertencem ao arco escolhido, inclusive "desequipado", e o efeito depende do que cada mod faz com esses
avisos.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Ativar o arco sem efeitos em outros mods (Priority: P1)

O jogador tem um arco escolhido e, no inventário, itens com script de outros mods (como o livro do Perk Point Book).
Ao ativar e desativar o modo arco pela hotkey, só acontece o que o INTEGRATEDBOW promete: o arco e as flechas são
equipados e, depois, o equipamento anterior volta. Nenhuma janela, mensagem ou efeito de outro mod aparece.

**Why this priority**: é o defeito relatado. Além de incomodar, pode causar dano real: o Perk Point Book dá pontos de
perk, e outros mods podem gastar itens, mudar estado de quests ou disparar scripts pesados.

**Independent Test**: com o Perk Point Book instalado e o livro no inventário, escolher um arco que ainda não foi
marcado pelo mod, ativar e desativar o modo arco várias vezes e verificar que a janela "How many perk points?" nunca
abre.

**Acceptance Scenarios**:

1. **Given** um arco escolhido e o livro do Perk Point Book no inventário, **When** o jogador ativa o modo arco pela
   hotkey, **Then** o arco é equipado e a janela do Perk Point Book não abre.
2. **Given** o modo arco ativo, **When** o jogador sai do modo arco (hotkey de novo, ou embainhar no modo Hold/Smart),
   **Then** o equipamento anterior volta e nenhum outro mod reage.
3. **Given** um arco escolhido, **When** o jogador ativa o modo arco 20 vezes seguidas, **Then** em nenhuma delas um
   item de outro mod reage.

---

### User Story 2 - Saves e configurações já afetados são corrigidos sozinhos (Priority: P1)

O jogador já usou uma versão com o defeito: o arco escolhido dele já carrega uma marca que colide com a de outro item, e
essa marca está gravada no save e na configuração do mod. Ao carregar o save com a versão corrigida, o problema some sem
que o jogador precise escolher o arco de novo ou fazer qualquer outra coisa.

**Why this priority**: sem isso a correção não chega a quem já foi afetado, como o próprio save onde o defeito foi
visto. Tem a mesma prioridade da US1 porque, para esses jogadores, a US1 sozinha não resolve nada.

**Independent Test**: carregar o save da sessão de 2026-12-08 (arco "Long Bow" marcado com o número 1), ativar o modo
arco e verificar que a janela do Perk Point Book não abre e que o mesmo arco continua sendo o escolhido.

**Acceptance Scenarios**:

1. **Given** um save em que o arco escolhido tem uma marca que colide com a de outro item, **When** o save é carregado
   e o modo arco é ativado, **Then** nenhum outro mod reage.
2. **Given** o mesmo save, **When** o jogador abre o inventário depois da correção, **Then** o arco escolhido continua
   sendo o mesmo de antes (mesmo nome e mesma cópia) e o ícone de "arco escolhido" continua nele.

---

### User Story 3 - O arco escolhido continua reconhecido (Priority: P2)

A correção não pode quebrar o que a marca existe para fazer: reconhecer **qual cópia** do arco é a escolhida (por
exemplo, quando o jogador tem dois "Long Bow", um deles melhorado na forja), entre sessões e após salvar e carregar.

**Why this priority**: é a função original da marca. Sem ela, o mod pode equipar a cópia errada do arco ou perder o
arco escolhido.

**Independent Test**: com duas cópias do mesmo arco no inventário, escolher uma delas, salvar, sair do jogo, carregar
o save e ativar o modo arco: a cópia equipada é a escolhida.

**Acceptance Scenarios**:

1. **Given** duas cópias do mesmo arco no inventário, uma delas escolhida, **When** o jogador salva, carrega e ativa o
   modo arco, **Then** a cópia escolhida é a equipada.
2. **Given** um arco escolhido, **When** o jogador o vende, larga ou guarda em um baú, **Then** o mod deixa de
   considerá-lo escolhido, como já faz hoje.

---

### Edge Cases

- O arco escolhido já tinha uma marca dada **pelo jogo** (por exemplo, por ter vindo de um mod com script): o mod
  MUST reutilizá-la e não criar outra.
- O livro (ou outro item com script) entra no inventário **depois** de o arco ter sido marcado: a marca do arco não
  pode passar a colidir com a do novo item.
- O jogador escolhe outro arco: a marca do arco anterior não pode ficar órfã de forma que continue a receber ou desviar
  avisos de outros itens.
- Vários itens com script de mods diferentes no inventário ao mesmo tempo: nenhum deles reage ao modo arco.
- Arco escolhido que ainda não pode ser marcado (por exemplo, vindo do inventário inicial do personagem): o mod MUST
  continuar equipando-o mesmo sem marca, como já faz desde a correção de 2026-12-08, e marcá-lo assim que possível.
- O mesmo problema no **Skyrim SE 1.5.97** e no **AE**: a correção vale para as duas edições, como o resto do plugin.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Ativar ou desativar o modo arco MUST NOT fazer nenhum item além do arco escolhido, das flechas e do
  equipamento anterior do jogador receber avisos de "equipado" ou "desequipado".
- **FR-002**: A marca de identificação que o mod dá ao arco escolhido MUST ser única entre **todos** os itens do
  inventário do jogador, seguindo a mesma regra de numeração que o jogo usa, e MUST registrar o jogador como dono.
- **FR-003**: Quando o arco já tem uma marca válida (dada pelo jogo ou por uma versão corrigida do mod), o mod MUST
  reutilizá-la em vez de criar outra.
- **FR-004**: Ao carregar um save, o mod MUST detectar se a marca do arco escolhido colide com a de outro item do
  inventário (ou não tem dono) e, nesse caso, MUST trocá-la por uma marca válida, mantendo a mesma cópia do arco como
  escolhida e atualizando o que estiver gravado na configuração do mod.
- **FR-005**: O mod MUST continuar reconhecendo a cópia escolhida do arco entre várias cópias do mesmo arco, entre
  sessões e após salvar e carregar.
- **FR-006**: O ícone de "arco escolhido" (Dynamic Inventory Icon Injector, quando instalado) MUST continuar aparecendo
  na cópia escolhida depois da correção e depois do reparo de saves antigos.
- **FR-007**: Na build debug, o log MUST registrar a marca dada ao arco, quando ela é criada, reutilizada ou reparada,
  e cada item que o mod equipa ou desequipa ao entrar e sair do modo arco, para permitir diagnosticar casos parecidos.
- **FR-008**: A correção MUST valer igualmente no Skyrim SE 1.5.97 e no AE 1.6.x, com a mesma DLL (como exige a spec
  001).

### Key Entities

- **Arco escolhido**: a cópia específica de um arco que a hotkey equipa. Identificada pelo tipo de arco e pela marca de
  identificação da cópia; persistida na configuração do mod e no save.
- **Marca de identificação de item**: número que o jogo associa a uma cópia de item no inventário de um dono. O jogo a
  usa para entregar avisos (equipado, desequipado, mudou de contêiner) ao script daquela cópia. Precisa ser única por
  dono, não por tipo de item.
- **Item com script de outro mod**: qualquer item do inventário cujo comportamento depende desses avisos (por exemplo,
  o livro "Ancient Text" do Perk Point Book).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Em 20 ativações e 20 desativações seguidas do modo arco, com o livro do Perk Point Book no inventário, a
  janela "How many perk points?" abre 0 vezes.
- **SC-002**: Com o save afetado de 2026-12-08, a primeira ativação do modo arco após carregar já não dispara o Perk
  Point Book, sem nenhuma ação do jogador além de carregar o save.
- **SC-003**: Em 5 ciclos de salvar, sair e carregar, com duas cópias do mesmo arco no inventário, a cópia equipada pelo
  modo arco é a escolhida em 100% dos ciclos.
- **SC-004**: Depois da correção, nenhum par de itens no inventário do jogador compartilha a mesma marca de
  identificação (verificável pelo log da build debug).
- **SC-005**: O comportamento de SC-001 a SC-003 se repete no SE 1.5.97 e no AE com a mesma DLL.

## Assumptions

- A causa descrita no Contexto (marca de identificação numerada só entre as cópias do arco e sem dono) é a explicação do
  defeito; o planejamento MUST confirmá-la, por exemplo verificando no log da build debug a marca do livro do Perk Point
  Book, antes de implementar a correção.
- O defeito existe desde que o mod passou a marcar o arco escolhido e não foi introduzido pela migração para a NG (o
  código da marca não mudou na migração).
- Reparar a marca de saves antigos sem pedir nada ao jogador é o comportamento desejado; não é preciso oferecer opção
  para desligar o reparo.
- O Perk Point Book é o caso observado e o teste de referência, mas a correção é genérica: nenhuma lógica específica
  para esse mod.
- **Fora do escopo**: a interceptação de "desequipar" do mod não devolve ao jogo a resposta que ele espera (se o item
  foi desequipado). Isso foi notado na mesma investigação, não tem relação comprovada com este defeito e deve ser
  tratado à parte.
