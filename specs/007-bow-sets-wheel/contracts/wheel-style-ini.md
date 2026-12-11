# Contract: `[Wheel]` e `[Popup]` no `IntegratedBow_Styles.ini`

**Requisitos**: FR-009, FR-010, FR-014, FR-021, FR-022 | **Research**: R8, R10

Arquivo: `Data/SKSE/Plugins/IntegratedBow_Styles.ini` (spec 005). Valem as regras gerais de lá: um valor ausente ou
inválido usa o padrão daquela chave, sem afetar as outras.

## `[Wheel]` (nova)

```ini
[Wheel]
; Escala de cada par (arco + flecha) da roda em relação ao tamanho da HUD.
Scale = 1.2
; Deslocamento do centro da roda a partir do centro da tela, em pixels de referência (1080p).
OffsetX = 0
OffsetY = 0
; Anel do conjunto ativo.
ActiveColor = 0xFFFFFFFF
; Destaque da fatia apontada (anel do par).
HighlightColor = 0xFF7AD2FF
; Preenchimento extra do par apontado.
HoverFillColor = 0x40FFFFFF
; Escurecimento da tela atrás da roda (0x00000000 desliga). Mais claro que o do popup: o jogo continua.
BackdropColor = 0x40000000
```

| Chave | Tipo | Faixa | Padrão |
| --- | --- | --- | --- |
| `Scale` | float | `0.5 .. 4.0` | `1.2` |
| `OffsetX`, `OffsetY` | float | `-2000 .. 2000` | `0` |
| `ActiveColor`, `HighlightColor`, `HoverFillColor`, `BackdropColor` | `0xAABBGGRR` | | acima |

## `[Popup]` (chave nova)

```ini
[Popup]
; Anel do conjunto ativo no popup do inventário.
ActiveColor = 0xFFFFFFFF
```

As outras chaves de `[Popup]` (spec 006) não mudam. `Scale` passa a valer para cada par do anel.

## Disposição (as duas)

- Cada conjunto é um par com a geometria da HUD (círculo do arco, círculo da flecha, `ArrowOffsetX/Y`), com as formas,
  cores, ícones, número e fonte da HUD.
- Os `N` pares ficam num anel centrado na tela + `OffsetX/OffsetY`; o conjunto 1 no alto, os seguintes em sentido
  horário (FR-010). O raio do anel é calculado (research R8); não há chave para ele.
- Um conjunto vazio mostra os dois círculos vazios. Na roda, uma fatia indisponível (sem arco, ou arco fora do
  inventário) aparece com 40% de opacidade.
- O número do conjunto (1..N) aparece pequeno, ao lado do par, na fonte da HUD. Com `N = 1`, não aparece (o popup fica
  igual ao da spec 006).
- Popup: dicas embaixo do anel (como na spec 006). Roda: no centro, o nome do arco e da flecha da fatia apontada; dicas
  embaixo do anel: `[combo] Soltar: usar` e `[Esc]/[Y] Cancelar`, com os ícones de `[General] ButtonIcons`.

## Aba HUD

Seção nova "Wheel (in game)" (`HUD_Section_Wheel`), recolhível como a do popup, com: escala, deslocamento X e Y, e as
quatro cores. Enquanto aberta, mostra a prévia da roda com `N` conjuntos de exemplo (`Wheel::MarkPreview()`, janela de
250 ms, como o popup). A seção do popup ganha a cor `ActiveColor`.
