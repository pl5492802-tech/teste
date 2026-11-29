#ifndef SAVE_H
#define SAVE_H
#include <stdint.h>

#define SAVE_NCARTAS 11   /* quantidade de cartas da loja (ver loja.h) */

/* Tudo o que o jogo grava no disco: estatisticas das partidas e as configuracoes. */
typedef struct {
    uint32_t solo_jogadas, solo_vitorias, solo_derrotas;   /* contra o coelho */
    uint32_t coop_jogadas, coop_vitorias_j1, coop_vitorias_j2;   /* duelo local */
    uint32_t rodadas_ganhas, rodadas_perdidas;             /* so no modo solo */
    uint32_t sequencia, melhor_sequencia;                  /* vitorias seguidas no solo */
    /* configuracoes */
    uint8_t velocidade, vibracao, musica, efeitos;
    /* loja de cartas (campos novos ficam sempre no fim) */
    uint32_t fichas;
    uint8_t loja_ok;                 /* 1 depois que as fichas iniciais foram dadas */
    uint8_t cartas[SAVE_NCARTAS];    /* quantas de cada carta o jogador tem */
} Save;

void save_carregar(Save *s);                 /* zera tudo se nao houver arquivo valido */
int  save_gravar(const Save *s);             /* 1 se gravou */
#endif
