#ifndef GAME_H
#define GAME_H

enum { EU, RIVAL };
enum { LUPA, CURATIVO, LATA, ALGEMA, SERRA, NITENS };
/* acoes: atirar no outro, atirar em si, ou usar o item (A_ITEM + tipo) */
enum { A_OUTRO, A_SI, A_ITEM, NACOES = A_ITEM + NITENS };
enum { RODADAS = 3, MAX_ITENS = 4 };

typedef struct {
    int bala[8], total, pos;       /* 1 = cartucho real, 0 = festim */
    int vida[2], vida_max, item[2][NITENS];
    int vez, serrada, preso[2], visto;   /* visto: o rival olhou com a lupa */
    int rodada, fim, vencedor;
    unsigned int seed;
    char msg[400];
} Game;

void game_reset(Game *g, unsigned int seed);
int  game_pode(const Game *g, int acao);
int  game_act(Game *g, int acao);      /* acao de quem esta na vez */
int  game_rival(const Game *g);        /* acao escolhida pelo computador */
void game_restantes(const Game *g, int *reais, int *festins);
#endif
