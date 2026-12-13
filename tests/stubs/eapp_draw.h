#ifndef TEST_EAPP_DRAW_H
#define TEST_EAPP_DRAW_H
#include <stdint.h>
#include <stddef.h>
struct eapp_sound;
extern unsigned test_sound_play_count;
struct eapp_framebuffer { uint16_t *pixels; uint32_t width,height,stride_pixels; };
void eapp_draw_pixel(const struct eapp_framebuffer*,int,int,uint16_t);
void eapp_draw_text(const struct eapp_framebuffer*,int,int,const char*,uint16_t,unsigned);
void eapp_clear(const struct eapp_framebuffer*,uint16_t);
void eapp_fill_rect(const struct eapp_framebuffer*,int,int,int,int,uint16_t);
void eapp_draw_line(const struct eapp_framebuffer*,int,int,int,int,uint16_t);
void *eapp_alloc(size_t);
void eapp_free(void*);
struct eapp_sound *eapp_sound_create(const void*,size_t,uint32_t,uint32_t,uint32_t);
void eapp_sound_free(struct eapp_sound*);
void eapp_sound_play(struct eapp_sound*);
void eapp_fill_triangle(const struct eapp_framebuffer*,int,int,int,int,int,int,uint16_t);
#endif
