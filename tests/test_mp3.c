/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/audio/mp3.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 const uint8_t bad[]={0,1,2,3,4,5,6,7};
 int16_t pcm[512];size_t samples=0;uint32_t rate=0,channels=0;
 assert(ruffle_mp3_decode(bad,sizeof bad,pcm,512,&samples,&rate,&channels)!=0);
 puts("MP3 decoder invalid-stream guard test passed");return 0;
}
