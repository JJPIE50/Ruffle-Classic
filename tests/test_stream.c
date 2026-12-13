/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/audio/stream.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 struct ruffle_audio_stream s;int16_t ring[8],in[8]={1,2,3,4,5,6,7,8},out[8];
 assert(ruffle_audio_stream_init(&s,ring,4,22050,2)==0);
 assert(ruffle_audio_stream_write(&s,in,3)==0);
 assert(ruffle_audio_stream_read(&s,out,2)==2&&out[0]==1&&out[3]==4);
 assert(ruffle_audio_stream_write(&s,in+6,1)==0);
 assert(ruffle_audio_stream_read(&s,out,2)==2&&out[0]==5&&out[1]==6&&out[2]==7&&out[3]==8);
 assert(ruffle_audio_stream_read(&s,out,1)==0&&out[0]==0&&s.underruns==1);
 puts("Streaming audio queue tests passed");return 0;
}
