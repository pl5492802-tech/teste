#include <stdio.h>
#include <string.h>
#include "ui.h"

#define SEM 0xFFFFFFFF
enum { BRANCO = 0xFFEDE6DA, CINZA = 0xFF807870, VERMELHO = 0xFFE03038, VERDE = 0xFF70D878,
       AMARELO = 0xFFF8C848, TELINHA = 0xFFC8D8B0, AZUL = 0xFF60A0F0 };

static void caixa(int x, int y, int w, int h, uint32_t borda)
{
    spr(S_BRANCO, x, y, w, h, borda);
    spr(S_BRANCO, x + 4, y + 4, w - 8, h - 8, 0xFF141012);
}

/* camera da cena: foco (cxx, cyy) com zoom cz em porcentagem; so a cena usa, o HUD nao */
enum { VIDA_Y = 335, VIDA_Q = 25, FOCO_Y = VIDA_Y + VIDA_Q / 2 };   /* vida dentro da tela de cada monitor */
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
    static const int arte[NITENS] = { S_IT_LUPA2, S_IT_MACO, S_IT_LATA, S_IT_ALGEMA, S_IT_SERRA,
                                      S_IT_INVERSOR, S_IT_CELULAR };
    int id = arte[it], w = SPR[id].w, h = SPR[id].h, m = w > h ? w : h;
    w = w * s / m;
    h = h * s / m;
    spr(id, x + (s - w) / 2, y + (s - h) / 2, w, h, SEM);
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
        icone(LUPA, 540 + sw, 300 + sw / 2, 220);
        break;
    }
    case CURATIVO:
        icone(CURATIVO, 520, 350, 240);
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
        centro(640, 357, 3, 0xFF203040, (t / 12 & 1) ? "..." : "?");
        break;
    }
}

/* a caixa de balas abre no meio da tela e mostra a carga, t = quadro (0 a BALAS_FIM) */
static void painel_balas(const Game *g, int t)
{
    enum { PCT = 180, BASE = 624, FRENTE = 167, BALA_Y = 131, BALA_W = 25, BALA_H = 49, VAO = 27 };
    int a = t < BALAS_SURGE ? t * 255 / BALAS_SURGE
          : t >= BALAS_SOME ? (BALAS_FIM - t) * 255 / (BALAS_FIM - BALAS_SOME) : 255;
    ret(0, 0, 1280, 720, (alfa(a) & 0xFF000000) | 0x00120D0E);

    /* quadro da caixa: 0 fechada ... 4 aberta; no fim volta ao contrario */
    int f = 0;
    if (t >= BALAS_SOME) f = 0;
    else if (t >= BALAS_FECHA) f = 3 - (t - BALAS_FECHA) / BALAS_PASSO;
    else if (t >= BALAS_ABERTA) f = 4;
    else if (t >= BALAS_SURGE) f = 1 + (t - BALAS_SURGE) / BALAS_PASSO;
    int id = S_CAIXA0 + f;
    int w = SPR[id].w * PCT / 100, h = SPR[id].h * PCT / 100;
    int x = 640 - w / 2, y = BASE - h;
    spr(id, x, y, w, h, alfa(a));
    if (f != 4) return;

    int reais, festins;
    game_restantes(g, &reais, &festins);
    int n = reais + festins, surge = alfa((t - BALAS_ABERTA) * 13);
    /* agrupadas por cor, para nao entregar a ordem dos cartuchos */
    for (int i = 0; i < n; i++) {
        int bx = 640 + (i * VAO - ((n - 1) * VAO + BALA_W) / 2) * PCT / 100;
        spr(i < reais ? S_BALA_VERM : S_BALA_AZUL, bx, y + BALA_Y * PCT / 100,
            BALA_W * PCT / 100, BALA_H * PCT / 100, surge);
    }
    /* a borda da frente da caixa passa por cima das balas */
    int fy = FRENTE * PCT / 100;
    spr_parte(id, 0, FRENTE, SPR[id].w, SPR[id].h - FRENTE, x, y + fy, w, h - fy, SEM);

    char b[32];
    centro(640, 36, 3, BRANCO, "CAIXA DE BALAS");
    snprintf(b, sizeof b, "%d %s", reais, reais == 1 ? "VERMELHA" : "VERMELHAS");
    centro(420, 636, 3, VERMELHO, b);
    snprintf(b, sizeof b, "%d %s", festins, festins == 1 ? "AZUL" : "AZUIS");
    centro(860, 636, 3, AZUL, b);
    centro(640, 696, 1, CINZA, "vermelha = real    azul = festim");
}

/* tabuleiro de 4 casas no canto esquerdo da mesa (0 1 em cima, 2 3 embaixo);
   quad_x e quad_y dao o centro de cada casa */
enum { MESA_X = 160, MESA_Y = 444, MESA_W = 340, MESA_H = 180, MESA_AFASTA = 50 };
static int quad_x(int q) { static const int x[MAX_ITENS] = { 341, 440, 276, 417 }; return x[q]; }
static int quad_y(int q) { return q < 2 ? 482 : 570; }
static int quad_lado(int q) { return q < 2 ? 60 : 74; }   /* a fileira de tras e menor */

