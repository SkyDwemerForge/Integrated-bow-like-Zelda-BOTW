# Quickstart: validar a nova escolha de arco e flecha

**Feature**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md)

## Pré-requisitos

- Build `release` e `debug` sem avisos (Developer PowerShell for VS 18):

  ```powershell
  cmake --preset release; cmake --build build/release
  cmake --preset debug;   cmake --build build/debug
  ```

  O MO2 usa a **última** build feita. Para ver os logs `[Popup]`, `[MenuHold]`, `[Resolver]` e `[QuickChoose]`, faça a
  build `debug` por último.
- `mod resources/` copiado para a pasta do mod no MO2, incluindo o `IntegratedBow.ini` novo.
- Wheeler instalado (os ícones de botão do popup vêm de `SKSE/Plugins/wheeler/resources/key/`).
- Um save com: dois arcos diferentes, duas cópias do mesmo arco (uma melhorada), uma besta, dois tipos de flecha e
  virotes.
- Um `IntegratedBow.ini` da versão anterior com `ScanCode1 = 48` (B) para o cenário 15.
- Testar com teclado e mouse e com controle (Xbox ou PlayStation).

## Cenários

Hotkeys padrão: popup `H` / `RB + LB`; ativação `V` / vazio (para os testes de controle, definir um combo de ativação
de controle na aba Controls, por exemplo `LS`).

| # | Passos | Resultado esperado | Cobre |
| --- | --- | --- | --- |
| 1 | Inventário, cursor num arco, `H` | Popup no centro com o arco e a flecha atuais; inventário escondido; só o círculo do arco destacado; dica com o nome do arco | FR-001, FR-005–FR-008, FR-013, FR-016 |
| 2 | No popup, clique esquerdo no círculo do arco | Ícone do arco muda na hora; arco **não** equipado; ao fechar, o nome do arco tem "(chosen)" e o ícone do DIII; no modo arco, esse arco é usado | FR-009, FR-011, FR-028, FR-029 |
| 3 | Cursor numa flecha, `H`, clique no círculo da flecha; depois clique no círculo do arco | Flecha vira a preferida (ícone e quantidade); clique no arco não muda nada e o arco não estava destacado | FR-008, FR-009 |
| 4 | Cursor numa espada, `H`, clicar nos dois círculos | Nenhum destaque, nada muda | FR-008, FR-009 |
| 5 | No popup: clique direito no arco; reabrir, clique direito na flecha | Arco limpo (círculo vazio, "(chosen)" some na hora ou ao reabrir o inventário, hotkey de ativação não faz nada, HUD some); flecha limpa e o modo arco usa a equipada; cada um sem mexer no outro | FR-010, FR-028 |
| 6 | Abrir o popup e fechar por Esc, por clique fora, por `H`, fechando o inventário (Tab) e abrindo o console (`~`) | Fecha em todos; o inventário **não** fecha no Esc; escolhas feitas antes ficam | FR-012, FR-015 |
| 7 | Controle: `RB + LB` num arco; mover com o analógico; A no arco; B na flecha; Y | Abre; cursor segue o analógico; A escolhe; B limpa; Y fecha; dicas mostram A/B/Y (Cruz/Círculo/Triângulo com `ButtonIcons = PlayStation`) | FR-013, FR-014, FR-022 |
| 8 | Duas cópias do mesmo arco: escolher a melhorada pelo popup; escolher de novo a mesma | Só a melhorada tem "(chosen)"; escolher de novo não muda nada (sem toggle) | Edge Cases, FR-009 |
| 9 | Quick Choose: cursor num arco, `V` | Arco escolhido sem equipar; mensagem "Arco escolhido: …" e som; inventário não reage ao `V` | FR-017, FR-018, FR-018a |
| 10 | Quick Choose numa flecha e num virote; depois numa poção | Munição preferida muda com mensagem e som; na poção nada, sem mensagem | FR-017, FR-018a |
| 11 | Ativação `Shift + V`; no inventário apertar `Shift` sozinho e esperar; depois `Shift + V` em até 0,3 s | `Shift` chega ao menu em até 0,3 s; o combo faz o Quick Choose e nenhuma das teclas chega ao menu (log `[MenuHold] consumed`) | FR-019, SC-003, SC-004 |
| 12 | Popup `V` e ativação `Shift + V`; apertar `V` sozinho; depois `Shift + V` | `V` abre o popup depois de até 0,3 s (pendente); `Shift + V` faz o Quick Choose e o popup não abre (log `[Resolver] … suppressed`) | FR-020 |
| 13 | Popup e ativação com o mesmo combo de teclado | A aba Controls mostra o aviso; no inventário, o combo abre o popup e não faz Quick Choose | FR-020, FR-024 |
| 14 | Na aba Controls: `Cap` num campo de teclado e apertar A no controle; `Cap` num campo de controle e apertar uma tecla | Nenhum dos dois campos aceita; o campo de controle aceita um botão e guarda o índice (`0..15`) | FR-022a |
| 15 | Instalar com o ini antigo (`ScanCode1 = 48`) | Log `[Config] old [Input] ScanCode1..3 ignored…`; ativação volta para `V`; depois de "Apply changes", o ini não tem mais `ScanCode1..3` | FR-022c |
| 16 | Definir os 4 combos, "Apply changes", reiniciar o jogo | Os 4 combos iguais; editar o ini à mão com `GamepadButton1 = 300` e `KeyboardScanCode1 = 270`: os dois viram `-1` | FR-023, FR-022a |
| 17 | Forçar a leitura do hover a falhar (build debug: `[Popup]` com `source=LastEquipped`, ou uma interface que o mod não lê); equipar um arco; abrir o popup; clicar no círculo do arco | O arco equipado vira o escolhido | FR-002, SC-005 |
| 18 | Com o hover lido (log `source=NativeList`), equipar o arco A e pôr o cursor no arco B; escolher | Vale o arco B | FR-003 |
| 19 | Segurar `V` e equipar um arco e uma flecha pelo inventário | Os dois são equipados normalmente; arco escolhido e flecha preferida não mudam | FR-026, SC-007 |
| 20 | Carregar um save da versão anterior com arco e flecha escolhidos | Mesmo arco e mesma flecha | FR-027, SC-006 |
| 21 | Fora do inventário: `V` (e o combo de controle de ativação) no jogo; `H` no jogo; popup/Quick Choose em baú e comércio | Modo arco como na `main`, pelo teclado e pelo controle; `H` não faz nada; baú e comércio sem popup nem Quick Choose | FR-030, Edge Cases |
| 22 | Com o Integrated Magics: `H` no menu de magias e no inventário | Cada popup só no seu menu | Edge Cases |
| 23 | Sem o SKSE Menu Framework | Popup e Quick Choose funcionam com o ini | Edge Cases |
| 24 | Aba HUD, seção Popup: mudar `Scale`, `OffsetY`, `ButtonIcons`, cores | Prévia do popup muda; salvo após "Apply changes" | FR-016 |
| 25 | Cronometrar: abrir o inventário, escolher arco e flecha pelo popup | Menos de 10 s | SC-001 |
| 26 | Modo segurar: segurar `V` (modo arco ativo), abrir o inventário, soltar `V`; com o inventário aberto e o modo ainda ativo, Quick Choose num arco que não é o escolhido; `H`, clique esquerdo e direito nos dois círculos; fechar o inventário e esperar a saída do modo | Quick Choose sem mensagem nem som; o popup abre com a dica "saia do modo arco", sem destaque, e nada muda; a saída desequipa o arco escolhido de antes e restaura o equipamento como na `main` (log `-> locked`) | FR-004a, FR-018, Edge Cases |
