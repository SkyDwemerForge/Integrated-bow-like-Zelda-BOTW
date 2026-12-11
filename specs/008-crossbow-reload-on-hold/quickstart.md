# Quickstart: validação no jogo

**Feature**: [spec.md](spec.md) | **Trace**: [contracts/debug-trace.md](contracts/debug-trace.md)

## Pré-requisitos

- Build **debug** instalada por último no MO2 (a última build instalada é a que vale).
- Skyrim SE ou AE com o Dawnguard (bestas), uma besta escolhida como arco do mod, pelo menos 30 virotes.
- Modo **Hold**, **Auto Attack** ligado, "S delay" no padrão (1,0 s), equipamento anterior: espada e escudo.
- Log: `Documents\My Games\Skyrim Special Edition\SKSE\INTEGRATEDBOW.log`.

## Cenário 0 — Portão: qual evento interrompe o disparo (research R3)

Pode ser feito com a build de hoje, antes de qualquer código.

1. Entrar no modo arco com a besta, armar e soltar a hotkey.
2. **Logo depois de o virote sair**, abrir o console (o jogo pausa) e digitar `player.sae attackStop`. Fechar o
   console.
3. Observar: a recarga parou? A besta continua sacada? No log, depois do `notify 'attackStop' -> <1|0>`, o
   `auto Releasing -> Idle` aparece logo (estado de ataque voltou a `kNone`)?
4. Com a besta ainda sacada e sem virote, abrir o console e digitar `player.sae reloadStart`. A recarga completa toca?
   O log mostra o clip de recarga e `arrowAttach`?
5. Segurar a hotkey: a besta arma e dispara normalmente?
6. Se o passo 3 falhar, repetir com `IdleStop` e depois com `IdleForceDefaultState`.

**Sobre o tempo do console**: o código vai mandar o evento logo depois de `arrowRelease`, cerca de 400 ms antes de
`arrowAttach`. No log, conferir se a linha `notify '<candidato>'` veio antes ou depois da anotação `arrowAttach` do
disparo. Se veio depois, o candidato foi testado num ponto mais avançado do clip: o resultado vale só como indício, e a
confirmação definitiva fica para o cenário 1, já com o código (T015).

Anotar na research (R3) qual candidato passou nos quatro critérios e se o teste foi antes ou depois de `arrowAttach`.
**Se nenhum passar, parar e levar o plano B ao usuário antes de implementar.**

## Cenário 1 — Disparo sem recarga (US1, SC-001)

Soltar a hotkey e não tocar em nada, 20 vezes.

**Esperado**: o virote sai, a recarga não começa, o modo arco sai no fim do período de graça. No log, a cada vez:
`graph '<interrupção>' why=crossbow-interrupt result=1`, `reload deferred=1 why=interrupted`,
`auto Releasing -> Idle why=reload-deferred`, e o `ExitBowMode` sem nenhum clip de recarga ativo.

## Cenário 2 — Segurar de novo recarrega e arma (US2, SC-002)

10 disparos seguidos, segurando a hotkey de novo dentro do período de graça.

**Esperado**: a cada vez, `auto WaitingBow -> Reloading why=reload-on-hold`, `graph 'reloadStart' ... result=1`,
`reload start cmd=<id> holdFrame=<f>`, `auto Reloading -> Arming why=reloaded`, e o disparo seguinte sai. Só um
`reloadStart` por disparo, mesmo soltando e segurando a hotkey várias vezes durante a recarga.

**Caso extra (Edge Cases, "hotkey segurada de novo muito cedo")**: em 3 dos 10 disparos, soltar e segurar a hotkey de
novo **antes** de o virote sair. Esperado: o virote sai normalmente, a interrupção é mandada em `arrowRelease`, depois
`auto Releasing -> Idle why=reload-deferred` e, sem soltar a hotkey, `Idle -> WaitingBow -> Reloading` com um único
`reloadStart`.

## Cenário 3 — Soltar no meio da recarga (US2 cenário 3, FR-009)

Segurar de novo, soltar no meio da recarga.

**Esperado**: a recarga termina, nenhum virote sai, `auto Reloading -> Idle why=reloaded-hotkey-up`. No log,
`grace hold reason=reloading` durante a recarga e `grace resume` quando ela termina; o modo arco sai "S delay" depois do
`resume`, não antes.

## Cenário 4 — Ataque e block reais (US1 cenário 3, US2 cenário 4, SC-003)

10 vezes, metade com ataque e metade com block: (a) durante o período de graça com a recarga adiada; (b) durante a
recarga do cenário 2.

**Esperado**: o modo arco sai na hora, a espada volta e ataca ou o escudo levanta. `reload deferred=0 why=cancel`.
Nenhuma espera pela recarga.

## Cenário 5 — Último virote (Edge Cases, R8)

Deixar 1 virote, disparar, segurar a hotkey de novo.

**Esperado**: `reload deferred=0 why=no-ammo`, sem `reloadStart`, `auto WaitingBow -> Idle why=no-ammo`.

## Cenário 6 — Sem regressão (US3, SC-004)

Um ciclo de disparo em cada caso: arco no Hold com Auto Attack; besta no Toggle; besta no Hold sem Auto Attack; besta
equipada pelo jogador fora do modo arco.

**Esperado**: igual à build anterior. Nenhuma linha `graph '...'`, `reload` ou `grace hold` no log.

## Cenário 7 — Interrupções e trocas (Edge Cases)

Com a recarga adiada: (a) trocar de conjunto pela roda (spec 007); (b) levar um stagger; (c) abrir o menu de pausa e
voltar; (d) "S delay" = 0.

**Esperado**: (a) e (b) descartam a recarga (`why=cancel` na roda, que passa pelo `BeginCancel`; `why=exit` ou
`why=weapon-changed` nos outros casos) e nada fica preso; (c) o estado
continua depois do menu; (d) o modo arco sai logo depois do disparo, sem recarga.

## Cenário 8 — Compatibilidade (FR-012)

Repetir os cenários 1 e 2 em SE e AE, com e sem o SkipEquipAnimation.

Opcional, se houver um mod de animação de besta instalado (substituição de `CrossBow_Release.hkx` ou
`CrossBow_Reload.hkx`): repetir os cenários 1 e 2 com ele. Esperado: o fim da recarga é reconhecido pelo clip marcado
com o comando (`reload start`, depois `Reloading -> Arming why=reloaded`) mesmo com outro nome de arquivo; se o mod
tirar as anotações `arrowRelease` ou `arrowAttach`, anotar o resultado na research como incompatibilidade conhecida.

## Portão final

Build release e debug sem erros. Na release, nenhuma linha `[Trace]` no log.
