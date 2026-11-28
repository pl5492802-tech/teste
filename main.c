// Roleta de Cartuchos: jogo de blefe e sorte para o Aurora (console RGH/JTAG), feito com o xsdk.
#include <stdint.h>
#include <stdio.h>

#include "game.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"

#define BLOCO "\xE2\x96\x88"   /* U+2588, bloco cheio */
enum {
    BRANCO = 0xFFE8E8E8, CINZA = 0xFF707070, VERMELHO = 0xFFD83030,
    VERDE = 0xFF50C060, AMARELO = 0xFFF0C040, ESCURO = 0xFF241818, FUNDO = 0xFF0C0808,
    PAUSA_RIVAL = 120,   /* quadros (2 s) para dar tempo de ler */
};

static uint32_t tela_w, tela_h;
static int ox, oy;       /* centraliza o desenho 1280x720 */

/* retangulo preenchido com blocos ampliados (80x160), recortados pelo scissor */
static void rect(int x, int y, int w, int h, uint32_t cor)
{
    x += ox; y += oy;
    xsdk_gpu_set_scissor(x, y, w, h);
    for (int j = 0; j < h; j += 160)
        for (int i = 0; i < w; i += 80)
            xsdk_text_draw(x + i, y + j, 8, cor, BLOCO);
    xsdk_gpu_set_scissor(0, 0, tela_w, tela_h);
}

static void texto(int x, int y, int escala, uint32_t cor, const char *s)
{
    xsdk_text_draw(ox + x, oy + y, escala, cor, s);
}

static void centro(int y, int escala, uint32_t cor, const char *s)
{
    uint32_t w, h;
    xsdk_text_measure(s, escala, &w, &h);
    texto((1280 - (int)w) / 2, y, escala, cor, s);
}

static void vidas(int x, int y, const char *nome, const Game *g, int p)
{
    texto(x, y, 2, g->vez == p ? AMARELO : BRANCO, nome);
    for (int i = 0; i < g->vida_max; i++)
        rect(x + i * 40, y + 50, 28, 28, i < g->vida[p] ? VERMELHO : ESCURO);
    if (g->preso[p]) texto(x, y + 90, 1, AMARELO, "ALGEMADO");
}

static void draw(const Game *g, int sel)
{
    static const char *acao[NACOES] = {
        "Atirar no rival", "Atirar em si mesmo", "Lupa: ver o cartucho", "Curativo: +1 vida",
        "Lata: ejetar o cartucho", "Algema: rival perde a vez", "Serra: dano dobrado" };
    char t[128];
    int reais, festins;
    game_restantes(g, &reais, &festins);

    centro(24, 3, VERMELHO, "ROLETA DE CARTUCHOS");
    snprintf(t, sizeof t, "Rodada %d de %d", g->rodada, RODADAS);
    centro(94, 1, CINZA, t);
    vidas(80, 130, "VOCÊ", g, EU);
    vidas(960, 130, "RIVAL", g, RIVAL);

    /* o rival: quantos itens tem de cada tipo */
    snprintf(t, sizeof t, "Itens: lupa %d  curativo %d  lata %d\n       algema %d  serra %d",
             g->item[RIVAL][LUPA], g->item[RIVAL][CURATIVO], g->item[RIVAL][LATA],
             g->item[RIVAL][ALGEMA], g->item[RIVAL][SERRA]);
    texto(880, 250, 1, CINZA, t);

    /* cartuchos restantes, agrupados por tipo para nao revelar a ordem */
    int n = reais + festins, x0 = 640 - n * 25;
    for (int i = 0; i < n; i++) {
        rect(x0 + i * 50 + 8, 140, 34, 70, i < reais ? VERMELHO : CINZA);
        rect(x0 + i * 50 + 8, 210, 34, 16, AMARELO);
    }
    snprintf(t, sizeof t, "%d reais   %d festins", reais, festins);
    centro(240, 2, BRANCO, t);
    if (g->serrada) centro(285, 1, AMARELO, "ARMA SERRADA: dano 2");

    rect(80, 320, 1120, 130, ESCURO);
    texto(100, 330, 1, BRANCO, g->msg);

    if (g->fim) {
        centro(500, 4, g->vencedor == EU ? VERDE : VERMELHO, g->vencedor == EU ? "VOCÊ VENCEU!" : "VOCÊ PERDEU");
        centro(610, 2, BRANCO, "START: jogar de novo    BACK: sair");
    } else if (g->vez == RIVAL) {
        centro(530, 2, AMARELO, "Vez do rival...");
    } else {
        for (int a = 0; a < NACOES; a++) {
            uint32_t cor = a == sel ? AMARELO : game_pode(g, a) ? BRANCO : CINZA;
            if (a < A_ITEM) snprintf(t, sizeof t, "%s %s", a == sel ? ">" : " ", acao[a]);
            else snprintf(t, sizeof t, "%s %s  (x%d)", a == sel ? ">" : " ", acao[a], g->item[EU][a - A_ITEM]);
            texto(a < A_ITEM ? 180 : 680, 480 + (a < A_ITEM ? a : a - A_ITEM) * 44, 2, cor, t);
        }
    }
    texto(80, 690, 1, CINZA, "Direcional: escolher   A: confirmar   BACK: sair");
}

