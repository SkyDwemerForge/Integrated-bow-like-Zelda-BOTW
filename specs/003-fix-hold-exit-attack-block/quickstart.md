# Quickstart: validar ataque e block durante a saída do modo Hold

**Feature**: [spec.md](spec.md) | **Contracts**: [grace-cancel-input.md](contracts/grace-cancel-input.md),
[debug-log.md](contracts/debug-log.md) | **Data model**: [data-model.md](data-model.md)

## Pré-requisitos

- Build **debug** instalada no MO2 (`D:\ModdingSkyrim\MO2\mods\INTEGRATEDBOW\SKSE\Plugins`). Compile a debug por último
  ou copie `build\debug\INTEGRATEDBOW.dll` e `.pdb` para lá; o Ninja não copia se não houve recompilação.
- No menu do mod: modo **Hold**, **Auto Attack** ligado, **Cancel hold exit delay on attack** ligado (depois da T027
  ela se chama **Cancel hold exit delay on attack or block**) e **Sheathed delay** de **1,5 s** (tempo de sobra para
  clicar dentro do período de graça).
- Arco escolhido, flechas, e no inventário: espada de uma mão, escudo, uma segunda espada, uma arma de duas mãos e um
  pergaminho. Magias conhecidas: uma de destruição, uma de cura e uma de nível Master (ocupa as duas mãos).
- Log: `C:\Users\igora\OneDrive\Documentos\My Games\Skyrim Special Edition\SKSE\INTEGRATEDBOW.log`.

Em todos os cenários, "atirar e soltar" significa: segurar a hotkey, esperar o auto ataque puxar a corda, soltar a
hotkey (a flecha sai e começa o período de graça).

## Cenário 0: confirmar as causas (antes da correção)

Com a build debug atual, espada e escudo equipados:

1. Atirar e soltar; apertar block durante o período de graça.
2. **Esperado** (defeito): bash com o arco. No log, a linha `[EventFilter] ShouldFilterBow` do clique mostra
   `userEvent=Left Attack/Block`, e não `Left Attack Attack/Block` (R1).
3. Atirar e soltar; clicar em ataque durante o período de graça.
4. **Esperado** (defeito): o arco sai, a espada volta e nenhum ataque acontece (R2).
5. Equipar espada na direita e a magia de cura na esquerda; entrar e sair do modo arco.
6. **Esperado** (defeito): a espada volta, a mão esquerda fica vazia. No log, a linha `[Equip] restore` não menciona a
   magia (R10).

Se o nome do evento no passo 2 for outro, usar o nome do log no R1 antes de seguir.

## Cenário 1: ataque com espada (US1, SC-001, SC-003)

1. Espada equipada, arma sacada. Atirar e soltar; clicar em ataque durante o período de graça.
2. **Esperado**: o arco sai, a espada volta e o personagem faz **um** ataque com ela, sem novo clique. Nenhuma flecha
   extra.
3. Log: `start button=Right shape=Tap`, `exit reason=AttackOrBlock`, linhas `wait`, `ready t=<ms>`, `press`,
   `release held≈100`, `idle`.
4. Repetir 20 vezes: ≥ 19 ataques e nenhum duplo.
5. SC-003: em cada tentativa, medir do primeiro `wait` com `rightOK=1 leftOK=1` (a espada já está na mão) até o
   `press`: ≤ 1000 ms. Conferir uma tentativa por vídeo. A diferença `ready` → `press` não serve, porque os dois são
   definidos pelo mod.

## Cenário 2: ataque segurando o botão (US1, cenário 3)

1. Como o cenário 1, mas segurar o botão de ataque por 2 s.
2. **Esperado**: um ataque simples (não power attack) e nada mais enquanto o botão estiver segurado. Log com `swallow`
   para os eventos "segurando" e "soltar" do botão físico.

## Cenário 3: ataque com armas guardadas antes (US1, cenário 2)

1. Fora de combate, espada equipada e **guardada**. Atirar e soltar; clicar em ataque durante o período de graça.
2. **Esperado**: a espada volta **sacada** e ataca. Log com `path=immediate`.

## Cenário 4: block com escudo e com duas mãos (US2, SC-002)

