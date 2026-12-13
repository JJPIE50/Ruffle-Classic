#ifndef TEST_EAPP_DRAW_H
#define TEST_EAPP_DRAW_H
#include <stdint.h>
struct eapp_framebuffer { uint16_t *pixels; uint32_t width,height,stride_pixels; };
void eapp_clear(const struct eapp_framebuffer*,uint16_t);
void eapp_fill_rect(const struct eapp_framebuffer*,int,int,int,int,uint16_t);
void eapp_draw_line(const struct eapp_framebuffer*,int,int,int,int,uint16_t);
void eapp_fill_triangle(const struct eapp_framebuffer*,int,int,int,int,int,int,uint16_t);
#endif
