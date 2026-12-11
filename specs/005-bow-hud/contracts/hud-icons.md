# Contract: ícones da HUD

Para quem faz pacotes de ícones e para quem implementa a escolha do ícone (FR-006 a FR-010, research R5 e R6).

## Formato

- SVG 1.1 lido pelo `nanosvg`: caminhos, formas básicas, cores sólidas e gradientes lineares e radiais. Texto (`<text>`),
  filtros e imagens embutidas são ignorados.
- O SVG é escalado para caber num quadrado de 256 px, mantendo a proporção, e centralizado.
- Para a tinta funcionar bem, use desenho claro (branco ou cinza) sobre fundo transparente, como os ícones padrão.

## Ordem de escolha

Para o arco escolhido e para a flecha mostrada (o mesmo para besta e virote). O primeiro arquivo que existir e for lido
com sucesso é usado.

| # | Origem | Caminho (relativo a `Data/SKSE/Plugins/`) | Exemplo |
| --- | --- | --- | --- |
| 1a | Único do mod, por plugin | `IntegratedBow/resources/icons/unique/<plugin>/<ID local, 8 hex>.svg` | `unique/Skyrim.esm/000139B5.svg` |
| 1b | Único do mod, nome plano | `IntegratedBow/resources/icons/unique/<plugin>__<ID local, 8 hex>.svg` | `unique/Skyrim.esm__000139B5.svg` |
| 1c | Único do mod, legado | `IntegratedBow/resources/icons/unique/<FormID de runtime, 8 hex>.svg` | `unique/000139B5.svg` |
| 2 | Wheeler | `wheeler/resources/icons_custom/FID_<plugin>_0X<ID local hex>.svg` | `FID_Skyrim.esm_0X0139B5.svg` |
| 3 | Padrão do tipo | `IntegratedBow/resources/icons/{bow,crossbow,arrow,bolt}.svg` | `bow.svg` |

- **ID local**: o FormID sem o índice do plugin (para `.esl` e plugins leves, os 3 dígitos baixos de 12 bits; para os
  demais, 6 dígitos). É o mesmo critério do Magics.
- **Maiúsculas**: nomes de arquivo comparados sem diferenciar maiúsculas (Windows). No Wheeler, `FID_`, `_0x` e
  `.svg` em qualquer caixa; o nome divide no último `_0x`.
- **1c** depende da ordem de carga: um pacote não deve usar esse formato.
- O Wheeler **não** precisa estar instalado: só a pasta dele é lida.

## Falhas

| Situação | Resultado |
| --- | --- |
| Arquivo da origem 1 ou 2 não lido (corrompido, vazio) | Próxima origem; uma linha de log por arquivo |
| Ícone padrão ausente ou corrompido | Elemento sem ícone; uma linha de log no início |
| Ícone por item ainda sendo lido | Mostra o padrão do tipo até ficar pronto |
| SVG trocado com o jogo aberto | Só vale depois de reiniciar o jogo |
