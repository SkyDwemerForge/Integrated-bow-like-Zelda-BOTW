# Contract: Exports do plugin para o SKSE

**Consumidores**: SKSE64 2.0.x (SE 1.5.97), SKSE64 2.1+/2.2+ (AE 1.6.x), SKSEVR (VR 1.4.15, que deve ser recusado).

## Símbolos exportados pela DLL `INTEGRATEDBOW.dll`

| Símbolo | Quem lê | Origem após a migração | Comportamento obrigatório |
| --- | --- | --- | --- |
| `SKSEPlugin_Version` (`SKSE::PluginDeclaration`) | SKSE do AE | gerado por `add_commonlibsse_plugin` | Name `INTEGRATEDBOW`, Version `1.5.0.0`, Author `LoliManiaco`, `AddressLibrary`, `StructCompatibility::Independent` |
| `SKSEPlugin_Query` | SKSE do SE e SKSEVR | gerado por `add_commonlibsse_plugin` | Preenche `infoVersion`/`name`/`version` e retorna `true` |
| `SKSEPlugin_Load` | todos | `SKSE_PLUGIN_LOAD(...)` em [src/plugin.cpp](../../src/plugin.cpp) | Ver abaixo |

Nenhum outro `SKSEPlugin_*` pode ser exportado (em particular, nenhum `SKSEPlugin_Query` ou `SKSEPlugin_Version` escrito
à mão).

## Comportamento de `SKSEPlugin_Load`

1. **Pré-Init**: se `RuntimeVersion() < 1.5.0`, inicializa o logger, grava uma linha de erro dizendo que o VR não é
   suportado e retorna `false`. Não chama `SKSE::Init` nem instala hooks.
2. **Init**: `SKSE::Init(skse)` → logger → grava `Runtime <versão> (<SE|AE>)`.
3. **Fluxo atual**: config, strings, modo, combo e registro dos listeners (SKSE messaging + DIII). Sem mudança de
   comportamento.
4. Retorna `true`.

## Verificação

- `dumpbin /exports INTEGRATEDBOW.dll` lista exatamente `SKSEPlugin_Load`, `SKSEPlugin_Query` e `SKSEPlugin_Version`.
- O log do SKSE de cada edição mostra o plugin como carregado (SE/AE) ou como falha de carregamento (VR).
