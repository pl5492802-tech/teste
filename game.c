#include "game.h"

static void serve(Game *g, int dir)
{
    g->bx = (W - BS) / 2;
    g->by = (H - BS) / 2;
    g->vx = 5 * dir;
    g->vy = ((g->s1 + g->s2) & 1) ? -3 : 3;
}

void game_reset(Game *g)
{
    g->p1 = g->p2 = (H - PH) / 2;
    g->s1 = g->s2 = 0;
    serve(g, 1);
}

static int clamp(int v) { return v < 0 ? 0 : v > H - PH ? H - PH : v; }

static void bounce(Game *g, int py)
{
    /* o ponto de contato define o angulo */
    g->vy = ((g->by + BS / 2) - (py + PH / 2)) / 7;
    g->vx = -g->vx;
    if (g->vx > 0 && g->vx < 10) g->vx++;
    if (g->vx < 0 && g->vx > -10) g->vx--;
}

void game_step(Game *g, int d1, int d2)
{
    if (g->s1 >= WIN || g->s2 >= WIN) return;
    g->p1 = clamp(g->p1 + d1 * 7);
    g->p2 = clamp(g->p2 + d2 * 7);
    g->bx += g->vx;
    g->by += g->vy;
    if (g->by < 0)      { g->by = -g->by; g->vy = -g->vy; }
    if (g->by > H - BS) { g->by = 2 * (H - BS) - g->by; g->vy = -g->vy; }

    if (g->vx < 0 && g->bx <= P1X + PW && g->bx + BS >= P1X &&
        g->by + BS >= g->p1 && g->by <= g->p1 + PH) {
        g->bx = P1X + PW;
        bounce(g, g->p1);
    }
    if (g->vx > 0 && g->bx + BS >= P2X && g->bx <= P2X + PW &&
        g->by + BS >= g->p2 && g->by <= g->p2 + PH) {
        g->bx = P2X - BS;
        bounce(g, g->p2);
    }
    if (g->bx + BS < 0) { g->s2++; serve(g, -1); }
    if (g->bx > W)      { g->s1++; serve(g, 1); }
}
