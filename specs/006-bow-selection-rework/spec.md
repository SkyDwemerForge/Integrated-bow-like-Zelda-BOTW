# Feature Specification: Nova escolha de arco e flecha (popup com hover, fallback e Quick Choose)

**Feature Branch**: `006-bow-selection-rework`

**Created**: 2026-12-11

**Status**: Draft

**Input**: User description: "Rework of the bow selection process: HUD with hover, equip fallback and Quick Choose, plus
removal of the old method of holding the hotkey while equipping. Baseado no mod integrated magic, ao pressionar uma
hotkey (ou combo) configurado no menu de controles se abre um HUD onde o arco que esta sobre hover ou ultimo equipado
caso não consiga acessar o hover é adicionado ao slot. Clicando nele. Ao pressionar a hotkey no menu de itens se abre um
HUD que vai ser igual ao HUD de execição do arco, com dois circulos, onde um aceita ser atribuido arco e outro aceita a
atribuição de flecha. O quick Choose consiste em pressionar a hotkey (ou combo) de ativação do arco enquanto fazendo
hover sobre o arco ou flecha. Tudo isso já esta implementado no meu mod D:\repositorios\Integrated-Magics. O menu de
config vai precisar de uma nova seção para configurar o combo de até 3 teclas que abre o HUD no itens menu."

## Contexto

Hoje o jogador escolhe o arco e a flecha do modo arco assim: abre o inventário, **segura a hotkey do modo arco** e
equipa o arco (ou a flecha). O mod cancela o equipar e grava o item como arco escolhido (ou munição preferida). O método
é pouco descoberto, exige apertar duas coisas ao mesmo tempo e se confunde com o equipar normal.

O **Integrated Magics** (`D:\repositorios\Integrated-Magics`), do mesmo autor, já resolve o mesmo problema para magias,
validado em jogo:

- **Popup de atribuição**: no menu de magias, o jogador aperta uma hotkey configurável (combo de até 3 teclas) e abre um
  popup com um círculo por slot. Clicar num círculo coloca nele o item em **hover**; clique direito limpa o slot.
  Escape, clicar fora ou apertar a hotkey de novo fecha o popup.
- **Fallback**: quando o mod não consegue ler qual item está em hover (menu alterado por outro mod, por exemplo), usa o
  último item equipado.
- **Quick bind**: com o menu aberto e um item em hover, apertar a hotkey de um slot coloca o item nele, sem abrir o
  popup. As teclas da hotkey ficam retidas por até 0,3 s para o menu não reagir a elas.

Esta feature traz esse modelo para o Integrated Bow, com o popup no formato da HUD do arco (spec 005): um círculo grande
para o arco e um círculo menor para a flecha. O método antigo (segurar a hotkey ao equipar) sai.

### Como o popup fica por padrão

```text
                 ╭───╮
                 │ 37│  ← círculo da flecha: aceita flechas e virotes
                 │ ➶ │
              ╭──┴───┴──╮
              │         │
              │   🏹    │  ← círculo do arco: aceita arcos e bestas
              │         │
              ╰─────────╯
      [Clique] Escolher    [Clique direito] Limpar    [Esc] Fechar
```

## Clarifications

### Session 2026-12-11

- Q: Em quais menus o popup e o Quick Choose funcionam? → A: Só no inventário do jogador. Baú, comércio e favoritos
  ficam fora.
- Q: Como é a hotkey do popup na aba Controls? → A: Como no Integrated Magics: dois combos separados de até 3 teclas,
  um de teclado (e mouse) e um de controle. Os campos de teclado não aceitam entradas do controle, e os do controle não
  aceitam teclado. Nesta mesma spec, a hotkey de ativação do modo arco também passa a ter os dois combos separados.
- Q: Que confirmação o jogador recebe num Quick Choose? → A: Mensagem curta na tela com o item escolhido e o som de
  confirmação do menu. (Posição: no alto da tela, centrada, por cima do inventário.)
- Q: Como converter a hotkey de ativação antiga (um combo misto) para os dois combos separados? → A: Não converter: o
  combo antigo é ignorado e os dois combos de ativação voltam ao padrão.
