/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/audio/pcm.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 const uint8_t pcm[]={1,0,0x3c,4,0,0,0,128,0,255,127};
 uint8_t out[32];size_t bytes=0;uint32_t rate=0,ch=0,bits=0;
 assert(ruffle_swf_decode_pcm(pcm,sizeof pcm,out,sizeof out,&bytes,&rate,&ch,&bits)==0);
 assert(rate==44100&&ch==1&&bits==8&&bytes==4);
 assert(out[0]==0&&out[1]==128&&out[2]==127&&out[3]==255);
 puts("SWF PCM decoding test passed");return 0;
}
