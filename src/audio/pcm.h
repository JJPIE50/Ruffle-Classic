/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_PCM_H
#define RUFFLE_PCM_H
#include <stddef.h>
#include <stdint.h>
/* Decodes DefineSound format 3 (uncompressed PCM) into eApp-compatible PCM.
   The caller supplies dst. 8-bit unsigned SWF samples become signed PCM. */
int ruffle_swf_decode_pcm(const uint8_t *tag,size_t tag_size,uint8_t *dst,size_t capacity,
                          size_t *bytes,uint32_t *rate,uint32_t *channels,uint32_t *bits);
#endif