1. Espada e escudo. Atirar e soltar; **segurar** block durante o período de graça por 2 s.
2. **Esperado**: nenhum bash com o arco; espada e escudo voltam e o personagem levanta o escudo até o botão ser solto.
   Log: `start button=Left shape=Mirror`, `press`, `release` no momento em que o botão foi solto.
3. Repetir 20 vezes: ≥ 19 blocks e 0 bash com o arco.
4. Repetir o passo 1 com a arma de duas mãos: bloqueia com ela.
5. Apertar e soltar block rápido (antes de a arma voltar): a saída acontece e **nada mais**: nenhum block, nenhum
   ataque. Log: `discard reason=released`.

## Cenário 5: botão esquerdo com outros equipamentos (US3)

1. Duas espadas: **segurar** block no período de graça e soltar depois que as espadas voltarem → ataque com a espada
   da mão esquerda. Um toque rápido só cancela.
2. Espada na direita e magia de destruição na esquerda (depende da US4, cenário 10): segurar block → a magia carrega;
   soltar → lança.
3. Mãos vazias: ataque → soco; block → levanta os punhos.

## Cenário 6: controle (US3, cenário 3; SC-005)

Com o controle, usando os gatilhos:

1. Cenário 1: 20 cancelamentos por ataque; ≥ 19 ataques e nenhum duplo.
2. Cenário 4, passo 1: 20 cancelamentos por block; ≥ 19 blocks e 0 bash com o arco.
3. Cenário 8, passos 1 e 2 (opção desligada): 10 gatilhos de ataque e 10 de block, sem mudança de comportamento.

## Cenário 7: descarte e casos de borda

1. Clicar em ataque e, antes de a espada voltar, abrir o inventário: log com `discard reason=blocked`; ao fechar, nenhum
   ataque acontece sozinho.
2. Clicar em ataque e block juntos: uma só saída e só a ação do primeiro botão.
3. Clicar em ataque e voltar a segurar a hotkey logo em seguida: `discard reason=hotkey`, o modo arco volta normalmente.
4. Vender a espada com o modo arco ativo, atirar, soltar e clicar em ataque: depois de 3 s, `discard reason=timeout` e
   o personagem não fica preso.
5. Repetir os cenários 1 e 4 com **Skip Equip Animation** ligado e desligado.

## Cenário 8: sem regressão (FR-009, SC-004)

1. Desligar a opção. Atirar e soltar; clicar 10 vezes em ataque e 10 em block durante o período de graça (em tentativas
   separadas).
2. **Esperado**: igual à versão atual: o período de graça corre até o fim, e nenhuma linha `[GraceCancel]` aparece.
3. Com a hotkey segurada, block faz o bash com o arco, como no jogo.
4. Modos Toggle e Smart: entrar e sair normalmente; nenhuma linha `[GraceCancel]`.
5. Com a opção **ligada**: atirar, soltar a hotkey e, ainda no período de graça, voltar a segurar a hotkey **sem
   clicar**. O modo arco continua, o auto ataque volta a puxar a corda e nenhuma linha `[GraceCancel]` aparece.

## Cenário 9: SE e AE (SC-005)

Repetir os cenários 1, 4 e 10 (passo 1) no SE 1.5.97 e no AE com a mesma DLL.

## Cenário 10: magias voltam depois do modo arco (US4, SC-006)

1. Espada na direita e magia de cura na esquerda. Entrar e sair do modo arco 10 vezes, alternando: Hold (fim do
   período de graça), Hold com cancelamento por ataque, Toggle (segundo toque), Smart e embainhar com a tecla do jogo.
   **Esperado**: nas 10, espada na direita e magia na esquerda. Log: `[Equip] enter capture hand=left kind=spell` e
   `[Equip] restore spell hand=left ... result=equipped`.
2. Magias diferentes nas duas mãos; depois a mesma magia nas duas: cada mão volta com a sua; o arco não fica na mão.
3. Magia na direita e escudo na esquerda: magia na direita, escudo na esquerda.
4. Magia de nível Master (duas mãos): volta ocupando as duas mãos; uma única linha `restore spell hand=both`.
5. Pergaminho na esquerda e espada na direita: comportamento igual ao de hoje (log `kind=item` para o pergaminho).
6. Com a opção **Skip Equip Animation** ligada, repetir o passo 1 uma vez em cada modo: as magias voltam do mesmo jeito.

## Portão de compilação

Build release e debug sem erros nem avisos novos.
