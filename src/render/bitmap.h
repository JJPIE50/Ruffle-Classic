/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_BITMAP_H
#define RUFFLE_BITMAP_H
#include <stddef.h>
#include <stdint.h>
#include "../render/render.h"
#include "../swf/decompress.h"
#define RUFFLE_BITMAP_MAX_DIMENSION 1024
struct ruffle_bitmap {
 uint16_t id,width,height;
 uint16_t *pixels;
 uint8_t *alpha;
};
int ruffle_bitmap_decode_tag(const uint8_t *tag,size_t size,uint16_t tag_code,
 struct ruffle_bitmap *out,ruffle_alloc_fn alloc_fn,ruffle_free_fn free_fn);
void ruffle_bitmap_destroy(struct ruffle_bitmap *bitmap,ruffle_free_fn free_fn);
void ruffle_bitmap_render(const struct ruffle_bitmap *bitmap,
 const struct eapp_framebuffer *fb,const struct ruffle_matrix *matrix);
#endif
