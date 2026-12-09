# Data Model: Migração da CommonLibSSE (po3) para a CommonLibSSE NG

**Feature**: [spec.md](./spec.md) | **Date**: 2026-12-07

Esta feature não cria dados novos. O modelo abaixo registra as entidades que a migração **não pode alterar** (FR-005,
FR-006) e a única entidade nova de runtime, a edição detectada.

## 1. Declaração do plugin (exportada ao SKSE)

Gerada pelo `add_commonlibsse_plugin` (research R2). Contrato completo:
[contracts/skse-plugin-exports.md](./contracts/skse-plugin-exports.md).

| Campo | Valor | Origem |
| --- | --- | --- |
| Name | `INTEGRATEDBOW` | `NAME` no CMake |
| Author | `LoliManiaco` | `AUTHOR` no CMake |
| Version | `1.5.0.0` | `project(INTEGRATEDBOW VERSION 1.5)` |
| RuntimeCompatibility | `VersionIndependence::AddressLibrary` | `USE_ADDRESS_LIBRARY` |
| StructCompatibility | `Independent` | padrão (sem `STRUCT_DEPENDENT`) |

**Mudança em relação a hoje**: hoje a compatibilidade é `{ RUNTIME_SSE_LATEST }` (AE mais recente) com
`UsesNoStructs()`. Passa a valer para qualquer versão coberta pelo Address Library.

## 2. Edição do jogo em execução (runtime)

| Atributo | Tipo | Regra |
| --- | --- | --- |
| runtimeVersion | `REL::Version` | Lida de `LoadInterface::RuntimeVersion()` antes do `Init` |
| edition | `SE` \| `AE` \| *(VR recusado)* | `< 1.5.0` → VR → recusar (R5). Depois do `Init`: `REL::Module::IsAE()` ? AE : SE |

**Transições** (carregamento do plugin):

```text
SKSE chama Load
  ├─ runtimeVersion < 1.5.0 (VR) ──► loga "VR não suportado" ──► return false   [estado final: NÃO CARREGADO]
  └─ caso contrário ──► SKSE::Init ──► loga "Runtime X (SE|AE)" ──► fluxo normal [estado final: CARREGADO]
```

## 3. Preferências por save (inalterado)

Arquivo `SaveBows.json` ao lado da DLL ([src/persistence/SaveBowDB.h](../../src/persistence/SaveBowDB.h)).

| Campo | Tipo | Significado |
| --- | --- | --- |
| *(chave)* | string normalizada | Identificador do save |
| `bow` | uint32 | FormID do arco escolhido |
| `bowUniqueID` | uint16 | `ExtraUniqueID` da instância do arco |
| `arrow` | uint32 | FormID da flecha preferida |

**Regra de validação**: um arquivo gravado pela versão po3 deve ser lido sem conversão, e um arquivo gravado pela versão
NG deve ser idêntico em formato (SC-003).

## 4. Configuração INI (inalterado)

Chaves como `[Input] ScanCode1..3` e `[Patches] HideEquippedFromJsonPatch, BlockPatch, SkipEquipBowAnimationPatch, ...`
([src/config/Config.cpp](../../src/config/Config.cpp)). Nenhuma chave é adicionada, removida ou renomeada.

## 5. Condições registradas no DIII (inalterado)

| Nome da condição | Classe | Regra |
| --- | --- | --- |
| `integratedBowSelected` | `IntegratedBow::SelectedBowCondition` | Instância do inventário == arco escolhido (base + ExtraDataList) |
| `integratedArrowSelected` | `IntegratedBow::SelectedArrowCondition` | Item == flecha preferida |

Contrato: [contracts/external-integrations.md](./contracts/external-integrations.md).
