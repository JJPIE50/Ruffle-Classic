/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_PLAYER_H
#define RUFFLE_PLAYER_H
#include "eapp_draw.h"
#include "../swf/swf.h"
#include "../runtime/timeline.h"
#include "../render/render.h"
#include "../render/bitmap.h"
#include "../render/morph.h"
#include "../render/effects.h"
#include "../text/font.h"
#include "../avm1/avm1.h"
#include "../avm2/abc.h"
#include "../audio/swf_stream.h"
#define RUFFLE_PLAYER_MAX_SHAPES 64
#define RUFFLE_PLAYER_MAX_MORPHS 16
#define RUFFLE_PLAYER_MAX_OBJECTS 48
#define RUFFLE_PLAYER_MAX_SOUNDS 24
#define RUFFLE_PLAYER_MAX_TEXTS 32
#define RUFFLE_PLAYER_MAX_BITMAPS 16
#define RUFFLE_PLAYER_MAX_SPRITES 24
#define RUFFLE_PLAYER_MAX_BUTTONS 24
#define RUFFLE_BUTTON_MAX_RECORDS 24
#define RUFFLE_BUTTON_MAX_ACTIONS 8
#define RUFFLE_PLAYER_MAX_FRAMES 256
struct ruffle_shape_ref { uint16_t id, tag_code; const uint8_t *data; size_t size; };
struct ruffle_morph_ref { uint16_t id, tag_code; const uint8_t *data; size_t size; };
struct ruffle_sound_ref { uint16_t id; uint8_t *pcm; size_t bytes; struct eapp_sound *handle; };
struct ruffle_text_ref { uint16_t id, tag_code; const uint8_t *data; size_t size; };
struct ruffle_sprite_ref { uint16_t id, frame_count; const uint8_t *data; size_t size; };
struct ruffle_button_record { uint8_t state_flags; uint16_t character_id, depth; struct ruffle_matrix matrix; };
struct ruffle_button_action { uint16_t conditions; const uint8_t *code; size_t size; };
struct ruffle_button_ref {
 uint16_t id, record_count, action_count;
 struct ruffle_button_record records[RUFFLE_BUTTON_MAX_RECORDS];
 struct ruffle_button_action actions[RUFFLE_BUTTON_MAX_ACTIONS];
};
#define RUFFLE_CLIP_MAX_ACTIONS 12
struct ruffle_clip_action { uint32_t events, size; const uint8_t *code; uint8_t key_code; };
#define RUFFLE_OBJECT_MAX_FILTERS 6
struct ruffle_object_filter {
 uint8_t kind, radius_x, radius_y, opacity, inner, knockout, composite_source;
 uint16_t color;
 int32_t offset_x_twips, offset_y_twips;
 int16_t matrix[12];
};
struct ruffle_display_object {
 uint16_t id, depth, clip_depth, ratio;
 struct ruffle_matrix matrix;
 struct ruffle_clip_action clip_actions[RUFFLE_CLIP_MAX_ACTIONS];
 uint8_t clip_action_count, load_fired, pointer_over, pointer_down, filter_count;
 struct ruffle_object_filter filters[RUFFLE_OBJECT_MAX_FILTERS];
};
struct ruffle_frame_range { size_t start, end; };
struct ruffle_player {
 const uint8_t *data; size_t size;
 struct ruffle_swf_movie movie;
 struct ruffle_timeline timeline;
 struct ruffle_avm1 avm1;
 struct ruffle_abc_info abc;
 struct ruffle_avm2_result avm2;
 uint8_t avm2_initialized;
 struct eapp_sound *stream_sound;
 int16_t *stream_pcm;
 size_t stream_pcm_bytes;
 uint32_t stream_sample_rate;
 uint8_t stream_channels;
 struct ruffle_shape_ref shapes[RUFFLE_PLAYER_MAX_SHAPES];
 struct ruffle_morph_ref morphs[RUFFLE_PLAYER_MAX_MORPHS];
 struct ruffle_text_ref texts[RUFFLE_PLAYER_MAX_TEXTS];
 struct ruffle_font_bank fonts;
 struct ruffle_sound_ref sounds[RUFFLE_PLAYER_MAX_SOUNDS];
 struct ruffle_bitmap bitmaps[RUFFLE_PLAYER_MAX_BITMAPS];
 struct ruffle_sprite_ref sprites[RUFFLE_PLAYER_MAX_SPRITES];
 struct ruffle_button_ref buttons[RUFFLE_PLAYER_MAX_BUTTONS];
 struct ruffle_display_object objects[RUFFLE_PLAYER_MAX_OBJECTS];
 struct ruffle_frame_range frames[RUFFLE_PLAYER_MAX_FRAMES];
 uint16_t shape_count, morph_count, text_count, sound_count, bitmap_count, sprite_count, button_count;
 unsigned object_count;
 uint16_t frame_count, applied_frame;
 uint16_t background, pointer_x, pointer_y, screen_width, screen_height;
 uint8_t pointer_pressed, has_abc, loaded, unsupported_tags;
};
void ruffle_player_destroy(struct ruffle_player *player);
int ruffle_player_load(struct ruffle_player *player,const uint8_t *data,size_t size);
void ruffle_player_tick(struct ruffle_player *player,uint32_t elapsed_ms);
void ruffle_player_seek(struct ruffle_player *player,uint16_t frame);
void ruffle_player_render(struct ruffle_player *player,const struct eapp_framebuffer *fb);
void ruffle_player_pointer_move(struct ruffle_player *player,int dx,int dy,unsigned width,unsigned height);
void ruffle_player_pointer_down(struct ruffle_player *player);
void ruffle_player_pointer_up(struct ruffle_player *player);
void ruffle_player_key(struct ruffle_player *player,uint8_t key_code,int key_down);
int ruffle_player_click(struct ruffle_player *player);
int ruffle_player_sprite_frame_objects(struct ruffle_player *player,uint16_t sprite_id,
                                       uint16_t frame,struct ruffle_display_object *out,
                                       size_t capacity,size_t *count);
#endif
