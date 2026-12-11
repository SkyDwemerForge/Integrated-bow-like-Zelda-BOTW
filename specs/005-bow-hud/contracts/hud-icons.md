# Contract: ícones da HUD

Para quem faz pacotes de ícones e para quem implementa a escolha do ícone (FR-006 a FR-010, research R5 e R6).

## Formato

- SVG 1.1 lido pelo `nanosvg`: caminhos, formas básicas, cores sólidas e gradientes lineares e radiais. Texto (`<text>`),
  filtros e imagens embutidas são ignorados.
- O SVG é escalado para caber num quadrado de 256 px, mantendo a proporção, e centralizado.
- Para a tinta funcionar bem, use desenho claro (branco ou cinza) sobre fundo transparente, como os ícones padrão.

## Ordem de escolha

Para o arco escolhido e para a flecha mostrada (o mesmo para besta e virote). Os ícones são os do Wheeler (dependência
do mod) e de pacotes de ícones para ele, como o WIO. Desde 2026-12-11 o mod não tem ícones próprios, exceto o `bolt.svg`,
que o Wheeler não tem.

| # | Origem | Caminho (relativo a `Data/SKSE/Plugins/`) | Exemplo |
| --- | --- | --- | --- |
| 1 | Custom do Wheeler, por item | `wheeler/resources/icons_custom/FID_<plugin>_0X<ID local hex>.svg` | `FID_Skyrim.esm_0X0139B5.svg` |
| 2 | Custom do Wheeler, por keyword | `wheeler/resources/icons_custom/KWD_<editor ID da keyword>.svg` | `KWD_WeapMaterialDaedric.svg` |
| 3 | Padrão do tipo | `wheeler/resources/icons/{bow,crossbow,arrow,bolt}.svg` | `bow.svg` |

- **ID local**: o FormID sem o índice do plugin (para `.esl` e plugins leves, os 3 dígitos baixos de 12 bits; para os
  demais, 6 dígitos). É o mesmo critério do Wheeler e do Magics.
- **Maiúsculas**: nomes de arquivo comparados sem diferenciar maiúsculas (Windows). `FID_`, `_0x` e `.svg` em qualquer
  caixa; o nome divide no último `_0x`.
- `bow.svg`, `crossbow.svg` e `arrow.svg` vêm do Wheeler (ou de um pacote que os substitui). `bolt.svg` vem com este
  mod, na mesma pasta.
- **Keywords**: valem as keywords do registro do item (arco, besta, flecha ou virote), na ordem do registro; com mais
  de uma keyword com ícone, a primeira ganha, e as outras são tentadas se ela falhar. O editor ID é comparado sem
  diferenciar maiúsculas. Keywords adicionadas por outros mods em tempo de execução (por exemplo, KID) contam, porque
  a lista é lida do jogo.

## Falhas

| Situação | Resultado |
| --- | --- |
| Arquivo custom não lido (corrompido, vazio) | Próximo custom, ou o padrão do tipo; uma linha de log |
| Ícone padrão ausente ou corrompido (por exemplo, sem o Wheeler) | Elemento sem ícone; uma linha de log no início |
| Ícone por item ainda sendo lido | Mostra o padrão do tipo até ficar pronto |
| SVG trocado com o jogo aberto | Só vale depois de reiniciar o jogo |
