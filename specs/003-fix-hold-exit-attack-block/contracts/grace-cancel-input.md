# Contract: entrada durante o período de graça do modo Hold

Comportamento que o jogador observa e que o [quickstart](../quickstart.md) verifica. Vale para mouse e controle, SE e AE.

**Pré-condições**: modo Hold, Auto Attack ligado, `CancelHoldExitDelayOnAttackPatch = true`, hotkey solta e o
período de graça (`SheathedDelaySeconds` > 0) ainda correndo.

## Garantias

1. **Reconhecimento**: um "pressionar" de `"Right Attack/Block"` ou `"Left Attack/Block"` encerra o modo arco no mesmo
   quadro.
2. **Nada com o arco**: nenhum evento do botão que cancelou chega ao jogo enquanto o arco está na mão. Não há bash,
   flecha nem puxada de corda causados por esse clique.
3. **Arma sacada**: o equipamento anterior (inclusive magias, ver garantia 8) volta sacado, mesmo que estivesse
   guardado ao entrar no modo arco.
4. **Ação única**:
   - ataque → exatamente um ataque simples com a mão direita, mesmo com o botão segurado;
   - block → a ação do botão esquerdo com o equipamento anterior, mantida enquanto o botão físico estiver pressionado
     e encerrada ao soltar; um toque (botão solto antes de o equipamento ficar pronto) só cancela o modo arco.
5. **No tempo certo**: a ação começa no primeiro quadro em que o equipamento está pronto e no máximo 3 s depois do
   clique. Depois de 3 s, nada é enviado.
6. **Descarte limpo**: menu, diálogo, estado que bloqueia entrada, hotkey pressionada de novo ou transformação
   descartam a ação. O personagem nunca fica preso atacando, bloqueando ou com o botão "segurado".
7. **Depois da ação**: quando a ação termina e o botão é solto, a entrada volta ao normal; cliques novos são do jogo.
   Um clique novo antes de o equipamento ficar pronto substitui a ação pendente (vale o último botão); depois de a
   ação sair, um clique novo do mesmo botão encerra a ação do mod e vai direto para o jogo.
8. **Magias voltam** (vale para **qualquer** saída do modo arco, em todos os modos, não só no período de graça): cada
   magia que estava em uma mão ao entrar volta para a mesma mão; uma magia de duas mãos volta ocupando as duas; uma
   magia que o jogador não conhece mais é ignorada. O arco nunca fica na mão depois da saída.

## Sem mudança

- Opção desligada: ataque e block no período de graça seguem como hoje (o período corre até o fim).
- Fora do período de graça, incluindo com a hotkey pressionada: nenhuma mudança; block com o arco continua sendo bash,
  como no jogo.
- Modos Toggle e Smart (não promovido a Hold): nenhuma mudança.
- Chave do INI e chaves de texto da opção.
