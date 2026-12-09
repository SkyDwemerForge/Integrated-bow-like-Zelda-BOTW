# Feature Specification: Migração da CommonLibSSE (po3) para a CommonLibSSE NG

**Feature Branch**: `001-commonlib-ng-migration`

**Created**: 2026-12-07

**Status**: Draft

**Input**: User description: "trocar o uso da commonlib sse pela commonlib ng"

## Contexto

Hoje o plugin INTEGRATEDBOW é compilado sobre a variante "po3" da biblioteca base de plugins SKSE, e o build gerado
atende a **uma única edição do jogo** (Anniversary Edition, versão mais recente), escolhida em tempo de compilação. Quem
joga na Special Edition (1.5.97) ou em versões anteriores do AE não consegue usar o mod sem uma build separada.

A variante "NG" da biblioteca permite que **um único arquivo do plugin** funcione em todas as edições suportadas,
detectando a edição em tempo de execução. O projeto já usou a NG antes e migrou para a po3 junto com a integração de
ícones (Dynamic Inventory Icon Injector); esta feature traz o projeto de volta à NG sem perder nada do que foi
construído desde então.

**Organização do repositório (reestruturada pelo autor em 2026-12-07, antes da migração)**:

- `include/`: headers de autoria do projeto (`.h`), organizados por módulo (`State/`, `input/`, `config/`, `UI/`,
  `patchs/`, `persistence/`, `DIII/`), além de `PCH.h` e `Hooks.h`.
- `src/`: implementação (`.cpp`), espelhando os módulos de `include/`.
- `extern/`: tudo o que não é de autoria do projeto: a biblioteca base (submódulo), Microsoft Detours, a API do
  Dynamic Inventory Icon Injector e o header do SKSE Menu Framework.

O `CMakeLists.txt` coleta automaticamente os arquivos de `include/` e `src/` e já foi preparado para a NG. A migração
parte desta organização e MUST preservá-la (FR-012).

## Clarifications

### Session 2026-12-07

- Q: O Skyrim VR entra no escopo desta migração? → A: Não. O VR fica fora do escopo e o plugin recusa o carregamento no
  VR com mensagem no log (mesma configuração de quando o projeto usava a NG, com VR desabilitado).
- Q: A reestruturação do repositório (`include/` / `src/` / `extern/`) e o novo `CMakeLists.txt` entram na spec? → A:
  Sim. Ela passa a ser a base da migração e é exigida por FR-012/SC-007. O submódulo da NG usa o caminho
  `extern/CommonLibVR-ng`, como o `CMakeLists.txt` já espera.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Jogador AE continua com o mod funcionando igual (Priority: P1)

Um jogador que já usa o mod na Anniversary Edition atualiza para a nova versão. Tudo continua funcionando exatamente
como antes: a escolha do arco, as combinações de teclas/botões do controle, a troca rápida de arco, a restauração do
equipamento anterior, o menu de configuração, os ícones do arco/flecha escolhidos e as preferências salvas por save.

**Why this priority**: É a base de usuários atual. Uma migração que quebre qualquer funcionalidade existente é uma
regressão inaceitável; sem isso, nenhuma outra história tem valor.

**Independent Test**: Instalar a nova build num AE atualizado, carregar um save que já tinha arco escolhido com a versão
anterior e percorrer todas as funcionalidades, comparando com a versão anterior do mod.

**Acceptance Scenarios**:

1. **Given** um save de AE criado com a versão anterior do mod e um arco escolhido, **When** o jogador carrega o save
   com a nova versão, **Then** o mesmo arco (inclusive a mesma instância, quando há arcos iguais no inventário) e a
   mesma flecha preferida continuam escolhidos.
2. **Given** o jogo carregado no AE, **When** o jogador usa a combinação de teclas ou de botões do controle configurada,
   **Then** o arco escolhido é equipado e, ao sair do modo arco, o equipamento anterior é restaurado como antes.
3. **Given** o Dynamic Inventory Icon Injector instalado, **When** o jogador abre o inventário, **Then** o arco e a
   flecha escolhidos aparecem com o ícone personalizado.
4. **Given** o menu de configuração do mod aberto, **When** o jogador altera uma opção, **Then** a alteração é aplicada
   e mantida da mesma forma que na versão anterior.

---

### User Story 2 - Jogador SE usa o mesmo arquivo do mod (Priority: P2)