static void item_na_casa(int it, int cx, int q)
{
    int s = quad_lado(q);
    icone(it, cx - s / 2, quad_y(q) - s / 2, s);
}

/* seta cheia: para cima ou para baixo, com a ponta centrada em cx */
static void seta(int cx, int y, int baixo, uint32_t cor)
{
    for (int i = 0; i < 7; i++) {
        int w = 6 + (baixo ? 6 - i : i) * 5;
        ret(cx - w / 2, y + i * 4, w, 4, cor);
    }
}

/* vai de a ate b conforme t anda de 0 a d, suavizando o comeco e o fim */
static int vai(int a, int b, int t, int d)
{
    int p = t <= 0 ? 0 : t >= d ? 100 : t * 100 / d;
    return a + (b - a) * (p * p * (300 - 2 * p) / 10000) / 100;
}

/* mao com o item centrado em (x, y) e escala s/100. base = primeiro sprite da mao
   (aberta, fundo, dedos); de_cima: o braco sai do alto da tela. it < 0: mao vazia */
static void mao(int base, int de_cima, int x, int y, int s, int it)
{
    int w = 48 * s / 100, h = 112 * s / 100;
    int mx = x - w / 2, my = y - (de_cima ? 84 : 28) * s / 100;
    int id = it < 0 ? base : base + 1;
    /* estica a ultima linha da manga ate a borda da tela */
    if (de_cima && my > 0) spr_parte(id, 0, 3, 48, 1, mx, 0, w, my + 3 * s / 100, SEM);
    if (!de_cima && my + h < 724) spr_parte(id, 0, 108, 48, 1, mx, my + 108 * s / 100, w, 720 - my - 108 * s / 100, SEM);
    spr(id, mx, my, w, h, SEM);
    if (it < 0) return;
    int lado = 32 * s / 100;
    icone(it, x - lado / 2, y - lado / 2, lado);
    spr(base + 2, mx, my, w, h, SEM);
}

/* centro da casa q do jogador p na tela da caixa: um tabuleiro de cada lado, espelhados */
static int vaga_x(int p, int q)
{
    return p ? 1280 + MESA_AFASTA - quad_x(q ^ 1) : quad_x(q) - MESA_AFASTA;
}

