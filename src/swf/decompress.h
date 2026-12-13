/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_DECOMPRESS_H
#define RUFFLE_DECOMPRESS_H
#include <stddef.h>
#include <stdint.h>
typedef void *(*ruffle_alloc_fn)(size_t);
typedef void (*ruffle_free_fn)(void *);
enum { RUFFLE_EXPAND_OK=0, RUFFLE_EXPAND_BAD_HEADER=-1, RUFFLE_EXPAND_BAD_LENGTH=-2,
       RUFFLE_EXPAND_BAD_STREAM=-3, RUFFLE_EXPAND_BAD_CHECKSUM=-4,
       RUFFLE_EXPAND_NO_MEMORY=-5, RUFFLE_EXPAND_UNSUPPORTED=-6 };
/* Writes a normalized FWS image into dst. dst_capacity must cover FileLength. */
int ruffle_swf_expand(const uint8_t *src, size_t src_size, uint8_t *dst,
                      size_t dst_capacity, size_t *dst_size,
                      ruffle_alloc_fn alloc_fn, ruffle_free_fn free_fn);
#endif