- Q: O clique direito pode limpar o arco escolhido? → A: Sim. Cada círculo é usado à parte: clique esquerdo escolhe e
  clique direito limpa, tanto no do arco quanto no da flecha. No controle, X (Cruz) escolhe e O (Círculo) limpa.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Escolher arco e flecha pelo popup (Priority: P1)

No inventário, o jogador passa o cursor sobre um arco e aperta a hotkey do popup. O popup abre no centro da tela com
os dois círculos, mostrando o arco e a flecha escolhidos hoje. O círculo do arco fica destacado como destino possível.
O jogador clica nele e o arco em hover passa a ser o arco do modo arco. O mesmo vale para uma flecha e o círculo menor.

**Why this priority**: É o substituto do método antigo. Sem ele o jogador não tem como escolher o arco depois que o
método antigo sair.

**Independent Test**: Com só esta história pronta: abrir o inventário, pôr o cursor sobre um arco, apertar a hotkey do
popup, clicar no círculo do arco, fechar o menu, entrar no modo arco e ver que o mod equipa esse arco. Repetir com uma
flecha e o círculo menor.

**Acceptance Scenarios**:

1. **Given** o inventário aberto e um arco em hover, **When** o jogador aperta a hotkey do popup, **Then** o popup
   abre, mostrando no círculo grande o arco escolhido hoje e no pequeno a flecha que o modo arco usa hoje, e destaca o
   círculo do arco como destino.
2. **Given** o popup aberto com um arco em hover, **When** o jogador clica no círculo do arco, **Then** esse arco passa
   a ser o arco escolhido, o círculo mostra o novo ícone na hora e o arco **não** é equipado.
3. **Given** o popup aberto com uma flecha em hover, **When** o jogador clica no círculo da flecha, **Then** essa flecha
   passa a ser a munição preferida e o círculo mostra o novo ícone e a quantidade dela.
4. **Given** o popup aberto com um arco em hover, **When** o jogador clica no círculo da flecha, **Then** nada muda (o
   círculo da flecha não aceita arcos) e o círculo não aparece destacado como destino.
5. **Given** o popup aberto com um item que não é arco, besta, flecha nem virote em hover (uma espada, uma poção),
   **When** o jogador clica em qualquer círculo, **Then** nada muda.
6. **Given** o popup aberto, **When** o jogador clica com o botão direito no círculo do arco, **Then** o arco escolhido
   é limpo, o círculo fica vazio e a munição preferida não muda; **When** clica com o botão direito no círculo da
   flecha, **Then** a munição preferida é limpa, o arco escolhido não muda e o modo arco volta a usar a flecha equipada.
7. **Given** o popup aberto, **When** o jogador aperta Escape (Triângulo/Y no controle), clica fora do popup, aperta a
   hotkey do popup de novo ou fecha o inventário, **Then** o popup fecha sem mudar nada além do que já foi clicado.
8. **Given** uma besta em hover, **When** o jogador clica no círculo do arco, **Then** a besta passa a ser a arma
   escolhida; **Given** um virote em hover, **When** clica no círculo da flecha, **Then** o virote passa a ser a
   munição preferida.
9. **Given** o jogador usa controle e o cursor do popup está sobre um círculo, **When** aperta Cruz/X (A no Xbox),
   **Then** o item considerado é escolhido naquele círculo; **When** aperta Círculo/O (B no Xbox), **Then** a escolha
   daquele círculo é limpa. As dicas de ação mostram esses botões.

---

### User Story 2 - Fallback para o último item equipado (Priority: P2)

Quando o mod não consegue saber qual item está em hover (por exemplo, com uma interface de inventário diferente), o
popup usa o último arco ou flecha que o jogador equipou. Assim o jogador ainda consegue escolher: equipa o arco do jeito
normal, abre o popup e clica no círculo do arco.

**Why this priority**: Sem o fallback, o popup não funciona com interfaces de inventário que o mod não reconhece. Com a
interface padrão e a do SkyUI, a história 1 já basta.

**Independent Test**: Forçar a leitura do hover a falhar (ou usar uma interface que o mod não lê), equipar um arco no
inventário, abrir o popup, clicar no círculo do arco e ver que o arco equipado passou a ser o escolhido.

**Acceptance Scenarios**:

1. **Given** o hover não pode ser lido e o jogador equipou um arco por último, **When** abre o popup e clica no círculo
   do arco, **Then** esse arco passa a ser o escolhido.
