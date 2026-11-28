/* musica e efeitos do jogo, criados por codigo; o tiro, a lupa e o cigarro vem de gravacoes */
#ifndef SINTESE_H
#define SINTESE_H
#include "game.h"

/* os 7 sons de item ficam em ordem: SOM_ITEM + tipo */
enum {
    SOM_MOVE, SOM_OK, SOM_VOLTA, SOM_MIRA, SOM_ARMA, SOM_TIRO, SOM_CLIQUE, SOM_DANO,
    SOM_ITEM, SOM_BAU_ABRE = SOM_ITEM + NITENS, SOM_BAU_FECHA, SOM_PEGA, SOM_GUARDA,
    SOM_CAIXA_ABRE, SOM_BALA, SOM_CAIXA_FECHA, SOM_VITORIA, SOM_DERROTA, SOM_TOTAL
};
enum { SOM_TAXA = 24000 };

void sintese_criar(void);                    /* gera tudo; chamar uma vez, antes de misturar */
void som_tocar(int id);                      /* pode ser chamada pelo jogo a qualquer hora */
void som_volume(int musica, int efeitos);    /* 0 (desligado) a 3 */
void som_misturar(float *saida, int n);      /* n amostras mono a 48 kHz, entre -1 e 1 */
#endif
