# Feature Specification: HUD do arco com ícone e contador de flechas

**Feature Branch**: `005-bow-hud`

**Created**: 2026-12-11

**Status**: Draft

**Input**: User description: "HUD showing icon and arrows number. Vamos fazer a HUD customizavel. A HUD vai carregar
svgs. Ela vai ser baseada na HUD do meu mod D:\repositorios\Integrated-Magics. O HUD vai conter dois icones, sendo o
svg do arco que esta selecionado e um svg menor das flechas com o número de flechas acima. A forma padrão dele vai ser
de dois circulos que se sobrepõe. O maior em baixo para o arco e um menor acima para as flechas."

## Contexto

Hoje o Integrated Bow não mostra nada na tela durante o jogo. O jogador só sabe qual arco o mod vai usar e quantas
flechas tem abrindo o inventário. A aba **HUD** do menu do mod já existe, mas está vazia ("HUD tab is empty for now").

O mod **Integrated Magics** (`D:\repositorios\Integrated-Magics`), do mesmo autor, já tem uma HUD pronta e validada em
jogo. Esta feature traz para o Integrated Bow uma HUD no mesmo estilo:

- **Ícones em SVG lidos do disco**, numa pasta de recursos do mod, que o jogador pode trocar sem recompilar nada.
- **Ícone único por item**: um SVG próprio para um item específico tem prioridade sobre o ícone padrão do tipo. O
  Magics aceita ícones da própria pasta `unique/` e, em segundo lugar, ícones feitos para o mod Wheeler
  (`SKSE/Plugins/wheeler/resources/icons_custom/FID_<plugin>_0X<ID>.svg`).
- **Aparência configurável** num arquivo de estilo (`styles.ini`) e numa aba HUD do menu do mod: âncora na tela,
  deslocamento, raio dos círculos, cores do fundo e do anel, espessura do anel, cor e sombra do texto, fonte, e cor,
  saturação e brilho dos ícones.
- **Regras de quando aparecer**: sempre, ou só em certas situações (em combate, com arma sacada, com o modo arco ativo).

### Como a HUD fica por padrão

```text
        ╭───╮
        │ 37│  ← círculo menor: quantidade de flechas em cima,
        │ ➶ │    ícone das flechas embaixo, perto da borda
     ╭──┴───┴──╮
     │         │
     │   🏹    │  ← círculo maior: ícone do arco selecionado
     │         │
     ╰─────────╯
```

Dois círculos que se sobrepõem: o maior embaixo, com o ícone do arco selecionado, e um menor em cima, com o ícone das
flechas e a quantidade de flechas. Dentro do círculo menor, o número fica na parte de cima e o ícone fica mais baixo,
perto da borda de baixo, sem que um cubra o outro.

## Clarifications

### Session 2026-12-11

- Q: Que formas o jogador pode escolher além dos dois círculos sobrepostos? → A: A forma de cada elemento pode ser
  trocada como no Integrated Magics: círculo, cantos arredondados (quadrado com raio de canto ajustável) ou polígono
  personalizado. O arranjo continua o padrão (pequeno sobreposto ao grande); não há arranjos prontos alternativos.
- Q: Onde fica o número de flechas? → A: Dentro do círculo pequeno, acima do ícone, sem se sobrepor a ele. No círculo
  pequeno, o ícone fica mais baixo, ajustado perto da borda de baixo, para deixar espaço ao número.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Ver o arco selecionado e as flechas restantes (Priority: P1)

O jogador escolhe um arco e uma flecha para o modo arco. Durante o jogo, uma HUD na tela mostra o ícone do arco
escolhido num círculo grande e, num círculo menor sobreposto, o ícone das flechas que o modo arco vai usar e quantas
delas o jogador ainda tem. O número muda sozinho quando o jogador atira, pega ou perde flechas.

**Why this priority**: É o objetivo da feature: saber, sem abrir o inventário, com qual arco vai entrar no modo arco e
se ainda tem flechas.

**Independent Test**: Com só esta história pronta, ícones padrão e aparência padrão: escolher um arco e uma flecha,
olhar a HUD, atirar algumas flechas e ver o número cair; pegar flechas do chão e ver o número subir.

