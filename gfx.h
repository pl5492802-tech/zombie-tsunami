#ifndef GFX_H
#define GFX_H
#include <stdint.h>
int  gfx_open(void);                 /* 1 se deu certo; a GPU ja deve estar aberta */
void gfx_frame(int ox, int oy);      /* sobra de cada lado (4:3 tem barras) */
void gfx_rect(int x, int y, int w, int h, uint32_t argb);
void gfx_text(int x, int y, int escala, uint32_t argb, const char *s);
#endif