/* o bau abre e as maos pegam os itens, um de cada vez; t = quadro (0 a itens_fim) */
static void painel_itens(const Game *g, int t, const char *eu, const char *outro, int coop)
{
    enum { PCT = 140, BASE = 610, BOCA_Y = 455 };
    int n0 = g->cx_n[0], n1 = g->cx_n[1], total = n0 + n1;
    int fecha = BAU_ABERTO + total * PEGA + BAU_PAUSA, some = fecha + 5 * BAU_PASSO;
    int a = t < BAU_SURGE ? t * 255 / BAU_SURGE : t >= some ? (some + BAU_SOME - t) * 255 / BAU_SOME : 255;
    ret(0, 0, 1280, 720, alfa(a) & 0xFF000000);

    /* quadro do bau: 0 fechado ... 5 aberto */
    int f = 0;
    if (t >= some) f = 0;
    else if (t >= fecha) f = 4 - (t - fecha) / BAU_PASSO;
    else if (t >= BAU_ABERTO) f = 5;
    else if (t >= BAU_SURGE) f = 1 + (t - BAU_SURGE) / BAU_PASSO;
    int id = S_BAU0 + f, w = SPR[id].w * PCT / 100, h = SPR[id].h * PCT / 100;
    spr(id, 640 - w / 2, BASE - h, w, h, alfa(a));
    if (t < BAU_ABERTO || t >= some) return;

    /* quadrados dos dois lados, com o que ja estava neles */
    int vazio[2][MAX_ITENS] = { { 0 } };
    for (int p = 0; p < 2; p++)
        for (int k = 0; k < g->cx_n[p]; k++) vazio[p][g->cx_slot[p][k]] = 1;
    /* a ordem alterna entre os dois jogadores */
    int vez_p = -1, vez_k = 0, passo = 0, ordem = 0;
    for (int k = 0; k < MAX_ITENS; k++)
        for (int p = 0; p < 2; p++) {
            if (k >= g->cx_n[p]) continue;
            int d = t - BAU_ABERTO - ordem++ * PEGA;
            if (d >= 62) vazio[p][g->cx_slot[p][k]] = 0;   /* ja guardado */
            if (d >= 0 && d < PEGA) { vez_p = p; vez_k = k; passo = d; }
        }
    spr(S_MESA, MESA_X - MESA_AFASTA, MESA_Y, MESA_W, MESA_H, SEM);
    spr(S_MESA_D, 1280 + MESA_AFASTA - MESA_X - MESA_W, MESA_Y, MESA_W, MESA_H, SEM);
    for (int p = 0; p < 2; p++)
        for (int q = 0; q < MAX_ITENS; q++)
            if (g->slot[p][q] && !vazio[p][q]) item_na_casa(g->slot[p][q] - 1, vaga_x(p, q), q);
    centro(300, 416, 1, AMARELO, eu);
    centro(980, 416, 1, AMARELO, outro);
    if (!n0) centro(280, 636, 1, CINZA, "mochila cheia");
    if (!n1) centro(1000, 636, 1, CINZA, "mochila cheia");

    int nome_item = -1;
    if (vez_p >= 0) {
        int p = vez_p, d = passo, it = g->cx_item[p][vez_k];
        int base = !p ? S_MAO_EU_ABERTA : coop ? S_MAO_OUTRO_ABERTA : S_MAO_PATA_ABERTA;
        int fora = p ? -220 : 900, mostra = p ? 390 : 330;
        int q = g->cx_slot[p][vez_k], vx = vaga_x(p, q), vy = quad_y(q);
        if (d < 18) {                           /* a mao entra no bau */
            mao(base, p, 640, vai(fora, BOCA_Y, d, 18), 400, -1);
        } else if (d < 24) {                    /* agarra */
            mao(base, p, 640, BOCA_Y, 400, it);
        } else if (d < 52) {                    /* levanta e mostra */
            int balanco = d >= 40 ? (d / 3 & 1) * 4 : 0;
            mao(base, p, 640, vai(BOCA_Y, mostra, d - 24, 16) + balanco, vai(400, 540, d - 24, 16), it);
            if (d >= 34) nome_item = it;
        } else if (d < 62) {                    /* leva para o lado do dono */
            mao(base, p, vai(640, vx, d - 52, 10), vai(mostra, vy, d - 52, 10), vai(540, 250, d - 52, 10), it);
        } else {                                /* solta e sai */
            mao(base, p, vx, vai(vy, fora, d - 62, 8), 250, -1);
        }
    }

    ret(430, 12, 420, 62, 0xFF141012);
    centro(640, 20, 3, AMARELO, "CAIXA DE ITENS");
    if (nome_item >= 0) {
        int y = vez_p ? 590 : 90;
        ret(440, y - 8, 400, 64, 0xFF141012);
        centro(640, y, 3, BRANCO, nome_curto[nome_item]);
    }
    if (t > 60) centro(640, 692, 1, CINZA, "A: pular");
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
    static const int botao[M_TOTAL] = {
        S_BOTAO0, S_BOTAO1, S_BOTAO_ONLINE, S_BOTAO_ESTAT, S_BOTAO2, S_BOTAO3 };
    static const char *dica[M_TOTAL] = {
        "Um jogador contra o coelho", "Jogador 1 contra Jogador 2, um controle para cada",
        "Jogue contra um amigo em outro console", "Suas partidas, vitórias e derrotas",
        "Velocidade do coelho e vibração", "Voltar ao Aurora" };
    fundo_menu();
    spr(S_LOGO, 40, 30, 642, 224, SEM);
    em_pe(S_COELHO, 250, 580, 130, SEM);
    em_pe(u->sel_menu == M_SAIR ? S_CARA3 : S_CARA5, 540, 560, 130, SEM);
    spr(S_BRANCO, 80, 578, 620, 22, 0xFF4A2C1C);
    for (int i = 0; i < 4; i++) {
        spr(S_FESTIM, 710 + i * 50, 90, 60, 79, SEM);
        spr(S_REAL, 710 + i * 50, 190, 50, 79, SEM);
    }
    for (int i = 0; i < M_TOTAL; i++) {
        /* todos com a mesma altura de espaco, para caberem os seis */
        int w = i == u->sel_menu ? 290 : 260, h = SPR[botao[i]].h * w / SPR[botao[i]].w;
        int y = 36 + i * 98 - (i == u->sel_menu ? 4 : 0);
        if (i == u->sel_menu) spr(S_BRANCO, 1070 - w / 2 - 6, y - 6, w + 12, h + 12, AMARELO);
        spr(botao[i], 1070 - w / 2, y, w, h, i == u->sel_menu ? SEM : 0xFFA0A0A0);
    }
    centro(640, 640, 2, BRANCO, dica[u->sel_menu]);
    centro(640, 688, 1, CINZA, "Direcional: escolher   A: confirmar");
}

static void config(const Ui *u)
{
    static const char *vel[3] = { "Lenta", "Normal", "Rápida" };
    static const char *vol[4] = { "Desligado", "Baixo", "Médio", "Alto" };
    char t[C_TOTAL][64];
    fundo_menu();
    centro(640, 70, 4, BRANCO, "CONFIGURAÇÕES");
    snprintf(t[C_VELOCIDADE], 64, "Coelho:  < %s >", vel[u->velocidade]);
    snprintf(t[C_VIBRACAO], 64, "Vibração:  < %s >", u->vibracao ? "Ligada" : "Desligada");
    snprintf(t[C_MUSICA], 64, "Música:  < %s >", vol[u->musica]);
    snprintf(t[C_EFEITOS], 64, "Efeitos:  < %s >", vol[u->efeitos]);
    snprintf(t[C_VOLTAR], 64, "Voltar");
    for (int i = 0; i < C_TOTAL; i++) {
        caixa(340, 160 + i * 92, 600, 68, i == u->sel_config ? AMARELO : CINZA);
        centro(640, 176 + i * 92, 2, i == u->sel_config ? AMARELO : BRANCO, t[i]);
    }
    centro(640, 650, 1, CINZA, "Esquerda/direita: mudar   B: voltar");
    em_pe(S_CARA1, 170, 520, 130, SEM);
    spr(S_LUPA, 1050, 360, 120, 123, SEM);
}

