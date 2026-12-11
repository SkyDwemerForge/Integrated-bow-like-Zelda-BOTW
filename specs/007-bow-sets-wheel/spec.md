# Feature Specification: Conjuntos de arco e flecha com roda de troca rápida

**Feature Branch**: `007-bow-sets-wheel`

**Created**: 2026-12-11

**Status**: Draft

**Input**: User description: "Can place up to N sets of chosen bow and arrow. Passa a ter um vetor para salvar os bows e
arrows escolhidos em pares. O número é configurável na aba geral. Por padrão 4. Quick Choose Bow and Arrow from a set of
chosen pair bow+arrow with a wheel (not the wheeler mod). Permite a tecla do popup durante in-game (fora de menus) abrir
um wheel para trocar qual o par de bow+arrow selecionado para ser usado. Se abrir o wheel enquanto o mod esta ativado
então ele desativa e executa o restore."

## Contexto

Depois da spec 006, o jogador tem **um** arco escolhido e **uma** munição preferida, escolhidos no inventário pelo popup
(dois círculos: arco e flecha) ou pelo Quick Choose (hotkey de ativação com um item em hover). Quem alterna entre, por
exemplo, um arco leve com flechas de fogo e uma besta com virotes de aço precisa abrir o inventário e refazer as duas
escolhas a cada troca.

Esta feature troca o par único por uma lista de **conjuntos** (arco + flecha), com até N conjuntos, N configurável na
aba General (padrão 4). Um dos conjuntos é o **conjunto ativo**: é ele que o modo arco usa e que a HUD mostra. Fora de
menus, a hotkey do popup (que hoje não faz nada fora do inventário) passa a abrir uma **roda** própria do mod, com uma
fatia por conjunto, para trocar o conjunto ativo sem abrir o inventário. A roda é do próprio mod: não usa nem depende do
Wheeler para funcionar.

### Como a roda fica por padrão (N = 4)

```text
                    ╭──────────╮
                    │  🏹  ➶37 │  ← conjunto 1 (ativo, destacado)
                    ╰──────────╯
     ╭──────────╮                  ╭──────────╮
     │  🏹  ➶12 │  ← conjunto 4    │  🏹  ➶ — │  ← conjunto 2 (sem flecha: usa a equipada)
     ╰──────────╯                  ╰──────────╯
                    ╭──────────╮
                    │  (vazio) │  ← conjunto 3 (vazio: não pode ser escolhido)
                    ╰──────────╯
     [Segure a hotkey e aponte] Escolher   [Solte] Usar este conjunto   [Esc] Cancelar
```

O popup do inventário (spec 006) passa a ter a mesma disposição em círculo: cada posição da roda é um conjunto com o
círculo grande do arco e o pequeno da flecha, onde o jogador escolhe e limpa como hoje.

## Clarifications

### Session 2026-12-11

- Q: Como o popup do inventário mostra os N conjuntos? → A: Todos de uma vez, em círculo, com a mesma disposição da
  roda. Cada posição é um conjunto com seu círculo de arco e seu círculo de flecha.
- Q: Como o jogador escolhe uma fatia na roda? → A: Segura a hotkey do popup, aponta com o mouse ou o analógico e
  solta a hotkey para escolher a fatia apontada.
- Q: O que acontece com o tempo do jogo enquanto a roda está aberta? → A: Segue normal (sem pausa nem câmera lenta).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Montar vários conjuntos no inventário (Priority: P1)

No inventário, o jogador abre o popup da spec 006 e vê os N conjuntos, cada um com um círculo de arco e um de flecha.
Ele escolhe um arco e uma flecha para cada conjunto que quiser, do mesmo jeito que hoje escolhe o par único: item em
hover, clique no círculo que aceita o item, clique direito para limpar.

**Why this priority**: Sem vários conjuntos montados, a roda não tem o que trocar. É a base das outras histórias.

**Independent Test**: Com só esta história pronta: no inventário, montar o conjunto 1 com um arco e flechas de aço e o
conjunto 2 com uma besta e virotes; fechar e reabrir o jogo e ver que os dois conjuntos continuam salvos no save.

**Acceptance Scenarios**:

1. **Given** o inventário aberto e N = 4, **When** o jogador abre o popup, **Then** o popup mostra os 4 conjuntos em
   círculo, nas mesmas posições da roda, cada um com o arco e a flecha que tem hoje (ou vazio), e marca qual é o
   conjunto ativo.
