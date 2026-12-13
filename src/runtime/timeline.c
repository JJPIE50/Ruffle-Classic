/* SPDX-License-Identifier: GPL-3.0-only */
#include "timeline.h"
void ruffle_timeline_init(struct ruffle_timeline*t,uint16_t f,uint16_t r){if(!t)return;t->frame_count=f;t->frame_rate_8_8=r;t->current_frame=0;t->phase=0;t->playing=1;}
void ruffle_timeline_play(struct ruffle_timeline*t){if(t)t->playing=1;}
void ruffle_timeline_stop(struct ruffle_timeline*t){if(t)t->playing=0;}
void ruffle_timeline_goto(struct ruffle_timeline*t,uint16_t f){if(!t)return;if(t->frame_count&&f>=t->frame_count)f=(uint16_t)(t->frame_count-1);t->current_frame=f;t->phase=0;}
unsigned ruffle_timeline_tick(struct ruffle_timeline*t,uint32_t ms){unsigned n=0;if(!t||!t->playing||!t->frame_count||!t->frame_rate_8_8)return 0;t->phase+=(uint32_t)(((uint64_t)ms*t->frame_rate_8_8));while(t->phase>=256000u&&n<120){t->phase-=256000u;t->current_frame++;if(t->current_frame>=t->frame_count)t->current_frame=0;n++;}return n;}
