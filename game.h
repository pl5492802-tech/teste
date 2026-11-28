#ifndef GAME_H
#define GAME_H

enum { EU, RIVAL };
enum { LUPA, CURATIVO, LATA, ALGEMA, SERRA, INVERSOR, CELULAR, NITENS };
/* CURATIVO = cigarro, LATA = cerveja */
/* acoes: atirar no outro, atirar em si, ou usar o item (A_ITEM + tipo) */
enum { A_OUTRO, A_SI, A_ITEM, NACOES = A_ITEM + NITENS };
enum { RODADAS = 3, MAX_ITENS = 6 };

typedef struct {
    int bala[8], total, pos;       /* 1 = cartucho real, 0 = festim */
    int vida[2], vida_max, item[2][NITENS];
    int vez, serrada, preso[2], visto;   /* visto: o rival olhou com a lupa */
    int rodada, fim, vencedor;
    unsigned int seed;
    int duelo, vitorias[2];        /* dois jogadores: melhor de 3 rodadas */
    /* ultimo disparo, para a animacao: ev conta os tiros */
    int ev, ev_quem, ev_alvo, ev_real;
    int cano;                      /* cano serrado: visual ate o fim da rodada */
    int cel_pos, cel_val;          /* cartucho revelado pelo celular */
    int evi, evi_quem, evi_tipo, evi_val;   /* ultimo item usado (animacao) */
    int cx, cx_n[2], cx_item[2][MAX_ITENS]; /* caixa de itens: cx conta as aberturas */
    char msg[400];
} Game;

void game_reset(Game *g, unsigned int seed);
int  game_pode(const Game *g, int acao);
int  game_act(Game *g, int acao);      /* acao de quem esta na vez */
int  game_rival(const Game *g);        /* acao escolhida pelo computador */
void game_restantes(const Game *g, int *reais, int *festins);
#endif
