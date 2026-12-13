/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_CLASSIC_SWF_H
#define RUFFLE_CLASSIC_SWF_H
#include <stddef.h>
#include <stdint.h>
struct ruffle_swf_info { int valid, compressed; uint8_t version; uint32_t declared_length; char version_text[8], length_text[16]; };
struct ruffle_swf_movie {
 struct ruffle_swf_info header;
 uint16_t frame_count, frame_rate_8_8;
 int32_t stage_x_min, stage_x_max, stage_y_min, stage_y_max;
 uint32_t tag_count, shape_count, bitmap_count, text_count, action_count, sound_count, sprite_count;
 uint8_t has_end_tag;
};
int ruffle_swf_parse_header(const uint8_t *, size_t, uint32_t, struct ruffle_swf_info *);
int ruffle_swf_parse(const uint8_t *, size_t, struct ruffle_swf_movie *);
#endif
