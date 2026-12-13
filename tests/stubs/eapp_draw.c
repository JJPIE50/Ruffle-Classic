#include "eapp_draw.h"
void eapp_clear(const struct eapp_framebuffer*f,uint16_t c){if(!f||!f->pixels)return;for(unsigned y=0;y<f->height;y++)for(unsigned x=0;x<f->width;x++)f->pixels[y*f->stride_pixels+x]=c;}
void eapp_fill_rect(const struct eapp_framebuffer*f,int x,int y,int w,int h,uint16_t c){(void)f;(void)x;(void)y;(void)w;(void)h;(void)c;}
void eapp_draw_line(const struct eapp_framebuffer*f,int x,int y,int a,int b,uint16_t c){(void)f;(void)x;(void)y;(void)a;(void)b;(void)c;}
void eapp_fill_triangle(const struct eapp_framebuffer*f,int x,int y,int a,int b,int c,int d,uint16_t e){(void)f;(void)x;(void)y;(void)a;(void)b;(void)c;(void)d;(void)e;}
