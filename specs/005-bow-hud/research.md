# Research: HUD do arco com ícone e contador de flechas

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-11

Fonte principal: leitura do Integrated Magics (`D:\repositorios\Integrated-Magics`, `main` em `49bea6e`), cuja HUD foi
validada em jogo, e do Integrated Bow em `main` (`e66c6d1`).

## R1. Como desenhar na tela do jogo

**Decision**: Mesmo caminho do Magics. O Integrated Bow cria **o seu próprio contexto ImGui** (ImGui real, pelo vcpkg,
com os bindings `dx11` e `win32`) e desenha nele a cada quadro, por dois hooks `write_call`:

| Hook | Alvo (SE, AE) | Offset | O que faz |
| --- | --- | --- | --- |
| Init do D3D | `RelocationID(75595, 77226)` | `VariantOffset(0x9, 0x275, 0x9)` | Depois da chamada original: pega o `ID3D11Device` do `BSGraphics::Renderer`, acha a janela do jogo, cria o contexto ImGui, `ImGui_ImplWin32_Init`, `ImGui_ImplDX11_Init`, lê ícones e fonte |
| Present | `RelocationID(75461, 77246)` | `VariantOffset(0x9, 0x9, 0x15)` | Depois da chamada original: `SetCurrentContext`, troca de fonte se pendente, `NewFrame` dos dois backends, sobe texturas prontas, desenha a HUD, `Render`, `ImGui_ImplDX11_RenderDrawData` |

**Rationale**: É o código que já funciona no Magics, no mesmo jogo e nas mesmas edições. Os IDs e offsets vêm de lá.

**Convivência com o Magics (FR-024)**: os dois mods fazem `write_call` nos mesmos dois pontos. O `write_call` do SKSE
grava a chamada para o thunk e guarda o destino anterior; quem instala por último chama o thunk de quem instalou antes,
que chama o original. As chamadas se encadeiam e cada mod desenha no seu contexto ImGui, com seu `NewFrame` e `Render`.
O ImGui 1.89 guarda os dados dos backends em `io.BackendRendererUserData`/`BackendPlatformUserData`, por contexto, então
os dois `ImGui_ImplDX11_Init` não se atrapalham. O SKSE Menu Framework já convive assim com o Magics hoje.

**Diferenças em relação ao Magics**:
- **Sem hook de `WndProc`**: a HUD do arco não recebe mouse nem teclado. `io.ConfigFlags` recebe `NoMouse` e
  `NoMouseCursorChange`, e nenhuma janela ImGui do arco captura input.
- **Sem leitura de controle no Present**: o Magics lê XInput e teclas ali por causa das capturas de atalho; o arco não
  precisa.

**Alternatives considered**:
- *Desenhar pelo SKSE Menu Framework* (`ImGuiMCP`, que o mod já usa no menu): o Menu Framework só desenha enquanto o
  menu dele está aberto e é dependência opcional. Rejeitado por FR-023.
- *HUD em Scaleform (SWF)*: exigiria um `.swf` novo, edição em Flash e não leria SVG em tempo de execução. Rejeitado.
- *Hook de `IDXGISwapChain::Present` pela vtable*: mais frágil com outros overlays (ReShade, ENB) e diferente do Magics.
  Rejeitado.

## R2. Espaço de trampolim

**Decision**: Reservar o trampolim uma vez, com `SKSE::AllocTrampoline(128)`, no `SKSE_PLUGIN_LOAD` logo depois do
`SKSE::Init`, e tirar o `SKSE::AllocTrampoline(64)` de `Hooks::Install_Hooks()`. Cada `write_call` usa 14 bytes; hoje
já há um `write_call` (PollInputDevices) e um `write_detour`. Os dois hooks novos somam 28 bytes. Registrar no log, como
o Magics, o uso do trampolim no fim de `Install_Hooks` (`allocated_size()` / `capacity()`).

**Momento da instalação**: o mod instala os hooks atuais no `kDataLoaded`. O init do D3D roda **antes** disso, ao abrir
o jogo, então um hook de init instalado no `kDataLoaded` nunca dispararia e a HUD não seria criada. Por isso o estilo
é lido e os dois hooks da HUD são instalados no `SKSE_PLUGIN_LOAD`, como no `LoadPlugin` do Magics, que faz o mesmo. Os
demais hooks do mod continuam no `kDataLoaded`; o trampolim precisa existir antes do primeiro uso, daí a reserva no
carregamento.

**Rationale**: Folga para os hooks novos sem risco de estouro, que fecha o jogo na inicialização.

## R3. Biblioteca de UI e coexistência com o `ImGuiMCP`