2. **Given** o hover não pode ser lido e o jogador equipou uma flecha por último, **When** clica no círculo da flecha,
   **Then** essa flecha passa a ser a preferida.
3. **Given** o hover pode ser lido, **When** o jogador clica num círculo, **Then** vale o item em hover, nunca o último
   equipado.
4. **Given** o hover não pode ser lido e o último arco equipado não está mais no inventário, **When** o jogador clica
   no círculo do arco, **Then** nada muda.

---

### User Story 3 - Quick Choose com a hotkey do modo arco (Priority: P2)

No inventário, com um arco ou uma flecha em hover, o jogador aperta a hotkey de ativação do modo arco. O item vira o
arco escolhido (ou a munição preferida) na hora, sem abrir o popup. O inventário não reage às teclas da hotkey.

**Why this priority**: É o caminho mais rápido para quem já conhece o mod e substitui o gesto do método antigo, agora
sem precisar equipar. Depende da mesma leitura de hover da história 1.

**Independent Test**: Abrir o inventário, pôr o cursor sobre um arco, apertar a hotkey do modo arco, fechar o menu e
entrar no modo arco com o arco novo. Conferir que o inventário não fez nada com as teclas (não equipou, não largou, não
trocou de aba).

**Acceptance Scenarios**:

1. **Given** o inventário aberto com um arco em hover, **When** o jogador aperta a hotkey de ativação do modo arco,
   **Then** esse arco passa a ser o escolhido, o arco não é equipado, aparece uma mensagem curta com o nome do arco e
   toca o som de confirmação do menu.
2. **Given** uma flecha ou um virote em hover, **When** o jogador aperta a hotkey de ativação, **Then** o item passa a
   ser a munição preferida.
3. **Given** um item que não é arco, besta, flecha nem virote em hover, **When** o jogador aperta a hotkey de ativação,
   **Then** nada muda, sem mensagem nem som.
4. **Given** uma hotkey de ativação de várias teclas, **When** o jogador aperta todas as teclas em até 0,3 s, **Then**
   o item é escolhido e o menu não reage a nenhuma das teclas: nem ao apertar, nem enquanto seguram, nem ao soltar.
5. **Given** uma tecla da hotkey de ativação apertada sozinha, sem completar a hotkey, **When** passam 0,3 s ou a tecla
   é solta, **Then** o menu recebe a tecla e reage a ela normalmente.
6. **Given** o hover não pode ser lido, **When** o jogador aperta a hotkey de ativação, **Then** vale o item equipado
   mais recentemente entre o último arco (ou besta) e a última flecha (ou virote); sem nenhum dos dois, nada muda.

---

### User Story 4 - Configurar as hotkeys com combos separados para teclado e controle (Priority: P2)

Na aba Controls do menu do mod, como no Integrated Magics, cada hotkey tem dois combos de até 3 teclas: um para teclado
e mouse e outro para controle. Uma nova seção configura a hotkey do popup. A seção da hotkey de ativação do modo arco,
que hoje tem um único combo misto, passa a ter os mesmos dois combos. Qualquer um dos dois combos de uma hotkey a
aciona.

**Why this priority**: O popup precisa de uma hotkey que não brigue com as teclas do jogador nem com outros mods, e quem
alterna entre teclado e controle precisa de um combo para cada dispositivo. As hotkeys padrão já permitem testar as
histórias 1 e 3 sem esta.

**Independent Test**: Definir na aba Controls um combo de teclado e um de controle para o popup e para a ativação;
abrir o inventário e ver que cada combo faz o que deve; tentar pôr um botão do controle num campo de teclado e ver que o
campo não aceita; reiniciar o jogo e ver que tudo continua salvo.

**Acceptance Scenarios**:

1. **Given** a aba Controls aberta, **When** o jogador define um combo de 1 a 3 teclas de teclado ou mouse para o popup
   e aplica, **Then** esse combo passa a abrir o popup no inventário.
2. **Given** o mesmo, **When** o jogador define um combo de 1 a 3 botões de controle para o popup, **Then** esse combo
   também abre o popup, e o combo de teclado continua valendo.
3. **Given** um campo de combo de teclado em captura, **When** o jogador aperta um botão do controle, **Then** o campo
   não aceita o botão; **Given** um campo de combo de controle em captura, **When** o jogador aperta uma tecla ou um botão
   do mouse, **Then** o campo não aceita.
