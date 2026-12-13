#include "eapp_draw.h"
#include <stdlib.h>
struct eapp_sound { int dummy; };
unsigned test_sound_play_count=0;
void *eapp_alloc(size_t n){return malloc(n);}
void eapp_free(void*p){free(p);}
struct eapp_sound *eapp_sound_create(const void*p,size_t n,uint32_t r,uint32_t c,uint32_t b){(void)p;(void)n;(void)r;(void)c;(void)b;return (struct eapp_sound*)malloc(sizeof(struct eapp_sound));}
void eapp_sound_free(struct eapp_sound*s){free(s);}
void eapp_sound_play(struct eapp_sound*s){if(s)test_sound_play_count++;}
void eapp_draw_pixel(const struct eapp_framebuffer*f,int x,int y,uint16_t c){if(!f||!f->pixels||x<0||y<0||x>=(int)f->width||y>=(int)f->height)return;f->pixels[(size_t)y*f->stride_pixels+(size_t)x]=c;}
void eapp_draw_text(const struct eapp_framebuffer*f,int x,int y,const char*s,uint16_t c,unsigned z){(void)f;(void)x;(void)y;(void)s;(void)c;(void)z;}
void eapp_clear(const struct eapp_framebuffer*f,uint16_t c){if(!f||!f->pixels)return;for(unsigned y=0;y<f->height;y++)for(unsigned x=0;x<f->width;x++)f->pixels[y*f->stride_pixels+x]=c;}
void eapp_fill_rect(const struct eapp_framebuffer*f,int x,int y,int w,int h,uint16_t c){if(!f||!f->pixels)return;for(int j=0;j<h;j++)for(int i=0;i<w;i++)eapp_draw_pixel(f,x+i,y+j,c);}
void eapp_draw_line(const struct eapp_framebuffer*f,int x,int y,int a,int b,uint16_t c){(void)f;(void)x;(void)y;(void)a;(void)b;(void)c;}
void eapp_fill_triangle(const struct eapp_framebuffer*f,int x,int y,int a,int b,int c,int d,uint16_t e){(void)f;(void)x;(void)y;(void)a;(void)b;(void)c;(void)d;(void)e;}
