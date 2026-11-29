#ifndef GAME_H
#define GAME_H

enum { EU, RIVAL };
enum { LUPA, CURATIVO, LATA, ALGEMA, SERRA, INVERSOR, CELULAR, NITENS };
/* CURATIVO = cigarro, LATA = cerveja */
/* acoes: atirar no outro, atirar em si, ou usar o item (A_ITEM + tipo) */
/* cartas da loja, na mesma ordem de loja.c; cada jogador leva ate 2 para a partida */
enum { C_ULTIMA, C_BALA, C_SOBREV, C_DEALER, C_INTERF, C_REVIRA, C_CONTRATO, C_NEGOCIO, C_DESTINO,
       C_CORINGA, C_RECOMECO,
       C_SANGUE, C_MAOS, C_SUSPIRO, C_VISAO, C_MUNICAO, C_TROCA, C_SEGUNDA,
       C_CURATIVO, C_SORTE, C_ESCUDO, C_DANO, NCARTAS_JOGO };
enum { NSLOT_CARTA = 2 };
/* acoes: atirar no outro, atirar em si, usar o item (A_ITEM + tipo) ou usar a carta (A_CARTA + quadrado) */
enum { A_OUTRO, A_SI, A_ITEM, A_CARTA = A_ITEM + NITENS, NACOES = A_CARTA + NSLOT_CARTA };
enum { RODADAS = 3, MAX_ITENS = 4 };     /* um item em cada quadrado da mesa */

typedef struct {
    int bala[8], total, pos;       /* 1 = cartucho real, 0 = festim */
    int vida[2], vida_max, item[2][NITENS];
    int vez, serrada, preso[2], visto;   /* visto: o rival olhou com a lupa */
    int rodada, fim, vencedor;
    unsigned int seed;
    int duelo, vitorias[2];        /* dois jogadores: melhor de 3 rodadas */
    /* ultimo disparo, para a animacao: ev conta os tiros */
    int ev, ev_quem, ev_alvo, ev_real, ev_dano;   /* ev_dano: vida que o alvo realmente perdeu */
    int cano;                      /* cano serrado: visual ate o fim da rodada */
    int cel_pos, cel_val;          /* cartucho revelado pelo celular */
    int evi, evi_quem, evi_tipo, evi_val;   /* ultimo item usado (animacao) */
    int cx, cx_n[2], cx_item[2][MAX_ITENS]; /* caixa de itens: cx conta as aberturas */
    int slot[2][MAX_ITENS];        /* o que ha em cada quadrado: tipo + 1, ou 0 se vazio */
    int cx_slot[2][MAX_ITENS];     /* em que quadrado caiu cada item da caixa */
    int escolhido;                 /* quadrado do item que sera usado */
    int cslot[2][NSLOT_CARTA];     /* carta + 1 em cada quadrado de carta, ou 0 se vazio */
    int bonus[2], escudo[2], destino[2], negocio[2];   /* efeitos de carta ativos na rodada */
    int repete[2], gratis[2];      /* Segunda Chance: joga de novo apos o tiro; Maos Ligeiras: proximo item nao gasta */
    int rev_usada[2], ultima_carta[2];   /* Reviravolta so uma vez; ultima carta de cada um (-1 nenhuma) */
    int ganho[2];                  /* fichas a receber (Ultimo negocio); quem joga neste console recolhe */
    int evc, evc_quem, evc_carta;  /* ultima carta usada (animacao) */
    char msg[400];
} Game;

void game_reset(Game *g, unsigned int seed);
int  game_pode(const Game *g, int acao);
int  game_act(Game *g, int acao);      /* acao de quem esta na vez */
int  game_rival(const Game *g);        /* acao escolhida pelo computador */
void game_restantes(const Game *g, int *reais, int *festins);
#endif
