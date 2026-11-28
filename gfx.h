#ifndef GFX_H
#define GFX_H
#include <stdint.h>
int  gfx_open(void);          /* 1 se deu certo; GPU ja aberta */
void gfx_frame(int ox, int oy);
#endif
