#ifndef UI_H
#define UI_H
#include <stdint.h>
#include "game.h"
#include "sprites.h"

/* fornecidas pelo backend de desenho (gfx.c no console) */
void spr(int id, int x, int y, int w, int h, uint32_t argb);
void spr_parte(int id, int sx, int sy, int sw, int sh, int x, int y, int w, int h, uint32_t argb);
void txt(int x, int y, int escala, uint32_t argb, const char *s);

enum { TELA_MENU, TELA_CONFIG, TELA_JOGO };
enum { M_JOGAR, M_COOP, M_CONFIG, M_SAIR, M_TOTAL };
enum { C_VELOCIDADE, C_VIBRACAO, C_VOLTAR, C_TOTAL };
enum { ANIM_FIM = 90, ANIM_IMPACTO = 32, ANIM_ITEM = 96, CX_FIM = 170, CAM_FIM = 120 };

typedef struct {
    int tela, sel_menu, sel_config, sel_acao;
    int velocidade, vibracao;          /* 0 lenta, 1 normal, 2 rapida */
    int coop, falta_controle, espiando;  /* coop: duelo local */
    int item_anim, cx_anim, cx_vista, cam_anim;   /* animacao de item, da caixa, e a caixa ja vista */
    int anim;                          /* quadro da animacao do tiro, -1 sem */
    Game g, antes;                     /* antes: o que se ve durante o tiro */
    uint32_t quadro;
} Ui;

void ui_draw(const Ui *u);
#endif