2. **Given** o popup aberto com um arco em hover, **When** o jogador clica no círculo de arco do conjunto 3, **Then**
   esse arco passa a ser o arco do conjunto 3, os outros conjuntos não mudam e o arco não é equipado.
3. **Given** o popup aberto com uma flecha em hover, **When** o jogador clica no círculo de flecha do conjunto 2,
   **Then** essa flecha passa a ser a flecha do conjunto 2.
4. **Given** o popup aberto, **When** o jogador clica com o botão direito no círculo de arco ou de flecha de um
   conjunto, **Then** só aquele círculo daquele conjunto é limpo.
5. **Given** o mesmo arco (a mesma cópia), **When** o jogador o coloca nos conjuntos 1 e 2, **Then** os dois conjuntos
   aceitam e guardam esse arco.
6. **Given** os conjuntos montados, **When** o jogador salva, sai e carrega o save, **Then** todos os conjuntos e o
   conjunto ativo continuam os mesmos.
7. **Given** o inventário aberto com um arco em hover e o popup fechado, **When** o jogador faz o Quick Choose da spec
   006 (hotkey de ativação), **Then** o arco vai para o **conjunto ativo**, com a mesma mensagem e o mesmo som de hoje.

---

### User Story 2 - Trocar o conjunto ativo pela roda, fora de menus (Priority: P1)

Durante o jogo, fora de qualquer menu, o jogador segura a hotkey do popup. Abre a roda com uma fatia por conjunto,
mostrando o arco e a flecha de cada um, e o jogo segue em velocidade normal. Ele aponta para uma fatia com o mouse ou o
analógico e solta a hotkey: esse conjunto passa a ser o ativo. Na próxima ativação o modo arco equipa o arco e a flecha
dele, e a HUD já mostra o conjunto novo.

**Why this priority**: É o objetivo da feature: trocar de arco e flecha em segundos, sem abrir o inventário.

**Independent Test**: Montar dois conjuntos (história 1), sair do inventário, segurar a hotkey do popup, apontar para
a fatia do conjunto 2 e soltar, ativar o modo arco e ver que o mod equipa o arco e a flecha do conjunto 2.

**Acceptance Scenarios**:

1. **Given** o jogador fora de menus e o modo arco inativo, **When** completa e segura a hotkey do popup, **Then** a
   roda abre com N fatias, uma por conjunto, cada uma com o ícone do arco e o da flecha (com a quantidade), e o
   conjunto ativo destacado.
2. **Given** a roda aberta, **When** o jogador aponta para a fatia de um conjunto que tem arco e solta a hotkey,
   **Then** esse conjunto passa a ser o ativo, a roda fecha, a HUD mostra o arco e a flecha dele e nada é equipado nem
   desequipado.
3. **Given** a roda aberta, **When** o jogador solta a hotkey apontando para a fatia de um conjunto sem arco (vazio, ou
   só com flecha) ou sem apontar para nenhuma fatia (cursor no centro), **Then** a roda fecha e o conjunto ativo não
   muda.
4. **Given** a roda aberta, **When** o jogador solta a hotkey sobre um conjunto com arco e sem flecha, **Then** o
   conjunto passa a ser o ativo e o modo arco usa a munição equipada, como hoje sem munição preferida.
5. **Given** a roda aberta, **When** o jogador aperta Escape (Triângulo/Y no controle) ou um menu abre, **Then** a roda
   fecha sem mudar o conjunto ativo, e soltar a hotkey depois não faz nada.
6. **Given** a roda aberta, **When** o tempo passa, **Then** o jogo segue em velocidade normal (sem pausa nem câmera
   lenta), e o jogador continua podendo andar.
7. **Given** o jogador usa controle, **When** segura a hotkey, aponta com o analógico direito e solta, **Then** a fatia
   apontada é escolhida, como com o mouse (FR-014).
8. **Given** o conjunto ativo trocado pela roda, **When** o jogador ativa o modo arco, **Then** o modo arco equipa o arco
   e a flecha do novo conjunto, como hoje equipa o arco escolhido e a munição preferida.

---

### User Story 3 - Abrir a roda com o modo arco ativo sai do modo (Priority: P2)

