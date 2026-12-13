/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_FONT_H
#define RUFFLE_FONT_H
#include <stddef.h>
#include <stdint.h>
#include "../render/render.h"
#define RUFFLE_MAX_FONTS 24
#define RUFFLE_MAX_GLYPHS 512
struct ruffle_font_glyph { const uint8_t *data; uint16_t size; };
struct ruffle_font {
 uint16_t id, glyph_count;
 uint16_t codes[RUFFLE_MAX_GLYPHS];
 struct ruffle_font_glyph glyphs[RUFFLE_MAX_GLYPHS];
};
struct ruffle_font_bank { struct ruffle_font fonts[RUFFLE_MAX_FONTS]; uint16_t count; };
void ruffle_font_bank_init(struct ruffle_font_bank *bank);
int ruffle_font_parse_tag(struct ruffle_font_bank *bank,uint16_t tag_code,const uint8_t *tag,size_t size);
int ruffle_font_render_glyph(const struct ruffle_font_bank *bank,uint16_t font_id,uint32_t glyph,
 const struct eapp_framebuffer *fb,const struct ruffle_matrix *matrix,uint16_t color);
int ruffle_text_render_tag(const uint8_t *tag,size_t size,uint16_t tag_code,
 const struct ruffle_font_bank *bank,const struct eapp_framebuffer *fb,
 const struct ruffle_matrix *object_matrix);
#endif
