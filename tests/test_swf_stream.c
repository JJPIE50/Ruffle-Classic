/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/audio/swf_stream.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 struct ruffle_swf_stream d;struct ruffle_audio_stream q;int16_t ring[16],scratch[16],out[16];
 const uint8_t head[]={0,0x3b,3,0};
 const uint8_t block[]={0xe8,0x03,0x18,0xfc,0xd0,0x07,0x30,0xf8,0xb8,0x0b,0x48,0xf4};
 assert(ruffle_swf_stream_init(&d,18,head,sizeof head)==0);
 assert(d.sample_rate==22050&&d.channels==2&&d.sample_16&&d.samples_per_block==3);
 assert(ruffle_audio_stream_init(&q,ring,8,22050,2)==0);
 assert(ruffle_swf_stream_decode_block(&d,block,sizeof block,&q,scratch,16)==3);
 assert(q.queued_frames==3&&d.blocks_decoded==1);
 assert(ruffle_audio_stream_read(&q,out,3)==3);
 assert(out[0]==1000&&out[1]==-1000&&out[2]==2000&&out[3]==-2000);
 {
  const uint8_t mp3_head[]={0,0x28,0x80,0x04,0,0};
  assert(ruffle_swf_stream_init(&d,45,mp3_head,sizeof mp3_head)==0);
  assert(d.format==2&&d.channels==1&&d.sample_rate==22050&&d.latency_seek==0);
 }
 puts("SWF SoundStreamHead and PCM block streaming tests passed");return 0;
}