Com o modo arco ativo (arco equipado pelo mod), o jogador aperta a hotkey do popup. O mod sai do modo arco como numa
saída normal, devolvendo as armas e a munição que o jogador tinha antes, e a roda abre. A devolução pode terminar
depois de a roda abrir (por exemplo, durante a animação de guardar o arco), mas trocar de conjunto nesse meio-tempo
nunca deixa o arco errado equipado.

**Why this priority**: Sem isso, trocar o conjunto com o modo ativo deixaria o arco antigo equipado e a saída do modo
desequiparia o arco errado (o mesmo problema que a spec 006 evita em FR-004a). A história 2 já entrega valor com o
modo inativo.

**Independent Test**: Ativar o modo arco, apertar a hotkey do popup e ver que as armas de antes voltam às mãos e a roda
abre; escolher outro conjunto, ativar o modo arco e ver que o arco novo é equipado.

**Acceptance Scenarios**:

1. **Given** o modo arco ativo, **When** o jogador aperta a hotkey do popup, **Then** o mod sai do modo arco, devolve o
   equipamento de antes (o mesmo restore de uma saída normal) e abre a roda.
2. **Given** o modo arco entrando (o mod ainda equipando o arco), **When** o jogador aperta a hotkey do popup, **Then** a
   roda abre, o modo não chega a ficar ativo: o mod espera o arco chegar à mão (no máximo 3 s) e devolve o
   equipamento de antes.
3. **Given** o modo arco saindo, **When** o jogador aperta a hotkey do popup, **Then** a saída termina normalmente e a
   roda abre.
4. **Given** o modo arco ativo e o jogador puxando o arco ou com uma flecha no arco, **When** aperta a hotkey do popup,
   **Then** o disparo em curso é cancelado sem soltar a flecha, e o restore acontece como no cenário 1. Vale em qualquer
   modo (segurar, apertar, smart) e com o auto draw ligado ou desligado, inclusive com o jogador segurando o botão de
   ataque para puxar o arco.
5. **Given** a roda aberta depois de sair do modo arco, **When** o jogador fecha a roda sem escolher, **Then** o modo
   arco continua inativo (a roda não reativa o modo).

---

### User Story 4 - Configurar o número de conjuntos (Priority: P2)

Na aba General do menu do mod, o jogador escolhe quantos conjuntos quer, de 1 a 8 (padrão 4). O popup do inventário e a
roda passam a mostrar esse número de conjuntos.

**Why this priority**: Cada jogador usa um número diferente de combinações; poucos conjuntos deixam a roda mais
rápida. O padrão 4 já permite testar as outras histórias.

**Independent Test**: Mudar o número para 6 na aba General, abrir o popup e a roda e contar 6 conjuntos; reiniciar o
jogo e ver que o número continua 6.

**Acceptance Scenarios**:

1. **Given** a aba General aberta, **When** o jogador muda o número de conjuntos para 6 e aplica, **Then** o popup do
   inventário e a roda mostram 6 conjuntos.
2. **Given** os conjuntos 5 e 6 montados, **When** o jogador reduz o número para 4, **Then** os conjuntos 5 e 6 deixam
   de aparecer no popup e na roda, mas continuam guardados no save; **When** volta para 6, **Then** eles reaparecem como
   estavam.
3. **Given** o conjunto ativo é o 6, **When** o jogador reduz o número para 4, **Then** o conjunto ativo passa a ser o
   primeiro conjunto visível com arco (ou o conjunto 1, se nenhum tiver arco).
4. **Given** o número salvo, **When** o jogador fecha e abre o jogo, **Then** o número continua o mesmo.
5. **Given** N = 1, **When** o jogador aperta a hotkey do popup fora de menus, **Then** a roda abre com uma fatia só.

---

### User Story 5 - Saves antigos viram o conjunto 1 (Priority: P3)

Um save feito com a versão anterior, com um arco escolhido e uma munição preferida, carrega com esse par no conjunto 1,
ativo, e os outros conjuntos vazios.

**Why this priority**: Evita que o jogador perca a escolha que já tinha ao atualizar o mod. Só importa para quem
atualiza com um save em andamento.

**Independent Test**: Carregar um save da versão anterior com arco escolhido e munição preferida e ver que o conjunto 1
tem os dois, está ativo e o modo arco usa os dois.

**Acceptance Scenarios**:

