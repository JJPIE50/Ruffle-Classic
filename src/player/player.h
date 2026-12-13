/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_PLAYER_H
#define RUFFLE_PLAYER_H
#include "eapp_draw.h"
#include "../swf/swf.h"
#include "../runtime/timeline.h"
#include "../render/render.h"
#include "../render/bitmap.h"
#include "../text/font.h"
#include "../avm1/avm1.h"
#include "../avm2/abc.h"
#define RUFFLE_PLAYER_MAX_SHAPES 64
#define RUFFLE_PLAYER_MAX_OBJECTS 48
#define RUFFLE_PLAYER_MAX_SOUNDS 24
#define RUFFLE_PLAYER_MAX_TEXTS 32
#define RUFFLE_PLAYER_MAX_BITMAPS 16
#define RUFFLE_PLAYER_MAX_SPRITES 24
#define RUFFLE_PLAYER_MAX_FRAMES 256
struct ruffle_shape_ref { uint16_t id, tag_code; const uint8_t *data; size_t size; };
struct ruffle_sound_ref { uint16_t id; uint8_t *pcm; size_t bytes; struct eapp_sound *handle; };
struct ruffle_text_ref { uint16_t id, tag_code; const uint8_t *data; size_t size; };
struct ruffle_sprite_ref { uint16_t id, frame_count; const uint8_t *data; size_t size; };
struct ruffle_display_object { uint16_t id, depth; struct ruffle_matrix matrix; };
struct ruffle_frame_range { size_t start, end; };
struct ruffle_player {
 const uint8_t *data; size_t size;
 struct ruffle_swf_movie movie;
 struct ruffle_timeline timeline;
 struct ruffle_avm1 avm1;
 struct ruffle_abc_info abc;
 struct ruffle_shape_ref shapes[RUFFLE_PLAYER_MAX_SHAPES];
 struct ruffle_text_ref texts[RUFFLE_PLAYER_MAX_TEXTS];
 struct ruffle_font_bank fonts;
 struct ruffle_sound_ref sounds[RUFFLE_PLAYER_MAX_SOUNDS];
 struct ruffle_bitmap bitmaps[RUFFLE_PLAYER_MAX_BITMAPS];
 struct ruffle_sprite_ref sprites[RUFFLE_PLAYER_MAX_SPRITES];
 struct ruffle_display_object objects[RUFFLE_PLAYER_MAX_OBJECTS];
 struct ruffle_frame_range frames[RUFFLE_PLAYER_MAX_FRAMES];
 uint16_t shape_count, text_count, sound_count, bitmap_count, sprite_count;
 unsigned object_count;
 uint16_t frame_count, applied_frame;
 uint16_t background;
 uint8_t has_abc, loaded, unsupported_tags;
};
void ruffle_player_destroy(struct ruffle_player *player);
int ruffle_player_load(struct ruffle_player *player,const uint8_t *data,size_t size);
void ruffle_player_tick(struct ruffle_player *player,uint32_t elapsed_ms);
void ruffle_player_seek(struct ruffle_player *player,uint16_t frame);
void ruffle_player_render(struct ruffle_player *player,const struct eapp_framebuffer *fb);
int ruffle_player_sprite_frame_objects(struct ruffle_player *player,uint16_t sprite_id,
                                       uint16_t frame,struct ruffle_display_object *out,
                                       size_t capacity,size_t *count);
#endif
