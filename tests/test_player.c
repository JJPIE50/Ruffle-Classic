/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/player/player.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 const uint8_t swf[]={'F','W','S',6,20,0,0,0,0x08,0x00,0x00,0x0c,2,0,0x40,0,0x40,0,0,0};
 struct ruffle_player p;
 assert(ruffle_player_load(&p,swf,sizeof swf)==0);
 assert(p.loaded&&p.movie.frame_count==2&&p.frame_count==2);
 assert(p.timeline.current_frame==0);
 ruffle_player_tick(&p,100);
 assert(p.timeline.current_frame==1);
 ruffle_player_seek(&p,0);
 assert(p.timeline.current_frame==0);
 puts("Player frame and timeline smoke test passed");return 0;
}