**Decision**: Adicionar `imgui` ao `vcpkg.json` com as features `dx11-binding`, `win32-binding` e `freetype`, travado em
`1.89.1` por `overrides` (mesma versão do Magics), e `find_package(imgui CONFIG REQUIRED)` +
`target_link_libraries(... imgui::imgui)` no `CMakeLists.txt`. Triplet já é `x64-windows-static-md`.

**Regra de inclusão**: o ImGui real (`<imgui.h>`) e o `SKSEMenuFramework.h` (namespace `ImGuiMCP`) **não entram na
mesma unidade de compilação**. O desenho da HUD (`src/UI/Hud*.cpp`) usa só `<imgui.h>`; a aba HUD do menu
(`src/UI/HudTab.cpp`, chamada por `src/UI/UI_IntegratedBow.cpp`) usa só `ImGuiMCP`. É a mesma separação do Magics (`MENU.cpp` não inclui `imgui.h`).
Tipos compartilhados entre os dois lados (estilo, cores) ficam em headers sem ImGui.

**Alternatives considered**: ImGui copiado em `extern/`: mais trabalho para atualizar, sem ganho. Rejeitado.

## R4. Leitura de SVG

**Decision**: Reaproveitar o `nanosvg` (`nanosvg.h`, `nanosvgrast.h`, header-only, licença zlib) do Magics, copiado em
`extern/nanosvg/`. Um único `.cpp` define `NANOSVG_IMPLEMENTATION` e `NANOSVGRAST_IMPLEMENTATION`. A função
`DecodeSvgFile(path, targetPx, out)` do Magics (rasteriza para RGBA8, quadrado `targetPx`, centralizado) é portada sem
mudanças de comportamento.

**Tamanho de rasterização**: os ícones são rasterizados em 256 px (mesmo `kWheelerIconPx` do Magics) e reduzidos pela
GPU. Cobre escala até ~2× do raio padrão sem serrilhado visível.

**Rationale**: Já validado no Magics com SVGs de packs reais (I4 Shout Icons). `nanosvg` não tem dependências.

## R5. Ordem de escolha do ícone e nomes de arquivo (FR-008, SC-005)

**Decision**: Para o arco escolhido e para a flecha mostrada, nesta ordem:

1. **Único do mod**, em `SKSE/Plugins/IntegratedBow/resources/icons/unique/`, com os mesmos três nomes do Magics:
   `<plugin>/<ID local de 8 dígitos>.svg`, `<plugin>__<ID local de 8 dígitos>.svg` e `<FormID de runtime de 8
   dígitos>.svg` (legado, depende da ordem de carga).
2. **Wheeler**, em `SKSE/Plugins/wheeler/resources/icons_custom/FID_<plugin>_0X<ID local hex>.svg`. O parser
   `ParseWheelerIconName` do Magics é portado como está (divide no último `_0x`, sem diferenciar maiúsculas).
3. **Padrão do tipo**: `bow.svg`, `crossbow.svg`, `arrow.svg` ou `bolt.svg` em `resources/icons/`.

Detalhes em [contracts/hud-icons.md](contracts/hud-icons.md).

**Rationale**: SC-005 pede que um pacote feito para o Magics ou para o Wheeler funcione sem renomear arquivos. Os nomes
são os mesmos; só a pasta do mod muda (cada mod tem a sua). A pasta do Wheeler é a mesma para todos.

**Alternatives considered**: Ler também `IntegratedMagics/resources/icons/unique/`: pacotes do Magics são de magias,
não de arcos. Acoplaria os dois mods sem ganho. Rejeitado.

## R6. Quando ler os ícones

**Decision**:
- **Ícones padrão** (4 arquivos): lidos de forma síncrona no Init do D3D, como no Magics. Um arquivo ausente é logado e
  o elemento fica sem ícone (FR-009, SC-007).
- **Índice do Wheeler**: a pasta é listada uma vez no `kDataLoaded`, mapeando nome → FormID de runtime. Nenhuma imagem é
  lida aí.
- **Ícones por item** (único ou Wheeler): lidos **sob demanda**, quando o arco escolhido ou a flecha mostrada muda, por
  uma thread de decodificação (porte do `IconDecodeWorker` do Magics). A thread só lê o arquivo e rasteriza; a textura é
  criada no Present, fora do par `NewFrame ... Render`, no máximo 2 por quadro. Enquanto não fica pronto, o elemento
  mostra o ícone padrão do tipo. O resultado fica em cache por FormID até o jogo fechar.
