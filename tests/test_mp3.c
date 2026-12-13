/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/audio/mp3.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 uint8_t data[2048];int16_t pcm[8192];size_t size,samples=0;uint32_t rate=0,channels=0;
 FILE*f=fopen("data/tone.mp3","rb");assert(f);
 size=fread(data,1,sizeof data,f);fclose(f);assert(size>100);
 assert(ruffle_mp3_decode(data,size,pcm,8192,&samples,&rate,&channels)==0);
 assert(samples>1000&&rate==22050&&channels==1);
 puts("Valid MP3 frame decoding test passed");return 0;
}