Um jogador da Special Edition (1.5.97) baixa **o mesmo arquivo** publicado para os jogadores AE, instala e o mod
funciona por completo, sem precisar procurar ou compilar uma versão específica.

**Why this priority**: É o principal ganho da migração: amplia o público do mod e elimina a manutenção de builds
separadas.

**Independent Test**: Instalar o mesmo arquivo do plugin, sem alterações, numa instalação SE 1.5.97 com os
pré-requisitos do mod e executar o mesmo roteiro de verificação da User Story 1.

**Acceptance Scenarios**:

1. **Given** uma instalação SE 1.5.97 com os pré-requisitos do mod, **When** o jogo inicia, **Then** o plugin carrega
   sem erros e registra no log a edição do jogo detectada.
2. **Given** o jogo SE em andamento, **When** o jogador usa todas as funcionalidades do mod, **Then** todas se comportam
   como no AE.

---

### User Story 3 - Desenvolvedor compila uma única vez (Priority: P3)

O autor do mod configura e compila o projeto do zero com o fluxo de sempre (presets Debug/Release) e obtém um único
plugin que atende a todas as edições suportadas, sem precisar escolher a edição com flags de compilação.

**Why this priority**: Simplifica a manutenção e o lançamento de versões, mas não muda nada para o jogador.

**Independent Test**: Clonar o repositório limpo, inicializar as dependências, compilar nos presets Debug e Release e
verificar que cada um gera exatamente um arquivo do plugin, sem erros.

**Acceptance Scenarios**:

1. **Given** um clone limpo do repositório, **When** o desenvolvedor inicializa as dependências e compila com qualquer
   preset existente, **Then** a compilação termina sem erros e produz um único arquivo do plugin.
2. **Given** a pasta de mods configurada no ambiente, **When** a compilação termina, **Then** o plugin é copiado para a
   pasta de mods como hoje.
3. **Given** o código após a migração, **When** se procura por blocos de código específicos de uma edição escolhidos em
   tempo de compilação, **Then** nenhum é encontrado; as diferenças entre edições são resolvidas em tempo de execução.

---

### Edge Cases

- **Edição/versão não suportada** (por exemplo VR, ou uma versão sem o Address Library correspondente): o plugin deve
  recusar o carregamento de forma limpa, registrando no log o motivo, sem travar o jogo.
- **Address Library ausente** para a versão do jogo: o plugin não deve carregar e o log deve indicar a dependência
  faltante.
- **Save antigo** com preferências gravadas pela versão po3 do mod: deve ser lido normalmente (formato compatível).
- **Dynamic Inventory Icon Injector ausente**: o mod funciona normalmente, apenas sem os ícones personalizados, como hoje.
- **Menu de configuração (SKSE Menu Framework) ausente**: o comportamento atual é mantido (o mod funciona com a
  configuração do arquivo INI).
- **Diferenças de layout entre edições** em pontos onde o mod intercepta o jogo (por exemplo, o deslocamento usado na
  leitura dos dispositivos de entrada): o comportamento deve ser correto em cada edição suportada.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: O projeto MUST usar a CommonLibSSE NG como biblioteca base no lugar da CommonLibSSE (po3), removendo a
  dependência da po3.
- **FR-002**: O build MUST produzir um único arquivo do plugin que carregue e funcione na Special Edition 1.5.97 e nas
  versões da Anniversary Edition suportadas pelo Address Library.
- **FR-003**: O Skyrim VR está fora do escopo: ao ser carregado no VR, o plugin MUST recusar o carregamento de forma
  limpa, sem travar o jogo, registrando no log que a edição VR não é suportada.
- **FR-004**: Todas as funcionalidades existentes MUST continuar com o mesmo comportamento observado pelo jogador:
  seleção do arco e da flecha preferida, combinações de teclas e de botões do controle, modos de ativação, troca e
  restauração de equipamento, patches de itens ocultos e de equipamento, menu de configuração e textos da interface.
- **FR-005**: As preferências salvas por save (arco escolhido, identificação da instância do arco e flecha preferida)
  MUST continuar sendo lidas e gravadas no mesmo formato, de modo que saves existentes mantenham as escolhas.
- **FR-006**: A integração com o Dynamic Inventory Icon Injector MUST continuar registrando as condições de arco e de
  flecha escolhidos e exibindo os ícones.
- **FR-007**: O plugin MUST se declarar ao SKSE como compatível com todas as edições suportadas (independente de
  versão, via Address Library) e registrar no log a edição e a versão do jogo detectadas ao carregar.
