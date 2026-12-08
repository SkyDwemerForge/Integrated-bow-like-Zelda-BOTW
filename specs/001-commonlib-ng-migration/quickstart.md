# Quickstart: validação da migração para a CommonLibSSE NG

**Feature**: [spec.md](./spec.md) | **Plan**: [plan.md](./plan.md)

Roteiro para provar que a migração funciona de ponta a ponta. Cada cenário aponta o requisito ou critério de sucesso
que valida.

## Pré-requisitos

- Visual Studio 18 (C++), usando o CMake e o Ninja embutidos, a partir de um Developer Shell x64. Depois de
  `Enter-VsDevShell`, restaurar `VCPKG_ROOT=D:cpkg`, porque o shell troca pelo vcpkg embutido no VS.
- Rede no **primeiro** configure: a NG baixa `commonlib-shared` e `hde64` via FetchContent (research R2).
- Instalações de teste:
  - Skyrim **SE 1.5.97** + SKSE64 2.0.20 + Address Library (SE);
  - Skyrim **AE 1.6.x** (o mais recente disponível) + SKSE64 compatível + Address Library (AE);
  - opcionais: Dynamic Inventory Icon Injector, SKSE Menu Framework;
  - opcional para o cenário 6: Skyrim VR + SKSEVR.
- Um save de AE criado com a **versão anterior (po3)** do mod, com arco e flecha escolhidos. Guardar uma cópia do
  `SaveBows.json` correspondente.

## 1. Build limpo: release, depois debug (US3, FR-010, FR-012, SC-004, SC-007)

```powershell
git clone <repo> ib-ng-test; cd ib-ng-test
git submodule update --init --recursive
cmake --preset release; cmake --build build/release
cmake --preset debug;   cmake --build build/debug
```

**Esperado**: as duas builds terminam sem erros e cada uma gera um único `INTEGRATEDBOW.dll`. Se `SKYRIM_MODS_FOLDER`
estiver definido, a DLL é copiada para `<mods>/INTEGRATEDBOW/SKSE/Plugins/`.

## 2. Exports e ausência de código por edição (FR-007, FR-009, SC-006)

```powershell
dumpbin /exports build/release/INTEGRATEDBOW.dll | Select-String SKSEPlugin
git grep -nE "SKYRIM_SUPPORT_AE|ENABLE_SKYRIM_|EXCLUSIVE_SKYRIM|RUNTIME_SSE_LATEST|SKSEPlugin_Query" -- src include
find src -name "*.h" -o -name "*.hpp"; find include -name "*.cpp"   # layout FR-012: ambos vazios
```

**Esperado**:
- os exports são exatamente `SKSEPlugin_Load`, `SKSEPlugin_Query` e `SKSEPlugin_Version`
  ([contrato](./contracts/skse-plugin-exports.md));
- o `git grep` e os dois `find` não retornam nada;
- `extern/CommonLibSSE` (po3) não existe mais, e `.gitmodules` aponta só para a NG.

## 3. AE: regressão completa (US1, FR-004, FR-005, SC-001, SC-003)

Instalar a DLL **release** no AE e carregar o save antigo.

| # | Ação | Esperado |
| --- | --- | --- |
| 3.1 | Abrir o log do plugin em `My Games/Skyrim Special Edition/SKSE/` | Linha `Runtime 1.6.x (AE)` |
| 3.2 | Carregar o save antigo | Mesmo arco (mesma instância, se houver duplicatas) e mesma flecha escolhidos |
| 3.3 | Combo de teclado configurado | O arco escolhido é equipado com a flecha preferida |
| 3.4 | Combo do controle | Igual ao 3.3 |
| 3.5 | Sair do modo arco | O equipamento anterior (armas, magias, escudo) é restaurado |
| 3.6 | Disparar flechas segurando e soltando o ataque | Mesmo comportamento da versão po3 (entrada sintética) |
| 3.7 | Tentar ativar o modo sentado, montado, sangrando ou em diálogo | O combo é bloqueado como antes (InputGate) |
| 3.8 | Abrir o menu do mod (SKSE Menu Framework) e alterar uma opção | A alteração é aplicada e persiste após reiniciar |
| 3.9 | Salvar, sair, recarregar | As escolhas persistem; `SaveBows.json` mantém o mesmo formato |
| 3.10 | Ligar os patches do INI um a um | Cada patch se comporta como na versão po3 |

## 4. Ícones do DIII (FR-006)

Com o DIII instalado, abrir o inventário.
**Esperado**: o arco e a flecha escolhidos mostram o ícone personalizado, e o log registra
`[DIII] RegisterCondition bow=true arrow=true`.
Sem o DIII: nenhum erro, apenas sem ícones.

## 5. SE com o **mesmo arquivo** (US2, FR-002, SC-001, SC-002)

Copiar **o mesmo `INTEGRATEDBOW.dll`** do cenário 3, sem recompilar, para a instalação SE 1.5.97.
**Esperado**:
- o log mostra `Runtime 1.5.97 (SE)`;
- os passos 3.2–3.10 se comportam igual ao AE (usar um save novo do SE para o 3.2);
- o log do SKSE (`skse64.log`) lista o plugin como carregado.

## 6. VR recusado (FR-003), opcional

Instalar a DLL no Skyrim VR.
**Esperado**:
- o jogo inicia sem travar;
- o log em `My Games/Skyrim VR/SKSE/` contém a linha de recusa;
- o `skse64_vr.log` mostra que o plugin falhou ao carregar.

## 7. Estabilidade (SC-005)

Jogar 30 minutos em cada edição (SE e AE), usando o modo arco com frequência.
**Esperado**: zero CTDs atribuíveis ao mod. Se houver crash, conferir o log do crash logger buscando `INTEGRATEDBOW`.
