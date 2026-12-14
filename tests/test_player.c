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
 assert(p.timeline.current_frame==0);ruffle_player_tick(&p,100);assert(p.timeline.current_frame==1);
 ruffle_player_seek(&p,0);assert(p.timeline.current_frame==0);ruffle_player_destroy(&p);
 {
  const uint8_t sound_swf[]={'F','W','S',6,36,0,0,0,0x08,0x00,0x00,0x0c,1,0,
   0x8b,0x03,1,0,0x3c,4,0,0,0,128,0,255,127,0xc3,0x03,1,0,0,0x40,0,0,0};
  test_sound_play_count=0;assert(ruffle_player_load(&p,sound_swf,sizeof sound_swf)==0);
  assert(p.sound_count==1&&p.sounds[0].handle!=0&&test_sound_play_count==1);ruffle_player_destroy(&p);
 }
 {
  const uint8_t sprite_swf[]={'F','W','S',6,43,0,0,0,0x08,0x00,0x00,0x0c,1,0,
   0xcf,0x09,2,0,1,0,5,1,7,0,3,0,0,0x40,0,0,0,
   0x86,0x06,6,1,0,2,0,0,0x40,0,0,0};
  struct ruffle_display_object objects[8];size_t count=0;
  assert(ruffle_player_load(&p,sprite_swf,sizeof sprite_swf)==0);
  assert(p.sprite_count==1&&p.sprites[0].id==2&&p.sprites[0].frame_count==1);
  assert(p.object_count==1&&p.objects[0].id==2);
  assert(ruffle_player_sprite_frame_objects(&p,2,0,objects,8,&count)==0);
  assert(count==1&&objects[0].id==7&&objects[0].depth==3);ruffle_player_destroy(&p);
 }
 {
  const uint8_t button_swf[]={
   'F','W','S',6,71,0,0,0,0x08,0x00,0x00,0x0c,1,0,
   0x16,0x09,3,0,5,2,0,1,0,120,156,251,255,159,129,225,63,16,2,0,20,243,3,253,
   0x93,0x08,4,0,0,10,0, 9,3,0,1,0,0,0,0, 0,0,1,0,7,0,
   0x86,0x06,6,1,0,4,0,0,0x40,0,0,0
  };
  assert(ruffle_player_load(&p,button_swf,sizeof button_swf)==0);
  assert(p.bitmap_count==1&&p.button_count==1&&p.object_count==1);
  ruffle_player_pointer_move(&p,-160,-120,320,240);
  assert(ruffle_player_click(&p)==1);
  assert(p.avm1.stopped);ruffle_player_destroy(&p);
 }
 {
  const uint8_t stream_swf[]={
   'F','W','S',6,30,0,0,0,0x08,0x00,0x00,0x0c,1,0,
   0x84,0x04,0,0x36,2,0,
   0xc4,0x04,0,0,0x00,0x80,0xff,0x7f,
   0x40,0,0,0
  };
  test_sound_play_count=0;
  assert(ruffle_player_load(&p,stream_swf,sizeof stream_swf)==0);
  assert(p.stream_sound!=0&&p.stream_pcm!=0&&p.stream_pcm_bytes==4);
  assert(p.stream_sample_rate==11025&&p.stream_channels==1);
  assert(test_sound_play_count==1);
  ruffle_player_destroy(&p);
 }
 puts("Player root, nested sprite, static sound, streamed PCM audio and button activation tests passed");return 0;
}
