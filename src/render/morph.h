/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_MORPH_H
#define RUFFLE_MORPH_H
#include <stddef.h>
#include <stdint.h>
#include "render.h"
/* Render a DefineMorphShape/DefineMorphShape2 tag at a PlaceObject ratio. */
int ruffle_morph_render_tag(const uint8_t *tag,size_t size,uint16_t tag_code,
                            uint16_t ratio,const struct eapp_framebuffer *fb,
                            const struct ruffle_matrix *matrix);
#endif