1. **Given** um save da versão anterior com arco escolhido e munição preferida, **When** o jogador carrega, **Then** o
   conjunto 1 tem esse arco e essa flecha, é o ativo, e os outros conjuntos estão vazios.
2. **Given** um save da versão anterior sem arco escolhido, **When** o jogador carrega, **Then** todos os conjuntos estão
   vazios e o conjunto 1 é o ativo.
3. **Given** um save da versão nova, **When** o jogador carrega com a versão anterior do mod, **Then** o comportamento
   não é garantido (não há compatibilidade para trás).

---

### Edge Cases

- **Arco de um conjunto saiu do inventário** (vendido, largado, roubado): o conjunto mantém a referência; na roda a
  fatia aparece indisponível e não pode ser escolhida enquanto o arco não voltar. Se o conjunto ativo perde o arco, a
  hotkey de ativação não faz nada e a HUD some, como hoje sem arco escolhido.
- **Flecha de um conjunto acabou**: o conjunto continua escolhível; a fatia mostra quantidade 0, e o modo arco se
  comporta como hoje com a munição preferida esgotada.
- **Mesmo arco em vários conjuntos**: permitido. Limpar o arco de um conjunto não mexe nos outros.
- **Hotkey do popup apertada com o inventário aberto**: abre o popup da spec 006, nunca a roda.
- **Hotkey do popup apertada em outros menus** (diário, mapa, baú, diálogo, console): não faz nada.
- **Roda aberta quando um menu abre por cima** (tela de carregamento, morte, script que abre um menu): a roda fecha sem
  mudar nada.
- **Hotkey do popup e hotkey de ativação parecidas** (uma contém a outra): fora de menus vale a mesma regra da spec 006
  (FR-020): vale a mais longa que completar. Com os dois combos iguais, vale o popup (abre a roda).
- **Hotkey de ativação apertada com a roda aberta**: não ativa o modo arco.
- **Combo de várias teclas fora de menus**: as teclas apertadas antes de o combo completar chegam ao jogo (por exemplo,
  `LB` do combo padrão `RB + LB` pode começar uma ação do jogo). A soltura delas também chega, para nada ficar preso. O
  README recomenda combos com uma tecla modificadora.
- **Jogador montado, nadando, em diálogo, em kill move ou morto**: a roda não abre nos estados em que a hotkey de
  ativação também não ativa o modo arco.
- **Integrated Magics ou Wheeler instalados juntos**: a roda do mod não abre nem fecha as rodas ou popups deles, e as
  teclas da roda só chegam a ela enquanto está aberta.

## Requirements *(mandatory)*

### Functional Requirements

#### Conjuntos

- **FR-001**: O mod MUST guardar uma lista de conjuntos; cada conjunto tem um arco (ou besta) e uma flecha (ou virote),
  e cada um dos dois pode estar vazio.
- **FR-002**: O número de conjuntos visíveis (N) MUST ser configurável na aba General, de 1 a 8, padrão 4.
- **FR-003**: Exatamente um conjunto MUST ser o ativo. O modo arco, a HUD (spec 005) e o Quick Choose MUST usar o
  conjunto ativo onde hoje usam o arco escolhido e a munição preferida.
- **FR-004**: Os conjuntos e qual é o ativo MUST ser gravados no save e carregados junto com ele.
- **FR-005**: Reduzir N MUST não apagar os conjuntos além de N: eles ficam guardados e reaparecem se N voltar a
  crescer. Se o conjunto ativo ficar além de N, o ativo MUST passar a ser o primeiro conjunto visível com arco, ou o
  conjunto 1 se nenhum tiver arco.
- **FR-006**: O mesmo arco (a mesma cópia) e a mesma flecha MUST poder estar em mais de um conjunto.
- **FR-007**: A marca no nome do arco e o ícone do Dynamic Inventory Icon Injector (spec 006, FR-028) MUST ficar só no
  arco do conjunto ativo e MUST passar para o novo arco quando o conjunto ativo muda.
- **FR-008**: Um save da versão anterior MUST carregar com o arco escolhido e a munição preferida no conjunto 1, ativo,
  e os outros conjuntos vazios.

#### Popup no inventário

- **FR-009**: O popup da spec 006 MUST mostrar os N conjuntos ao mesmo tempo, cada um com seu círculo de arco e seu
  círculo de flecha, e MUST marcar o conjunto ativo.
