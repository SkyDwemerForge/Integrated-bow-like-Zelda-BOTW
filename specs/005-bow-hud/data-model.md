# Data Model: HUD do arco

**Feature**: [spec.md](spec.md) | **Research**: [research.md](research.md)

Todos os tipos ficam no namespace `IntegratedBow::Hud`. Nenhum deles inclui ImGui ou `SKSEMenuFramework.h` (R3), salvo
onde dito.

## HudStyle

Configuração completa da HUD. Uma instância global, lida do `styles.ini` (formato em
[contracts/hud-style-ini.md](contracts/hud-style-ini.md)), editada pela aba HUD e lida pelo desenho. Acesso por
`HudStyle::Snapshot()` (cópia sob mutex) e `HudStyle::Edit(fn)` (altera sob mutex e incrementa `revision`).

| Campo | Tipo | Padrão | Faixa | Seção/chave |
| --- | --- | --- | --- | --- |
| `enabled` | bool | `true` | — | `[General] Enabled` |
| `visibility` | flags `VisibilityFlag` | `BowModeActive\|InCombat\|WeaponDrawn` | — | `[General] ShowAlways`, `ShowBowModeActive`, `ShowInCombat`, `ShowWeaponDrawn` |
| `fadeTime` | float s | `0.15` | 0–2 | `[General] FadeTime` |
| `showWithoutItems` | bool | `false` | — | `[General] ShowWithoutItems` |
| `anchor` | `Anchor` (9 valores) | `BottomRight` | — | `[Layout] Anchor` |
| `offsetX`, `offsetY` | float px | `-260`, `-20` (R14) | ±4000 | `[Layout] OffsetX`, `OffsetY` |
| `scale` | float | `1.0` | 0.25–4 | `[Layout] Scale` |
| `arrowOffsetX`, `arrowOffsetY` | float (fração do raio do arco) | `0.0`, `-1.10` | ±3 | `[Layout] ArrowOffsetX`, `ArrowOffsetY` |
| `drawArrowOnTop` | bool | `true` | — | `[Layout] ArrowOnTop` |
| `bow` | `ElementStyle` | ver abaixo | — | `[Bow]` |
| `arrow` | `ElementStyle` | ver abaixo | — | `[Arrows]` |
| `number` | `NumberStyle` | ver abaixo | — | `[Number]` |
| `iconColor` | `IconColorStyle` | ver abaixo | — | `[Icons]` |
| `font` | `FontStyle` | ver abaixo | — | `[Font]` |
| `revision` | uint32 | 0 | — | (memória) |

`arrowOffsetY = -1.10` põe o centro do elemento pequeno um pouco acima da borda de cima do grande, sem cobrir o ícone do
arco. É a forma padrão (FR-011).

### ElementStyle

| Campo | Tipo | Padrão arco | Padrão flechas | Faixa |
| --- | --- | --- | --- | --- |
| `shape` | `Shape { Circle, Rounded, Polygon }` | `Circle` | `Circle` | — |
| `radius` | float px (antes de `scale`) | `40` | `24` | 8–200 |
| `cornerSize` | float px | `8` | `6` | 0–radius |
| `polygon` | vetor de `{x, y}` em [-1, 1] | 16 lados | 16 lados | 3–64 vértices |
| `bgColor` | `0xAABBGGRR` | `0xC80C0C0C` | `0xE60F161E` | — |
| `ringColor` | `0xAABBGGRR` | `0x96464646` | `0x96464646` | — |
| `ringWidth` | float px | `2.5` | `2.0` | 0–20 |
| `iconSize` | fração do raio | `1.0` | `0.75` | 0.1–2 |
| `iconOffsetX`, `iconOffsetY` | fração do raio | `0`, `0` | `0`, `0.35` | ±1 |

### NumberStyle

| Campo | Tipo | Padrão | Faixa |
| --- | --- | --- | --- |
| `size` | float px | `14` | 6–64 |
| `color` | `0xAABBGGRR` | `0xFFDDDDDD` | — |
| `zeroColor` | `0xAABBGGRR` | `0xFF4040E0` (vermelho) | — |
| `offsetY` | fração do raio do elemento pequeno | `-0.38` | ±1 |
| `gap` | px mínimo entre número e ícone | `1` | 0–20 |
| `shadow` | bool | `true` | — |
| `shadowColor` | `0xAABBGGRR` | `0xCC000000` | — |
| `shadowOffsetX`, `shadowOffsetY` | px | `1`, `1` | ±10 |

