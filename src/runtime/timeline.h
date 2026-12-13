/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_TIMELINE_H
#define RUFFLE_TIMELINE_H
#include <stdint.h>
struct ruffle_timeline { uint16_t frame_count, frame_rate_8_8, current_frame; uint32_t phase; uint8_t playing; };
void ruffle_timeline_init(struct ruffle_timeline*t,uint16_t frames,uint16_t rate_8_8);
void ruffle_timeline_play(struct ruffle_timeline*t);
void ruffle_timeline_stop(struct ruffle_timeline*t);
void ruffle_timeline_goto(struct ruffle_timeline*t,uint16_t frame);
unsigned ruffle_timeline_tick(struct ruffle_timeline*t,uint32_t elapsed_ms);
#endif