- **FR-010**: Os conjuntos no popup MUST ficar dispostos em círculo, nas mesmas posições das fatias da roda (o conjunto
  1 no alto e os seguintes em sentido horário), para que cada conjunto fique no mesmo lugar no popup e na roda.
- **FR-011**: Escolher e limpar pelo popup MUST funcionar como na spec 006 (FR-005 a FR-016), por círculo de cada
  conjunto, e MUST mudar só o círculo clicado.
- **FR-012**: O Quick Choose da spec 006 (FR-017 a FR-021) MUST colocar o item no conjunto ativo.
- **FR-012a**: A regra da spec 006 FR-004a (nenhuma escolha nem limpeza com o modo arco ativo, entrando ou saindo)
  MUST valer para todos os conjuntos, no popup e no Quick Choose.

#### Roda fora de menus

- **FR-013**: Fora de menus, completar a hotkey do popup (qualquer um dos dois combos da spec 006, FR-022) MUST abrir a
  roda, nos mesmos estados em que a hotkey de ativação pode ativar o modo arco. A roda MUST ficar aberta enquanto o
  jogador segura a hotkey.
- **FR-014**: A roda MUST ter uma fatia por conjunto visível (N fatias), cada uma com o ícone do arco e o da flecha (com
  a quantidade), e MUST destacar o conjunto ativo e a fatia apontada. O jogador MUST poder apontar com o mouse ou com o
  analógico direito do controle. A roda MUST mostrar dicas de ação com os ícones de botão da opção da aba HUD (spec
  006, FR-013).
- **FR-015**: Soltar a hotkey (qualquer tecla do combo que a abriu) MUST escolher a fatia apontada e fechar a roda.
  Soltar sem apontar para nenhuma fatia (cursor no centro) MUST fechar a roda sem mudar nada.
- **FR-016**: Com a roda aberta, o tempo do jogo MUST seguir em velocidade normal: sem pausa e sem câmera lenta.
- **FR-017**: Soltar sobre uma fatia de um conjunto com arco no inventário MUST torná-lo o ativo. Se a saída do modo
  arco ainda estiver em curso (FR-023, FR-024), a troca MUST ser aplicada assim que a saída terminar. Soltar sobre uma
  fatia sem arco, ou com o arco fora do inventário, MUST não mudar nada. Nos dois casos a roda fecha.
- **FR-018**: Trocar o conjunto ativo pela roda MUST não equipar nem desequipar nada e MUST não ativar o modo arco.
- **FR-019**: Escape (Triângulo no PlayStation, Y no Xbox) ou a abertura de qualquer menu MUST fechar a roda sem mudar o
  conjunto ativo; soltar a hotkey depois disso MUST não fazer nada.
- **FR-020**: Com a roda aberta, o jogo MUST não reagir às entradas usadas pela roda: o movimento do mouse e do
  analógico direito não gira a câmera, os cliques não atacam e as teclas da hotkey não chegam ao jogo. As teclas de
  movimento (WASD, analógico esquerdo) MUST continuar chegando ao jogo.
- **FR-021**: A roda MUST abrir no centro da tela por padrão. A aba HUD MUST ter uma seção da roda para ajustar a
  escala, o deslocamento e as cores do destaque, do hover e do fundo; formas, cores e ícones dos círculos MUST seguir o
  estilo da HUD.
- **FR-022**: A roda MUST ser do próprio mod e MUST funcionar sem o Wheeler instalado (com as dicas só em texto, como o
  popup da spec 006).

#### Abrir a roda com o modo arco ativo

- **FR-023**: Completar a hotkey do popup com o modo arco ativo MUST sair do modo arco com o mesmo restore de uma saída
  normal (armas, munição e itens devolvidos como antes da entrada) e abrir a roda. A roda pode abrir antes de a
  devolução terminar (por exemplo, durante a animação de guardar a arma), mas trocar de conjunto nesse meio-tempo MUST
  nunca desequipar ou deixar equipado o arco errado. (Precisão do plano, research R5 e R6.)
- **FR-024**: Com o modo arco entrando, a hotkey do popup MUST impedir que o modo fique ativo: o mod espera o arco
  chegar à mão (no máximo 3 s) e faz o restore. Com o modo saindo, MUST deixar a saída terminar. Nos dois casos a roda
  MUST abrir no mesmo frame.