/* uma linha de um quadro de estatisticas: nome a esquerda, numero a direita */
static void linha_estat(int x, int y, const char *nome, uint32_t valor)
{
    char t[16];
    txt(x + 32, y, 2, BRANCO, nome);
    snprintf(t, sizeof t, "%u", (unsigned)valor);
    centro(x + 460, y, 2, AMARELO, t);
}

static void tela_estat(const Ui *u)
{
    const Save *s = u->estat;
    fundo_menu();
    centro(640, 50, 4, BRANCO, "ESTATÍSTICAS");
    if (!s) return;
    caixa(90, 140, 530, 460, CINZA);
    centro(355, 165, 2, VERDE, "CONTRA O COELHO");
    linha_estat(90, 225, "Partidas", s->solo_jogadas);
    linha_estat(90, 275, "Vitórias", s->solo_vitorias);
    linha_estat(90, 325, "Derrotas", s->solo_derrotas);
    linha_estat(90, 375, "Rodadas ganhas", s->rodadas_ganhas);
    linha_estat(90, 425, "Rodadas perdidas", s->rodadas_perdidas);
    linha_estat(90, 475, "Sequência atual", s->sequencia);
    linha_estat(90, 525, "Melhor sequência", s->melhor_sequencia);
    caixa(660, 140, 530, 460, CINZA);
    centro(925, 165, 2, AZUL, "DUELO LOCAL");
    linha_estat(660, 225, "Partidas", s->coop_jogadas);
    linha_estat(660, 275, "Vitórias do J1", s->coop_vitorias_j1);
    linha_estat(660, 325, "Vitórias do J2", s->coop_vitorias_j2);
    centro(640, 660, 1, CINZA, "B: voltar");
}

static const uint32_t COR_RAR[N_RARIDADES] = { 0xFFB0B0B0, 0xFF60A0F0, 0xFFC070F0, 0xFFF8C848 };

static void paragrafo(int cx, int y, int larg, uint32_t cor, const char *s);

/* quebra o texto em linhas de no maximo larg letras, entre palavras */
static void quebrar(const char *s, char *out, size_t cap, int larg)
{
    size_t n = 0;
    int col = 0;
    while (*s && n + 1 < cap) {
        const char *w = s;
        int len = 0;
        while (*w && *w != ' ') { if ((*w & 0xC0) != 0x80) len++; w++; }
        if (col && col + 1 + len > larg) { out[n++] = '\n'; col = 0; }
        else if (col) { if (n + 1 < cap) out[n++] = ' '; col++; }
        for (; s < w && n + 1 < cap; s++) { out[n++] = *s; if ((*s & 0xC0) != 0x80) col++; }
        while (*s == ' ') s++;
    }
    out[n] = 0;
}

/* uma das telinhas do cenario: rodada e nome (a vida e desenhada entre eles) */
static void telinha(int cx, const char *nome, const Game *g, int p)
{
    char t[32];
    snprintf(t, sizeof t, "RODADA %d", g->rodada);
    centro(cx, 286, 2, TELINHA, t);
    centro(cx, 316, 1, g->vez == p ? AMARELO : CINZA, nome);
    int y = 361;
    if (g->preso[p]) { centro(cx, y, 1, AMARELO, "ALGEMADO"); y += 15; }
    /* efeitos de carta ativos */
    if (g->bonus[p]) { snprintf(t, sizeof t, "+%d DANO", g->bonus[p]); centro(cx, y, 1, VERMELHO, t); y += 15; }
    if (g->escudo[p]) { centro(cx, y, 1, AZUL, "ESCUDO"); y += 15; }
    if (g->destino[p]) { centro(cx, y, 1, AMARELO, "DESTINO"); y += 15; }
    if (g->negocio[p]) { centro(cx, y, 1, VERDE, "NEGÓCIO"); y += 15; }
    if (g->repete[p]) { centro(cx, y, 1, AMARELO, "2ª CHANCE"); y += 15; }
    if (g->gratis[p]) centro(cx, y, 1, AZUL, "MÃOS LIGEIRAS");
}

static void troca(int *a, int *b) { int x = *a; *a = *b; *b = x; }

