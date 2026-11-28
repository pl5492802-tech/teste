#include "sons.h"
#include "sintese.h"

static void caixas(const Ui *u)
{
    const Game *g = &u->g;
    int t = u->cx_anim, itens = itens_fim(g), total = g->cx_n[0] + g->cx_n[1];
    if (t < itens) {
        if (t == BAU_SURGE) som_tocar(SOM_BAU_ABRE);
        if (t == BAU_ABERTO + total * PEGA + BAU_PAUSA) som_tocar(SOM_BAU_FECHA);
    } else {
        int b = t - itens;
        if (b == BALAS_SURGE) som_tocar(SOM_CAIXA_ABRE);
        if (b == BALAS_FECHA) som_tocar(SOM_CAIXA_FECHA);
    }
}

static int acabou(const Ui *u)
{
    return u->tela == TELA_JOGO && u->g.fim && u->anim < 0 && u->cam_anim < 0 && u->cx_anim < 0;
}

void sons_do_jogo(const Ui *a, const Ui *u)
{
    if (u->tela == TELA_INTRO || a->tela == TELA_INTRO) return;
    if (u->tela != a->tela) {
        som_tocar(u->tela == TELA_MENU ? SOM_VOLTA : SOM_OK);
        return;
    }
    if (u->tela == TELA_MENU) {
        if (u->sel_menu != a->sel_menu) som_tocar(SOM_MOVE);
        return;
    }
    if (u->tela == TELA_CONFIG) {
        if (u->sel_config != a->sel_config) som_tocar(SOM_MOVE);
        if (u->velocidade != a->velocidade || u->vibracao != a->vibracao ||
            u->musica != a->musica || u->efeitos != a->efeitos) som_tocar(SOM_OK);
        return;
    }
    if (a->g.fim && !u->g.fim) som_tocar(SOM_OK);                    /* jogar de novo */
    if (u->anim >= 0) {
        if (a->anim < 0) som_tocar(SOM_ARMA);
        if (u->anim == ANIM_IMPACTO && a->anim != ANIM_IMPACTO)
            som_tocar(u->g.ev_real ? SOM_TIRO : SOM_CLIQUE);
    }
    if (u->cam_anim == 40 && a->cam_anim != 40) som_tocar(SOM_DANO);  /* os quadradinhos piscam */
    if (u->item_anim >= 0 && a->item_anim < 0) som_tocar(SOM_ITEM + u->g.evi_tipo);
    if (u->nos_itens != a->nos_itens || (u->nos_itens && u->sel_item != a->sel_item))
        if (u->anim < 0) som_tocar(SOM_MOVE);
    if (u->cx_anim >= 0 && u->cx_anim != a->cx_anim) caixas(u);
    if (acabou(u) && !acabou(a))
        som_tocar(u->coop || u->g.vencedor == EU ? SOM_VITORIA : SOM_DERROTA);
}