**Acceptance Scenarios**:

1. **Given** um arco escolhido e uma flecha preferida com 37 unidades no inventário, **When** a HUD está visível,
   **Then** o círculo grande mostra o ícone do arco, e o círculo pequeno mostra o número 37 em cima e o ícone da flecha
   embaixo, perto da borda, sem se cobrirem.
2. **Given** a HUD mostrando 37 flechas, **When** o jogador atira uma flecha, **Then** a HUD passa a mostrar 36 em menos
   de meio segundo.
3. **Given** a HUD mostrando 36 flechas, **When** o jogador pega 5 flechas do mesmo tipo, **Then** a HUD passa a mostrar
   41.
4. **Given** nenhuma flecha preferida definida, **When** a HUD está visível, **Then** o círculo pequeno mostra a flecha
   que está equipada no momento e a quantidade dela.
5. **Given** o jogador troca o arco escolhido ou a flecha preferida, **When** a troca é feita, **Then** a HUD mostra o
   novo arco ou a nova flecha sem precisar recarregar o jogo.
6. **Given** uma besta escolhida em vez de um arco, **When** a HUD está visível, **Then** o círculo grande mostra o ícone
   de besta e o círculo pequeno o ícone de virote, com a quantidade de virotes.

---

### User Story 2 - Personalizar a aparência da HUD (Priority: P2)

O jogador muda onde a HUD aparece, o tamanho de cada círculo, quanto o círculo pequeno se sobrepõe ao grande, as cores,
a fonte do número e as regras de quando a HUD aparece. Pode fazer isso no jogo, pela aba HUD do menu do mod, vendo o
resultado na hora, ou editando o arquivo de estilo. As escolhas ficam salvas entre sessões.

**Why this priority**: O jogador pediu uma HUD customizável. Cada jogador usa outras HUDs e outros mods de interface, e
uma posição fixa vai colidir com alguma delas.

**Independent Test**: Abrir a aba HUD, mudar a âncora para o canto superior esquerdo, aumentar o círculo grande, mudar a
cor do anel, fechar o menu e ver a HUD mudada; sair do jogo, voltar e ver que continua igual.

**Acceptance Scenarios**:

1. **Given** a HUD na posição padrão, **When** o jogador escolhe outra âncora e outro deslocamento na aba HUD, **Then** a
   HUD muda de lugar enquanto o menu ainda está aberto.
2. **Given** a HUD com a aparência padrão, **When** o jogador muda o raio de um dos círculos ou a posição do círculo
   pequeno em relação ao grande, **Then** a HUD é redesenhada com as novas medidas.
3. **Given** valores alterados e salvos, **When** o jogador fecha e abre o jogo, **Then** a HUD volta com os mesmos
   valores.
4. **Given** o arquivo de estilo editado à mão com um valor inválido (texto onde se espera número), **When** o jogo
   carrega, **Then** a HUD usa o valor padrão daquele item e as demais configurações continuam valendo.
5. **Given** a regra de visibilidade "só em combate", **When** o jogador sai do combate, **Then** a HUD some; **When**
   entra em combate, **Then** a HUD aparece.
6. **Given** a opção para desligar a HUD, **When** o jogador a desliga, **Then** nada da HUD é desenhado.
7. **Given** os dois elementos em forma de círculo, **When** o jogador muda a forma do elemento grande para cantos
   arredondados, **Then** o fundo e o anel do elemento grande passam a ter cantos arredondados e o pequeno continua
   círculo.
8. **Given** o elemento pequeno com número e ícone, **When** o jogador aumenta o tamanho do número, **Then** o número
   continua acima do ícone, dentro do elemento, sem cobri-lo.

---

### User Story 3 - Usar ícones próprios para cada arco e cada flecha (Priority: P3)

O jogador ou um autor de pacote de ícones coloca um SVG próprio para um arco ou uma flecha específica. A HUD usa esse
ícone em vez do ícone padrão do tipo. Ícones feitos para o mod Wheeler também são aceitos, como no Integrated Magics.

**Why this priority**: Os ícones padrão já resolvem a história 1. Ícones por item deixam a HUD mais bonita e
reaproveitam pacotes que já existem, mas não são necessários para a HUD funcionar.