- **FR-008**: Pontos de interceptação do jogo cujos endereços ou deslocamentos diferem entre edições MUST resolver o
  valor correto para a edição detectada em tempo de execução.
- **FR-009**: O código MUST deixar de depender de flags de compilação para escolher a edição do jogo (por exemplo, o
  bloco condicional atual de declaração da versão do plugin).
- **FR-010**: O fluxo de build existente (presets Debug/Release, dependências gerenciadas pelo projeto, cópia automática
  para a pasta de mods) MUST continuar funcionando sem passos manuais adicionais.
- **FR-011**: A documentação de setup do projeto (README) MUST refletir a biblioteca base usada, as edições suportadas
  e a organização de diretórios (`include/`, `src/`, `extern/`).
- **FR-012**: A organização do repositório MUST seguir a separação vigente: headers próprios em `include/`,
  implementação em `src/` e código de terceiros (biblioteca base, Detours, APIs de outros mods) em `extern/`. Nenhum
  arquivo de terceiros pode ficar em `include/` ou `src/`, e nenhum arquivo próprio pode ficar em `extern/`. Os
  `#include` de headers próprios MUST usar caminhos relativos à raiz `include/` (ex.: `"State/ChosenBow.h"`), e não
  caminhos relativos ao `.cpp`. O build MUST compilar nas configurações Release e Debug com essa organização.

### Key Entities

- **Plugin INTEGRATEDBOW**: o arquivo distribuído aos jogadores; tem nome, versão e lista de edições compatíveis
  declaradas ao SKSE.
- **Edição do jogo em execução**: SE ou AE (VR é recusado, conforme FR-003); determina quais endereços e deslocamentos
  são usados.
- **Preferências por save**: arco escolhido, identificador da instância do arco e flecha preferida, associados a cada
  save; o formato deve permanecer estável entre as versões.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 100% das funcionalidades listadas em FR-004 passam no roteiro manual de verificação tanto no AE quanto no
  SE, usando o mesmo arquivo do plugin.
- **SC-002**: O número de arquivos de plugin distintos necessários para atender SE e AE cai de 2 (uma build por edição)
  para 1.
- **SC-003**: 100% dos saves de teste criados com a versão anterior do mod mantêm o arco e a flecha escolhidos após
  carregar com a nova versão.
- **SC-004**: Um clone limpo do repositório compila nos presets Debug e Release sem erros e sem passos manuais além dos
  documentados no README.
- **SC-005**: Zero travamentos (CTD) atribuíveis ao mod em sessões de teste de pelo menos 30 minutos em cada edição
  suportada.
- **SC-006**: Nenhum bloco de código condicional que escolha a edição do jogo em tempo de compilação permanece no código
  do plugin.
- **SC-007**: 100% dos headers próprios estão em `include/`, 100% dos `.cpp` próprios em `src/` e 100% do código de
  terceiros em `extern/`. O projeto compila em Release e em Debug, nessa ordem, sem erros.

## Assumptions

- A "CommonLibSSE NG" adotada será o fork mantido pela comunidade que o projeto já usou antes (alandtse/CommonLibSSE-NG,
  antigo alandtse/CommonLibVR, branch `ng`), por ser o mais ativamente mantido. O submódulo fica em
  `extern/CommonLibVR-ng`, caminho que o `CMakeLists.txt` reestruturado já espera.
- O ambiente de build de referência é o Visual Studio 18 (MSVC da geração 2026) com CMake e Ninja do próprio VS e vcpkg
  em `VCPKG_ROOT`. As dependências precisam ter versões que compilem nesse compilador.
- As versões suportadas são as cobertas pelo Address Library: SE 1.5.97 e AE 1.6.x. O Skyrim VR está fora do escopo
  (ver Clarifications).
- Os IDs do Address Library já presentes no código para SE e AE continuam válidos; apenas a forma de resolvê-los muda.
- O Dynamic Inventory Icon Injector e o SKSE Menu Framework continuam sendo dependências opcionais, e suas interfaces não
  dependem da variante da biblioteca base.
- O formato de serialização das preferências por save não depende da biblioteca base e não precisa ser alterado.
- A validação é feita por roteiro manual dentro do jogo; não existe hoje suíte de testes automatizados para o plugin.
- A versão do plugin (1.5) poderá ser incrementada no lançamento, mas isso não faz parte desta especificação.
