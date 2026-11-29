#ifndef LOJA_H
#define LOJA_H
#include <stdint.h>
#include "save.h"

/* Loja de cartas: o jogador ganha fichas jogando e compra cartas. Cada visita mostra
   LOJA_SLOTS cartas sorteadas pela chance de cada raridade. */
enum { NCARTAS = SAVE_NCARTAS, LOJA_SLOTS = 4, LOJA_MAX_CARTA = 9, LOJA_MAX_FICHAS = 999,
       LOJA_RENOVAR = 1, FICHAS_INICIAIS = 5 };
enum { RAR_COMUM, RAR_RARA, RAR_EPICA, RAR_LENDARIA, N_RARIDADES };
enum { AV_NADA, AV_COMPROU, AV_SEM_FICHAS, AV_VENDIDA, AV_LIMITE, AV_RENOVADA };

typedef struct {
    const char *nome, *efeito;
    int raridade, preco;
} Carta;

typedef struct {
    int pronta, sel;                 /* pronta: o estoque ja foi sorteado nesta visita */
    int estoque[LOJA_SLOTS];         /* indice da carta em cada vitrine */
    int vendido[LOJA_SLOTS];
    unsigned int seed;
    uint32_t fichas;                 /* copia do Save, so para desenhar */
    int cartas[NCARTAS];
    int aviso, aviso_t;              /* resultado da ultima acao e por quantos quadros mostrar */
} Loja;

const Carta *loja_carta(int i);
const char *loja_raridade(int r);
int  loja_chance(int r);                          /* em % */
int  loja_chance_carta(int i);                    /* chance de uma vitrine ser a carta i, em decimos de % */
void loja_sincronizar(Loja *l, Save *sv);         /* da as fichas iniciais (1a vez) e copia o save */
void loja_renovar(Loja *l, unsigned int seed);    /* sorteia as vitrines de novo, de graca */
int  loja_comprar(Loja *l, Save *sv);             /* compra a vitrine l->sel; 1 se o save mudou */
int  loja_renovar_pago(Loja *l, Save *sv, unsigned int seed);   /* paga LOJA_RENOVAR ficha */
void loja_premio(Save *sv, int rodadas_ganhas, int venceu, int duelo);   /* fichas do fim da partida */
#endif