/* ve a partida pelo lado do Jogador 2: ele passa a ser "EU" */
static void virar(Game *g)
{
    troca(&g->vida[0], &g->vida[1]);
    for (int i = 0; i < NITENS; i++) troca(&g->item[0][i], &g->item[1][i]);
    troca(&g->preso[0], &g->preso[1]);
    troca(&g->vitorias[0], &g->vitorias[1]);
    for (int i = 0; i < MAX_ITENS; i++) {
        troca(&g->cx_item[0][i], &g->cx_item[1][i]);
        troca(&g->cx_slot[0][i], &g->cx_slot[1][i]);
        troca(&g->slot[0][i], &g->slot[1][i]);
    }
    troca(&g->cx_n[0], &g->cx_n[1]);
    for (int i = 0; i < NSLOT_CARTA; i++) troca(&g->cslot[0][i], &g->cslot[1][i]);
    troca(&g->bonus[0], &g->bonus[1]);
    troca(&g->escudo[0], &g->escudo[1]);
    troca(&g->destino[0], &g->destino[1]);
    troca(&g->negocio[0], &g->negocio[1]);
    troca(&g->repete[0], &g->repete[1]);
    troca(&g->gratis[0], &g->gratis[1]);
    troca(&g->rev_usada[0], &g->rev_usada[1]);
    troca(&g->ultima_carta[0], &g->ultima_carta[1]);
    troca(&g->ganho[0], &g->ganho[1]);
    g->evc_quem = !g->evc_quem;
    g->evi_quem = !g->evi_quem;
    g->vez = !g->vez;
    g->ev_quem = !g->ev_quem;
    g->ev_alvo = !g->ev_alvo;
    g->vencedor = !g->vencedor;
}

/* animacao de uso de carta, t = quadro (0 a ANIM_CARTA) */
static void painel_carta(const Game *e, const char *quem, int t)
{
    const Carta *k = loja_carta(e->evc_carta);
    char b[96];
    caixa(300, 200, 680, 400, AMARELO);
    snprintf(b, sizeof b, "%s usou:", quem);
    centro(640, 222, 2, BRANCO, b);
    int w = t < 20 ? 150 * t / 20 : 150;           /* a carta vira */
    if (w < 4) w = 4;
    caixa(640 - w / 2, 262, w, 180, COR_RAR[k->raridade]);
    if (t >= 20) centro(640, 336, 2, COR_RAR[k->raridade], loja_raridade(k->raridade));
    centro(640, 462, 3, COR_RAR[k->raridade], k->nome);
    if (t >= 20) paragrafo(640, 520, 56, TELINHA, k->efeito);
}

/* vida de um jogador, na tela do monitor dele. Se p for o alvo, os quadradinhos
   perdidos piscam e somem (t = quadro da camera) */
static void caixa_vida(int cx, const char *nome, const Game *g, int p, int alvo, int dano, int t)
{
    enum { Q = VIDA_Q, G = 5 };
    int esc = cz >= 150 ? 2 : 1;
    int x0 = cx - (g->vida_max * Q + (g->vida_max - 1) * G) / 2;
    for (int i = 0; i < g->vida_max; i++) {
        uint32_t c = i < g->vida[p] ? 0xFFC8B8A8 : 0xFF2A2222;
        if (p == alvo && i >= g->vida[p] - dano && i < g->vida[p]) {
            if (t >= 75) c = 0xFF2A2222;
            else if (t >= 40) c = (t / 5 & 1) ? 0xFFE03038 : 0xFFC8B8A8;
        }
        cspr(S_BRANCO, x0 + i * (Q + G), VIDA_Y, Q, Q, c);
    }
    if (cz >= 150) txt(tx(cx) - letras(nome) * 5 * esc, ty(VIDA_Y - 22), esc, p == alvo ? AMARELO : BRANCO, nome);
}

