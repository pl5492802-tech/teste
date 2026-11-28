#include <stdio.h>
#include <string.h>
#include "ui.h"

#define SEM 0xFFFFFFFF
enum { BRANCO = 0xFFEDE6DA, CINZA = 0xFF807870, VERMELHO = 0xFFE03038, VERDE = 0xFF70D878,
       AMARELO = 0xFFF8C848, TELINHA = 0xFFC8D8B0 };

static void caixa(int x, int y, int w, int h, uint32_t borda)
{
    spr(S_BRANCO, x, y, w, h, borda);
    spr(S_BRANCO, x + 4, y + 4, w - 8, h - 8, 0xFF141012);
}

/* camera da cena: foco (cxx, cyy) com zoom cz em porcentagem; so a cena usa, o HUD nao */
enum { VIDA_Y = 400, VIDA_W = 200, VIDA_H = 44, FOCO_Y = VIDA_Y + VIDA_H / 2 };   /* caixa de vida sob cada monitor */
static int cz = 100, cxx = 640, cyy = 360;

static int tx(int x) { return (x - cxx) * cz / 100 + 640; }
static int ty(int y) { return (y - cyy) * cz / 100 + 360; }

static void cspr(int id, int x, int y, int w, int h, uint32_t cor)
{
    spr(id, tx(x), ty(y), tx(x + w) - tx(x), ty(y + h) - ty(y), cor);
}

static void cspr_parte(int id, int sx, int sy, int sw, int sh, int x, int y, int w, int h, uint32_t cor)
{
    spr_parte(id, sx, sy, sw, sh, tx(x), ty(y), tx(x + w) - tx(x), ty(y + h) - ty(y), cor);
}

/* t = quadro da camera (0 a CAM_FIM) ou -1: centraliza em (fx, FOCO_Y), espera e volta */
static void camera(int t, int fx)
{
    if (t < 0) {
        cz = 100; cxx = 640; cyy = 360;
        return;
    }
    int p = t < 30 ? t * 100 / 30 : t < CAM_FIM - 30 ? 100 : (CAM_FIM - t) * 100 / 30;
    int e = p * p * (300 - 2 * p) / 10000;      /* suaviza o comeco e o fim */
    cz = 100 + 140 * e / 100;
    cxx = 640 + (fx - 640) * e / 100;
    cyy = 360 + (FOCO_Y - 360) * e / 100;
}

/* sprite centrado em cx, apoiado em base, ampliado em porcentagem */
static void em_pe(int id, int cx, int base, int pct, uint32_t cor)
{
    int w = SPR[id].w * pct / 100, h = SPR[id].h * pct / 100;
    cspr(id, cx - w / 2, base - h, w, h, cor);
}

/* largura em letras, contando acentos UTF-8 uma vez */
static int letras(const char *s)
{
    int n = 0, maior = 0;
    for (; *s; s++) {
        if (*s == '\n') n = 0;
        else if ((*s & 0xC0) != 0x80 && ++n > maior) maior = n;
    }
    return maior;
}

static void centro(int cx, int y, int escala, uint32_t cor, const char *s)
{
    txt(cx - letras(s) * 5 * escala, y, escala, cor, s);
}


static const char *nome_curto[NITENS] = { "Lupa", "Cigarro", "Cerveja", "Algema", "Serra", "Inversor", "Celular" };

static void ret(int x, int y, int w, int h, uint32_t cor) { spr(S_BRANCO, x, y, w, h, cor); }

/* onda triangular de 0 a m */
static int tri(int x, int m)
{
    x %= 2 * m;
    return x < m ? x : 2 * m - x;
}

static uint32_t alfa(int a)
{
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    return (uint32_t)a << 24 | 0x00FFFFFF;
}

/* a parte do cano que a serra corta: linha do sprite da arma onde fica o corte */
enum { ARMA_TOPO = 110, ARMA_CORTE = 165 };