static uint16_t botoes(void)
{
    INPUT_STATE c = { 0 };
    if (XamInputGetState(0, 0, &c) != ERROR_SUCCESS) return 0;
    uint16_t b = c.gamepad.buttons;
    if (c.gamepad.thumb_ly > 16000) b |= INPUT_GAMEPAD_DPAD_UP;
    if (c.gamepad.thumb_ly < -16000) b |= INPUT_GAMEPAD_DPAD_DOWN;
    return b;
}

static void run(void)
{
    Game g;
    int jogando = 0, sel = 0, espera = 0;
    uint16_t antes = 0xFFFF;

    for (uint32_t quadro = 0;; quadro++) {
        uint16_t b = botoes(), novo = b & ~antes;
        antes = b;
        if (novo & INPUT_GAMEPAD_BACK) return;

        if (!jogando || g.fim) {
            if (novo & (jogando ? INPUT_GAMEPAD_START : INPUT_GAMEPAD_A | INPUT_GAMEPAD_START)) {
                game_reset(&g, quadro);   /* o momento do botao sorteia a partida */
                jogando = 1;
                sel = espera = 0;
            }
        } else if (g.vez == RIVAL) {
            if (++espera >= PAUSA_RIVAL) {
                game_act(&g, game_rival(&g));
                espera = 0;
            }
        } else {
            if (novo & INPUT_GAMEPAD_DPAD_UP) sel = (sel + NACOES - 1) % NACOES;
            if (novo & INPUT_GAMEPAD_DPAD_DOWN) sel = (sel + 1) % NACOES;
            if (novo & (INPUT_GAMEPAD_DPAD_LEFT | INPUT_GAMEPAD_DPAD_RIGHT)) sel = sel < A_ITEM ? A_ITEM : 0;
            if ((novo & INPUT_GAMEPAD_A) && game_act(&g, sel)) espera = 0;
        }

        uint32_t address;
        if (!NT_SUCCESS(xsdk_present_begin(&address, 5000))) return;
        xsdk_gpu_set_target(tela_w, tela_h);
        xsdk_gpu_set_scissor(0, 0, tela_w, tela_h);
        if (jogando) {
            draw(&g, sel);
        } else {
            centro(180, 5, VERMELHO, "ROLETA DE CARTUCHOS");
            centro(330, 2, BRANCO, "Cartuchos reais e festins em ordem secreta.\nFestim em si mesmo mantém a sua vez.\nVença 3 rodadas.");
            centro(540, 3, AMARELO, "Aperte A");
        }
        xsdk_gpu_resolve(address, tela_w, tela_h, FUNDO);
        xsdk_present_end();
    }
}

int main(void)
{
    if (!NT_SUCCESS(xsdk_gpu_open())) return 1;
    if (!NT_SUCCESS(xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, &tela_w, &tela_h))) return 1;
    if (!NT_SUCCESS(xsdk_text_open())) {
        xsdk_log_write("roleta: xsdk_text_open falhou");
        return 1;
    }
    ox = ((int)tela_w - 1280) / 2;
    oy = ((int)tela_h - 720) / 2;
    run();
    xsdk_present_close();
    xsdk_text_close();
    xsdk_gpu_close();
    return 0;
}