- **Falha de leitura** (FR-009): o thread principal monta a lista de **todos** os candidatos que existem no disco, em
  ordem (único → Wheeler). Se um falha na decodificação, o próximo é submetido; o padrão do tipo só entra quando todos
  falham. Assim um ícone único corrompido ainda cai para o ícone do Wheeler.

**Rationale**: No máximo dois ícones por item ficam visíveis ao mesmo tempo. Ler tudo de antemão (como o Magics faz com
`unique/`) gastaria memória de vídeo com arcos que o jogador nunca escolhe, e ler no thread de render causaria
travadas (SC-004).

## R7. Estado mostrado e contagem de flechas (FR-002, FR-003, SC-001, SC-002)

**Decision**: O estado é calculado **no thread principal do jogo**, no hook de `PollInputDevices` que o mod já tem
(`src/Hooks.cpp`), e publicado para o Present num snapshot protegido por mutex (mesma ideia do `HudView` do Magics). O
Present nunca toca em `TESForm`, inventário ou ator.

- **Arco**: `cfg.chosenBowFormID` → `TESObjectWEAP`; `IsCrossbow()` escolhe o ícone padrão.
- **Flecha**: `BowState::GetPreferredArrow()`; se nulo, `player->GetCurrentAmmo()`. `TESAmmo::IsBolt()` escolhe o ícone
  padrão.
- **Quantidade**: total no inventário do jogador para aquele `TESAmmo`. Recalculada quando (a) um
  `TESContainerChangedEvent` envolvendo o jogador e aquela munição chega (sink novo, marca "sujo"), (b) a flecha
  mostrada muda, ou (c) a cada 250 ms, como rede de segurança. A leitura é feita só se a HUD vai aparecer.
- **Modo arco ativo** (FR-020): `BowState::IsUsingBow()`.

**Rationale**: 250 ms no pior caso cumpre SC-002 (0,5 s); o evento deixa a resposta imediata no caso comum (atirar
dispara `TESContainerChangedEvent` quando a flecha sai do inventário). Ler inventário fora do thread principal é
corrida de dados com o jogo.

**Alternatives considered**: Só polling a cada quadro: custo desnecessário (`GetInventory` cria um mapa). Só eventos:
há caminhos (scripts, outros mods) que mudam contagem sem o evento esperado. Rejeitados isoladamente.

## R8. Quando a HUD some (FR-021)

**Decision**: A HUD é desenhada só se **todas** valem:

1. Não há bloqueio forte: jogador existe; `Main Menu`, `Loading Menu` e `Fader Menu` fechados (lista do Magics).
2. Nenhum menu da lista "suave" do Magics está aberto (inventário, magia, mapa, diálogo, console, MCM, etc.), **exceto**
   no modo prévia (R10).
3. `UI::IsShowingMenus()` é verdadeiro (a HUD do jogo não foi desligada com `tm`).
4. `PlayerCamera::IsInFreeCameraMode()` é falso.
5. O filme do `HUD Menu` está visível (cobre cutscenes e cenas que escondem a HUD do jogo).
6. A regra de visibilidade do jogador (R9) pede para mostrar, e há arco escolhido (FR-005).

**Rationale**: (1) e (2) são do Magics e já validados. (3)–(5) cobrem o que a spec pede além do Magics. A verificação
(5) precisa ser confirmada em jogo; se não cobrir alguma cena, a quickstart registra o caso.

## R9. Regras de visibilidade e fade (FR-019, FR-020, FR-022)

**Decision**: Mesmo modelo de flags do Magics (`Always`, `SlotActive` → aqui `BowModeActive`, `InCombat`,
`WeaponDrawn`). Padrão: `BowModeActive | InCombat | WeaponDrawn`. `Enabled = false` desliga tudo. O fade é um alfa de
0 a 1 que anda `dt / FadeTime` por quadro no Present; `FadeTime = 0` troca na hora. O alfa multiplica todas as cores
dos dois elementos.

## R10. Prévia ao vivo pela aba HUD (FR-016)

**Decision**: A aba HUD edita o **mesmo objeto de estilo em memória** que o desenho lê (com mutex: a aba roda no
contexto do Menu Framework, o desenho no Present). Enquanto a aba HUD está sendo desenhada, ela grava um carimbo de tempo;
por 250 ms depois do último carimbo a HUD entra em **modo prévia**: ignora R8 (2) e R9 e aparece mesmo sem combate ou
arma sacada. Sem arco escolhido, a prévia usa o ícone padrão de arco e o número `37`, para o jogador ver a forma.

