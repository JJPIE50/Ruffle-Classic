/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_JPEG_H
#define RUFFLE_JPEG_H
#include <stddef.h>
#include <stdint.h>
#include "bitmap.h"
int ruffle_jpeg_decode_tag(const uint8_t *tag,size_t size,uint16_t tag_code,
                           struct ruffle_bitmap *out,
                           ruffle_alloc_fn alloc_fn,ruffle_free_fn free_fn);
#endif
