# Contract: Integrações externas que a migração deve preservar

Todas as interfaces abaixo já existem e **não podem mudar** com a troca da CommonLib.

## 1. Dynamic Inventory Icon Injector (DIII), opcional

- **Canal**: SKSE messaging, listener registrado para o sender `"DynamicInventoryIconInjector"`, mensagem
  `kMessage_GetAPI = 0xD111` com `data = DIII::IAPI*` ([include/DIII_API.h](../../include/DIII_API.h)).
- **Registro**: `IAPI::RegisterCondition(name, builder)` para:
  - `integratedBowSelected` → `SelectedBowCondition`;
  - `integratedArrowSelected` → `SelectedArrowCondition`.
- **ABI**: `ICondition::Match(RE::InventoryEntryData*)`, `ConditionBuilder(const Json::Value&, RE::FormType)`. Os tipos
  `RE::` são passados só por ponteiro ou enum, e o layout de `InventoryEntryData` é igual em SE/AE.
- **Quando o DIII está ausente**: nenhum erro; o mod funciona sem ícones.

## 2. SKSE Menu Framework, opcional

- Header [include/SKSEMenuFramework.h](../../include/SKSEMenuFramework.h). Só usa `RE::InputEvent*` por ponteiro.
- **Quando está ausente**: o mod funciona com a configuração do INI.

## 3. Arquivos no disco

| Arquivo | Local | Contrato |
| --- | --- | --- |
| `SaveBows.json` | pasta da DLL | Formato descrito em [data-model.md §3](../data-model.md#3-preferências-por-save-inalterado) |
| INI de configuração | pasta da DLL | Chaves descritas em [data-model.md §4](../data-model.md#4-configuração-ini-inalterado) |
| Log do plugin | `My Games/<edição>/SKSE/` | Novo: linha com a edição detectada; no VR, linha de recusa |