/* arma em primeira pessoa; com o cano serrado some o trecho da frente */
static void arma(int frame, int cx, int base, int pct, int cano)
{
    int id = S_ARMA0 + frame, w = SPR[id].w * pct / 100, h = SPR[id].h * pct / 100;
    if (!cano) {
        cspr(id, cx - w / 2, base - h, w, h, SEM);
        return;
    }
    int corte = ARMA_CORTE * pct / 100, esq = cx - w / 2;
    cspr_parte(id, 0, ARMA_CORTE, SPR[id].w, SPR[id].h - ARMA_CORTE, esq, base - h + corte, w, h - corte, SEM);
    cspr(S_BRANCO, esq + 62 * pct / 100, base - h + corte - 1, 73 * pct / 100, 4 * pct / 100 + 2, 0xFFC8CCD0);
}

static void anel(int x, int y, int s)
{
    ret(x, y, s, s, 0xFFB0B0B8);
    ret(x + s / 6, y + s / 6, s * 2 / 3, s * 2 / 3, 0xFF141012);
}

/* desenho de cada item em um quadrado de lado s */
static void icone(int it, int x, int y, int s)
{
    switch (it) {
    case LUPA: {
        int w = s * 8 / 10;
        spr(S_LUPA, x + s / 10, y, w, w * 92 / 90, SEM);
        break;
    }
    case CURATIVO:
        ret(x, y + s * 5 / 12, s, s / 6, 0xFFF0EBDD);
        ret(x, y + s * 5 / 12, s / 4, s / 6, 0xFFD8883C);
        ret(x + s - s / 8, y + s * 5 / 12, s / 8, s / 6, 0xFFE03038);
        break;
    case LATA:
        ret(x + s / 4, y, s / 2, s, 0xFF3C8C4C);
        ret(x + s / 4, y, s / 2, s / 12 + 1, 0xFFC0C0C0);
        ret(x + s / 4, y + s * 3 / 8, s / 2, s / 4, AMARELO);
        break;
    case ALGEMA:
        anel(x, y + s / 4, s * 5 / 12);
        anel(x + s * 7 / 12, y + s / 4, s * 5 / 12);
        ret(x + s * 5 / 12, y + s * 7 / 16, s / 6 + 1, s / 8, 0xFFB0B0B8);
        break;
    case SERRA:
        ret(x, y + s * 3 / 8, s / 3, s / 4, 0xFF8A5A2B);
        ret(x + s / 3, y + s * 3 / 8, s * 2 / 3, s / 4, 0xFFC8CCD0);
        for (int i = 0; i < 5; i++) ret(x + s / 3 + i * s * 2 / 15, y + s * 5 / 8, s / 15 + 1, s / 10, 0xFF9098A0);
        break;
    case INVERSOR: {
        int w = s * 3 / 8;
        spr(S_REAL, x + s / 8, y + s / 8, w, w * 153 / 100, SEM);
        spr(S_FESTIM, x + s * 9 / 16, y + s / 8, w, w * 156 / 122, SEM);
        break;
    }
    default:
        ret(x + s / 4, y, s / 2, s, 0xFF707880);
        ret(x + s / 4 + s / 20, y + s / 10, s / 2 - s / 10, s * 8 / 10, 0xFF58B0E0);
        break;
    }
}