- **FR-025**: Um disparo em curso (arco puxado ou flecha no arco) MUST ser cancelado sem soltar a flecha quando a roda
  abre com o modo ativo, em qualquer modo de ativação e com o auto draw ligado ou desligado. Soltar depois o botão de
  ataque que puxava o arco MUST não disparar.
- **FR-026**: Fechar a roda MUST nunca reativar o modo arco.

#### Configuração e textos

- **FR-027**: O número de conjuntos MUST ser salvo no arquivo de configuração do mod, carregado ao iniciar o jogo e
  poder ser editado à mão. Um valor fora de 1 a 8 no arquivo MUST ser trazido para o limite mais próximo.
- **FR-028**: Os textos novos (opção da aba General, seção da roda na aba HUD, dicas e títulos da roda) MUST
  estar no arquivo de textos traduzíveis do mod.

#### O que não muda

- **FR-029**: O modo arco, o auto ataque e o auto draw MUST funcionar como hoje, usando o arco e a flecha do conjunto
  ativo. Fora a roda, a hotkey do popup e a de ativação MUST se comportar como na spec 006.

### Key Entities

- **Conjunto**: um par arco (ou besta) + flecha (ou virote); cada um pode estar vazio. Identificado pela posição na
  lista (1 a 8). O arco é guardado como a cópia exata, como o arco escolhido de hoje.
- **Lista de conjuntos**: até 8 conjuntos, gravada no save; só os N primeiros aparecem.
- **Conjunto ativo**: o conjunto que o modo arco e a HUD usam. Gravado no save.
- **Número de conjuntos (N)**: opção da aba General, de 1 a 8, padrão 4, no arquivo de configuração.
- **Roda**: a interface fora de menus, aberta pela hotkey do popup, com uma fatia por conjunto visível.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Com dois conjuntos montados, o jogador troca de um para o outro fora de menus em menos de 3 segundos,
  sem abrir o inventário.
- **SC-002**: Em 100% dos testes, depois de escolher um conjunto na roda, a próxima ativação do modo arco equipa o
  arco e a flecha desse conjunto.
- **SC-003**: Em 100% dos testes de abrir a roda com o modo arco ativo, o equipamento de antes do modo volta igual ao
  de uma saída normal.
- **SC-004**: Saves da versão anterior carregam com o par antigo no conjunto 1 em 100% dos casos.
- **SC-005**: Os conjuntos e o conjunto ativo sobrevivem a salvar e carregar em 100% dos testes, para N de 1 a 8.
- **SC-006**: Em 100% dos testes com a roda aberta, a câmera e o personagem não reagem às entradas usadas na roda.

## Assumptions

- **Base**: esta feature parte da spec 006 pronta (popup, Quick Choose, hotkeys com combos de teclado e de controle,
  regra FR-004a). A hotkey da roda é a hotkey do popup, sem uma hotkey nova.
- **Limite de 8 conjuntos**: o pedido fala em "N configurável"; o máximo de 8 mantém as fatias da roda legíveis e é o
  padrão de rodas de seleção em jogos. O mínimo é 1.
- **Marca só no arco ativo**: a marca no nome e o ícone de arco escolhido indicam o arco que o modo arco vai equipar,
  então ficam só no arco do conjunto ativo (FR-007).
- **Conjunto sem arco não é escolhível na roda**: sem arco, a hotkey de ativação não faz nada; tornar ativo um conjunto
  assim só deixaria o jogador sem modo arco.
- **Segurar e soltar**: a roda segue o estilo das rodas de jogos de ação (segurar, apontar, soltar). Como o tempo
  não para (Clarifications), o movimento continua com o jogador e só o apontar (mouse, analógico direito) e os cliques
  ficam com a roda (FR-020). No inventário, a hotkey do popup continua abrindo e fechando o popup como na spec 006.
- **Restore**: "executa o restore" é a mesma devolução de equipamento que o mod já faz numa saída normal do modo arco;
  nenhuma regra nova de restore.
- **Fora do escopo**: nomear ou reordenar conjuntos; trocar de conjunto com o modo arco ativo sem sair dele; atalhos
  para pular direto para um conjunto sem a roda; usar a roda do Wheeler; compatibilidade de saves novos com a versão
  anterior do mod.