static void jogo(const Ui *original)
{
    /* no duelo, quem esta agindo fica sempre na parte de baixo da tela */
    Ui visao = *original;
    int lado = 0;
    if (visao.coop) {
        if (visao.online) lado = visao.lado_online;     /* online: a tela e sempre a minha */
        else lado = visao.anim >= 0 || visao.cam_anim >= 0 ? visao.antes.vez : visao.g.fim ? visao.g.vencedor : visao.g.vez;
        if (lado) {
            virar(&visao.g);
            virar(&visao.antes);
        }
    }
    const Ui *u = &visao;
    char eu[40] = "VOCÊ", outro[40] = "COELHO";
    static const char *explica[NACOES] = {
        "Tira vida do rival\nse for real.", "Se for festim, você\njoga de novo.",
        "Mostra o próximo\ncartucho.", "Recupera 1 vida.", "Ejeta o cartucho\natual.",
        "O rival perde\na próxima vez.", "Cano serrado: o\nprox. tiro tira 2.",
        "Troca o cartucho\natual (real/festim).", "Revela um cartucho\nadiante." };
    int animando = u->anim >= 0, t = u->anim;
    int itanim = u->item_anim >= 0, cxanim = u->cx_anim >= 0, camanim = u->cam_anim >= 0;
    int cartanim = u->carta_anim >= 0;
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
    cspr(S_MESA, MESA_X, MESA_Y, MESA_W, MESA_H, SEM);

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
        /* a boca do cano olha para a tela */
        int tremor = atingido ? ((t / 3 & 1) ? 12 : -12) : 0;
        em_pe(S_ARMA_MIM, 640 + tremor, 720, 400, SEM);
        if (atingido) spr(S_FOGO, 440, 255, 400, 370, SEM);
    } else if (!g->fim && g->vez == EU && !itanim && !cartanim && !camanim) {
        /* ao trocar a mira, a arma nova sobe */
        int sobe = u->mira_t < MIRA_TROCA ? (MIRA_TROCA - u->mira_t) * 22 : 0;
        if (u->sel_acao == A_SI) em_pe(S_ARMA_MIM, 640, 720 + sobe, 330, SEM);
        else arma(0, 640, 720 + sobe, 130, g->cano);
    }
    {
        const Game *pv = animando || camanim ? &u->antes : g;     /* a vida so cai quando a camera olha */
        int dano = camanim && e->ev_real ? e->ev_dano : 0;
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
        if (u->online) snprintf(s, sizeof s, "%s", g->vencedor == EU ? "Você ganhou!" : "Você perdeu...");
        else if (u->coop) snprintf(s, sizeof s, "Jogador %d venceu!", lado + 1);
        else snprintf(s, sizeof s, "%s", g->vencedor == EU ? "Você ganhou!" : "Você perdeu...");
        centro(640, 470, u->coop && !u->online ? 3 : 4, g->vencedor == EU ? VERDE : VERMELHO, s);
        if (!u->online) centro(640, 575, 2, BRANCO, "A: jogar de novo   B: menu");
        else if (u->lado_online == 0) centro(640, 575, 2, BRANCO, "A: revanche   B: sair");
        else centro(640, 575, 2, BRANCO, "Aguardando a revanche...   B: sair");
        return;
    }

    /* os quadrados com os itens */
    int minha = !animando && !itanim && !cartanim && !cxanim && !camanim && g->vez == EU;
    if (!animando && !camanim) {
        for (int q = 0; q < MAX_ITENS; q++) {
            int marcado = minha && u->nos_itens && q == u->sel_item;
            if (marcado) spr(S_MESA_SEL0 + q, MESA_X, MESA_Y, MESA_W, MESA_H, SEM);
            if (g->slot[EU][q]) item_na_casa(g->slot[EU][q] - 1, quad_x(q), q);
        }
        /* os 2 quadrados de carta, ao lado esquerdo do tabuleiro de itens */
        txt(10, 446, 1, CINZA, "CARTAS");
        for (int sl = 0; sl < NSLOT_CARTA; sl++) {
            int c = g->cslot[EU][sl] - 1, y = 468 + sl * 80;
            int marcado = minha && u->nos_cartas && sl == u->sel_carta;
            int pode = minha && c >= 0 && game_pode(g, A_CARTA + sl);
            caixa(6, y, 150, 72, marcado ? AMARELO : CINZA);
            if (c < 0) centro(81, y + 28, 1, CINZA, "vazio");
            else paragrafo(81, y + 10, 13, pode ? COR_RAR[loja_carta(c)->raridade] : CINZA, loja_carta(c)->nome);
        }
    }
    if (minha) {
        const char *alvo = !u->coop ? "ATIRAR NO COELHO" : lado ? "ATIRAR NO JOGADOR 1" : "ATIRAR NO JOGADOR 2";
        for (int a = A_OUTRO; a <= A_SI; a++) {
            int y = 456 + a * 52, ativa = !u->nos_itens && !u->nos_cartas && u->sel_acao == a;
            uint32_t cor = ativa ? AMARELO : CINZA;
            caixa(804, y, 456, 46, cor);
            seta(836, y + 9, a == A_SI, cor);
            txt(868, y + 7, 2, ativa ? AMARELO : BRANCO, a == A_SI ? "ATIRAR EM MIM" : alvo);
        }
        if (u->nos_cartas) {
            int c = g->cslot[EU][u->sel_carta] - 1;
            caixa(270, 636, 520, 80, AMARELO);
            if (c < 0) {
                txt(284, 664, 1, CINZA, "Quadrado de carta vazio");
            } else {
                const Carta *k = loja_carta(c);
                char w[160];
                quebrar(k->efeito, w, sizeof w, 48);
                txt(284, 642, 1, COR_RAR[k->raridade], k->nome);
                txt(284, 664, 1, game_pode(g, A_CARTA + u->sel_carta) ? BRANCO : CINZA, w);
            }
        } else if (u->nos_itens) {
            int tipo = g->slot[EU][u->sel_item] - 1;
            caixa(8, 630, 260, 86, AMARELO);
            txt(18, 635, 1, AMARELO, tipo < 0 ? "Vazio" : nome_curto[tipo]);
            if (tipo >= 0) txt(18, 658, 1, game_pode(g, A_ITEM + tipo) ? BRANCO : CINZA, explica[A_ITEM + tipo]);
        } else {
            txt(12, 690, 1, CINZA, "< itens");
        }
    }
    if (u->coop && g->vez == EU && !animando && !camanim) {
        snprintf(s, sizeof s, "Vez do Jogador %d", lado + 1);
        txt(12, 150, 1, AMARELO, s);
        if (u->falta_controle) txt(200, 150, 1, VERMELHO, "Ligue o controle 2");
        int vis = g->visto >= 0 && (!u->online || u->dono_visto == lado);
        int cel = g->cel_pos >= g->pos && g->cel_pos < g->total && (!u->online || u->dono_cel == lado);
        if (vis || cel) {
            caixa(440, 400, 400, 60, AMARELO);
            if (!u->espiando) snprintf(s, sizeof s, "Y: espiar");
            else if (vis)
                snprintf(s, sizeof s, "Próximo: %s", g->visto ? "REAL" : "FESTIM");
            else snprintf(s, sizeof s, "Cartucho %d: %s", g->cel_pos - g->pos + 1, g->cel_val ? "REAL" : "FESTIM");
            centro(640, 410, 2, AMARELO, s);
        }
    } else if (g->vez == RIVAL && !animando && !camanim) {
        if (u->online) { snprintf(s, sizeof s, "Vez do Jogador %d...", 2 - lado); centro(640, 680, 2, AMARELO, s); }
        else centro(640, 680, 2, AMARELO, "Vez do coelho...");
    }

    if (itanim) painel_item(e->evi_tipo, e->evi_val, u->item_anim);
    if (cartanim) painel_carta(e, e->evc_quem == EU ? eu : outro, u->carta_anim);
    if (cxanim) {
        int itens = itens_fim(e);
        if (u->cx_anim < itens) painel_itens(e, u->cx_anim, eu, outro, u->coop);
        else painel_balas(e, u->cx_anim - itens);
    }
}