**Independent Test**: Colocar um SVG com o nome de um arco específico na pasta de ícones únicos, escolher esse arco e
ver a HUD mostrar o ícone novo; escolher outro arco e ver o ícone padrão.

**Acceptance Scenarios**:

1. **Given** um SVG único para o Arco Daédrico na pasta de ícones únicos do mod, **When** o Arco Daédrico é o arco
   escolhido, **Then** a HUD mostra esse SVG no círculo grande.
2. **Given** só um ícone de Wheeler para uma flecha, **When** essa flecha é a usada, **Then** a HUD mostra o ícone do
   Wheeler.
3. **Given** um ícone único do mod e um do Wheeler para o mesmo item, **When** o item é mostrado, **Then** a HUD usa o
   ícone único do mod.
4. **Given** nenhum ícone próprio para o item, **When** o item é mostrado, **Then** a HUD usa o ícone padrão do tipo
   (arco, besta, flecha ou virote).

---

### Edge Cases

- **Nenhum arco escolhido**: a HUD não aparece, a menos que a opção "mostrar sem arco ou flechas" (`ShowWithoutItems`) esteja ligada; nesse caso os dois elementos aparecem vazios, com o número 0.
- **Arco escolhido, mas nenhuma flecha disponível** (sem flecha preferida e sem flecha equipada): o círculo pequeno
  aparece vazio, com o número 0.
- **Flecha preferida com 0 unidades no inventário**: o círculo pequeno continua com o ícone dessa flecha e mostra 0 em
  destaque (cor de alerta configurável), para avisar que o modo arco vai entrar sem flechas.
- **Quantidade grande** (999 ou mais): o número cabe no círculo pequeno sem sair dele; a partir de 1000 aparece
  abreviado (por exemplo, `1.2k`).
- **Arco escolhido sai do inventário** (vendido, largado, roubado): a HUD segue a mesma regra do modo arco para arco
  ausente; se o mod limpar a escolha, a HUD some.
- **SVG ausente, ilegível ou corrompido**: a HUD passa para a próxima origem da ordem de FR-008, como manda FR-009, e
  registra o problema no log uma vez; se o ícone padrão também faltar, o elemento aparece sem ícone, sem travar nem
  fechar o jogo.
- **Menus abertos, tela de carregamento, cutscene, câmera livre, HUD do jogo escondida**: a HUD some junto com a HUD do
  jogo.
- **Resolução ou proporção de tela diferente** (16:9, 21:9, 4:3) e janela redimensionada: a HUD continua presa à âncora
  escolhida e dentro da tela.
- **Integrated Magics instalado junto**: as duas HUDs funcionam ao mesmo tempo; a posição padrão do Integrated Bow não
  fica em cima da posição padrão do Integrated Magics.
- **SKSE Menu Framework ausente**: a HUD funciona com o que está no arquivo de estilo; só a aba HUD do menu não existe.

## Requirements *(mandatory)*

### Functional Requirements

#### Conteúdo da HUD

- **FR-001**: A HUD MUST mostrar dois elementos: um elemento grande com o ícone do arco escolhido para o modo arco e um
  elemento menor com o ícone das flechas e a quantidade delas. Na forma padrão os dois são círculos (FR-011).
- **FR-002**: As flechas mostradas MUST ser as que o modo arco vai usar: a flecha preferida, se houver; senão, a flecha
  equipada no momento.
- **FR-003**: A quantidade MUST ser o total dessas flechas no inventário do jogador e MUST se atualizar quando o total
  muda (atirar, pegar, comprar, vender, largar, trocar de flecha), em até meio segundo.
- **FR-004**: A HUD MUST mostrar o ícone, a quantidade e o arco certos também quando a arma escolhida é uma besta e as
  flechas são virotes.
- **FR-005**: A HUD MUST ficar escondida quando nenhum arco está escolhido.

#### Ícones

- **FR-006**: Todos os ícones MUST ser arquivos SVG lidos de uma pasta de recursos do mod, que o jogador pode trocar
  sem recompilar.