4. **Given** a seção da hotkey de ativação, **When** o jogador define um combo de teclado e outro de controle, **Then**
   qualquer um dos dois ativa o modo arco fora de menus e faz o Quick Choose no inventário.
5. **Given** as hotkeys salvas, **When** o jogador fecha e abre o jogo, **Then** os quatro combos continuam os mesmos.
6. **Given** o combo do popup igual ao combo de ativação do mesmo dispositivo, **When** o jogador aplica, **Then** a aba
   mostra um aviso de conflito.
7. **Given** os dois combos do popup vazios, **When** o jogador está no inventário, **Then** o popup nunca abre e o
   Quick Choose continua funcionando.
8. **Given** um arquivo de configuração da versão anterior, com a hotkey de ativação num único combo misto, **When** o
   jogo carrega, **Then** o combo antigo é ignorado e os dois combos de ativação ficam com os valores padrão (FR-022c).

---

### User Story 5 - Fim do método antigo (Priority: P3)

Segurar a hotkey do modo arco enquanto equipa um arco ou uma flecha deixa de escolher o item. O equipar acontece
normalmente.

**Why this priority**: Remove um caminho confuso que concorre com os novos. Só faz sentido depois das histórias 1 e 3
prontas, para o jogador não ficar sem forma de escolher.

**Independent Test**: No inventário, segurar a hotkey do modo arco e equipar um arco que não é o escolhido: o arco é
equipado e o arco escolhido continua o mesmo.

**Acceptance Scenarios**:

1. **Given** o inventário aberto, **When** o jogador segura a hotkey do modo arco e equipa um arco, **Then** o arco é
   equipado como em qualquer equipar e o arco escolhido não muda.
2. **Given** o mesmo, **When** o jogador equipa uma flecha, **Then** a flecha é equipada e a munição preferida não muda.
3. **Given** um save feito com a versão anterior, com arco escolhido e munição preferida, **When** o jogador carrega o
   save na versão nova, **Then** o arco escolhido e a munição preferida continuam os mesmos.

---

### Edge Cases

- **Popup aberto e cursor sobre ele**: o item considerado é o que estava em hover no menu quando o popup abriu; mexer o
  cursor dentro do popup não troca o item.
- **Item em hover sai do inventário com o popup aberto** (por exemplo, por outro mod): o clique não muda nada.
- **Inventário aberto com o modo arco ativo, ou entrando ou saindo dele**: o inventário pode abrir nesses estados (por
  exemplo, no modo segurar, soltando a hotkey com o menu aberto). Trocar ou limpar o arco aí faria a saída do modo
  desequipar o arco errado. Por isso nenhuma escolha nem limpeza acontece (FR-004a): o popup abre, mostra os itens e
  avisa que é preciso sair do modo arco; o Quick Choose não faz nada, sem mensagem nem som.
- **Várias cópias do mesmo arco** (melhoradas, encantadas, com nomes diferentes): a cópia escolhida é a que está em
  hover (ou a última equipada, no fallback), e a marca de arco escolhido vai para ela, como no método antigo.
- **Arco escolhido que já é o arco em hover**: clicar de novo não muda nada e não duplica a marca no nome.
- **Hotkey do popup e hotkey de ativação parecidas** (uma contém a outra, por exemplo `Shift+V` e `V`): vale a mais
  longa que completar, como no Integrated Magics; a mais curta espera até 0,3 s pela mais longa antes de agir.
- **Combo do popup igual ao de ativação no mesmo dispositivo**: o popup abre e o Quick Choose não acontece; a aba
  Controls avisa do conflito (User Story 4). Combos de dispositivos diferentes nunca conflitam.
- **Hotkey de ativação personalizada na versão anterior**: depois da atualização ela volta ao padrão (FR-022c); o
  jogador refaz os combos na aba Controls.
- **Hotkey apertada fora do inventário**: a hotkey do popup não faz nada; a hotkey de ativação continua fazendo só o
  que faz hoje.
- **Outros menus com itens** (baú, comércio, favoritos): nem o popup nem o Quick Choose funcionam neles.
- **SKSE Menu Framework ausente**: popup e Quick Choose funcionam; as hotkeys só podem ser mudadas editando o
  arquivo de configuração.
