/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_SHAPE_H
#define RUFFLE_SHAPE_H
#include <stddef.h>
#include <stdint.h>
#include "render.h"
/* Render a DefineShape/2/3/4 tag body (without the SWF tag header).
   Solid fills and straight/quadratic edges are supported; unsupported fill
   types are skipped safely. Returns 0 on a parsed shape, negative on bad data. */
struct ruffle_bitmap;
int ruffle_shape_render_tag_assets(const uint8_t *tag,size_t size,uint16_t tag_code,
                            const struct ruffle_bitmap *bitmaps,size_t bitmap_count,
                            const struct eapp_framebuffer *fb,
                            const struct ruffle_matrix *matrix);
int ruffle_shape_render_tag(const uint8_t *tag,size_t size,uint16_t tag_code,
                            const struct eapp_framebuffer *fb,
                            const struct ruffle_matrix *matrix);
#endif