- **FR-007**: O mod MUST trazer ícones padrão para arco, besta, flecha e virote.
- **FR-008**: Para cada arco e cada flecha, o ícone MUST ser escolhido nesta ordem: (1) ícone único do item na pasta de
  ícones únicos do mod; (2) ícone do item feito para o Wheeler; (3) ícone padrão do tipo. Os nomes de arquivo aceitos
  MUST ser os mesmos do Integrated Magics, para que um mesmo pacote de ícones sirva aos dois mods.
- **FR-009**: Um SVG ausente ou inválido MUST cair para o próximo item da ordem de FR-008, sem travar nem fechar o jogo,
  com uma linha no log.
- **FR-010**: As configurações de cor dos ícones (tinta, saturação, brilho, transparência) MUST valer para todos os
  ícones, inclusive os únicos.

#### Forma e personalização

- **FR-011**: A forma padrão MUST ser dois círculos sobrepostos: o elemento grande embaixo, com o arco, e o pequeno em
  cima, com as flechas, sobrepondo a borda de cima do grande.
- **FR-012**: O jogador MUST poder configurar, no mínimo: âncora na tela (cantos, meios das bordas e centro),
  deslocamento horizontal e vertical, escala geral, raio de cada círculo, posição do círculo pequeno em relação ao
  grande, cor de fundo e cor e espessura do anel de cada círculo, tamanho e posição do ícone dentro do círculo, fonte,
  tamanho, cor e sombra do número, cor do número quando a quantidade é 0, e cor, saturação e brilho dos ícones.
- **FR-013**: O jogador MUST poder trocar a forma de cada elemento, como no Integrated Magics: círculo (padrão), cantos
  arredondados com tamanho de canto ajustável, ou polígono personalizado desenhado na aba HUD. A forma vale para o
  fundo e para o anel do elemento. O arranjo dos dois elementos continua o padrão (pequeno sobreposto ao grande),
  ajustável só pelas medidas de FR-012; arranjos prontos alternativos ficam fora do escopo.
- **FR-014**: O número de flechas MUST ficar dentro do elemento pequeno, acima do ícone das flechas, sem que número e
  ícone se cubram. Por padrão, o ícone das flechas fica deslocado para baixo, perto da borda de baixo do elemento
  pequeno, e o número ocupa a parte de cima. A posição vertical do ícone e a do número MUST ser ajustáveis.
- **FR-014a**: Ao aumentar o tamanho do número ou do ícone, o número MUST continuar dentro do elemento pequeno e sem
  cobrir o ícone; se não couber, o número diminui até caber.
- **FR-015**: As configurações MUST ficar num arquivo de estilo próprio do Integrated Bow, editável à mão, separado do
  arquivo de configuração geral do mod.
- **FR-016**: Quando o SKSE Menu Framework está instalado, a aba HUD do menu do mod MUST permitir mudar todas as
  configurações de FR-012 a FR-014 e FR-018, mostrar o resultado na HUD do jogo enquanto o menu está aberto, e salvar no
  arquivo de estilo.
- **FR-017**: A aba HUD MUST ter um botão para voltar todas as configurações da HUD ao padrão.
- **FR-018**: Um valor ausente ou inválido no arquivo de estilo MUST ser trocado pelo valor padrão daquele item, sem
  afetar os demais.

#### Visibilidade

- **FR-019**: O jogador MUST poder ligar e desligar a HUD.
- **FR-020**: O jogador MUST poder escolher quando a HUD aparece, combinando estas condições como no Integrated Magics:
  sempre; com o modo arco ativo; em combate; com arma sacada. Por padrão: com o modo arco ativo ou em combate ou com
  arma sacada.
- **FR-021**: A HUD MUST sumir sempre que a HUD do jogo some: menus abertos, telas de carregamento, cutscenes, câmera
  livre, HUD do jogo desligada.
- **FR-022**: A HUD MUST aparecer e sumir com um fade curto, com duração configurável (0 desliga o fade).

#### Convivência

- **FR-023**: A HUD MUST funcionar sem o SKSE Menu Framework instalado.
- **FR-024**: A HUD MUST funcionar junto com o Integrated Magics instalado, cada mod desenhando a sua HUD, sem que uma
  apague ou quebre a outra; as posições padrão das duas MUST não se sobrepor.
