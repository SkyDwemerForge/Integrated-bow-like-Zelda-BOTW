---

description: "Tarefas para corrigir a marca do arco escolhido que dispara scripts de outros mods"
---

# Tasks: Ativar o arco não pode disparar outros mods

**Input**: Design documents from `/specs/002-fix-bow-triggers-other-mods/`

**Prerequisites**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [data-model.md](data-model.md),
[contracts/](contracts/), [quickstart.md](quickstart.md)

**Tests**: a spec não pede testes automatizados, e o projeto não tem infraestrutura para eles (plan.md, Testing). A
verificação é por build (release e debug sem erros), pelo log da build debug ([contracts/debug-log.md](contracts/debug-log.md))
e pelos cenários no jogo do [quickstart.md](quickstart.md). Tarefas marcadas **(usuário)** precisam do jogo e não podem
ser automatizadas.

**Organization**: as tarefas são agrupadas por user story. A fase de diagnóstico (Phase 2) é um **portão**: ela confirma
a causa antes de qualquer mudança de comportamento.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: pode rodar em paralelo (arquivos diferentes, sem dependência de tarefa incompleta)
- **[Story]**: a user story da tarefa (US1, US2, US3)

## Path Conventions

Projeto único: headers em `include/`, implementação em `src/`, includes a partir da raiz (ex.: `"State/ChosenBow.h"`).
Build com o helper `C:\Users\igora\AppData\Local\Temp\claude\s\470663769851\scratchpad\vsbuild.ps1`
(`-Step build -Preset debug|release`). O CMake copia a DLL para o MO2 só quando há recompilação; se o Ninja disser
"no work to do", copie `build\<preset>\INTEGRATEDBOW.dll` (e o `.pdb` na debug) para
`D:\ModdingSkyrim\MO2\mods\INTEGRATEDBOW\SKSE\Plugins`.

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: proteger o save de referência antes de qualquer teste.

- [ ] T001 (usuário) Copiar o save afetado de 2026-12-08 (arco "Long Bow" escolhido com `uniqueID=1`) e o arquivo
  correspondente do `SaveBowDB` para uma pasta de backup fora de `Documents\My Games\Skyrim Special Edition\Saves`;
  anotar o nome do save na seção "Validação" deste arquivo (quickstart.md, Pré-requisitos)

---

## Phase 2: Foundational (Blocking Prerequisites) — diagnóstico e portão da causa

**Purpose**: confirmar no jogo que o livro do Perk Point Book e o arco escolhido compartilham a marca (research R1) e
descobrir o dono que o jogo grava nas marcas dele (research R2). Nenhuma mudança de comportamento nesta fase.

**⚠️ CRITICAL**: nenhuma tarefa de user story começa antes de T005 registrar o resultado do cenário 0.

- [X] T002 Implementar `void DumpInventoryUniqueIDs(std::string_view reason)` em `src/State/ChosenBow.cpp` e declarar
  em `include/State/ChosenBow.h`: percorrer `player->GetInventoryChanges()->entryList`, para cada `InventoryEntryData`
  e cada `ExtraDataList` com `RE::ExtraUniqueID` emitir
  `[UniqueID] item form=<FormID hex> name='<GetDisplayName>' owner=<baseID hex> uid=<uniqueID>`, antes
  `[UniqueID] dump begin reason=<reason> count=<n>` e depois `[UniqueID] dump end duplicates=<n>`, onde `duplicates` é o
  número de pares (owner, uid) que aparecem mais de uma vez. Tudo via `BOW_DEBUG_LOG`; na release a função não pode
  emitir nada nem percorrer o inventário (corpo vazio quando `INTEGRATEDBOW_DEBUG` não está definido)
  (contracts/debug-log.md, "Lista de marcas do inventário")
