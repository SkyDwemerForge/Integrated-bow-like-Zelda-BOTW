# Contract: arquivo de estilo da HUD

**Arquivo**: `Data/SKSE/Plugins/IntegratedBow_Styles.ini`, ao lado da DLL (no repositório:
`mod resources/SKSE/Plugins/IntegratedBow_Styles.ini`). Separado do `IntegratedBow.ini` (FR-015). Até 2026-12-11 ficava
em `Data/SKSE/Plugins/IntegratedBow/styles.ini`; esse caminho antigo só é lido quando o novo não existe.

**Leitura**: no carregamento do plugin (`SKSE_PLUGIN_LOAD`), antes do init do D3D, que acontece antes do `kDataLoaded`. **Escrita**: pelo botão "Apply changes" do menu e pelo "Restore
defaults" seguido de "Apply changes". O arquivo é gravado inteiro, com todas as chaves, em UTF-8.

**Regras** (FR-018):
- Arquivo ausente → todos os padrões; o arquivo é criado no próximo "Apply changes".
- Chave ausente, valor não numérico, `NaN` ou fora da faixa → padrão daquela chave; uma linha de log por chave.
- Cores em `0xAABBGGRR` (o `ImU32` do ImGui em hexadecimal, o mesmo formato do Magics: o vermelho é o byte baixo), com ou sem sufixo `u` (o Magics grava com `u`; os dois são aceitos).
- Booleanos: `true`/`false`/`1`/`0`, sem diferenciar maiúsculas.
- Âncoras aceitas: `TopLeft`, `TopCenter`, `TopRight`, `MiddleLeft`, `Center`, `MiddleRight`, `BottomLeft`,
  `BottomCenter`, `BottomRight`, ou os números `0`–`8` nessa ordem (como no Magics).
- Formas aceitas: `Circle`, `Rounded`, `Polygon`.

Faixas e significado de cada campo: [data-model.md](../data-model.md#hudstyle).

## Arquivo padrão

```ini
[General]
Enabled = true
ShowAlways = false
ShowBowModeActive = true
ShowInCombat = true
ShowWeaponDrawn = true
FadeTime = 0.15
ShowWithoutItems = false

[Layout]
Anchor = BottomRight
OffsetX = -260.0
OffsetY = -20.0
Scale = 1.0
ArrowOffsetX = 0.0
ArrowOffsetY = -1.10
ArrowOnTop = true

[Bow]
Shape = Circle
Radius = 40.0
CornerSize = 8.0
BgColor = 0xC80C0C0Cu
RingColor = 0x96464646u
RingWidth = 2.5
IconSize = 1.0
IconOffsetX = 0.0
IconOffsetY = 0.0
PolygonCount = 16
V0 = 0.000000,-1.000000
; ... V1 a V15: polígono regular de 16 lados

[Arrows]
Shape = Circle
Radius = 24.0
CornerSize = 6.0
BgColor = 0xE60F161Eu
RingColor = 0x96464646u
RingWidth = 2.0
IconSize = 0.75
IconOffsetX = 0.0
IconOffsetY = 0.35
PolygonCount = 16
V0 = 0.000000,-1.000000
; ... V1 a V15

[Number]
Size = 14.0
Color = 0xFFDDDDDDu
ZeroColor = 0xFF4040E0u
OffsetY = -0.38
Gap = 1.0
Shadow = true
ShadowColor = 0xCC000000u
ShadowOffsetX = 1.0
ShadowOffsetY = 1.0

[Icons]
TintColor = 0x00000000u
TintStrength = 1.0
Saturation = 255
Brightness = 128
Alpha = 230

[Font]
Path = .\Data\SKSE\Plugins\IntegratedBow\resources\fonts\FuturaStd-Book.otf
```

Os valores de `OffsetX`/`OffsetY` são provisórios até a validação da quickstart (research R14).

## Pastas de recursos

```text
Data/SKSE/Plugins/
├── IntegratedBow_Styles.ini
├── IntegratedBow/resources/fonts/FuturaStd-Book.otf
└── wheeler/resources/icons/
    └── bolt.svg               (o único ícone do pacote; bow, crossbow e arrow vêm do Wheeler, ver hud-icons.md)
```
