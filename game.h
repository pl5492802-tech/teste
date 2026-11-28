#ifndef GAME_H
#define GAME_H
#define W 640
#define H 480
#define PW 12
#define PH 80
#define BS 12
#define P1X 24
#define P2X (W - 24 - PW)
#define WIN 7
typedef struct { int p1, p2, bx, by, vx, vy, s1, s2; } Game;
void game_reset(Game *g);
void game_step(Game *g, int d1, int d2);   /* d = -1 sobe, 0 parado, 1 desce */
#endif
