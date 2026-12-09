# Implementation Plan: Ativar o arco não pode disparar outros mods

**Branch**: `002-fix-bow-triggers-other-mods` | **Date**: 2026-12-08 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `/specs/002-fix-bow-triggers-other-mods/spec.md`

## Summary

Ao ativar o modo arco, o jogo abre a janela do Perk Point Book porque o evento "equipado" do arco chega ao script do
livro desse mod. A causa provável (research R1) é a marca de identificação que o INTEGRATEDBOW cria para reconhecer a
cópia escolhida do arco: o número é calculado só entre as cópias do próprio arco (o primeiro é sempre 1), o dono fica 0
e o contador do inventário do jogo nunca é consultado. Assim, a marca repete a do livro, que o jogo numerou com o
contador.

Abordagem:

1. **Diagnóstico primeiro**: na build debug, listar as marcas do inventário para confirmar a colisão e descobrir o dono
   que o jogo usa (R1, R5).
2. **Marca correta**: criar a marca com `InventoryChanges::GetNextUniqueID()` e o dono do jogo, reutilizando marcas
   válidas (R2, R3).
3. **Reparo automático**: substituir marcas legadas (dono 0 ou número repetido) na mesma `ExtraDataList`, atualizando a
   configuração (R4).
4. **Log de equipamento** na build debug para diagnósticos futuros (R5).

## Technical Context

**Language/Version**: C++23, MSVC 19.52 (Visual Studio 18 Community)

**Primary Dependencies**: CommonLibSSE NG v19.0.0 (`extern/CommonLibVR-ng`), SKSE64, spdlog, nlohmann-json, vcpkg
(triplet `x64-windows-static-md`)

**Storage**: `IntegratedBow.ini` (`chosenBowFormID`, `chosenBowUniqueID`); `SaveBowDB` (JSON por save, `bowUniqueID`);
a própria marca no save do jogo. Nenhum formato muda (data-model.md).

**Testing**: não há testes automatizados no projeto (nem infraestrutura para rodar código do jogo fora dele). Validação
pela build debug, pelo log e pelos cenários no jogo do [quickstart.md](quickstart.md). O build release e debug sem erros
é o portão de compilação.

**Target Platform**: Windows x64; Skyrim SE 1.5.97 e AE 1.6.x (sessão de referência: runtime 1.7.104), uma DLL; VR
recusado (spec 001).

**Project Type**: plugin SKSE (DLL nativa carregada pelo jogo)

**Performance Goals**: a verificação de validade (R3) percorre o inventário do jogador uma vez por resolução da cópia
escolhida (ao carregar, ao escolher, ao ativar). Custo desprezível na ativação, que hoje já percorre o inventário em
`EnsureChosenBowInInventory`.

**Constraints**: nunca escrever na marca de outro item (contrato, item 4); manter o ponteiro da `ExtraDataList` da cópia
escolhida (condição do DIII); diagnóstico só na build debug.

**Scale/Scope**: alterações concentradas em `src/State/ChosenBow.cpp` (marca, reparo e diagnóstico de marcas) e em
`src/input/ModeController.cpp` + `src/State/LoadoutRestore.cpp` (log de equipamento). Sem arquivos novos de módulo, sem
mudança de interface pública além de, no máximo, uma função de diagnóstico em `include/State/ChosenBow.h`.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

A constituição do projeto (`.specify/memory/constitution.md`) ainda é o modelo sem preenchimento: não há princípios nem
portões ratificados. **Resultado: PASS (sem portões aplicáveis)**, antes e depois do design. Recomendação fora desta
feature: preencher a constituição com `/speckit-constitution`.

Restrições herdadas da spec 001 e respeitadas por este plano: uma DLL para SE e AE sem código por edição (FR-008 desta
spec), headers próprios em `include/` e código em `src/`, includes a partir da raiz.

## Project Structure

### Documentation (this feature)

```text
specs/002-fix-bow-triggers-other-mods/
├── spec.md
├── plan.md              # este arquivo
├── research.md          # Fase 0: causa, decisões R1–R8
├── data-model.md        # Fase 1: marca, arco escolhido, persistência, estados
├── quickstart.md        # Fase 1: cenários de validação no jogo
├── contracts/
│   ├── item-unique-id.md  # garantias sobre marcas no inventário
│   └── debug-log.md       # linhas de diagnóstico usadas na validação
├── checklists/
│   └── requirements.md
└── tasks.md             # Fase 2 (/speckit-tasks; não criado aqui)
```

### Source Code (repository root)

```text
include/
└── State/
    └── ChosenBow.h          # (talvez) declarar o dump de marcas para chamar do ModeController
src/
├── State/
│   ├── ChosenBow.cpp        # R2/R3/R4: substituir ComputeNextUniqueID/EnsureExtraUniqueID por
│   │                        #   criação via GetNextUniqueID, validação e reparo; R1/R5: dump de marcas
│   └── LoadoutRestore.cpp   # R5: log das chamadas de equipar/desequipar na restauração
└── input/
    └── ModeController.cpp   # R5: log de equipar/desequipar em EnterBowMode/ExitBowMode; dump ao entrar
```

**Structure Decision**: projeto único existente (`include/` + `src/` + `extern/`). A correção fica no módulo `State`,
dono do arco escolhido; o log de equipamento fica onde as chamadas de equipar já estão.

## Fases de implementação (para /speckit-tasks)

1. **Diagnóstico** (R1, R5): dump de marcas na build debug ao carregar e ao entrar no modo arco. Compilar debug e
   rodar o cenário 0 do quickstart. **Portão**: o livro e o arco aparecem com o mesmo número; anotar o dono. Se não
   aparecerem, parar e voltar à pesquisa.
2. **Marca correta** (R2, R3): criação via `GetNextUniqueID` com o dono observado; validação (dono ≠ 0 e par único);
   reutilização de marcas válidas.
3. **Reparo** (R4): troca de marca legada na mesma `ExtraDataList` em `LoadChosenBow`, `EnsureChosenBowInInventory` e
   `SetChosenBow`; atualizar e salvar `chosenBowUniqueID`.
4. **Log de equipamento** (R5).
5. **Validação**: build release e debug sem erros; cenários 1 a 5 do quickstart.

## Riscos

| Risco | Mitigação |
| --- | --- |
| A causa não é a colisão de marcas | Portão da fase 1: o cenário 0 confirma antes de qualquer mudança de comportamento. |
| Marca criada à mão não é reconhecida pelo jogo como as dele | Dono copiado do que o jogo usa (cenário 0); plano B: `InventoryChanges::SetUniqueID` (R2). |
| Reparo muda a cópia escolhida | Reparo na mesma `ExtraDataList`; cenário 2 confere o ícone e a cópia. |
| Saves já salvos com a marca antiga sem reparo | Reparo idempotente em toda resolução (R4). |

## Complexity Tracking

Sem violações a justificar (não há portões na constituição).