- **Integrated Magics instalado junto**: cada popup só abre no seu menu (magias ou itens), e um não fecha nem desenha
  sobre o outro.
- **Popup aberto quando outro menu abre por cima do inventário** (diário, console, tela de carregamento) **ou o
  inventário fecha por fora** (morte, script): o popup fecha.

## Requirements *(mandatory)*

### Functional Requirements

#### Item em hover e fallback

- **FR-001**: Com o inventário aberto, o mod MUST saber qual item está em hover, com a interface padrão do jogo e com
  a interface do SkyUI.
- **FR-002**: Quando o item em hover não pode ser lido, o mod MUST usar o último arco ou besta equipado pelo jogador
  para o círculo do arco, e a última flecha ou virote equipado para o círculo da flecha.
- **FR-003**: Quando o item em hover pode ser lido, o mod MUST usar o item em hover e MUST não usar o último equipado.
- **FR-004**: Um item só MUST ser aceito se ainda estiver no inventário do jogador no momento da escolha.
- **FR-004a**: Com o modo arco ativo, ou durante a entrada ou a saída dele, escolher e limpar (pelo popup ou pelo Quick
  Choose) MUST não mudar nada. O popup MUST abrir mesmo assim, mostrar a escolha atual e uma dica de que é preciso sair
  do modo arco; o Quick Choose MUST não mostrar mensagem nem tocar som.

#### Popup de escolha

- **FR-005**: A hotkey do popup MUST abrir o popup só com o inventário aberto. Apertar a hotkey de novo com o popup
  aberto MUST fechá-lo.
- **FR-006**: O popup MUST ter a mesma forma da HUD do arco (spec 005): um elemento grande para o arco e um pequeno para
  a flecha, com as formas, cores e ícones que o jogador configurou para a HUD, e a quantidade da flecha no elemento
  pequeno.
- **FR-007**: O popup MUST mostrar o arco escolhido e a flecha que o modo arco usa no momento, e MUST atualizar os dois
  elementos assim que uma escolha é feita.
- **FR-008**: O elemento do arco MUST aceitar só arcos e bestas; o elemento da flecha MUST aceitar só flechas e
  virotes. O elemento que aceita o item considerado MUST aparecer destacado; o outro não.
- **FR-009**: Clicar num elemento que aceita o item considerado MUST torná-lo o arco escolhido ou a munição preferida.
  Clicar num elemento que não aceita o item MUST não mudar nada.
- **FR-010**: Cada elemento MUST ser usado à parte. Clique direito no elemento do arco MUST limpar o arco escolhido; no
  elemento da flecha MUST limpar a munição preferida (o modo arco volta a usar a munição equipada). Sem arco escolhido,
  a hotkey de ativação não faz nada e a HUD do arco some, como já acontece hoje, até o jogador escolher outro arco.
- **FR-011**: Escolher pelo popup MUST não equipar nem desequipar nada.
- **FR-012**: O popup MUST fechar com Escape (Triângulo no PlayStation, Y no Xbox), clique fora dele, a hotkey do
  popup, ou o fechamento do inventário.
  Fechar o popup MUST não desfazer escolhas já feitas.
- **FR-013**: O popup MUST mostrar dicas de ação (escolher, limpar, fechar) com os ícones de botão escolhidos numa
  opção da aba HUD (teclado e mouse, Xbox ou PlayStation), sempre esses, qualquer que seja o dispositivo em uso ou
  conectado. A mesma opção vale para o ícone da hotkey do modo arco na HUD. (Revisto em 2026-12-11: antes os ícones
  seguiam o último dispositivo usado.)
- **FR-014**: O popup MUST poder ser usado com controle, com cursor como no Integrated Magics. Sobre um elemento, o
  botão Cruz/X do PlayStation (A no Xbox) MUST escolher, como o clique esquerdo, e o botão Círculo/O (B no Xbox) MUST
  limpar, como o clique direito.
- **FR-015**: Com o popup aberto, o inventário MUST não reagir aos cliques e teclas usados no popup.
- **FR-016**: O popup MUST abrir no centro da tela por padrão. A aba HUD MUST ter uma seção do popup para ajustar a
  escala e o deslocamento dele, o desenho dos botões do controle (FR-013) e as cores do destaque, do hover e do fundo;
  o resto (formas, cores e ícones dos elementos) MUST seguir o estilo da HUD.

