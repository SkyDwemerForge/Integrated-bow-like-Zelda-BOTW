# Research: Skip Equip Animation no retorno também quando há magia nas mãos

Fontes: o código deste repositório na `main` em `e77ba49`, o histórico do git e o mod SkipEquipAnimation
(`D:\repositorios\SkipEquipAnimation`, `src/hook.cpp`, `src/state_sync.cpp`, `specs/002-fix-skip-weapon-magic`).

## R1. Por que o skip do retorno desliga com magia

**Fato**: em `RestorePrevWeaponsAndAmmo` ([LoadoutRestore.cpp:184-193](../../src/State/LoadoutRestore.cpp#L184-L193)) o
skip só liga com `skipEquipReturnToMeleePatch && !hasSpell()`. `hasSpell()` é verdadeiro quando `prevRight.base` ou
`prevLeft.base` é `Spell`, `Shout` ou `Scroll`. O guard `ScopedSkipEquipReturn` vale para o retorno inteiro, então a mão
com arma também perde o skip.

**Histórico**:

| Commit | Data | O que mudou |
| --- | --- | --- |
| `6411386` | 2025-11-19 | A captura das mãos passa de `GetEquippedObject` para `GetEquippedEntryData`. Magia não é item de inventário: a mão com magia passa a ser registrada como vazia. |
| `2491878` | 2026-03-27 | "Fixed the Skip Equip Animation between bow and magic". No **mesmo commit**: (a) o controle troca as variáveis do modo **Skip** (`SkipEquipAnimation`, `LoadBoundObjectDelay`, `Skip3DLoading`) pela variável do modo **InstantEquipAnim**; (b) entra o teste `hasSpell()`. |
| `a09fd37` | 2026-04-01 | Refactor: o teste vai para `LoadoutRestore.cpp` sem mudar. |
| spec 003 (R10) | 2026-12-10 | A captura volta a registrar a magia de cada mão (`EquippedSpellInHand`) e o retorno devolve as magias por `EquipSpell`. |

**Conclusão**: quando `2491878` entrou, a captura já não registrava magias, então `hasSpell()` **só podia ser
verdadeiro para pergaminhos** (que são itens de inventário). A correção real daquele commit foi a troca do modo Skip
pelo InstantEquipAnim. A spec 003 já tinha notado isso ("ele nunca é verdadeiro") e deixou o teste como estava. Ao
voltar a registrar magias, a spec 003 **ligou** o teste: desde 2026-12-10, qualquer retorno com magia numa mão perde o
skip. É uma regressão nascida da spec 003, não um comportamento antigo.

**O bug que o teste queria evitar** está descrito no SkipEquipAnimation, spec 002: no modo **Skip**, a troca entre arma
e magia equipa sem passar pelo grafo de animação, o grafo fica com `iRightHandType`/`iLeftHandType` antigos (9 =
magia) e o jogador **não consegue atacar nem conjurar**. O modo **InstantEquipAnim** foi criado justamente para isso: ele
toca a animação de equipar real, acelerada até o fim num update, e o grafo se atualiza. Este mod usa só o
InstantEquipAnim (`SkipEquipController.cpp`, `kVarInstaAnim`).

**Hipótese H1**: com o InstantEquipAnim, o retorno com magia não tem o bug do grafo, e o teste `hasSpell()` pode sair.

**Decisão**: tratar H1 como hipótese, não como fato. Ela é testada no cenário 2 do [quickstart](quickstart.md) (portão
da fase 3): com o teste removido, para cada combinação com magia, ataque e conjuração no primeiro comando e
`iRightHandType`/`iLeftHandType` coerentes com as mãos (linha `skip-return done` do
[rastro](contracts/debug-trace.md)). Se H1 falhar numa combinação, vale o plano B do R3.

**Alternativas consideradas**: manter o teste e só tirar os pergaminhos (não resolve o caso relatado); remover o teste
sem medir (pode trazer de volta um bug real, contra a FR-003).

## R2. Como o InstantEquipAnim pula a animação, e o que isso exige da janela

**Fato** (SkipEquipAnimation `src/hook.cpp`): com `InstantEquipAnim == true`, `OnEquipItemPC` segue normal. No
`hkbClipGenerator::Activate`, cada clip do jogador cujo `animationName` contém `"Equip"` (sem diferenciar maiúsculas) vai
para uma lista. No `Update` seguinte, o clip é avançado até o fim (`duration + 0.01`) e marcado `atEnd`. A variável é lida
**no `Activate` de cada clip**, não no momento do `EquipObject`.

**Consequências**:

1. Só é pulado o clip que **ativa com a janela aberta**. A janela de hoje abre no começo de
   `RestorePrevWeaponsAndAmmo` e fecha 200 ms depois do fim da função (`kSkipReturnDisableAfterMs`), com um limite de
   1000 ms. A research R1 da spec 003 mediu que o jogo começa a troca ~165 ms depois da saída. Com magia, a troca pode
   começar mais tarde (o `EquipObject` dos itens é enfileirado, o `EquipSpell` vem depois dos itens).
2. Só é pulado o clip cujo nome contém `"Equip"`. Os nomes dos clips de equipar magia não são conhecidos.

**Decisão**: medir os dois pontos no cenário 1 do quickstart com o rastro de clips que já existe (spec 004,
`clip activate '<animationName>'`) e com a linha nova `skip-window` (contracts). Critérios:

- clip de equipar ativado com a janela fechada → R4 (janela até o retorno terminar);
- clip de equipar magia sem `"Equip"` no nome → limitação do SkipEquipAnimation; vale o caso de borda da spec (a mão
  com arma pula, a magia toca a animação e continua lançável) e a dica do menu documenta (FR-011). Pedir a mudança no
  SkipEquipAnimation fica fora desta feature.

## R3. Plano B se H1 falhar: magias depois da janela

Se o cenário 2 mostrar o grafo errado (ataque ou conjuração recusados) numa combinação com magia, a janela não pode
cobrir a magia. Como `InstantEquipAnim` é uma variável global do grafo, não dá para ligar só numa mão.

**Decisão do plano B**: o retorno passa a ter duas etapas: (1) itens de inventário com a janela aberta; (2) quando a
janela fecha (linha `skip-window close`), as magias são equipadas por `EquipSpell`, com a animação normal. A mão com
arma pula a animação, a magia toca a dela e o grafo se atualiza como no jogo sem o mod. Isso cumpre o caso de borda da
spec e a FR-004. A FR-005 fica parcial para as combinações afetadas, e a dica do menu documenta isso (FR-011).

**Alternativas**: manter o teste só para as combinações quebradas (a arma perde o skip, contra a FR-004); escrever
`iRightHandType` no grafo (o SkipEquipAnimation spec 002, R4, mostra que o grafo sobrescreve a variável no update
seguinte).

## R4. Janela do skip até o retorno terminar (condicional ao R2)

> **Aplicado (R9, linha 11).** A janela do retorno fecha com `why=return-done` quando a observação do retorno vê a
> troca terminar; o teto de 1000 ms continua. O fechamento usa o token da janela, para não fechar uma janela aberta
> depois (por exemplo, uma nova entrada no modo arco).

**Hoje**: `EnableAndArmDisable(1000 ms)` no começo, `ArmDisable(200 ms)` no fim da função; o `Tick` desliga
(`SkipEquipController.cpp`).

**Decisão**: aplicar só se o cenário 1 ou o 2 mostrar um clip de equipar ativado com a janela fechada. A janela passa
a fechar quando o retorno termina, pela regra de fim do retorno abaixo. O limite de 1000 ms continua como teto, para não
vazar para uma troca feita pelo jogador depois (FR-010).

**Regra de fim do retorno** (usada pela linha `skip-return done` desde a fase 2 e pelo R4 se ele entrar). A regra
ingênua ("mãos com o item certo e nenhuma troca em andamento") **não serve**: a spec 003 (research R1, correção de
2026-12-10) mediu que, no quadro da saída, as mãos já informam o item novo, `IsEquipping` ainda é falso e a animação de
equipar só começa alguns quadros depois (~165 ms). A regra seria verdadeira em `t≈0`: o rastro leria `iRightHandType`
antes de o grafo se atualizar, e o R4 fecharia a janela antes do clip de equipar ativar. Por isso o fim do retorno usa a
mesma regra de "pronto" da spec 003:

- nunca antes de `kPostExitMinSettleMs` (100 ms) desde o começo do retorno;
- "troca em andamento" = `IsEquipping` ou `IsUnequipping` verdadeiros, ou (só se as armas estavam sacadas no começo do
  retorno) `weaponState != kDrawn`. Quando isso é visto num quadro, marca `sawSwap`. Com as armas guardadas,
  `weaponState` fica `kSheathed` o tempo todo e não conta;
- fim = as duas mãos com o item esperado (`IsHandReady`), sem troca em andamento, e (`sawSwap` ou já passaram
  `kPostExitNoSwapSettleMs`, 350 ms). O segundo caso cobre trocas sem animação, que é justamente o que o skip produz;
- limite de 2000 ms (`timeout=1` no rastro).

As constantes já existem em `include/input/InputTiming.h` (`BowInput::Timing`) e são reutilizadas, não copiadas.

**Alternativa rejeitada**: só aumentar os 200 ms. Esconde o problema numa máquina mais lenta e alarga a janela para
todos os retornos, inclusive os que já funcionam.

## R5. Escudo, tocha e extras devolvidos depois das armas (condicional ao R8)

> **Não aplicado (R8, achado A4).** A premissa abaixo estava errada para o escudo: `GetEquippedEntryData(true)` não
> devolve o escudo, a captura registra `left=empty`, e o mod nunca equipa nem desequipa o escudo. Quem o reequipa é o
> próprio jogo, e ele volta **invisível** (problema conhecido, achado A4). Também não houve finalize nas linhas testadas. O texto original fica abaixo para o histórico.

**Fato** (código, original): a captura das mãos em `EnterBowMode` usa `GetEquippedEntryData`, que devolve o escudo e a tocha da mão
esquerda. Os dois ficam registrados em `prevLeft` e voltam pelo **caminho de item** (`EquipObject`) dentro do retorno,
com a janela aberta. A lista de extras (`prevExtraEquipped`) é outra coisa: ela só junta **armaduras** que sumiram ao
equipar o arco (`CaptureWornArmorSnapshot` + `DiffArmorSnapshot`) e os itens escondidos pelo Hidden Items Patch. A
tocha (`TESObjectLIGH`) nunca está nela. O escudo **pode** estar nas duas (`prevLeft` e extras), e nesse caso é
equipado duas vezes: uma no retorno, outra em `UpdateDeferredFinalize`, quando as mãos estão prontas ou depois de 2 s,
possivelmente com a janela já fechada.

**Decisão**: confirmar no cenário 1 (T011), pelas linhas `[Equip] restore` e `clip activate`, por onde o escudo e a
tocha voltam e se algum clip de equipar ativa durante o finalize. **Só se** um clip de equipar ativar no finalize com a
opção ligada, `ReequipPrevExtraEquipped` passa a rodar com a janela aberta de novo (mesma chamada `EnableAndArmDisable`
+ `ArmDisable` do guard atual, motivo `finalize`). Se o escudo for equipado duas vezes, anotar no R8: é um achado para o
problema conhecido do escudo invisível, tratado à parte, e não muda nesta feature. O cenário 4 verifica que o escudo não
fica invisível em mais casos que antes.

## R6. Pergaminhos e gritos

**Fato**: `IsSpellForm` só reconhece `FormType::Spell`. Um pergaminho numa mão volta pelo caminho de item
(`EquipObject`). Grito não ocupa mão: `prevRight/prevLeft` nunca é um `Shout`.

**Decisão**: com o teste `hasSpell()` removido, pergaminhos ganham o skip como as armas (spec, Assumptions). Gritos não
entram em nenhuma decisão.

## R7. Validação

Sem testes automatizados (como nas specs 003, 004 e 008): o comportamento depende do grafo de animação do jogo e de
outro mod. A validação é a matriz da FR-001 no jogo, com a build debug ([quickstart](quickstart.md)), antes e depois da
mudança. A build release e a debug sem erros são o portão de compilação. Lembrete do projeto: a última build feita é a
que o MO2 carrega; fazer a debug por último antes de testar.

## R8. Matriz "antes" (T010/T011)

Build da T009 (rastro, comportamento de hoje), log de 2026-12-11 20:52 a 21:01. Relato do usuário: "em todos os casos
de magia a animação de equipar é executada"; linha 6 "equipou duas espadas, a mesma espada, apesar de ser um item único
no inventário, foi colocada nas duas mãos; não reequipou a magia". As linhas 1 a 4 não tiveram queixa.

| # | Direita | Esquerda | Saídas no log | Decisão (`skip-return`) | Clip de equipar (quadro desde o retorno) | Janela fechou | `done` | Resultado |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | espada 1M | vazio | 1 ataque, 2 normais | `enabled=1 why=on` | `1HM_Equip` (+3) | +7 (201–234 ms) | 367–401 ms | sem animação |
| 2 | espada 1M | escudo | 1 normal | `enabled=1 why=on`, `L=empty` | `1HM_Equip` (+3) | +6 (201 ms) | `timeout=1`, L=escudo | sem animação (timeout é do rastro, achado A4) |
| 3 | espada 2M | (2M) | 1 normal | `enabled=1 why=on` | `2HC_Equip` (+3) | +7 | 401 ms | sem animação |
| 4 | espada 1M | maça 1M | 2 normais | `enabled=1 why=on` | `1HM_Equip` (+3) | +7 | 400 ms | sem animação |
| 5 | espada 1M | magia | 1 ataque, 2 normais | `enabled=0 why=spell-excluded` | `1HM_Equip` (+4) | — | **1866 ms** | **animação** |
| 6 | magia | espada 1M | 2 normais | `enabled=0 why=spell-excluded` | `1HM_Equip` (+4) e `XPMSE\xpe0_1hm_equip` (+4 a +22) | — | `timeout=1`, **R=L=espada** | **animação; espada nas duas mãos, magia perdida** (achado A5) |
| 7 | magia A | magia B | 1 normal | `enabled=0 why=spell-excluded` | `MRh_and_MLh_ForceEquip` (+3) | — | 900 ms | **animação** |
| 8 | magia A | magia A | 1 normal | `enabled=0 why=spell-excluded` | `MRh_and_MLh_ForceEquip` (+3) | — | 901 ms | **animação** |
| 9 | magia | vazio | 1 normal | `enabled=0 why=spell-excluded` | `MRh_and_MLh_ForceEquip` (+2) | — | 867 ms | **animação** |
| 10 | vazio | magia | 2 normais | `enabled=0 why=spell-excluded` | `H2H_Equip` (+3) | — | 732–734 ms | **animação** |
| 12 | magia | escudo | 1 ataque, 1 normal | `enabled=0 why=spell-excluded`, `L=empty` | `MRh_and_MLh_ForceEquip` (+2/+3) | — | `timeout=1`, L=escudo | **animação** |

Linhas 11 e 13 a 16 e a saída por block não foram rodadas. Pelo código, o resultado "antes" delas é o mesmo das linhas
de magia: `hasSpell()` também pega `Scroll`, então pergaminho (15, 16), magia de duas mãos (11), magia com tocha (13) e
cajado com magia (14) fecham a janela. Elas entram direto no portão (T016/T020).

### Achados

- **A1 (causa confirmada).** Em toda linha com magia a decisão é `why=spell-excluded`, a janela nem abre e a animação
  toca. Sem magia, `why=on` e nenhuma queixa. É exatamente o teste `hasSpell()` (R1).
- **A2 (R2, ponto 2; critério 3 do portão).** Os clips de equipar das linhas com magia são `MRh_and_MLh_ForceEquip`,
  `H2H_Equip`, `1HM_Equip` e `XPMSE\xpe0_1hm_equip`. Todos contêm "Equip", e o SkipEquipAnimation compara sem
  diferenciar maiúsculas (`Util::String::iContains(nm, "Equip")`, `src/hook.cpp:16`). Nenhuma limitação de nome.
- **A3 (R2, ponto 1).** Nas linhas com a janela aberta, o clip de equipar ativa 3 quadros depois do retorno e a janela
  fecha 6 a 7 quadros depois (201–234 ms). Nas linhas de magia, sem janela, o primeiro clip de equipar ativa 2 a 4
  quadros depois do retorno, dentro do que a janela de hoje cobriria. Indício de que o R4 não será preciso; o portão
  confirma.
- **A4 (R5 não se aplica).** O escudo não passa pelo mod: a captura registra `left=empty`, não há nenhuma linha
  `[Equip] restore` dele e é o jogo que o reequipa (`iL=10`, a mão esquerda informa o escudo), mas ele fica
  **invisível**, segundo o usuário, nas linhas 2 (skip ligado) e 12 (skip desligado por `spell-excluded`). É o problema
  conhecido do escudo invisível depois de sair com o arco sacado, que já acontecia com a opção de skip desligada: não
  vem do skip nem da exclusão das magias, e esta spec não o corrige (só garante que não piora, T023). O que o R8
  acrescenta a esse problema: o escudo não é capturado em lugar nenhum (nem em `prevLeft`, nem na lista de extras, que
  ficou vazia), então nenhum caminho do mod poderia reequipá-lo hoje. Também não houve finalize, e não há escudo
  equipado duas vezes. A linha `done` dessas saídas termina em `timeout=1` só porque a observação esperava a mão esquerda vazia;
  corrigido no rastro (a esquerda conta como pronta quando o retorno não pôs nada nela e ela mostra uma armadura).
- **A5 (bug novo, FR-007).** Linha 6: a espada da mão esquerda é devolvida com `EquipObject` sem slot. Com o arco (duas
  mãos) ainda equipado, o jogo a põe na direita. Logo depois `EquipSpell` põe a magia na direita, e o resultado é a
  mesma espada nas duas mãos (`R=L=00012EB7`, `iR=iL=1`) e a magia perdida, com um segundo clip de equipar 18 quadros
  depois. Não depende do skip. Na linha 4 não acontece porque a direita recebe a espada antes e a maça vai para a
  esquerda que sobrou. Correção: equipar o item da mão esquerda com o slot da mão esquerda quando ele é arma ou
  pergaminho (tarefa T027). Afeta também a linha 15 (pergaminho à direita, espada à esquerda) e "vazio / arma".
- **A6 (tempo).** Retornos com skip terminam em ~400 ms; com magia, de 730 a 1870 ms (linha 5: 1866 ms).

### Conclusão prévia sobre a FR-003

A matriz já mostra que o teste `hasSpell()` é a causa (A1) e que o nome dos clips não é obstáculo (A2). Falta o critério
1 do portão (uso: arma e magia funcionam no primeiro comando depois de um retorno com a janela aberta, `iR`/`iL`
certos), que só a build sem o teste mostra (T015/T016).

## R9. Portão H1 (T016)

Build da T015 (sem o teste `hasSpell()`, com a T027), log de 2026-12-11 21:10 a 21:22. Relato do usuário: linha 11
"a animação de equipar foi executada"; pergaminho de Fire Storm (duas mãos) "não foi reequipado"; "todos os outros
casos funcionaram".

| # | Direita | Esquerda | Retornos | Clip de equipar (quadro) | Janela fechou | `iR`/`iL` no `done` | Critério 1 (uso) | Critério 2 (clip com a janela aberta) | Critério 3 (nome) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 2 | espada 1M | escudo | 1 | `1HM_Equip` (+3) | +7 | 1 / 10 | ok | ok | ok |
| 5 | espada 1M | magia | 3 | `1HM_Equip`, `xpe3_1hm_equip` (+5) | +6 / +7 | 1 / 9 | ok | ok (folga de 1 a 2 quadros) | ok |
| 6 | magia | espada 1M | 1 | `MRh_and_MLh_ForceEquip` (+3) | +6 | 9 / 1 | ok (T027: espada só na esquerda) | ok | ok |
| 7 | magia A | magia B | 1 | `MRh_and_MLh_ForceEquip` (+3) | +6 | 9 / 9 | ok | ok | ok |
| 8 | magia A | magia A | 2 | `MRh_and_MLh_Equip`, `MRh_and_MLh_ForceEquip` (+3/+4) | +6 | 9 / 9 | ok | ok | ok |
| 9 | magia | vazio | 2 | `MRh_and_MLh_ForceEquip` (+3) | +6 / +7 | 9 / 0 | ok | ok | ok |
| 10 | vazio | magia | 1 | `H2H_Equip` (+3) | +7 | 0 / 9 | ok | ok | ok |
| 11 | magia 2M | (2M) | 4 | `MRh_and_MLh_ForceEquip` (+6) | +6 / +7 | 9 / 9 | ok | **falhou em 3 de 4**: o clip ativa no quadro em que a janela fecha | ok |
| 12 | magia | escudo | 2 | `MRh_Equip`, `MRh_and_MLh_ForceEquip` (+3) | +6 | 9 / 10 | ok (escudo invisível, problema conhecido) | ok | ok |
| 13 | magia | tocha | 1 | `MRh_and_MLh_ForceEquip` (+3) | +7 | 9 / 11 | ok | ok | ok |
| 14 | cajado | magia | 2 | `StaffRight_Equip`, `MRh_and_MLh_ForceEquip` (+3) | +6 / +7 | 8 / 9 | ok | ok | ok |
| 15/16 | pergaminho de duas mãos | — | 1 | — | — | — | **falhou**: não foi capturado | — | — |

### Conclusões

- **H1 confirmada** para o critério 1: com a janela aberta e magia nas mãos, `iRightHandType`/`iLeftHandType` ficam
  certos (9 para magia) e arma e magia funcionam no primeiro comando. O teste `hasSpell()` podia sair (FR-003). O
  plano B (R3, T018) não é preciso.
- **Linha 11 (critério 2):** o clip de equipar de uma magia de duas mãos ativa ~6 quadros (~200 ms) depois do retorno,
  contra 3 nas outras, e disputa o quadro com o fechamento da janela (200 ms depois do fim da função). Quando a janela
  fecha antes, a animação toca (`done` em 1000 ms); quando o clip vem antes, é pulada (`done` em 500 ms). Na linha 5 a
  folga também foi de 1 a 2 quadros. Aplicado o R4 (T017).
- **Pergaminho (achado A7, bug novo, FR-004/FR-007):** a captura registrou as duas mãos vazias. `GetEquippedEntryData`
  não devolve pergaminho, e o caminho de magia só aceitava `FormType::Spell` (pergaminho é `ScrollItem`,
  `FormType::Scroll`). Não depende do skip e já acontecia antes desta spec. Correção (T028): capturar pergaminho pela
  mão, como a magia, e devolvê-lo pelo caminho de item; o de duas mãos, que aparece nas duas mãos, é equipado uma vez
  com o slot dele. Os pergaminhos de uma mão (linhas 15 e 16) não foram testados e dependem da mesma correção.

## R10. Magia de duas mãos trocada pelos itens de antes (T029)

Build da T017/T028, log de 2026-12-11 21:42. Relato do usuário: pergaminho de duas mãos funcionou; Fire Storm funcionou
quando as mãos estavam vazias antes de equipá-lo, mas, se antes havia espada e magia, o retorno termina com espada e
magia em vez do Fire Storm; com os patches de equipar desligados, funciona.

**Fato** (log): nos 4 retornos com Fire Storm o mod chama só `restore unequip` do arco e `restore spell hand=both`.
Nos 2 que falharam, ~6 quadros depois o **jogo** toca `WeapOutRightReplaceForceEquip` com `1HM_Equip` e as mãos
terminam com espada e Flames (`done ... R=00012EB7 L=00012FCD timeout=1`). Antes dessas entradas, o Fire Storm foi
equipado pelo menu logo depois de espada e Flames (`1HM_Equip`, f=4100, e depois `MagicForceEquip`, f=4299). Nos que
funcionaram, as mãos estavam vazias antes (`H2H_Equip`, f=3259). O SkipEquipAnimation não equipa nada (só acelera
clips).

**Hipótese H2**: o jogo guarda os itens de uma mão que uma magia de duas mãos tirou em `PlayerCharacter::lastOneHandItems[2]`
(o mesmo campo usado para repor as mãos depois de arma conjurada e de transformação) e os repõe no retorno. Por que só
com o skip ligado ainda não se sabe.

**Decisão**: rastro novo (`enter last1h=`, e `last1h=` nas linhas `skip-return` e `done`) para ver o campo na entrada,
no retorno e no fim; repetir o caso com os dois patches ligados, só com "Skip bow equip animation" desligado e só com
"Skip equip animation on return" desligado, para saber qual dispara a troca. Correção depois disso.

### Resultado do rastro (log de 2026-12-11 21:51)

O log só tem a última sessão do jogo (o arquivo é recriado a cada abertura): um retorno com os dois patches desligados
(sem nenhuma linha `skip-window`) e dois com os dois ligados. Os três falharam do mesmo jeito.

- Na entrada com Fire Storm equipado depois de espada e Flames: `enter last1h=00012FCD,00012EB7` (Flames, Iron Sword).
  O campo continua assim na decisão do retorno e fica `empty,empty` no `done`, com espada e Flames nas mãos: o jogo
  usou o campo para repor as mãos por cima do `EquipSpell` do Fire Storm.
- Na entrada com espada e Flames: `enter last1h=empty,empty`, mas na decisão do retorno o campo já vale
  `00012FCD,00012EB7`. Equipar o arco (duas mãos) também guarda os itens de uma mão que ele tirou, magias inclusive.
  Nesses casos o jogo repõe a mesma coisa que o retorno, e ninguém percebe.

**Conclusão**: H2 confirmada, e **os patches de skip não são o gatilho** (falha igual com os dois desligados). O
relato anterior de que funcionava sem os patches deve ter vindo de um teste em que as mãos estavam vazias antes do
Fire Storm. **Correção aplicada**: o retorno zera `lastOneHandItems` antes de equipar
(`GetInfoRuntimeData().lastOneHandItems`, SE e AE); ele mesmo repõe as duas mãos, e depois de uma troca normal o jogo
também deixa o campo vazio. Como nos retornos só de magia o jogo também repunha as magias por esse campo, as linhas 5
a 10 precisam ser testadas de novo.