/* animacao de uso do item, t = quadro (0 a ANIM_ITEM) */
static void painel_item(int it, int val, int t)
{
    caixa(380, 232, 520, 380, AMARELO);
    switch (it) {
    case SERRA:
        if (t <= 60) {
            spr_parte(S_ARMA0, 0, ARMA_TOPO, 184, 159, 456, 270, 368, 318, SEM);
        } else {
            spr_parte(S_ARMA0, 0, ARMA_CORTE, 184, 104, 456, 380, 368, 208, SEM);
            ret(580, 378, 146, 5, 0xFFC8CCD0);
            spr_parte(S_ARMA0, 0, ARMA_TOPO, 184, 55, 456, 270 + (t - 60) * 8, 368, 110, alfa(255 - (t - 60) * 7));
        }
        if (t >= 8 && t <= 60) {
            int bx = 480 + tri(t * 9, 80);
            ret(bx, 372, 180, 16, 0xFFC8CCD0);
            for (int i = 0; i < 9; i++) ret(bx + i * 20, 388, 10, 8, 0xFF9098A0);
            ret(bx + 180, 366, 70, 28, 0xFF8A5A2B);
            for (int i = 0; i < 6; i++)
                ret(590 + (t * 37 + i * 53) % 110, 350 + (t * 23 + i * 71) % 36, 6, 6, i & 1 ? AMARELO : 0xFFFFFFFF);
        }
        break;
    case LUPA: {
        int sw = tri(t * 3, 40) - 20;
        spr(S_LUPA, 540 + sw, 300 + sw / 2, 200, 205, SEM);
        break;
    }
    case CURATIVO:
        icone(CURATIVO, 520, 400, 240);
        for (int i = 0; i < 3; i++)
            spr(S_FUMACA, 700 + i * 20 - t / 4, 380 - (t * 2 + i * 45) % 130, 90, 76,
                alfa(160 - (t * 3 + i * 40) % 160));
        if (t > 50) spr(S_CORACAO, 560, 330 - (t - 50), 70, 59, SEM);
        break;
    case LATA: {
        icone(LATA, 530, 300, 220);
        int k = t - 40, y = 330 - k * 6 + k * k / 5;
        if (k > 0 && y < 560) spr(val ? S_REAL : S_FESTIM, 720 + k * 4, y, 60, 92, SEM);
        break;
    }
    case ALGEMA: {
        int k = t < 50 ? t : 50;
        anel(420 + k * 2, 380, 130);
        anel(640 - k * 2, 380, 130);
        if (t >= 50) centro(640, 300, 3, AMARELO, "CLIC!");
        break;
    }
    case INVERSOR: {
        int k = t < 60 ? t : 60, arco = (k < 30 ? k : 60 - k) * 3;
        spr(S_REAL, 500 + k * 220 / 60, 380 - arco, 80, 122, SEM);
        spr(S_FESTIM, 720 - k * 220 / 60, 380 + arco / 2, 90, 115, SEM);
        if (t > 60) centro(640, 300, 3, AMARELO, "INVERTIDO!");
        break;
    }
    default:
        icone(CELULAR, 500, 270, 280);
        centro(640, 400, 4, 0xFF203040, (t / 12 & 1) ? "..." : "?");
        break;
    }
}

/* a caixa abre e solta os itens de cada jogador, t = quadro (0 a CX_FIM) */
static void painel_caixa(const Game *g, int t, const char *eu, const char *outro)
{
    int tampa = t < 40 ? 0 : t - 40 > 30 ? 30 : t - 40;
    int sx = t > 15 && t < 40 ? ((t / 3 & 1) ? 3 : -3) : 0;
    caixa(200, 140, 880, 460, AMARELO);
    centro(640, 156, 3, AMARELO, "CAIXA DE ITENS");
    if (t >= 40) {
        int b = (t - 40) * 2;
        if (b > 40) b = 40;
        ret(540 - b + sx, 250 - b / 2, 200 + 2 * b, 110 + b, 0x40F8C848);
    }
    ret(560 + sx, 250, 160, 110, 0xFF8A5A2B);
    ret(560 + sx, 286, 160, 4, 0xFF5A3A1C);
    ret(560 + sx, 322, 160, 4, 0xFF5A3A1C);
    ret(560 + sx, 250, 8, 110, 0xFF5A3A1C);
    ret(712 + sx, 250, 8, 110, 0xFF5A3A1C);
    ret(552 + sx + tampa * 5, 232 - tampa, 176, 22, 0xFF6E4620);
    for (int p = 0; p < 2; p++) {
        int y0 = 384 + p * 96;
        txt(224, y0 + 20, 1, TELINHA, p ? outro : eu);
        for (int k = 0; k < g->cx_n[p]; k++) {
            int idade = t - (70 + (p * 4 + k) * 8);
            if (idade < 0) continue;
            int x = 400 + k * 110, pulo = idade < 12 ? (12 - idade) * 4 : 0;
            icone(g->cx_item[p][k], x, y0 - pulo, 56);
            centro(x + 28, y0 + 60, 1, BRANCO, nome_curto[g->cx_item[p][k]]);
        }
    }
    int reais, festins;
    char b[32];
    game_restantes(g, &reais, &festins);
    caixa(790, 196, 260, 170, CINZA);
    txt(806, 204, 2, BRANCO, "CARGA");
    for (int i = 0; i < reais; i++) spr(S_REAL, 806 + i * 32, 232, 24, 37, SEM);
    snprintf(b, sizeof b, "%d reais", reais);
    txt(806, 272, 1, VERMELHO, b);
    for (int i = 0; i < festins; i++) spr(S_FESTIM, 806 + i * 32, 296, 29, 37, SEM);
    snprintf(b, sizeof b, "%d festins", festins);
    txt(806, 336, 1, BRANCO, b);
    if (t > 60) centro(640, 572, 1, CINZA, "A: continuar");
}

