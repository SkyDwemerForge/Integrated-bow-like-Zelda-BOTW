# Research: Ativar o arco não pode disparar outros mods

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-08

## R1. Causa raiz e como confirmá-la

**Observação**: no log de 2026-12-08 22:14 o arco escolhido ("Long Bow") foi carregado com `uniqueID=1`. Na ativação
(22:14:55) nenhum evento de teclado ou mouse passou para o jogo (todos os eventos da hotkey foram removidos pelo
filtro), então a hotkey não é o gatilho. O Perk Point Book (Inigo's Perk Point Giver, Nexus 2254) tem um único script
de item, `inigoPerkPointGiver`, que responde a `OnEquipped(Actor)` no livro "Ancient Text" e abre a mensagem
"How many perk points?".

**Leitura do código** (`src/State/ChosenBow.cpp`):

- `ComputeNextUniqueID(base)` procura o maior `uniqueID` **apenas entre as cópias do próprio arco** e soma 1. O primeiro
  arco marcado recebe sempre 1.
- `EnsureExtraUniqueID` cria a `ExtraUniqueID` com `BSExtraData::Create<RE::ExtraUniqueID>()`, que zera a memória:
  o campo `baseID` (dono) fica 0. O contador de marcas do inventário do jogador (o mesmo que o jogo usa) não é
  consultado nem avançado.
- O jogo numera as marcas com um contador por inventário (`InventoryChanges::GetNextUniqueID`). O livro, que tem script
  e entrou no inventário pelo quest do mod, recebeu uma marca desse contador, muito provavelmente a 1.

**Hipótese**: ao equipar o arco, o jogo resolve o objeto de script do item a partir da marca (dono + número). Como a
marca do arco repete o número do livro, o evento `OnEquipped` chega ao script do livro. O mesmo vale para
`OnUnequipped` e `OnContainerChanged`.

**Decision**: confirmar a hipótese **antes** de corrigir, com um diagnóstico só da build debug que lista todas as
marcas do inventário do jogador (objeto, nome, dono, número) ao carregar o save e ao entrar no modo arco. A confirmação
é: o livro "Ancient Text" e o arco escolhido aparecem com o mesmo número. O mesmo diagnóstico mostra qual valor o jogo
grava no campo de dono das marcas que ele mesmo cria, e esse valor define a convenção de R2.

**Resultado (2026-12-09, T005)**: confirmado. O dump da build debug mostrou `Ancient Text owner=00000014 uid=1` e,
depois que o mod marcou o arco, `Long Bow owner=00000000 uid=1`. O dono que o jogo usa é o jogador (`0x00000014`). O
dump original contava repetições pelo par (dono, número) e por isso marcou `duplicates=0` com os donos diferentes:
o critério certo é o **número** dentro do inventário (R3).

**Rationale**: a spec pede a confirmação (Assumptions), e a CommonLibSSE NG não documenta como a máquina de scripts
calcula o identificador de um item de inventário. O diagnóstico também atende FR-007 e permite medir SC-004.

**Alternatives considered**: corrigir direto sem diagnóstico (rejeitado: se a causa for outra, a correção não resolve e
ninguém percebe até o próximo relato); depurar o jogo com breakpoints no despacho de eventos de script (rejeitado:
caro, e o diagnóstico por log responde à mesma pergunta).

## R2. Como marcar o arco escolhido

**Decision**: a marca do arco passa a ser criada com o **contador do próprio inventário**:

1. número = `InventoryChanges::GetNextUniqueID()` do inventário do jogador. A função é do jogo
   (`RELOCATION_ID(15908, 16148)`), avança o contador e garante que nenhuma marca futura dada pelo jogo repita o número;
2. dono = o mesmo valor que o jogo grava nas marcas dele, observado em R1. O valor esperado é o FormID do jogador
   (`0x00000014`); se o diagnóstico mostrar outro, vale o observado;
3. a marca é criada com o construtor `RE::ExtraUniqueID(baseID, uniqueID)` (que já registra o vtable) e adicionada à
   `ExtraDataList` da cópia escolhida.

`ComputeNextUniqueID` é removida. Se a cópia já tiver uma marca **válida** (R3), ela é reutilizada (FR-003).

**Rationale**: o contador do jogo é a única fonte que garante unicidade em todo o inventário, inclusive para itens que
entrarem depois (Edge Cases da spec). Todas as entradas da função são conhecidas, então o resultado é previsível e fácil
de conferir no log.

**Alternatives considered**:

- `InventoryChanges::SetUniqueID(extra, nullptr, bow)` (`RELOCATION_ID(15907, 16147)`), a rotina que o jogo usa
  quando um item muda de forma (temperar, encantar) e precisa manter o script ligado. Rejeitada como caminho principal:
  a semântica de `a_oldForm`/`a_newForm` não está documentada e ela pode mexer em vínculos de script. Fica como plano B
  se o diagnóstico mostrar que marcas criadas à mão não são reconhecidas pelo jogo.
- Manter a numeração por arco e só preencher o dono. Rejeitada: o número continuaria colidindo com itens de outros
  tipos.
- Deixar de marcar o arco e identificar a cópia escolhida só pelo ponteiro da `ExtraDataList`. Rejeitada: o ponteiro
  não sobrevive a salvar e carregar, e a marca é o que permite reencontrar a cópia certa (US3, FR-005).

## R3. Quando uma marca existente é válida

**Decision**: uma marca na cópia escolhida é **inválida** (legada) se:

- o dono é 0 (o jogo nunca cria marcas sem dono; só as versões antigas do mod fazem isso); ou
- o **número** aparece também em **outro** item do inventário do jogador, de qualquer tipo, seja qual for o dono. O
  contador do jogo é um só por inventário, e o teste de T005 mostrou a colisão com donos diferentes (0 e `0x14`).

Caso contrário, é válida e é reutilizada. Isso cobre marcas dadas pelo jogo (arco vindo de mod com script) e marcas já
criadas pela versão corrigida.

**Rationale**: os dois critérios juntos pegam todo arco marcado pelas versões antigas (dono 0), mesmo quando o número
ainda não colide com nada, e evitam que uma marca nova repita uma existente.

**Alternatives considered**: considerar inválida só a colisão (rejeitado: uma marca legada sem colisão hoje passa a
colidir quando o jogo der aquele número a um item novo, já que o contador do jogo nunca soube dela).

## R4. Reparo de saves e configurações afetados

**Decision**: a verificação de R3 roda sempre que o mod resolve a cópia escolhida: ao carregar o save
(`LoadChosenBow`), em `EnsureChosenBowInInventory` e em `SetChosenBow`. Quando a marca é legada:

1. a `ExtraUniqueID` existente é **regravada no lugar**: dono e número passam a ser os de R2. A primeira versão do
   plano previa remover a marca e criar outra; a regravação dá o mesmo resultado sem alocar nem liberar memória
   (`ExtraDataList::Remove` da NG só desliga a marca da lista, não a libera) e mantém o mesmo objeto;
2. `cfg.chosenBowUniqueID` recebe o novo número e a configuração é salva. O `SaveBowDB` grava o novo número no próximo
   save, pelo fluxo que já existe (`ReadPrefsFromConfig`).

A `ExtraDataList` não muda, então `chosenBow.extra`, a condição do DIII (`SelectedBowCondition`, que compara pelo
ponteiro da `ExtraDataList`) e o ícone continuam valendo (FR-006).

**Rationale**: o reparo é transparente para o jogador (US2) e idempotente. Se ele carregar o save, não salvar e
carregar de novo, o save ainda tem a marca antiga, o `SaveBowDB` ainda aponta para ela, `FindLiveExtraByUniqueID` acha a
mesma cópia e o reparo roda de novo.

**Alternatives considered**: reparar só ao carregar o save (rejeitado: um arco escolhido na sessão atual com a versão
antiga ficaria sem reparo até o próximo carregamento); pedir ao jogador para escolher o arco de novo (rejeitado pela
spec, US2).

## R5. Diagnóstico no log (FR-007)

**Decision**: só na build debug (`BOW_DEBUG_LOG`, ligado por `INTEGRATEDBOW_DEBUG`):

- lista de marcas do inventário do jogador (R1) ao carregar o save e ao entrar no modo arco;
- uma linha por marca criada, reutilizada ou reparada (dono, número, motivo);
- uma linha por item equipado ou desequipado pelo mod em `EnterBowMode`, `ExitBowMode` e na restauração do
  equipamento anterior.

**Rationale**: o log da release fica limpo (decisão do commit `a3c4822`), e na debug esses registros respondem de
imediato a próxima pergunta do tipo "o que o mod equipou?", que não tinha resposta no log desta investigação.

## R6. Edições SE e AE

**Decision**: nada específico por edição. `GetNextUniqueID` tem ID nas duas edições
(`RELOCATION_ID(15908, 16148)`), e `ExtraUniqueID` tem o mesmo layout (0x18) nas duas. O VR continua recusado.

## R7. Arco sem marca possível (inventário inicial)

**Decision**: sem mudança de comportamento: o arco é equipado sem `ExtraDataList`, como a correção `0f8f75d` já faz.
Quando o jogo cria a entrada do arco, a próxima chamada de `EnsureChosenBowInInventory` encontra a `ExtraDataList` e a
marca segundo R2.

## R8. Fora do escopo: retorno do detour de desequipar

`UnequipObjectHook::thunk` (`src/Hooks.cpp`) declara a original como `bool(...)` mas o thunk retorna `void`, então quem
chama recebe lixo em `al`. Não tem relação comprovada com este defeito. Registrar como pendência separada.
