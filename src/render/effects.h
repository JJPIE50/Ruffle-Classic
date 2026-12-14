/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_EFFECTS_H
#define RUFFLE_EFFECTS_H
#include <stddef.h>
#include <stdint.h>
#include "render.h"
/* 3x4 RGB color matrix. Coefficients are signed 8.8 fixed point. */
int ruffle_effects_color_matrix(uint16_t *pixels,unsigned width,unsigned height,unsigned stride,
 const int16_t matrix[12]);
/* Separable box blur; scratch must hold width*height RGB565 pixels. radius is 1..12. */
int ruffle_effects_blur(uint16_t *pixels,unsigned width,unsigned height,unsigned stride,
 uint16_t *scratch,size_t scratch_pixels,unsigned radius);
/* Separable blur that preserves transparent pixels using an 8-bit alpha plane.
   Scratch arrays must each hold width*height entries. */
int ruffle_effects_blur_masked(uint16_t *pixels,uint8_t *alpha,
 unsigned width,unsigned height,unsigned stride,uint16_t *pixel_scratch,
 uint8_t *alpha_scratch,size_t capacity,unsigned radius_x,unsigned radius_y);
/* Separable blur of an alpha-only plane. scratch and output each hold width*height bytes. */
int ruffle_effects_blur_alpha(const uint8_t *source,uint8_t *scratch,uint8_t *output,
 unsigned width,unsigned height,unsigned stride,unsigned radius_x,unsigned radius_y);
/* Tint and composite an 8-bit mask with an RGB565 color and opacity. */
int ruffle_effects_tint_mask_blit(const struct eapp_framebuffer *fb,const uint8_t *mask,
 unsigned width,unsigned height,unsigned mask_stride,int dst_x,int dst_y,
 uint16_t color,uint8_t opacity);
/* Composites an RGB565 source through an 8-bit alpha mask over the framebuffer. */
int ruffle_effects_mask_blit(const struct eapp_framebuffer *fb,const uint16_t *source,
 const uint8_t *mask,unsigned width,unsigned height,unsigned source_stride,
 unsigned mask_stride,int dst_x,int dst_y);
/* Interpolates compatible morph-shape point arrays at ratio 0..65535. */
int ruffle_morph_interpolate_points(const struct ruffle_point *start,
 const struct ruffle_point *end,struct ruffle_point *out,size_t count,uint16_t ratio);
#endif