### IconColorStyle

Mesmo modelo do `[Icons]` do Magics: `tintColor` (`0x00000000` = sem tinta), `tintStrength` (0–1), `saturation`
(0–255, 255 = original), `brightness` (0–255, 128 = original), `alpha` (0–255, padrão 230). Vale para todos os ícones
(FR-010).

### FontStyle

`path` (padrão `.\Data\SKSE\Plugins\IntegratedBow\resources\fonts\FuturaStd-Book.otf`). O tamanho vem de
`NumberStyle.size`. Mudar `path` ou `size` marca o atlas para reconstrução (R10).

### Regras de validação

- Valor ausente, não numérico, `NaN` ou fora da faixa → padrão daquele campo, e só dele (FR-018). Uma linha de log por
  chave inválida.
- `polygon` com menos de 3 vértices válidos → polígono padrão de 16 lados.
- Âncora desconhecida → `BottomRight`.

## HudSnapshot

O que o desenho mostra no quadro. Escrito pelo thread principal (hook de PollInputDevices), lido pelo Present (R7).

| Campo | Tipo | Origem |
| --- | --- | --- |
| `shouldDraw` | bool | R8 + R9 + modo prévia |
| `preview` | bool | aba HUD desenhada nos últimos 250 ms (R10) |
| `bowFormID` | `RE::FormID` | `cfg.chosenBowFormID`; 0 = sem arco |
| `bowKind` | `WeaponKind { Bow, Crossbow }` | `TESObjectWEAP::IsCrossbow()` |
| `bowIcon` | `IconKey` | R5 |
| `ammoFormID` | `RE::FormID` | flecha preferida, senão `GetCurrentAmmo()`; 0 = nenhuma |
| `ammoKind` | `AmmoKind { Arrow, Bolt }` | `TESAmmo::IsBolt()` |
| `ammoIcon` | `IconKey` | R5 |
| `ammoCount` | int32 | inventário do jogador |

Sem arco (`bowFormID == 0`) e fora do modo prévia: `shouldDraw = false` (FR-005). Arco sem flecha: elemento pequeno
sem ícone e `ammoCount = 0` (Edge Cases).

## IconKey e IconCache

- **IconKey**: `{ formID, candidates: [ { source: Unique | Wheeler, path } ... ] }`, com os candidatos que existem no
  disco em ordem de prioridade (R5). Lista vazia = só o padrão do tipo, que vem de `bowKind`/`ammoKind`.
  Resolvido no thread principal quando o arco ou a flecha mudam (o thread principal pode consultar `TESForm` para
  achar plugin e ID local).
- **IconCache** (thread de render): `FormID → { state: Queued | Ready | Failed, candidateIndex, texture, width, height }`,
  mais os 4 ícones padrão. `Queued` desenha o padrão do tipo; uma falha passa ao próximo candidato; `Failed` (todos os
  candidatos falharam) desenha o padrão do tipo e não tenta de novo na sessão. O tempo do quadro para o fade vem do
  `ImGui::GetIO().DeltaTime` no Present, não do snapshot.
  Recolorir (tinta, saturação, brilho) refaz a textura a partir dos pixels guardados, quando `IconColorStyle` muda.

### Transições do ícone por item

```text
(sem entrada) --candidatos não vazios--> Queued[i=0] --decodificou-----------> Ready
                                         Queued[i]   --falhou, há i+1--------> Queued[i+1] (log)
                                         Queued[i]   --falhou, último--------> Failed (log)
(sem entrada) --candidatos vazios-------> usa textura padrão (sem fila)
```

## Fluxo por quadro

```text
Thread principal (PollInputDevices)          Present (render)
-----------------------------------          ----------------
lê cfg, BowState, jogador, menus
resolve IconKey se arco/flecha mudou ──► fila do worker (path, formID)
conta flechas se sujo ou 250 ms
publica HudSnapshot ──────────────────────► lê HudSnapshot + HudStyle
                                            reconstrói fonte se suja
                                            sobe até 2 texturas prontas
                                            NewFrame
                                            anda o fade; desenha se alfa > 0
                                            Render
```
