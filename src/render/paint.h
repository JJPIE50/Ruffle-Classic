/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_PAINT_H
#define RUFFLE_PAINT_H
#include <stddef.h>
#include <stdint.h>
#include "render.h"
#define RUFFLE_GRADIENT_MAX_STOPS 15
struct ruffle_gradient_stop { uint8_t ratio; uint16_t color; };
struct ruffle_gradient {
 uint8_t count, radial, spread, interpolation;
 int16_t focal;
 struct ruffle_gradient_stop stops[RUFFLE_GRADIENT_MAX_STOPS];
};
struct ruffle_texture {
 const uint16_t *pixels;
 uint16_t width, height;
 uint32_t stride_pixels;
 uint8_t repeat_x, repeat_y, clip;
};
/* x/y are in SWF gradient coordinates (-16384..16384). */
uint16_t ruffle_gradient_sample(const struct ruffle_gradient *gradient,int32_t x,int32_t y);
/* Matrix maps source gradient/bitmap coordinates into the shape's local twips. */
int ruffle_render_gradient_polygon(const struct eapp_framebuffer *fb,
 const struct ruffle_matrix *shape_matrix,const struct ruffle_matrix *gradient_matrix,
 const struct ruffle_point *points,unsigned count,const struct ruffle_gradient *gradient);
int ruffle_render_bitmap_polygon(const struct eapp_framebuffer *fb,
 const struct ruffle_matrix *shape_matrix,const struct ruffle_matrix *bitmap_matrix,
 const struct ruffle_point *points,unsigned count,const struct ruffle_texture *texture);
#endif
