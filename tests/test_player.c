/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/player/player.h"
#include <assert.h>
#include <stdio.h>
extern unsigned test_sound_play_count;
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
 ruffle_player_destroy(&p);
 {
  const uint8_t sound_swf[]={
   'F','W','S',6,36,0,0,0,0x08,0x00,0x00,0x0c,1,0,
   0x8b,0x03, 1,0,0x3c,4,0,0,0,128,0,255,127,
   0xc3,0x03, 1,0,0,
   0x40,0,0,0
  };
  test_sound_play_count=0;
  assert(ruffle_player_load(&p,sound_swf,sizeof sound_swf)==0);
  assert(p.sound_count==1&&p.sounds[0].handle!=0);
  assert(test_sound_play_count==1);
  ruffle_player_destroy(&p);
 }
 puts("Player timeline and PCM sound playback smoke tests passed");return 0;
}