- **FR-025**: A HUD MUST não mudar o comportamento atual do modo arco, do auto ataque nem da escolha de arco e flecha.

### Key Entities

- **Estilo da HUD**: o conjunto de configurações de aparência e visibilidade (âncora, deslocamento, escala, raios,
  posição relativa dos círculos, cores, fonte, regras de visibilidade, fade). Fica no arquivo de estilo e é editado
  pela aba HUD.
- **Elemento da HUD**: um dos dois elementos (arco ou flechas), com sua forma (círculo, cantos arredondados ou
  polígono), seu tamanho, suas cores, seu ícone e a posição do ícone e, no caso das flechas, o número e a posição
  dele.
- **Ícone**: um SVG ligado a um item específico (único do mod ou do Wheeler) ou a um tipo (arco, besta, flecha, virote),
  com a ordem de prioridade de FR-008.
- **Estado mostrado**: o arco escolhido, a flecha que o modo arco vai usar e a quantidade dela no inventário.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Em 100% das vezes em que a HUD está visível, ela mostra o arco escolhido e a quantidade correta da flecha
  que o modo arco vai usar (conferido contra o inventário).
- **SC-002**: Depois de atirar, pegar ou largar flechas, o número da HUD fica certo em até 0,5 s.
- **SC-003**: Um jogador consegue mudar posição, tamanho e cores da HUD pela aba HUD em menos de 2 minutos, sem editar
  arquivos.
- **SC-004**: Com a HUD visível, o jogo não perde mais de 1 quadro por segundo em média, comparado com a HUD desligada.
- **SC-005**: Um pacote de ícones feito para o Integrated Magics ou para o Wheeler funciona na HUD do arco sem mudar
  nenhum nome de arquivo.
- **SC-006**: Com Integrated Magics e Integrated Bow instalados, nas configurações padrão, as duas HUDs aparecem
  inteiras e sem se cobrir, em 16:9 e em 21:9.
- **SC-007**: Arquivo de estilo apagado ou corrompido, ou ícone faltando, nunca trava nem fecha o jogo; a HUD sempre
  volta a aparecer com os padrões.

## Assumptions

- **"Arco selecionado"** é o arco escolhido para o modo arco (o mesmo que o mod equipa ao entrar no modo), não
  necessariamente a arma equipada no momento.
- **Bestas e virotes** contam como arco e flecha para a HUD, como já contam para o modo arco.
- **A HUD do Integrated Magics é a referência** de comportamento e de nomes de configuração: formato do arquivo de
  estilo, âncoras, cores no formato `0xAARRGGBB`, regras de visibilidade, ordem de prioridade dos ícones e nomes de
  arquivo dos ícones únicos. O que funciona lá deve funcionar igual aqui, salvo o que esta spec mudar.
- **Leitura dos ícones**: os ícones padrão são lidos quando os gráficos do jogo iniciam; o ícone próprio de um arco ou
  de uma flecha é lido na primeira vez que esse item aparece na HUD e fica guardado até o jogo fechar. Nos dois casos,
  trocar um SVG com o jogo aberto só vale depois de reiniciar o jogo.
- **Posição padrão**: canto inferior direito, deslocada para não cobrir a HUD do Integrated Magics, que também fica no
  canto inferior direito por padrão. O valor exato fica para o plano.
- **Fonte**: o mod traz a mesma fonte padrão do Integrated Magics; o jogador pode apontar outra fonte no arquivo de
  estilo.
- **Textos da aba HUD** seguem o arquivo de textos traduzíveis do mod, como as outras abas.
- **Fora do escopo**: mostrar a durabilidade ou o encantamento do arco; mostrar mais de um tipo de flecha ao mesmo tempo;
  trocar de arco ou de flecha pela HUD (ela só mostra); suporte a Skyrim VR (o mod já não carrega no VR).
- **Dependência**: o arquivo `integratedbow.swf` em `Interface/IntegratedBow` não faz parte desta HUD; ele é usado pela
  integração com o Dynamic Inventory Icon Injector e continua como está.
