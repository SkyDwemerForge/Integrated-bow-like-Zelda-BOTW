# Contract: entradas no inventário (popup aberto, retenção, Quick Choose)

**Requisitos**: FR-005, FR-009, FR-010, FR-012, FR-014, FR-015, FR-017 a FR-021 | **Research**: R4 a R7

Tudo roda no hook de PollInputDevices, no thread principal, nesta ordem por frame:

1. `UpdateBowInputState` (estado das teclas, como hoje).
2. `HandleCaptureEvents` (captura da aba Controls, agora com filtro de dispositivo).
3. Se o inventário está aberto, sem janela do SKSE Menu Framework e sem captura ativa:
   - **popup aberto** → §1 (filtro do popup);
   - **popup fechado** → §2 (retenção) e §3 (resolvedor).
4. `ProcessBowLogic`, `Hud::State::OnFrame`, `Popup::OnFrame` (publica o snapshot).
5. Reenvio de um evento da retenção (§2) e `FlushSyntheticInput`.

## §1. Popup aberto

Todos os eventos de botão, movimento do mouse e analógico são tirados da lista. Exceção: soltura (`value == 0`) de uma
tecla que não tem papel no popup passa para o menu.

| Entrada | Ação |
| --- | --- |
| Movimento do mouse | cursor += delta |
| Analógico esquerdo (`|eixo| > 0,15`) | cursor += eixo × 12 px (y invertido) |
| Mouse esquerdo (aperto) / controle A (aperto) | **escolher** no elemento sob o cursor; fora dos elementos e das dicas: **fechar** |
| Mouse direito (aperto) / controle B (aperto) | **limpar** o elemento sob o cursor; fora: nada |
| Esc (`0x01`, aperto) / controle Y (aperto) | **fechar** |
| Combo do popup completo (teclado ou controle) | **fechar** |

**Trava do modo arco** (FR-004a): com `!CanChangeChoice()` (modo arco ativo, entrando ou saindo), escolher e limpar
não fazem nada; "clique fora" e os outros fechamentos continuam valendo.

**Escolher** no elemento do arco: só se o item considerado é arco ou besta; no da flecha: só se é flecha ou virote.
Senão, nada. Escolher o arco que já é o escolhido: nada. Mudou o arco: `RefreshInventoryListIfOpen()`.

**Limpar** no arco: `ClearChosenBow`, e `RefreshInventoryListIfOpen()` se ela retornou `true`; na flecha:
`SetPreferredArrow(nullptr)`. Elemento já vazio: nada.

O cursor fica preso dentro da tela. Os botões A, B e Y são constantes de `PopupInput` (o Magics usa X para escolher;
ver research R5).

## §2. Retenção das teclas da hotkey (popup fechado)

Donos: `Activation.kb`, `Activation.gp`, `Popup.kb`, `Popup.gp`. Um código é "de hotkey" se está em algum desses
combos.

| Evento | Regra |
| --- | --- |
| Aperto novo de código que não é de hotkey | passa |
| Roda do mouse | passa, nunca retida |
| Aperto novo de código de hotkey, com um combo dono que o contém **já completo** | consumido |
| Aperto novo de código de hotkey, nenhum combo completo | retido na fila |
| Repetição (segurando) | segue o destino do aperto; nunca guardada |
| Soltura | segue o destino do aperto: retida vai para a fila; consumida é consumida; passada passa |

A cada frame:

1. Cada combo dono **completo** consome todos os eventos dos seus códigos na fila e na saída.
2. Os apertos na fila envelhecem `dt`.
3. Da frente da fila para a saída, em ordem: um aperto quando fez **0,3 s** ou a tecla foi solta; uma soltura na hora.
4. Um evento da saída é reenviado por frame, como evento sintético com o **dispositivo original**.

Fila e saída são descartadas ao fechar o inventário, ao abrir o popup e no "Apply changes".

## §3. Resolvedor de donos (popup fechado)

Por frame, `Popup` está completo se `Popup.kb` ou `Popup.gp` está todo apertado; o mesmo para `Activation`.

1. **Pendente** que vê um dono de combo mais longo que o contém ficar completo: descartado.
2. **Pendente** cujo tempo passou de 0,3 s, ou cujas teclas foram soltas: dispara.
3. **Completo neste frame**:
   - se o outro dono está completo com um combo mais longo que contém este (mesmo dispositivo): descartado;
   - se o outro dono completou junto com o mesmo combo: vale `Popup`;
   - se existe um combo mais longo do outro dono que contém este: vira pendente;
   - senão: dispara.

Disparar `Popup`: abre o popup (lê o item considerado, esconde o menu). Disparar `Activation`: Quick Choose.

## §4. Quick Choose

Com `!CanChangeChoice()` (FR-004a), nada acontece, sem mensagem nem som. Senão:

1. Lê o item considerado (research R1, R2). O fallback usa o último arco **ou** a última flecha: se nenhum dos dois
   existe, nada; se só um existe, ele; se os dois, o mais recente.
2. Arco ou besta: `ChooseBow` (e `RefreshInventoryListIfOpen()` se mudou). Flecha ou virote: `SetPreferredArrow`. Outro: nada.
3. Se a escolha mudou: mensagem por 2 s (`QuickChoose_Bow` / `QuickChoose_Arrow` com o nome) e o som `UIMenuOK`.
   Se não mudou (mesmo item, ou item não aceito): nada.

## Fora do inventário

Nada desta página roda. O `HotkeyDetector` trata a hotkey de ativação como hoje, aceitando o combo de teclado ou o de
controle (research R8). O combo do popup não tem efeito.

## Log (build debug)

- `[MenuHold] <code> held|consumed|handed after <s>s (<window|released>)`
- `[Resolver] <owner> fired|pending|suppressed by <owner>`
- `[Popup] open|close (<reason>) considered=<name> source=<NativeList|GfxPath|LastEquipped>`
- `[Popup] choose|clear <bow|arrow> -> <result|locked>`
- `[QuickChoose] <name> -> <bow|arrow|ignored|locked>`