- [X] T003 Chamar `BowState::DumpInventoryUniqueIDs("load")` em `src/plugin.cpp` no tratamento de `kPostLoadGame`, logo
  depois de `BowState::EnsureChosenBowInInventory()` (bloco que chama `BowState::LoadChosenBow(bow, prefs.bowUniqueID)`),
  e `BowState::DumpInventoryUniqueIDs("enter")` em `src/input/ModeController.cpp` no início de
  `BowModeController::EnterBowMode`, antes do `EquipObject` do arco (linha ~481) (depende de T002)
- [X] T004 Compilar debug e release com o helper (`-Preset debug`, depois `-Preset release`), conferir 0 erros e 0
  avisos `warning C` nos logs do build, e deixar a **debug** instalada no MO2 (copiar manualmente se o Ninja não
  recompilar) (depende de T003)
- [X] T005 (usuário) Rodar o **cenário 0** do quickstart.md com o save afetado e registrar em "Validação": o `uid` e o
  `owner` do "Ancient Text", o `uid` e o `owner` do "Long Bow" e o valor de `duplicates`. **Portão**: se o livro e o arco
  não compartilharem o `uid`, parar e voltar ao research.md (R1) antes de qualquer outra tarefa. Se compartilharem,
  registrar o `owner` do livro como o dono a usar em T007 (esperado `0x00000014`)

**Checkpoint**: causa confirmada e dono do jogo conhecido. As user stories podem começar.

---

## Phase 3: User Story 1 - Ativar o arco sem efeitos em outros mods (Priority: P1) 🎯 MVP

**Goal**: um arco escolhido **sem marca** recebe uma marca única no inventário, e entrar ou sair do modo arco não
dispara scripts de outros itens.

**Independent Test**: em um save sem arco escolhido, com o livro do Perk Point Book no inventário, escolher um arco e
ativar e desativar o modo arco 20 vezes: "How many perk points?" nunca aparece (quickstart.md, cenário 1; SC-001).

### Implementation for User Story 1

- [X] T006 [US1] Implementar em `src/State/ChosenBow.cpp` (namespace anônimo) `bool IsUniqueIDValid(RE::ExtraDataList const* extra, RE::ExtraUniqueID const* xid)`:
  retorna falso se `xid->baseID == 0` (data-model.md: "Dono 0 = marca legada criada pelo mod antigo") ou se o par
  (`baseID`, `uniqueID`) aparece em **outra** `ExtraDataList` de qualquer item de
  `player->GetInventoryChanges()->entryList` (data-model.md, Validação: "Uma marca é válida se dono ≠ 0 e o par (dono,
  número) não aparece em outra cópia do inventário do jogador"); só leitura, nunca altera outros itens
  (contracts/item-unique-id.md, item 4)
