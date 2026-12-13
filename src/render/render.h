/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_RENDER_H
#define RUFFLE_RENDER_H
#include <stdint.h>
#include "eapp_draw.h"
struct ruffle_matrix { int32_t a,b,c,d,tx,ty; };
struct ruffle_point { int32_t x,y; };
void ruffle_matrix_identity(struct ruffle_matrix *m);
struct ruffle_point ruffle_matrix_apply(const struct ruffle_matrix *m,int32_t x_twips,int32_t y_twips);
void ruffle_render_polyline(const struct eapp_framebuffer *fb,const struct ruffle_matrix *m,
                            const struct ruffle_point *points,unsigned count,uint16_t color);
void ruffle_render_convex(const struct eapp_framebuffer *fb,const struct ruffle_matrix *m,
                          const struct ruffle_point *points,unsigned count,uint16_t color);
void ruffle_render_polygon(const struct eapp_framebuffer *fb,const struct ruffle_matrix *m,
                           const struct ruffle_point *points,unsigned count,uint16_t color);
#endif