/* abertura: o nome do jogo e, embaixo, o autor; aparece, fica e some antes do menu */
static void intro(const Ui *u)
{
    int t = u->intro_t, a = 255;
    if (t < 40) a = t * 255 / 40;
    else if (t > INTRO_FIM - 40) a = (INTRO_FIM - t) * 255 / 40;
    if (a < 0) a = 0;
    fundo_menu();
    spr(S_LOGO, 222, 150, 835, 291, SEM);
    centro(640, 480, 3, AMARELO, "created by redzin");
    ret(0, 0, 1280, 720, (uint32_t)(255 - a) << 24);       /* preto por cima: entra e sai suave */
}

/* texto centrado, quebrando linhas entre palavras com no maximo "larg" letras */
static void paragrafo(int cx, int y, int larg, uint32_t cor, const char *s)
{
    char linha[96];
    while (*s) {
        int i = 0, n = 0, corte = 0;
        while (s[i] && i < (int)sizeof linha - 1) {
            if (s[i] == ' ') corte = i;
            if ((s[i] & 0xC0) != 0x80 && ++n > larg) break;
            i++;
        }
        if (s[i] && corte) i = corte;
        memcpy(linha, s, (size_t)i);
        linha[i] = 0;
        centro(cx, y, 1, cor, linha);
        y += 24;
        s += i;
        while (*s == ' ') s++;
    }
}

static void tela_loja(const Ui *u)
{
    static const uint32_t cor_rar[N_RARIDADES] = { 0xFFB0B0B0, 0xFF60A0F0, 0xFFC070F0, 0xFFF8C848 };
    static const char *const aviso[] = { "", "Carta comprada!", "Fichas insuficientes.",
        "Essa carta já foi vendida.", "Você já tem o máximo dessa carta.", "Vitrine renovada." };
    const Loja *l = &u->loja;
    char t[64];
    fundo_menu();
    centro(640, 50, 4, BRANCO, "LOJA DE CARTAS");
    snprintf(t, sizeof t, "Fichas: %u", (unsigned)l->fichas);
    centro(640, 130, 2, AMARELO, t);
    for (int i = 0; i < LOJA_SLOTS; i++) {
        int c = l->estoque[i], x = 40 + i * 305, cx = x + 142;
        const Carta *k = loja_carta(c);
        caixa(x, 190, 285, 360, i == l->sel ? AMARELO : CINZA);
        centro(cx, 215, 1, cor_rar[k->raridade], loja_raridade(k->raridade));
        paragrafo(cx, 260, 24, BRANCO, k->nome);
        paragrafo(cx, 325, 24, TELINHA, k->efeito);
        snprintf(t, sizeof t, "Você tem: %d", l->cartas[c]);
        centro(cx, 460, 1, CINZA, t);
        if (l->vendido[i]) {
            centro(cx, 500, 2, VERMELHO, "VENDIDA");
        } else {
            snprintf(t, sizeof t, "%d fichas", k->preco);
            centro(cx, 500, 2, AMARELO, t);
        }
    }
    if (l->aviso_t > 0) centro(640, 580, 2, l->aviso == AV_COMPROU || l->aviso == AV_RENOVADA ? VERDE : VERMELHO,
                               aviso[l->aviso]);
    snprintf(t, sizeof t, "X: renovar a vitrine (%d ficha)", LOJA_RENOVAR);
    centro(640, 640, 1, BRANCO, t);
    centro(640, 680, 1, CINZA, "Esquerda/direita: escolher   A: comprar   B: voltar");
}