- [X] T007 [US1] Reescrever `EnsureExtraUniqueID` (`src/State/ChosenBow.cpp:369`) e remover `ComputeNextUniqueID`
  (`src/State/ChosenBow.cpp:325`): se a `ExtraDataList` já tem `ExtraUniqueID` e `IsUniqueIDValid` é verdadeiro,
  reutilizá-la e logar `[UniqueID] chosen bow form=<hex> action=reused owner=<hex> uid=<n>`; se não tem marca, obter
  `player->GetInventoryChanges()`, pedir o número a `changes->GetNextUniqueID()` (data-model.md: "MUST vir de
  `InventoryChanges::GetNextUniqueID()` do inventário do jogador") e criar `new RE::ExtraUniqueID(<dono de T005>, número)`
  (dono esperado `player->GetFormID()` = `0x00000014`; data-model.md: "MUST seguir a convenção do jogo observada em R1"),
  adicioná-la com `extra->Add(...)` e logar `action=created`; se `GetInventoryChanges()` for nulo, não criar marca e
  retornar `nullptr` (data-model.md, Validação: o arco continua utilizável sem marca). Deixar o caso "marca existente
  inválida" retornando a marca existente sem mudança, com um comentário apontando para T010 (depende de T005, T006)
- [X] T008 [P] [US1] Adicionar em `src/input/ModeController.cpp` uma linha
  `[Equip] <enter|exit> equip|unequip form=<hex> name='<nome>' extra=<ponteiro> uid=<n ou 0>` (`BOW_DEBUG_LOG`) antes de
  cada `EquipObject`/`UnequipObject` feito por `EnterBowMode` (linhas ~481 e ~497) e `ExitBowMode`
  (contracts/debug-log.md, "Itens equipados e desequipados pelo mod"; FR-007)
- [X] T009 [P] [US1] Adicionar a mesma linha `[Equip] restore ...` (`BOW_DEBUG_LOG`) antes de cada
  `EquipObject`/`UnequipObject` em `src/State/LoadoutRestore.cpp`: `ReequipPrevExtraEquipped` (~79),
  `ApplyHiddenItemsPatch` (~109) e `RestorePrevWeaponsAndAmmo` (~150, ~169, ~173, ~177, ~179); usar um helper local para
  montar a linha e não repetir código
- [ ] T010 [US1] Compilar debug e release sem erros nem avisos `warning C`, instalar a debug no MO2 e rodar o
  **cenário 1** do quickstart.md (usuário): registrar em "Validação" a linha `action=created`, os `duplicates` dos dumps e
  quantas vezes a janela do Perk Point Book abriu em 20 ativações e 20 desativações (esperado 0) (depende de T007, T008,
  T009)

**Checkpoint**: arcos novos não disparam outros mods. O save afetado ainda dispara (a marca dele é legada): isso é a US2.

---

## Phase 4: User Story 2 - Saves e configurações já afetados são corrigidos sozinhos (Priority: P1)

**Goal**: a marca legada da cópia escolhida (dono 0 ou par repetido) é trocada por uma marca válida na mesma
`ExtraDataList`, e o novo número é persistido, sem ação do jogador.

**Independent Test**: carregar a cópia do save afetado e ativar o modo arco: a janela não abre, o log mostra
`action=repaired`, e o mesmo "Long Bow" continua escolhido (quickstart.md, cenário 2; SC-002).

### Implementation for User Story 2

- [X] T011 [US2] Completar `EnsureExtraUniqueID` em `src/State/ChosenBow.cpp`: quando a marca existente é inválida
  (`IsUniqueIDValid` falso), guardar `baseID`/`uniqueID` antigos, removê-la com `extra->Remove(oldXid)`
  (`ExtraDataList::Remove<RE::ExtraUniqueID>`), criar a nova como em T007 **na mesma** `ExtraDataList` (data-model.md:
  "O reparo MUST manter o mesmo ponteiro (a condição do DIII compara por ele)") e logar
  `[UniqueID] chosen bow ... action=repaired owner=<hex> uid=<n> old_owner=<hex> old_uid=<n> reason=<owner0|duplicate>`;
  nunca tocar a marca de outro item (contracts/item-unique-id.md, item 4) (depende de T007)
- [X] T012 [US2] Fazer toda resolução da cópia escolhida passar por `EnsureExtraUniqueID` em `src/State/ChosenBow.cpp`
  (research R4): em `LoadChosenBow` (~579) chamar `EnsureExtraUniqueID` sempre, em vez de usar `GetExtraUniqueID`
  primeiro; em `EnsureChosenBowInInventory` nos caminhos `foundExact` (~726) e `foundAnyExtra` (~731–739) e em
  `SetChosenBow` (~838); em todos, se o número resultante for diferente de `cfg.chosenBowUniqueID`, gravar o novo com
  `cfg.chosenBowUniqueID.store(...)` e `cfg.Save()` (data-model.md, Transições: "marca antiga removida;
  `chosenBowUniqueID` = novo número; ini salvo"). O `SaveBowDB` não muda: ele recebe o número no próximo save por
  `ReadPrefsFromConfig` em `src/plugin.cpp` (depende de T011)
- [ ] T013 [US2] Compilar debug e release sem erros nem avisos `warning C`, instalar a debug e rodar o **cenário 2** do
  quickstart.md (usuário) com a cópia do save de T001: registrar em "Validação" a linha `action=repaired` (com
  `old_uid` e `reason`), o `duplicates=0` do dump `enter` seguinte, se o ícone do DIII continua no mesmo arco e o
  `action=reused` depois de salvar e carregar (depende de T012)

**Checkpoint**: US1 e US2 funcionam: arcos novos e saves antigos não disparam outros mods.

---

## Phase 5: User Story 3 - O arco escolhido continua reconhecido (Priority: P2)

**Goal**: com duas cópias do mesmo arco, a escolhida continua sendo a equipada entre sessões, com as marcas novas.

**Independent Test**: com duas cópias do mesmo arco (uma melhorada na forja), escolher a melhorada e fazer 5 ciclos de
salvar, sair e carregar: o modo arco equipa a melhorada nos 5 (quickstart.md, cenário 3; SC-003).

### Implementation for User Story 3

- [X] T014 [US3] Revisar `FindLiveExtraByUniqueID` (`src/State/ChosenBow.cpp:449`) e o fallback de `LoadChosenBow`
  (~562–575) com as marcas novas: a busca continua por número entre as cópias do próprio arco, o que basta porque o
  número agora é único no inventário; garantir que, quando a busca falha (número salvo não existe mais), o log
  `LoadChosenBow uniqueID lookup failed` aparece e o fallback não cria uma marca para a cópia errada sem logar
  `action=created` com o `form` da cópia escolhida. Registrar em "Validação" se foi preciso mudar código (depende de T012)
- [ ] T015 [US3] (usuário) Rodar o **cenário 3** do quickstart.md com a build debug e registrar em "Validação" quantos
  dos 5 ciclos equiparam a cópia escolhida (esperado 5) (depende de T014)

**Checkpoint**: as três user stories funcionam de forma independente.

---

## Phase 6: Polish & Cross-Cutting Concerns

**Purpose**: edições, release e registro.

- [X] T016 Conferir que nenhuma mudança desta feature tem código por edição (`REL::Module::IsAE`, `IsSE`,
  `RELOCATION_ID`, `VariantOffset` novos) em `src/State/ChosenBow.cpp`, `src/input/ModeController.cpp`,
  `src/State/LoadoutRestore.cpp` e `src/plugin.cpp` (FR-008; plan.md, Constitution Check)
- [ ] T017 (usuário) Rodar os cenários 1 e 3 do quickstart.md no **Skyrim SE 1.5.97** com a mesma DLL debug e
  registrar em "Validação" (cenário 4; SC-005)
- [ ] T018 Compilar a release por último, instalar no MO2 e conferir que `build\release\INTEGRATEDBOW.dll` não contém
  as strings `[UniqueID]` nem `[Equip]` (busca de bytes na DLL); (usuário) repetir o cenário 1 com a release e conferir
  que o log não tem essas linhas (cenário 5)
- [ ] T019 Preencher a seção "Validação" deste arquivo com os resultados de T005, T010, T013, T015, T017 e T018 e uma
  tabela FR/SC → tarefa → resultado; registrar como pendência separada o retorno `void` do
  `UnequipObjectHook::thunk` em `src/Hooks.cpp` (research R8); mudar o **Status** de `specs/002-fix-bow-triggers-other-mods/spec.md`
  para "Implemented" quando todos os cenários passarem

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: T001 antes de qualquer teste no jogo (T005 em diante).
- **Foundational (Phase 2)**: T002 → T003 → T004 → T005. **Bloqueia todas as user stories**: o portão de T005 decide se
  a correção planejada vale.
- **US1 (Phase 3)**: depois de T005. T006 → T007; T008 e T009 em paralelo com T006/T007; T010 por último.
- **US2 (Phase 4)**: depende de T007 (reaproveita a criação de marca). T011 → T012 → T013.
- **US3 (Phase 5)**: depende de T012 (resolução unificada). T014 → T015.
- **Polish (Phase 6)**: depois das user stories desejadas.

### User Story Dependencies

- **US1 (P1)**: só depende da fase 2. É o MVP: corrige o defeito para arcos escolhidos a partir de agora.
- **US2 (P1)**: depende do código de criação da US1 (T007), mas é testável sozinha com o save afetado.
- **US3 (P2)**: depende da resolução unificada da US2 (T012); é principalmente uma verificação.

### Within Each User Story

- Lógica de validação (T006) antes da criação (T007) antes do reparo (T011) antes da unificação dos caminhos (T012).
- Build e cenário no jogo fecham cada story.
- `src/State/ChosenBow.cpp` concentra T002, T006, T007, T011, T012 e T014: essas tarefas são sequenciais entre si.

### Parallel Opportunities

- T008 (`src/input/ModeController.cpp`) e T009 (`src/State/LoadoutRestore.cpp`) não dependem uma da outra nem de
  T006/T007 e podem ser feitas juntas.
- T016 (revisão) pode rodar enquanto o usuário faz T017.

---

## Parallel Example: User Story 1

```text
# Depois de T005, em paralelo:
Task: "T006 IsUniqueIDValid em src/State/ChosenBow.cpp" (seguida de T007 no mesmo arquivo)
Task: "T008 linhas [Equip] em src/input/ModeController.cpp"
Task: "T009 linhas [Equip] em src/State/LoadoutRestore.cpp"
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. T001 (backup) e Phase 2 (diagnóstico + portão).
2. Phase 3 (US1): arcos escolhidos a partir de agora recebem marca única.
3. **PARAR e VALIDAR**: cenário 1. O defeito some para escolhas novas; o save de 2026-12-08 ainda dispara até a US2.

### Incremental Delivery

1. Diagnóstico → causa confirmada.
2. US1 → cenário 1 → commit.
3. US2 → cenário 2 → commit (agora o save afetado também se corrige).
4. US3 → cenário 3.
5. Polish → SE, release, registro.

---

## Validação

*Preencher durante a implementação (T005, T010, T013, T015, T017, T018, T019).*

### Fase 2 (diagnóstico), 2026-12-08

- **T002**: `BowState::DumpInventoryUniqueIDs(reason)` em `src/State/ChosenBow.cpp`, declarada em
  `include/State/ChosenBow.h`. Na release o corpo é vazio (`#ifdef INTEGRATEDBOW_DEBUG`).
- **T003**: chamada em `src/input/ModeController.cpp` no início de `EnterBowMode` (`"enter"`) e em `src/plugin.cpp` no
  fim do tratamento de `kPostLoadGame`, logo antes de `RefreshDIIIIcons()` (`"load"`). **Desvio da tarefa**: em vez de
  logo depois de `EnsureChosenBowInInventory`, a chamada fica no fim do bloco para rodar em todo carregamento, inclusive
  em saves sem arco escolhido ou sem entrada no `SaveBowDB`.
- **T004**: release e debug com 0 erros e 0 avisos `warning C`. A string `[UniqueID] dump begin` está na DLL debug e não
  está na release. DLL e PDB debug copiados para `D:\ModdingSkyrim\MO2\mods\INTEGRATEDBOW\SKSE\Plugins` (22:27:59).
- **T001**: sem confirmação do usuário de que o backup do save afetado foi feito. Fazer antes do cenário 2 (T013).

### T005 (cenário 0), 2026-12-09 10:35–10:38: **portão aprovado**

Log `INTEGRATEDBOW.log` da sessão. O teste foi feito escolhendo um arco na hora (`SetChosenBow` às 10:37:07, arco ainda
sem entrada de inventário), não carregando o save de 2026-12-08: não houve dump `reason=load`, porque o carregamento
não passou pelo `SaveBowDB`.

| Dump `enter` | Ancient Text | Long Bow | `duplicates` (por par) |
| --- | --- | --- | --- |
| 10:37:09 (1ª ativação) | `owner=00000014 uid=1` | sem marca ainda | 0 |
| 10:37:28 e 10:37:36 | `owner=00000014 uid=1` | `owner=00000000 uid=1` | 0 |

- **Causa confirmada**: o livro e o arco marcado pelo mod usam o mesmo número, 1. O arco ficou com dono 0, como previsto
  em R1.
- **Dono a usar (R2)**: `0x00000014`, o jogador.
- **Achado**: o `duplicates` por par (dono, número) não detecta a colisão, porque os donos diferem. O critério foi
  mudado para o **número** dentro do inventário em research R3, data-model e contratos, no `DumpInventoryUniqueIDs` e na
  validação da marca.
- O Papyrus está com log desligado (`bEnableLogging=0` no `Skyrim.ini` do perfil `Default`), então não há registro do
  script do livro para cruzar.

### US1 + US2 + US3 (código), 2026-12-09

- **T006**: `IsUniqueIDUsedElsewhere` e `InvalidUniqueIDReason` em `src/State/ChosenBow.cpp`, sobre um helper
  `ForEachInventoryMark` também usado pelo dump. **Desvio**: inválida = dono 0 (`owner0`) ou **número** repetido em outra
  `ExtraDataList` do inventário (`duplicate`), conforme o achado de T005, e não par repetido.
- **T007**: `ComputeNextUniqueID` removida. `EnsureExtraUniqueID` reutiliza marca válida (`action=reused`) ou cria
  `new RE::ExtraUniqueID(player->GetFormID(), changes->GetNextUniqueID())` (`action=created`). Sem
  `InventoryChanges`, não cria e tenta de novo na próxima resolução.
- **T008 / T009**: `BowState::LogEquipCall(phase, equip, object, extra)` (só debug) chamado antes de cada
  `EquipObject`/`UnequipObject` do `EnterBowMode` (2) e do `LoadoutRestore.cpp` (7: `ReequipPrevExtraEquipped`,
  `ApplyHiddenItemsPatch` como `enter`/`unequip`, e `RestorePrevWeaponsAndAmmo`). O `ExitBowMode` não equipa nada
  diretamente: ele delega para `RestorePrevWeaponsAndAmmo`.
- **T011**: **desvio**: a marca legada é **regravada no lugar** (dono e número novos na mesma `ExtraUniqueID`) em vez
  de removida e recriada. Mesmo efeito, sem alocar nem liberar memória (`ExtraDataList::Remove` da NG não libera o
  objeto). Log `action=repaired ... old_owner old_uid reason`.
- **T012**: helper `ResolveUniqueID` usado em `LoadChosenBow`, `EnsureChosenBowInInventory` (`foundExact`,
  `foundAnyExtra` e o caminho do arco sem `ExtraDataList`) e `SetChosenBow`. O caminho `foundExact` (cópia já conhecida,
  o de toda ativação) antes não olhava a marca; agora repara e salva `chosenBowUniqueID` se o número mudou.
- **T014**: sem mudança de código. `FindLiveExtraByUniqueID` procura o número entre as cópias do próprio arco, o que
  continua correto (inclusive para saves antigos, cuja numeração por arco era distinta entre cópias do mesmo arco).
  Quando a busca falha, `LoadChosenBow` cai em `EnsureInstanceExtraForBase` e `ResolveUniqueID` registra `action=created`
  com o `form` da cópia.
- **T016**: `git diff` sem `IsAE`/`IsSE`/`IsVR`/`RELOCATION_ID`/`VariantOffset`/`VariantID` novos.
- **Build**: release e debug com 0 erros e 0 avisos `warning C` (dois `C4189` da release, por variáveis usadas só no log,
  foram corrigidos com `[[maybe_unused]]`). `[UniqueID]` e `[Equip]` só na DLL debug. Debug instalada no MO2
  (2026-12-09 11:11:16).
- **T010 / T013 / T015**: build feito; falta o usuário rodar os cenários 1, 2 e 3.

---

## Notes

- Tarefas **(usuário)** dependem do jogo; registrar o resultado aqui antes de marcar `[X]`.
- Commitar só quando o usuário pedir.
- Se T005 refutar a causa, as fases 3 a 5 deixam de valer como estão: voltar ao `/speckit-plan`.