**Salvar**: segue o padrão do menu do mod: as mudanças valem na hora (prévia) e são gravadas no `styles.ini` pelo botão
"Apply changes" que já existe. O botão "Restore defaults" (FR-017) troca o estilo em memória pelos padrões e marca o
menu como pendente.

**Fonte**: trocar fonte ou tamanho do número reconstrói o atlas de fontes, e isso só pode acontecer antes do
`NewFrame` (regra do Magics, spec 011). A aba só marca "fonte suja"; o Present reconstrói na próxima volta.

## R11. Formas, anel e polígono (FR-013)

**Decision**: Cada elemento tem `Shape = Circle | Rounded | Polygon`.

- `Circle`: `AddCircleFilled` / `AddCircle` com segmentos automáticos.
- `Rounded`: quadrado inscrito no raio, `AddRectFilled` / `AddRect` com `CornerSize`.
- `Polygon`: vértices normalizados em [-1, 1] (mesmo formato do `[SlotShape]` do Magics), escalados pelo raio. O
  preenchimento usa leque a partir do centroide (`PolyFill::Triangulate` do Magics), o anel usa `AddPolyline` fechada.
  Na aba HUD, o editor de polígono do Magics é portado de forma enxuta: presets (círculo de 16 lados, hexágono,
  losango, estrela) e arrastar vértices.

**Ícone recortado**: o ícone é um quadrado dentro da forma, dimensionado por `IconSize` (fração do raio), e não é
recortado pela forma; com os tamanhos padrão ele cabe inteiro dentro do círculo.

## R12. Número e ícone dentro do elemento pequeno (FR-014, FR-014a)

**Decision**: O elemento pequeno é dividido em duas faixas verticais que não se sobrepõem:

- **Ícone**: quadrado de lado `IconSize × raio`, centrado em `IconOffsetY × raio` abaixo do centro (padrão `0.35`, que
  o deixa perto da borda de baixo).
- **Número**: centrado horizontalmente, com a base `NumberGap` px acima do topo do ícone; o centro vertical padrão é
  `NumberOffsetY × raio` acima do centro (padrão `-0.38`).

**Ajuste para caber** (FR-014a): calcula-se a caixa do texto no tamanho pedido. Se ela sair da corda do círculo
naquela altura ou invadir a faixa do ícone, o tamanho da fonte é reduzido em passos de 5% até caber, com mínimo de 50%
do tamanho pedido. Abaixo do mínimo, o texto é cortado no limite (caso extremo de configuração). `ImDrawList::AddText`
aceita tamanho de fonte por chamada, então isso não exige reconstruir o atlas.

**Formato** (Edge Cases): `0` a `999` como está; `1000+` como `1.2k` (uma casa, ponto como separador); `0` usa
`CountZeroColor`.

Essa conta não depende do jogo: fica em funções puras em `include/UI/HudLayout.h`.

## R13. Fonte

**Decision**: Mesma fonte padrão do Magics (`FuturaStd-Book.otf`), copiada para
`SKSE/Plugins/IntegratedBow/resources/fonts/`, caminho configurável em `[Font] Path`. Só a faixa de dígitos, `k`, `.`
e `-` é carregada (o número é o único texto da HUD), o que deixa o atlas pequeno. Fonte ausente → fonte padrão do ImGui,
com log.

**Risco**: a Futura é uma fonte comercial. O Magics já a distribui; vale confirmar a licença antes de publicar. A
alternativa sem risco é uma fonte livre (ex.: uma fonte OFL de números condensados), trocando só o arquivo padrão.

## R14. Posição padrão (FR-024, SC-006)

**Decision**: `Anchor = BottomRight`. O Magics também usa `BottomRight` com `OffsetX = 0`, `OffsetY = 0`, e o tamanho
dele depende do número de slots. O padrão do arco começa em `OffsetX = -260`, `OffsetY = -20` (px em 1080p, escalados
pela altura da tela) e o valor final é fixado na validação da quickstart, em 16:9 e 21:9, com o Magics no padrão.

## R15. Testes

**Decision**: Sem projeto de testes automatizados (como nas specs 001–004). A lógica pura (layout, ajuste do número,
formato do número, parser do Wheeler, leitura de valores do ini) fica isolada em headers sem tipos do jogo, para poder
ser testada no futuro. Validação: build `release` e `debug` sem avisos e os cenários da [quickstart.md](quickstart.md)
no jogo, lembrando que a última build feita é a que o MO2 usa.

## R16. Ícones padrão

**Decision**: Quatro SVGs originais, monocromáticos (branco sobre transparente, para o tint funcionar), desenhados para
este mod: arco recurvo, besta, flecha e virote. Sem copiar arte de outro jogo.
