# Contract: seção `[Popup]` do `styles.ini`

**Requisitos**: FR-006, FR-013, FR-016 | **Research**: R4

Arquivo: `Data/SKSE/Plugins/IntegratedBow_Styles.ini` (spec 005, [hud-style-ini.md](../../005-bow-hud/contracts/hud-style-ini.md)).
As regras gerais de lá valem aqui: valor ausente ou inválido usa o padrão daquela chave, sem afetar as outras.

## Chaves

```ini
[Popup]
; Escala do popup em relação ao tamanho da HUD (raio, ícones, número, anel).
Scale = 1.6
; Deslocamento do centro do popup a partir do centro da tela, em pixels de referência (1080p).
OffsetX = 0
OffsetY = 0
; Cor do anel de destaque do elemento que aceita o item considerado.
HighlightColor = 0xFF7AD2FF
; Preenchimento extra do elemento sob o cursor.
HoverFillColor = 0x40FFFFFF
; Escurecimento da tela atrás do popup (0x00000000 desliga).
BackdropColor = 0x80000000
```

| Chave | Tipo | Faixa | Padrão |
| --- | --- | --- | --- |
| `Scale` | float | `0.5 .. 4.0` | `1.6` |
| `OffsetX`, `OffsetY` | float | `-2000 .. 2000` | `0` |
| `HighlightColor`, `HoverFillColor`, `BackdropColor` | `0xAABBGGRR` (o formato do resto do `styles.ini`) | | acima |

Tudo o mais (forma de cada elemento, cores do fundo e do anel, ícones, fonte, número) vem das seções `[Bow]`,
`[Arrows]`, `[Number]`, `[Icons]` e `[Font]` da HUD. A âncora e o deslocamento da HUD (`[Layout]`) **não** valem para o
popup: ele fica no centro da tela mais `OffsetX/OffsetY`.

## Chave `[General] ButtonIcons`

Revisto em 2026-12-11: os ícones de botão não seguem mais o último dispositivo usado. Uma chave só, em `[General]`,
vale para as dicas do popup e para o ícone da hotkey do modo arco:

```ini
[General]
; Keyboard: ícones de teclado e mouse, e o combo de teclado. Xbox ou PlayStation: ícones desse controle, e o combo de
; controle. Sempre esses, com ou sem controle conectado.
ButtonIcons = Keyboard
```

| Chave | Tipo | Padrão |
| --- | --- | --- |
| `ButtonIcons` | `Keyboard` \| `Xbox` \| `PlayStation` | `Keyboard` |

## Seção `[ActivationHint]`

Adicionada em 2026-12-11, a pedido do autor: o ícone da hotkey (ou combo) do modo arco na HUD, embaixo do elemento do
arco.

```ini
[ActivationHint]
; Mostra a hotkey do modo arco embaixo do elemento do arco.
Enabled = true
; Tamanho em relação à escala da HUD (ícone de 24 px de referência com Scale = 1).
Scale = 1.0
; Deslocamento a partir do lugar padrão (centralizado, 6 px abaixo do elemento do arco), em pixels de estilo.
OffsetX = 0
OffsetY = 0
```

| Chave | Tipo | Faixa | Padrão |
| --- | --- | --- | --- |
| `Enabled` | bool | | `true` |
| `Scale` | float | `0.25 .. 4.0` | `1.0` |
| `OffsetX`, `OffsetY` | float | `-500 .. 500` | `0` |

- Combo mostrado: com `ButtonIcons = Keyboard`, o combo de teclado e mouse; com `Xbox` ou `PlayStation`, o combo de
  controle. Combo vazio: nada.
- Ícones: `wheeler/resources/key/`, no desenho de `[General] ButtonIcons`. Tecla sem ícone no Wheeler
  (por exemplo `'`, `\`, teclado numérico, botões 4 e 5 do mouse): o nome da tecla num quadro.
- Aparece e some junto com a HUD (mesma transparência).

## Aba HUD

Nova seção **Popup** com os seis campos acima. Enquanto a aba HUD está aberta, a prévia mostra o popup no centro (com
o item considerado de exemplo "—"), como a prévia da HUD (spec 005, R10). "Restore defaults" também volta `[Popup]` ao
padrão.
