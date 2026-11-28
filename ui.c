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

/* sprite centrado em cx, apoiado em base, ampliado em porcentagem */
static void em_pe(int id, int cx, int base, int pct, uint32_t cor)
{
    int w = SPR[id].w * pct / 100, h = SPR[id].h * pct / 100;
    spr(id, cx - w / 2, base - h, w, h, cor);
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

/* uma das telinhas do cenario: rodada e coracoes */
static void telinha(int cx, const char *nome, const Game *g, int p)
{
    char t[32];
    snprintf(t, sizeof t, "RODADA %d", g->rodada);
    centro(cx, 292, 2, TELINHA, t);
    for (int i = 0; i < g->vida_max; i++)
        spr(S_CORACAO, cx - g->vida_max * 15 + i * 30, 338, 28, 24,
            i < g->vida[p] ? SEM : 0xFF302828);
    centro(cx, 368, 1, g->vez == p ? AMARELO : CINZA, nome);
    if (g->preso[p]) centro(cx, 415, 1, AMARELO, "ALGEMADO");
}

static void troca(int *a, int *b) { int x = *a; *a = *b; *b = x; }

/* ve a partida pelo lado do Jogador 2: ele passa a ser "EU" */
static void virar(Game *g)
{
    troca(&g->vida[0], &g->vida[1]);
    for (int i = 0; i < NITENS; i++) troca(&g->item[0][i], &g->item[1][i]);
    troca(&g->preso[0], &g->preso[1]);
    troca(&g->vitorias[0], &g->vitorias[1]);
    g->vez = !g->vez;
    g->ev_quem = !g->ev_quem;
    g->ev_alvo = !g->ev_alvo;
    g->vencedor = !g->vencedor;
}

static void jogo(const Ui *original)
{
    /* no duelo, quem esta agindo fica sempre na parte de baixo da tela */
    Ui visao = *original;
    int lado = 0;
    if (visao.coop) {
        lado = visao.anim >= 0 ? visao.antes.vez : visao.g.fim ? visao.g.vencedor : visao.g.vez;
        if (lado) {
            virar(&visao.g);
            virar(&visao.antes);
        }
    }
    const Ui *u = &visao;
    char eu[40] = "VOCÊ", outro[40] = "COELHO";
    static const char *acao[NACOES] = { "Atirar no coelho", "Atirar em mim", "Lupa", "Curativo", "Lata",
                                        "Algema", "Serra" };
    static const char *explica[NACOES] = {
        "Tira vida do rival\nse for real.", "Se for festim, você\njoga de novo.",
        "Mostra o próximo\ncartucho.", "Recupera 1 vida.", "Ejeta o cartucho\natual.",
        "O rival perde\na próxima vez.", "Próximo tiro real\ntira 2 vidas." };
    int animando = u->anim >= 0, t = u->anim;
    const Game *g = animando && t < ANIM_IMPACTO + 16 ? &u->antes : &u->g;
    const Game *e = &u->g;          /* dados do disparo */
    int quadro = animando ? (t / 8 > 7 ? 7 : t / 8) : 0;
    int atingido = animando && e->ev_real && t >= ANIM_IMPACTO && t < ANIM_IMPACTO + 40;
    char s[160];
    if (u->coop) {
        snprintf(eu, sizeof eu, "JOGADOR %d  (%d)", lado + 1, g->vitorias[EU]);
        snprintf(outro, sizeof outro, "JOGADOR %d  (%d)", 2 - lado, g->vitorias[RIVAL]);
    }

    spr(S_CENA, 0, 0, 1280, 720, SEM);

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

    telinha(152, eu, g, EU);
    telinha(1130, outro, g, RIVAL);

    /* arma em primeira pessoa */
    if (animando && e->ev_quem == EU && e->ev_alvo == RIVAL) {
        int f = e->ev_real ? quadro : (quadro > 1 ? 0 : quadro);
        em_pe(S_ARMA0 + f, 640, 720, 145, SEM);
    } else if (animando && e->ev_quem == EU) {
        int desce = t < ANIM_IMPACTO ? t * 8 : 256;
        em_pe(S_ARMA0, 640, 720 + desce, 145, SEM);
        if (atingido) spr(S_FOGO, 440, 380, 400, 370, SEM);
    } else if (!g->fim && g->vez == EU) {
        em_pe(S_ARMA0, 640, 720, 130, SEM);
    }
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

    /* cartuchos restantes, agrupados para nao revelar a ordem */
    int reais, festins;
    game_restantes(g, &reais, &festins);
    caixa(900, 500, 372, 212, CINZA);
    for (int i = 0; i < reais + festins; i++) {
        if (i < reais) spr(S_REAL, 912 + i * 43, 508, 40, 63, SEM);
        else           spr(S_FESTIM, 912 + i * 43, 508, 46, 61, SEM);
    }
    snprintf(s, sizeof s, "%d reais  %d festins", reais, festins);
    txt(916, 576, 1, BRANCO, s);
    if (g->serrada) txt(1150, 576, 1, AMARELO, "DANO x2");
    snprintf(s, sizeof s, "%s lupa %d  curativo %d\nlata %d  algema %d  serra %d",
             u->coop ? "Rival:" : "Coelho:", g->item[RIVAL][LUPA], g->item[RIVAL][CURATIVO], g->item[RIVAL][LATA],
             g->item[RIVAL][ALGEMA], g->item[RIVAL][SERRA]);
    txt(916, 658, 1, CINZA, s);

    if (!animando && g->vez == EU) {
        txt(916, 604, 1, AMARELO, explica[u->sel_acao]);
        caixa(8, 440, 390, 272, CINZA);
        for (int a = 0; a < NACOES; a++) {
            uint32_t cor = a == u->sel_acao ? AMARELO : game_pode(g, a) ? BRANCO : CINZA;
            if (a == u->sel_acao) spr(S_BRANCO, 14, 448 + a * 37, 378, 36, 0xFF503818);
            if (a < A_ITEM) snprintf(s, sizeof s, "%s",
                                     u->coop && a == A_OUTRO ? "Atirar no rival" : acao[a]);
            else snprintf(s, sizeof s, "%s x%d", acao[a], g->item[EU][a - A_ITEM]);
            txt(24, 446 + a * 37, 2, cor, s);
        }
    }
    if (u->coop && g->vez == EU && !animando) {
        snprintf(s, sizeof s, "Vez do Jogador %d", lado + 1);
        txt(12, 414, 1, AMARELO, s);
        if (u->falta_controle) txt(200, 414, 1, VERMELHO, "Ligue o controle 2");
        if (g->visto >= 0) {
            caixa(440, 400, 400, 60, AMARELO);
            centro(640, 410, 2, AMARELO, !u->espiando ? "Y: espiar" : g->visto ? "REAL" : "FESTIM");
        }
    } else if (g->vez == RIVAL && !animando) {
        centro(200, 560, 2, AMARELO, "Vez do coelho...");
    }
}

void ui_draw(const Ui *u)
{
    if (u->tela == TELA_MENU) menu(u);
    else if (u->tela == TELA_CONFIG) config(u);
    else jogo(u);
}
