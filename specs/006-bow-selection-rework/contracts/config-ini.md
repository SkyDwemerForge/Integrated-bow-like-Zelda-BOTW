# Contract: hotkeys no `IntegratedBow.ini`

**Requisitos**: FR-022, FR-022a, FR-022c, FR-023 | **Research**: R8

Arquivo: `Data/SKSE/Plugins/IntegratedBow.ini` (o mesmo de hoje). As outras chaves de `[Input]` e `[Patches]` não
mudam.

## Seções novas

```ini
[ActivationInput]
KeyboardScanCode1 = 47
KeyboardScanCode2 = -1
KeyboardScanCode3 = -1
GamepadButton1 = -1
GamepadButton2 = -1
GamepadButton3 = -1

[PopupInput]
KeyboardScanCode1 = 35
KeyboardScanCode2 = -1
KeyboardScanCode3 = -1
GamepadButton1 = 9
GamepadButton2 = 8
GamepadButton3 = -1
```

Mesmos nomes de chave do `[HudPopup]` do Integrated Magics.

## Valores

| Chave | Aceita | Fora disso |
| --- | --- | --- |
| `KeyboardScanCodeN` | `-1`; scan code DirectInput `0..255`; botão do mouse `256..265` (`256` esquerdo, `257` direito, `258` meio, `259..265` extras) | `-1` |
| `GamepadButtonN` | `-1`; índice `0..15`: 0 Cima, 1 Baixo, 2 Esquerda, 3 Direita, 4 Start, 5 Back, 6 LS, 7 RS, 8 LB, 9 RB, 10 A, 11 B, 12 X, 13 Y, 14 LT, 15 RT | `-1` |

- Valor que não é inteiro: `-1`.
- Chave ausente: o padrão da tabela acima (só se a **seção** inteira faltar); com a seção presente, chave ausente é `-1`.
- Um combo é a lista dos valores diferentes de `-1`; todos têm que estar apertados ao mesmo tempo.

## Conversão da versão anterior

- `[Input] ScanCode1`, `ScanCode2`, `ScanCode3` **não são lidas**. Se `[ActivationInput]` não existe, os combos de
  ativação ficam com o padrão acima, mesmo que as chaves antigas tenham outro valor.
- Se as chaves antigas existem, o carregamento registra uma vez no log:
  `[Config] old [Input] ScanCode1..3 ignored; activation hotkey reset to defaults (spec 006)`.
- O próximo `Save` apaga `[Input] ScanCode1..3`.
- O `IntegratedBow.ini` distribuído em `mod resources/` passa a ter as seções novas e não tem mais as chaves antigas.

## Aba Controls

- Seção **Bow mode hotkey**: `Keyboard / mouse` com 3 campos e `Gamepad` com 3 campos.
- Seção **Choose popup hotkey (inventory)**: os mesmos 6 campos.
- Cada campo: valor numérico, botão `Cap` e, durante a captura, `X` para cancelar (como hoje). A captura de um campo de
  teclado ignora eventos de controle; a de um campo de controle ignora teclado e mouse. Ao capturar um botão de controle,
  o campo guarda o **índice** (`0..15`), não o código unificado.
- Aviso em cor de alerta, embaixo das duas seções, quando o combo de teclado do popup é igual ao de ativação, ou o de
  controle do popup é igual ao de ativação (comparação como conjunto, ignorando `-1`).
- "Apply changes" grava o ini e recarrega os quatro combos.
