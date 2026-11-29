#ifndef UI_H
#define UI_H
#include <stdint.h>
#include "game.h"
#include "sprites.h"
#include "loja.h"
#include "save.h"

/* fornecidas pelo backend de desenho (gfx.c no console) */
void spr(int id, int x, int y, int w, int h, uint32_t argb);
void spr_parte(int id, int sx, int sy, int sw, int sh, int x, int y, int w, int h, uint32_t argb);
void txt(int x, int y, int escala, uint32_t argb, const char *s);

enum { TELA_MENU, TELA_CONFIG, TELA_JOGO, TELA_INTRO, TELA_LOJA, TELA_ESTAT, TELA_CARTAS, TELA_INDICE };
enum { INTRO_FIM = 240 };            /* abertura: 4 segundos (60 quadros por segundo) */
enum { M_JOGAR, M_COOP, M_ONLINE, M_ESTAT, M_CONFIG, M_SAIR, M_TOTAL };
enum { C_VELOCIDADE, C_VIBRACAO, C_MUSICA, C_EFEITOS, C_VOLTAR, C_TOTAL };
enum { ANIM_FIM = 90, ANIM_IMPACTO = 32, ANIM_ITEM = 96, CAM_FIM = 120, ANIM_CARTA = 100 };
/* caixa de itens: o bau abre, as maos pegam um item de cada vez, e ele fecha */
enum {
    BAU_SURGE = 24, BAU_PASSO = 6,
    BAU_ABERTO = BAU_SURGE + 5 * BAU_PASSO,
    PEGA = 70,                         /* quadros para pegar um item */
    BAU_PAUSA = 60, BAU_SOME = 18,
    MIRA_TROCA = 12,                   /* quadros para virar a arma */
};
/* a caixa de itens vem primeiro; depois dela, a de balas */
static inline int itens_fim(const Game *g)
{
    return BAU_ABERTO + (g->cx_n[0] + g->cx_n[1]) * PEGA + BAU_PAUSA + 5 * BAU_PASSO + BAU_SOME;
}
/* caixa de balas, em quadros (60 por segundo): aparece, abre, fica 15 s aberta, fecha e some */
enum {
    BALAS_SURGE = 30, BALAS_PASSO = 6,
    BALAS_ABERTA = BALAS_SURGE + 3 * BALAS_PASSO,
    BALAS_FECHA = BALAS_ABERTA + 15 * 60,
    BALAS_SOME = BALAS_FECHA + 4 * BALAS_PASSO,
    BALAS_FIM = BALAS_SOME + 30,
};

typedef struct {
    int tela, sel_menu, sel_config, sel_acao;
    int velocidade, vibracao;          /* 0 lenta, 1 normal, 2 rapida */
    int coop, falta_controle, espiando;  /* coop: duelo local */
    int online, lado_online;           /* partida online: cada console ve sempre o seu proprio lado (0 = J1, 1 = J2) */
    int dono_visto, dono_cel;          /* online: quem usou a lupa / o celular (so ele pode espiar), -1 ninguem */
    int item_anim, cx_anim, cx_vista, cam_anim;   /* animacao de item, da caixa, e a caixa ja vista */
    int anim;                          /* quadro da animacao do tiro, -1 sem */
    Game g, antes;                     /* antes: o que se ve durante o tiro */
    uint32_t quadro;
    int nos_itens, sel_item;           /* escolhendo item nos quadrados, e qual */
    int nos_cartas, sel_carta;         /* escolhendo nos 2 quadrados de carta, e qual */
    int carta_anim;                    /* quadro da animacao de carta, -1 sem */
    int equip[NSLOT_CARTA];            /* cartas levadas para a partida: carta + 1, ou 0 */
    int equip_slot, equip_sel;         /* tela de cartas: quadrado e carta marcados */
    int ind_sel;                       /* indice de cartas: posicao marcada na lista (por raridade) */
    int mira_t;                        /* quadros desde a ultima troca de mira */
    int musica, efeitos;               /* volume: 0 desligado a 3 */
    Loja loja;                         /* a loja de cartas */
    int intro_t;                       /* quadros da abertura */
    const Save *estat;                 /* o que a tela de estatisticas mostra */
} Ui;

void ui_draw(const Ui *u);
#endif