static void fundo_menu(void)
{
    spr(S_BRANCO, 0, 0, 1280, 720, 0xFF231D1F);
    for (int y = 0; y < 720; y += 90) {
        spr(S_BRANCO, 0, y, 1280, 3, 0xFF1A1517);
        for (int x = (y / 90 & 1) * 80; x < 1280; x += 160)
            spr(S_BRANCO, x, y, 3, 90, 0xFF1A1517);
    }
}

static void menu(const Ui *u)
{
    static const int botao[M_TOTAL] = { S_BOTAO0, S_BOTAO1, S_BOTAO2, S_BOTAO3 };
    static const char *dica[M_TOTAL] = {
        "Um jogador contra o coelho", "Jogador 1 contra Jogador 2, um controle para cada",
        "Velocidade do coelho e vibração", "Voltar ao Aurora" };
    fundo_menu();
    spr(S_LOGO, 40, 30, 642, 224, SEM);
    em_pe(S_COELHO, 250, 580, 130, SEM);
    em_pe(u->sel_menu == M_SAIR ? S_CARA3 : S_CARA5, 540, 560, 130, SEM);
    spr(S_BRANCO, 80, 578, 620, 22, 0xFF4A2C1C);
    for (int i = 0; i < 4; i++) {
        spr(S_FESTIM, 730 + i * 55, 90, 60, 79, SEM);
        spr(S_REAL, 730 + i * 55, 190, 50, 79, SEM);
    }
    for (int i = 0; i < M_TOTAL; i++) {
        int w = i == u->sel_menu ? 340 : 300, h = SPR[botao[i]].h * w / SPR[botao[i]].w;
        int y = 150 + i * 115;
        if (i == u->sel_menu) spr(S_BRANCO, 1070 - w / 2 - 6, y - 6, w + 12, h + 12, AMARELO);
        spr(botao[i], 1070 - w / 2, y, w, h, i == u->sel_menu ? SEM : 0xFFA0A0A0);
    }
    centro(640, 640, 2, BRANCO, dica[u->sel_menu]);
    centro(640, 688, 1, CINZA, "Direcional: escolher   A: confirmar");
}

static void config(const Ui *u)
{
    static const char *vel[3] = { "Lenta", "Normal", "Rápida" };
    char t[3][64];
    fundo_menu();
    centro(640, 90, 4, BRANCO, "CONFIGURAÇÕES");
    snprintf(t[0], 64, "Coelho:  < %s >", vel[u->velocidade]);
    snprintf(t[1], 64, "Vibração:  < %s >", u->vibracao ? "Ligada" : "Desligada");
    snprintf(t[2], 64, "Voltar");
    for (int i = 0; i < C_TOTAL; i++) {
        caixa(340, 240 + i * 110, 600, 80, i == u->sel_config ? AMARELO : CINZA);
        centro(640, 260 + i * 110, 2, i == u->sel_config ? AMARELO : BRANCO, t[i]);
    }
    centro(640, 650, 1, CINZA, "Esquerda/direita: mudar   B: voltar");
    em_pe(S_CARA1, 170, 520, 130, SEM);
    spr(S_LUPA, 1050, 360, 120, 123, SEM);
}

