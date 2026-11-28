// Pong em XEX para o Aurora (console RGH/JTAG), feito com o xsdk.
#include <stdint.h>
#include <stdio.h>

#include "game.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"

#define BLOCO "\xE2\x96\x88"   /* U+2588, bloco cheio */

static int ox, oy;             /* centraliza o campo 640x480 */

/* retangulo (ate 80x160): um bloco ampliado, recortado pelo scissor */
static void rect(int x, int y, int w, int h, uint32_t cor)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    if (w <= 0 || h <= 0) return;
    xsdk_gpu_set_scissor(ox + x, oy + y, w, h);
    xsdk_text_draw(ox + x, oy + y, 8, cor, BLOCO);
}

/* placar com digitos de 3x5 blocos */
static void digit(int x, int y, int n)
{
    static const unsigned short f[10] = {
        075557, 026227, 071747, 071717, 055711,
        074717, 074757, 071111, 075757, 075717 };
    for (int i = 0; i < 15; i++)
        if (f[n % 10] & (1 << (14 - i)))
            rect(x + (i % 3) * 10, y + (i / 3) * 10, 10, 10, 0xFFFFFFFF);
}

static void draw(const Game *g)
{
    for (int y = 0; y < H; y += 24)
        rect(W / 2 - 2, y, 4, 12, 0xFF606060);
    rect(P1X, g->p1, PW, PH, 0xFFFFFFFF);
    rect(P2X, g->p2, PW, PH, 0xFFFFFFFF);
    rect(g->bx, g->by, BS, BS, 0xFFFFFFFF);
    digit(W / 2 - 80, 20, g->s1);
    digit(W / 2 + 50, 20, g->s2);
}

static int dir(const INPUT_STATE *p)
{
    if ((p->gamepad.buttons & INPUT_GAMEPAD_DPAD_UP) || p->gamepad.thumb_ly > 12000) return -1;
    if ((p->gamepad.buttons & INPUT_GAMEPAD_DPAD_DOWN) || p->gamepad.thumb_ly < -12000) return 1;
    return 0;
}

static void run(uint32_t width, uint32_t height)
{
    Game g;
    int start_antes = 0, pausa = 0, humano2 = 0;
    game_reset(&g);
    ox = ((int)width - W) / 2;
    oy = ((int)height - H) / 2;

    for (;;) {
        INPUT_STATE c1 = { 0 }, c2 = { 0 };
        if (XamInputGetState(0, 0, &c1) != ERROR_SUCCESS) c1 = (INPUT_STATE){ 0 };
        if (XamInputGetState(1, 0, &c2) != ERROR_SUCCESS) c2 = (INPUT_STATE){ 0 };
        if (c1.gamepad.buttons & INPUT_GAMEPAD_BACK) return;

        int start = (c1.gamepad.buttons & INPUT_GAMEPAD_START) != 0;
        if (start && !start_antes) {
            if (g.s1 >= WIN || g.s2 >= WIN) game_reset(&g);
            else pausa = !pausa;
        }
        start_antes = start;
        if (dir(&c2)) humano2 = 1;   /* 2o jogador entra ao se mover */

        if (!pausa) {
            int alvo = g.by + BS / 2 - (g.p2 + PH / 2);
            int cpu = (g.vx > 0 && (g.bx & 15) > 3) ? (alvo > 10) - (alvo < -10) : 0;
            game_step(&g, dir(&c1), humano2 ? dir(&c2) : cpu);
        }

        uint32_t address;
        if (!NT_SUCCESS(xsdk_present_begin(&address, 5000))) return;
        xsdk_gpu_set_target(width, height);
        draw(&g);
        xsdk_gpu_resolve(address, width, height, 0xFF000000);
        xsdk_present_end();
    }
}

int main(void)
{
    uint32_t width = 0, height = 0;
    if (!NT_SUCCESS(xsdk_gpu_open())) return 1;
    if (!NT_SUCCESS(xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, &width, &height))) return 1;
    if (!NT_SUCCESS(xsdk_text_open())) {
        xsdk_log_write("pong: xsdk_text_open falhou");
        return 1;
    }
    run(width, height);
    xsdk_present_close();
    xsdk_text_close();
    xsdk_gpu_close();
    return 0;
}