#### Quick Choose

- **FR-017**: Com o inventário aberto e o popup fechado, completar a hotkey de ativação do modo arco MUST escolher o
  item considerado (FR-001 a FR-004): arco ou besta vira o arco escolhido; flecha ou virote vira a munição preferida;
  qualquer outro item não muda nada.
- **FR-018**: O Quick Choose MUST não equipar nem desequipar nada e MUST não ativar o modo arco.
- **FR-018a**: Cada Quick Choose que muda a escolha MUST mostrar uma mensagem curta no alto da tela com o tipo e o nome
  do item (por exemplo, "Arco escolhido: Arco Élfico" ou "Flecha preferida: Flecha de Aço") e tocar o som de
  confirmação do menu. O texto MUST estar no arquivo de textos traduzíveis. Um Quick Choose que não muda nada (item
  não aceito) MUST não mostrar mensagem nem tocar som.
- **FR-019**: No inventário, uma tecla que faz parte da hotkey de ativação ou da hotkey do popup MUST ser retida por
  até 0,3 s. Se a hotkey completar, as teclas dela MUST nunca chegar ao menu (nem ao apertar, nem ao segurar, nem ao
  soltar). Se não completar, a tecla MUST chegar ao menu ao fim dos 0,3 s ou ao ser solta, o que vier primeiro, na
  ordem em que foi apertada.
- **FR-020**: Quando uma hotkey contém a outra, MUST valer a mais longa que completar; a mais curta MUST esperar até
  0,3 s pela mais longa antes de agir. A comparação é feita entre combos do mesmo dispositivo. Quando o combo do
  popup e o de ativação são iguais, MUST valer o popup.
- **FR-021**: FR-017 a FR-020 MUST valer para teclado, botões do mouse e controle, para hotkeys de 1 a 3 teclas.

#### Configuração

- **FR-022**: Cada hotkey do mod (popup e ativação) MUST ter dois combos de até 3 teclas, como no Integrated Magics: um
  de teclado e mouse e um de controle. Completar qualquer um dos dois MUST acionar a hotkey. Uma tecla vazia é ignorada;
  um combo todo vazio nunca aciona.
- **FR-022a**: Os campos de um combo de teclado MUST aceitar só teclas e botões do mouse; os de um combo de controle MUST
  aceitar só botões do controle. Os dois MUST rejeitar entradas do outro dispositivo, na captura pela aba Controls e na
  leitura do arquivo de configuração.
- **FR-022b**: A aba Controls MUST ter uma nova seção para a hotkey do popup, e a seção da hotkey de ativação MUST
  passar do combo misto atual para os dois combos separados.
- **FR-022c**: O combo misto de ativação de um arquivo de configuração da versão anterior MUST ser ignorado: os dois
  combos de ativação começam com os valores padrão, e o combo antigo deixa de ser lido. O carregamento MUST registrar a
  troca no log uma vez.
- **FR-023**: Os quatro combos MUST ser salvos no arquivo de configuração do mod e carregados ao iniciar o jogo, e MUST
  poder ser editados à mão nesse arquivo.
- **FR-024**: A aba Controls MUST avisar quando o combo do popup for igual ao combo de ativação do mesmo dispositivo.
- **FR-025**: Os textos novos (seção, avisos, dicas do popup) MUST estar no arquivo de textos traduzíveis do mod.

#### Método antigo

- **FR-026**: Segurar a hotkey de ativação enquanto equipa um arco, uma besta, uma flecha ou um virote MUST não escolher
  o item; o equipar MUST acontecer normalmente.
- **FR-027**: O arco escolhido e a munição preferida gravados por versões anteriores MUST continuar valendo.

#### O que não muda

- **FR-028**: Uma escolha feita pelo popup ou pelo Quick Choose MUST ter o mesmo efeito de uma escolha feita pelo método
  antigo: a mesma marca no nome do arco escolhido, o mesmo ícone no inventário (integração com o Dynamic Inventory Icon
  Injector), a mesma gravação no save, e a HUD (spec 005) mostra o item novo. Limpar o arco escolhido MUST tirar a marca
  e o ícone do arco que os tinha.