/* uma das telinhas do cenario: rodada e nome (a vida fica na caixa da mesa) */
static void telinha(int cx, const char *nome, const Game *g, int p)
{
    char t[32];
    snprintf(t, sizeof t, "RODADA %d", g->rodada);
    centro(cx, 292, 2, TELINHA, t);
    centro(cx, 330, 1, g->vez == p ? AMARELO : CINZA, nome);
    if (g->preso[p]) centro(cx, 352, 1, AMARELO, "ALGEMADO");
}

static void troca(int *a, int *b) { int x = *a; *a = *b; *b = x; }

/* ve a partida pelo lado do Jogador 2: ele passa a ser "EU" */
static void virar(Game *g)
{
    troca(&g->vida[0], &g->vida[1]);
    for (int i = 0; i < NITENS; i++) troca(&g->item[0][i], &g->item[1][i]);
    troca(&g->preso[0], &g->preso[1]);
    troca(&g->vitorias[0], &g->vitorias[1]);
    for (int i = 0; i < MAX_ITENS; i++) troca(&g->cx_item[0][i], &g->cx_item[1][i]);
    troca(&g->cx_n[0], &g->cx_n[1]);
    g->evi_quem = !g->evi_quem;
    g->vez = !g->vez;
    g->ev_quem = !g->ev_quem;
    g->ev_alvo = !g->ev_alvo;
    g->vencedor = !g->vencedor;
}

/* vida de um jogador, logo abaixo do monitor dele. Se p for o alvo, os quadradinhos
   perdidos piscam e somem (t = quadro da camera) */
static void caixa_vida(int cx, const char *nome, const Game *g, int p, int alvo, int dano, int t)
{
    enum { Q = 28, G = 5 };
    int x = cx - VIDA_W / 2, esc = cz >= 150 ? 2 : 1;
    cspr(S_BRANCO, x, VIDA_Y, VIDA_W, VIDA_H, 0xFF6E5A50);
    cspr(S_BRANCO, x + 4, VIDA_Y + 4, VIDA_W - 8, VIDA_H - 8, 0xFF0C0A0A);
    int x0 = cx - (g->vida_max * Q + (g->vida_max - 1) * G) / 2;
    for (int i = 0; i < g->vida_max; i++) {
        uint32_t c = i < g->vida[p] ? 0xFFC8B8A8 : 0xFF2A2222;
        if (p == alvo && i >= g->vida[p] - dano && i < g->vida[p]) {
            if (t >= 75) c = 0xFF2A2222;
            else if (t >= 40) c = (t / 5 & 1) ? 0xFFE03038 : 0xFFC8B8A8;
        }
        cspr(S_BRANCO, x0 + i * (Q + G), VIDA_Y + 8, Q, Q, c);
    }
    if (cz >= 150) txt(tx(cx) - letras(nome) * 5 * esc, ty(VIDA_Y - 22), esc, p == alvo ? AMARELO : BRANCO, nome);
}