/* escolhe as 2 cartas que vao para a partida */
static void tela_cartas(const Ui *u)
{
    char t[96];
    fundo_menu();
    centro(640, 40, 4, BRANCO, "CARTAS EQUIPADAS");
    for (int s = 0; s < NSLOT_CARTA; s++) {
        int x = 250 + s * 400, c = u->equip[s] - 1;
        caixa(x, 110, 380, 80, s == u->equip_slot ? AMARELO : CINZA);
        snprintf(t, sizeof t, "QUADRADO %d", s + 1);
        txt(x + 16, 120, 1, CINZA, t);
        if (c < 0) txt(x + 16, 150, 2, CINZA, "vazio");
        else txt(x + 16, 150, 2, COR_RAR[loja_carta(c)->raridade], loja_carta(c)->nome);
    }
    int ini = u->equip_sel - 3;
    if (ini > NCARTAS - 7) ini = NCARTAS - 7;
    if (ini < 0) ini = 0;
    for (int i = ini; i < NCARTAS && i < ini + 7; i++) {
        int y = 215 + (i - ini) * 46, tem = u->loja.cartas[i];
        const Carta *k = loja_carta(i);
        caixa(250, y, 780, 40, i == u->equip_sel ? AMARELO : CINZA);
        txt(268, y + 8, 2, tem ? COR_RAR[k->raridade] : CINZA, k->nome);
        for (int s = 0; s < NSLOT_CARTA; s++)
            if (u->equip[s] == i + 1) {
                snprintf(t, sizeof t, "[%d]", s + 1);
                txt(700 + s * 50, y + 8, 2, AMARELO, t);
            }
        snprintf(t, sizeof t, "x%d", tem);
        txt(950, y + 8, 2, tem ? BRANCO : CINZA, t);
    }
    paragrafo(640, 550, 70, TELINHA, loja_carta(u->equip_sel)->efeito);
    centro(640, 630, 1, CINZA, "Cada carta usada na partida é gasta do seu estoque.");
    centro(640, 680, 1, CINZA, "Cima/baixo: carta   Esq/dir: quadrado   A: equipar   Y: limpar   B: voltar");
}

/* indice: todas as cartas que podem aparecer na loja, da mais comum a mais rara */
static void tela_indice(const Ui *u)
{
    enum { LINHAS = 9, Y0 = 130, PASSO = 46 };
    int ordem[NCARTAS], n = 0, tipos = 0;
    for (int r = 0; r < N_RARIDADES; r++)
        for (int i = 0; i < NCARTAS; i++)
            if (loja_carta(i)->raridade == r) ordem[n++] = i;
    for (int i = 0; i < NCARTAS; i++) tipos += u->loja.cartas[i] > 0;
    int sel = u->ind_sel < 0 ? 0 : u->ind_sel >= NCARTAS ? NCARTAS - 1 : u->ind_sel;
    int ini = sel - LINHAS / 2;
    if (ini > NCARTAS - LINHAS) ini = NCARTAS - LINHAS;
    if (ini < 0) ini = 0;
    char t[96];
    fundo_menu();
    centro(640, 30, 4, BRANCO, "ÍNDICE DE CARTAS");
    snprintf(t, sizeof t, "%d cartas no jogo   Você tem %d tipos   Carta %d de %d", NCARTAS, tipos, sel + 1, NCARTAS);
    centro(640, 90, 1, CINZA, t);
    for (int k = ini; k < NCARTAS && k < ini + LINHAS; k++) {
        int c = ordem[k], y = Y0 + (k - ini) * PASSO, tem = u->loja.cartas[c];
        const Carta *a = loja_carta(c);
        caixa(150, y, 980, 40, k == sel ? AMARELO : CINZA);
        txt(168, y + 8, 2, COR_RAR[a->raridade], a->nome);
        txt(640, y + 14, 1, COR_RAR[a->raridade], loja_raridade(a->raridade));
        snprintf(t, sizeof t, "%d fichas", a->preco);
        txt(780, y + 14, 1, AMARELO, t);
        snprintf(t, sizeof t, "%d.%d%%", loja_chance_carta(c) / 10, loja_chance_carta(c) % 10);
        txt(920, y + 14, 1, TELINHA, t);
        snprintf(t, sizeof t, "x%d", tem);
        txt(1060, y + 8, 2, tem ? BRANCO : CINZA, t);
    }
    {
        const Carta *a = loja_carta(ordem[sel]);
        caixa(150, 555, 980, 100, COR_RAR[a->raridade]);
        centro(640, 566, 2, COR_RAR[a->raridade], a->nome);
        paragrafo(640, 604, 80, TELINHA, a->efeito);
    }
    centro(640, 690, 1, CINZA, "Cima/baixo: escolher carta   B: voltar   (valores: preço, chance na vitrine, quantas você tem)");
}

void ui_draw(const Ui *u)
{
    if (u->tela == TELA_INTRO) intro(u);
    else if (u->tela == TELA_MENU) menu(u);
    else if (u->tela == TELA_CONFIG) config(u);
    else if (u->tela == TELA_LOJA) tela_loja(u);
    else if (u->tela == TELA_ESTAT) tela_estat(u);
    else if (u->tela == TELA_CARTAS) tela_cartas(u);
    else if (u->tela == TELA_INDICE) tela_indice(u);
    else jogo(u);
}
