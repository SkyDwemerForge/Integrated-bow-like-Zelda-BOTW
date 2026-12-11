# Quickstart: validar a HUD do arco

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md)

## Pré-requisitos

- Build `release` e `debug` sem avisos (Developer PowerShell for VS 18):

  ```powershell
  cmake --preset release; cmake --build build/release
  cmake --preset debug;   cmake --build build/debug
  ```

  O MO2 usa a **última** build feita. Para ver as linhas de log da HUD (`[HUD]`), faça a build `debug` por último.
- Arquivos de `mod resources/` copiados para a pasta do mod no MO2, incluindo `SKSE/Plugins/IntegratedBow/` (ver
  [contracts/hud-style-ini.md](contracts/hud-style-ini.md#pastas-de-recursos)).
- Um save com pelo menos um arco, uma besta, dois tipos de flecha e virotes.
- Para o cenário 12: Integrated Magics instalado. Para o 6: um pacote de ícones do Wheeler com um arco ou flecha.

## Cenários

Cada linha cita os requisitos que cobre. Resultado esperado = o que deve aparecer na tela ou no log.

| # | Passos | Resultado esperado | Cobre |
| --- | --- | --- | --- |
| 1 | Carregar o save sem arco escolhido; sacar uma espada | Nenhuma HUD do arco | FR-005 |
| 2 | Escolher um arco e uma flecha preferida (37 unidades); entrar no modo arco | Círculo grande com ícone de arco; círculo pequeno em cima, sobreposto, com `37` em cima e ícone de flecha embaixo, sem se cobrirem | FR-001, FR-002, FR-011, FR-014 |
| 3 | Atirar 1 flecha; pegar 5 do chão; largar 10 | `36`, `41`, `31`, cada um em até 0,5 s | FR-003, SC-002 |
| 4 | Limpar a flecha preferida com outra equipada | Pequeno mostra a flecha equipada e a quantidade dela | FR-002 |
| 5 | Escolher uma besta com virotes | Ícones de besta e virote; contagem de virotes | FR-004 |
| 6 | Pôr `unique/Skyrim.esm/<ID>.svg` para o arco; reiniciar | Ícone único no grande. Apagar o único com um ícone do Wheeler para o mesmo arco: ícone do Wheeler. Único corrompido com Wheeler presente: ícone do Wheeler e uma linha no log. Único corrompido sem Wheeler: ícone padrão e uma linha no log | FR-008, FR-009, SC-005 |
| 7 | Aba HUD: mudar âncora, offset, raios, forma do grande para `Rounded`, polígono no pequeno, cores, tamanho do número | A HUD muda com o menu aberto; número continua acima do ícone e dentro do pequeno, encolhendo se preciso | FR-012–FR-014a, FR-016 |
| 8 | "Apply changes"; sair e voltar ao jogo. Depois "Restore defaults" + "Apply changes" | Estilo salvo volta igual; depois, forma padrão | FR-015, FR-017 |
| 9 | Editar `styles.ini` com `Radius = abc` e apagar a seção `[Number]` | Raio daquele elemento no padrão, número no padrão, o resto como estava; log aponta as chaves | FR-018, SC-007 |
| 10 | Regras: só "em combate". Fora de combate, depois entrar em combate | Some fora, aparece em combate, com fade | FR-019, FR-020, FR-022 |
| 11 | Abrir inventário, mapa, console; usar `tm`; `tfc`; carregar save | HUD some em todos e volta ao fechar | FR-021 |
| 12 | Com o Integrated Magics no padrão, em 16:9, 21:9 e 4:3; depois, no modo janela, redimensionar a janela | As duas HUDs inteiras e sem se cobrir; a HUD do arco continua presa à âncora e dentro da tela; fixar aqui o `OffsetX`/`OffsetY` padrão (R14) | FR-024, SC-006, Edge Cases |
| 13 | Desinstalar o SKSE Menu Framework | HUD aparece com o que está no `styles.ini`; sem aba HUD | FR-023 |
| 14 | Entrar e sair do modo arco, auto ataque, trocar arco e flecha pela hotkey | Mesmo comportamento da `main` | FR-025 |
| 15 | Ver FPS com a HUD ligada e desligada (mesmo lugar, 30 s cada) | Diferença média ≤ 1 FPS | SC-004 |
| 16 | 1250 flechas; 0 flechas da preferida | `1.2k`; `0` na cor de alerta, ícone da flecha mantido | Edge Cases |
| 17 | Com a HUD visível, vender o arco escolhido a um mercador; depois largá-lo no chão (em outra tentativa) | A HUD segue o modo arco: se o mod limpar a escolha, a HUD some; se mantiver, continua mostrando o arco | Edge Cases |

## Log esperado (build debug)

```text
[Hooks] HUD D3D init hook installed
[Hooks] HUD present hook installed
[Hooks] hook space: N / 128 B used
[HUD] graphics ready: 4/4 built-in icons, font <path>
[HUD] icon bow=<FormID> source=unique|wheeler|builtin
[HUD] icon ammo=<FormID> source=...
```

Uma falha de ícone ou de chave do ini aparece como `warn` também na build `release`.