static void jogo(const Ui *original)
{
    /* no duelo, quem esta agindo fica sempre na parte de baixo da tela */
    Ui visao = *original;
    int lado = 0;
    if (visao.coop) {
        lado = visao.anim >= 0 || visao.cam_anim >= 0 ? visao.antes.vez : visao.g.fim ? visao.g.vencedor : visao.g.vez;
        if (lado) {
            virar(&visao.g);
            virar(&visao.antes);
        }
    }
    const Ui *u = &visao;
    char eu[40] = "VOCÊ", outro[40] = "COELHO";
    static const char *acao[NACOES] = { "Atirar no coelho", "Atirar em mim", "Lupa", "Cigarro", "Cerveja",
                                        "Algema", "Serra", "Inversor", "Celular" };
    static const char *explica[NACOES] = {
        "Tira vida do rival\nse for real.", "Se for festim, você\njoga de novo.",
        "Mostra o próximo\ncartucho.", "Recupera 1 vida.", "Ejeta o cartucho\natual.",
        "O rival perde\na próxima vez.", "Cano serrado: o\nprox. tiro tira 2.",
        "Troca o cartucho\natual (real/festim).", "Revela um cartucho\nadiante." };
    int animando = u->anim >= 0, t = u->anim;
    int itanim = u->item_anim >= 0, cxanim = u->cx_anim >= 0, camanim = u->cam_anim >= 0;
    const Game *g = animando && t < ANIM_IMPACTO + 16 ? &u->antes : &u->g;
    const Game *e = &u->g;          /* dados do disparo */
    int quadro = animando ? (t / 8 > 7 ? 7 : t / 8) : 0;
    int atingido = animando && e->ev_real && t >= ANIM_IMPACTO && t < ANIM_IMPACTO + 40;
    char s[160];
    if (u->coop) {
        snprintf(eu, sizeof eu, "JOGADOR %d  (%d)", lado + 1, g->vitorias[EU]);
        snprintf(outro, sizeof outro, "JOGADOR %d  (%d)", 2 - lado, g->vitorias[RIVAL]);
    }

    camera(u->cam_anim, camanim && e->ev_alvo == RIVAL ? 1130 : 152);   /* foca em quem levou o tiro */
    cspr(S_CENA, 0, 0, 1280, 720, SEM);

    /* coelho */
    if (animando && e->ev_quem == RIVAL && e->ev_alvo == EU) {
        int f = e->ev_real ? quadro : (quadro > 2 ? 2 : quadro);
        em_pe(S_MIRA0 + f, 640, 382, 170, SEM);
    } else if (animando && e->ev_alvo == RIVAL) {
        int dx = atingido ? ((t / 3 & 1) ? 10 : -10) : 0;
        em_pe(atingido ? S_CARA2 : S_CARA4, 640 + dx, 370, 150, SEM);
        if (atingido) spr(S_FOGO, 560, 190, 160, 148, SEM);
    } else if (g->fim) {
        em_pe(g->vencedor == EU ? S_CARA3 : S_CARA5, 640, 370, 160, SEM);
    } else {
        em_pe(S_COELHO, 640, 382 + (int)(u->quadro / 30 & 1) * 3, 112, SEM);
    }

    if (!camanim) {
        telinha(152, eu, g, EU);
        telinha(1130, outro, g, RIVAL);
    }

    /* arma em primeira pessoa */
    if (animando && e->ev_quem == EU && e->ev_alvo == RIVAL) {
        int f = e->ev_real ? quadro : (quadro > 1 ? 0 : quadro);
        arma(f, 640, 720, 145, g->cano);
    } else if (animando && e->ev_quem == EU) {
        int desce = t < ANIM_IMPACTO ? t * 8 : 256;
        arma(0, 640, 720 + desce, 145, g->cano);
        if (atingido) spr(S_FOGO, 440, 380, 400, 370, SEM);
    } else if (!g->fim && g->vez == EU && !itanim && !camanim) {
        arma(0, 640, 720, 130, g->cano);
    }
    {
        const Game *pv = animando || camanim ? &u->antes : g;     /* a vida so cai quando a camera olha */
        int dano = camanim && e->ev_real ? (u->antes.serrada ? 2 : 1) : 0;
        int al = camanim ? e->ev_alvo : -1;
        caixa_vida(152, eu, pv, EU, al, dano, u->cam_anim);
        caixa_vida(1130, outro, pv, RIVAL, al, dano, u->cam_anim);
    }
    camera(-1, 640);
    if (atingido && e->ev_alvo == EU) spr(S_BRANCO, 0, 0, 1280, 720, 0x70D00000);

    /* mensagem do alto */
    caixa(260, 4, 760, 128, CINZA);
    if (!animando) {
        const char *m = g->msg[0] ? g->msg : "A rodada vai começar...";
        int linhas = 1;
        for (const char *p = m; *p; p++) linhas += *p == '\n';
        /* letra grande quando couber */
        int escala = linhas <= 3 && letras(m) <= 36 ? 2 : 1;
        txt(276, 10, escala, BRANCO, m);
    } else if (t < ANIM_IMPACTO) {
        centro(640, 45, 2, BRANCO, "...");
    } else {
        centro(640, 40, 3, e->ev_real ? VERMELHO : BRANCO, e->ev_real ? "BANG!" : "CLIQUE.");
    }

    if (g->fim && !animando) {
        caixa(340, 440, 600, 190, g->vencedor == EU ? VERDE : VERMELHO);
        if (u->coop) snprintf(s, sizeof s, "Jogador %d venceu!", lado + 1);
        else snprintf(s, sizeof s, "%s", g->vencedor == EU ? "Você ganhou!" : "Você perdeu...");
        centro(640, 470, u->coop ? 3 : 4, g->vencedor == EU ? VERDE : VERMELHO, s);
        centro(640, 575, 2, BRANCO, "A: jogar de novo   B: menu");
        return;
    }

    caixa(900, 568, 372, 144, CINZA);
    if (g->serrada) txt(916, 576, 1, AMARELO, "CANO SERRADO x2");
    else if (g->cano) txt(916, 576, 1, CINZA, "cano serrado");
    snprintf(s, sizeof s, "%s lupa %d  cigarro %d\ncerveja %d  algema %d  serra %d\ninversor %d  celular %d",
             u->coop ? "Rival:" : "Coelho:", g->item[RIVAL][LUPA], g->item[RIVAL][CURATIVO],
             g->item[RIVAL][LATA], g->item[RIVAL][ALGEMA], g->item[RIVAL][SERRA],
             g->item[RIVAL][INVERSOR], g->item[RIVAL][CELULAR]);
    txt(916, 646, 1, CINZA, s);

    if (!animando && !itanim && !cxanim && !camanim && g->vez == EU) {
        txt(916, 604, 1, AMARELO, explica[u->sel_acao]);
        caixa(8, 498, 390, 218, CINZA);
        for (int a = 0; a < NACOES; a++) {
            uint32_t cor = a == u->sel_acao ? AMARELO : game_pode(g, a) ? BRANCO : CINZA;
            if (a < A_ITEM) snprintf(s, sizeof s, "%s",
                                     u->coop && a == A_OUTRO ? "Atirar no rival" : acao[a]);
            else snprintf(s, sizeof s, "%s x%d", acao[a], g->item[EU][a - A_ITEM]);
            txt(24, 503 + a * 23, 2, cor, s);
        }
    }
    if (u->coop && g->vez == EU && !animando && !camanim) {
        snprintf(s, sizeof s, "Vez do Jogador %d", lado + 1);
        txt(12, 150, 1, AMARELO, s);
        if (u->falta_controle) txt(200, 150, 1, VERMELHO, "Ligue o controle 2");
        int cel = g->cel_pos >= g->pos && g->cel_pos < g->total;
        if (g->visto >= 0 || cel) {
            caixa(440, 400, 400, 60, AMARELO);
            if (!u->espiando) snprintf(s, sizeof s, "Y: espiar");
            else if (g->visto >= 0)
                snprintf(s, sizeof s, "Próximo: %s", g->visto ? "REAL" : "FESTIM");
            else snprintf(s, sizeof s, "Cartucho %d: %s", g->cel_pos - g->pos + 1, g->cel_val ? "REAL" : "FESTIM");
            centro(640, 410, 2, AMARELO, s);
        }
    } else if (g->vez == RIVAL && !animando && !camanim) {
        centro(200, 560, 2, AMARELO, "Vez do coelho...");
    }

    if (itanim) painel_item(e->evi_tipo, e->evi_val, u->item_anim);
    if (cxanim) painel_caixa(e, u->cx_anim, eu, outro);
}

void ui_draw(const Ui *u)
{
    if (u->tela == TELA_MENU) menu(u);
    else if (u->tela == TELA_CONFIG) config(u);
    else jogo(u);
}