- **FR-029**: A marca de arco escolhido no inventário (e a retirada dela, ao limpar) SHOULD aparecer na hora; se o menu
  de itens não puder ser atualizado com ele aberto, MUST aparecer ao reabrir o menu.
- **FR-030**: A feature MUST não mudar o modo arco, o auto ataque nem o auto draw. Fora do inventário, a hotkey de
  ativação MUST se comportar como hoje; a única mudança é poder ser completada por qualquer um dos dois combos
  (FR-022).

### Key Entities

- **Arco escolhido**: o arco ou a besta (a cópia exata) que o modo arco equipa. Gravado no save.
- **Munição preferida**: a flecha ou o virote que o modo arco usa. Gravada no save. Sem ela, o modo arco usa a munição
  equipada.
- **Item considerado**: o item em hover no inventário ou, se o hover não pode ser lido, o último arco/besta ou
  flecha/virote equipado, conforme o elemento.
- **Combo**: até 3 teclas de um só dispositivo: teclado e mouse, ou controle.
- **Hotkey do popup**: um combo de teclado e um combo de controle; qualquer um abre e fecha o popup no inventário.
- **Hotkey de ativação**: a hotkey que já existe para o modo arco, agora com um combo de teclado e um de controle; no
  inventário ela faz o Quick Choose.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Um jogador escolhe um arco e uma flecha pelo popup em menos de 10 segundos, contando da abertura do
  inventário.
- **SC-002**: Com o Quick Choose, escolher um arco em hover leva uma única hotkey, sem abrir nenhum popup.
- **SC-003**: Em 100% dos testes de Quick Choose e de abrir o popup (teclado, mouse e controle; hotkeys de 1, 2 e 3
  teclas), o inventário não reage a nenhuma tecla de uma hotkey completada.
- **SC-004**: Em 100% dos testes, uma tecla que não completa hotkey chega ao menu em até 0,3 s.
- **SC-005**: Com uma interface de inventário que o mod não lê, o jogador ainda consegue escolher arco e flecha pelo
  fallback em 100% das tentativas.
- **SC-006**: Saves feitos na versão anterior carregam com o mesmo arco escolhido e a mesma munição preferida em 100%
  dos casos.
- **SC-007**: Segurar a hotkey de ativação e equipar um arco nunca muda o arco escolhido.

## Assumptions

- **O Wheeler é dependência**: os ícones de botão das dicas do popup vêm de `SKSE/Plugins/wheeler/resources/key` do
  Wheeler (Quick Action Wheel). Sem o Wheeler, as dicas aparecem só como texto (`LMB`, `RMB`, `Esc`, `A`, `B`, `Y`).
- **Inventário** é o inventário do jogador, chamado de "menu de itens" na descrição original (confirmado em
  Clarifications). Baús, comércio e favoritos ficam fora do escopo.
- **O Integrated Magics é a referência** de comportamento: leitura do hover com fallback para o último equipado, popup
  com clique para escolher e clique direito para limpar, fechamento por Escape, clique fora ou hotkey, dicas de ação,
  uso com controle, retenção de 0,3 s das teclas no menu e a regra de hotkeys que se contêm. O que funciona lá deve
  funcionar igual aqui, salvo o que esta spec mudar.
- **Estilo do popup**: reaproveita o estilo da HUD do arco (spec 005); escala, deslocamento, desenho dos botões e as
  cores de destaque, hover e fundo são próprios do popup (FR-016).
- **Hotkeys padrão**: o combo de teclado da ativação continua `V`. Os combos padrão do popup (teclado e controle) e o
  combo de controle padrão da ativação não podem colidir com as teclas padrão do inventário nem entre si; os valores
  exatos ficam para o plano.
- **"Último equipado"** conta qualquer equipar do jogador (pelo inventário, favoritos ou outro mod), desde o início da
  sessão de jogo.
- **Bestas e virotes** contam como arco e flecha, como já contam no modo arco e na HUD. Escolher uma besta com uma
  munição preferida (ou um arco com um virote) segue o comportamento atual do modo arco para munição incompatível.
- **Fora do escopo**: escolher pelo popup fora do inventário; mais de um arco ou mais de uma flecha por vez; vários
  conjuntos de arco e flecha; manter o método antigo como opção.
- **Dependência**: a HUD do arco (spec 005) e o estilo dela existem, já que o popup usa as mesmas formas, cores e
  ícones.
