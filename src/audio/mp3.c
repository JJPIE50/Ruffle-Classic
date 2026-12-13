/* SPDX-License-Identifier: GPL-3.0-only */
#define MINIMP3_IMPLEMENTATION
#include "../../vendor/minimp3/minimp3.h"
#include "mp3.h"
#include <string.h>

int ruffle_mp3_decode(const uint8_t*data,size_t size,int16_t*out,size_t capacity,
                      size_t*out_samples,uint32_t*rate,uint32_t*channels){
 static mp3dec_t decoder;
 static mp3d_sample_t frame[MINIMP3_MAX_SAMPLES_PER_FRAME];
 mp3dec_frame_info_t info;size_t offset=0,written=0;uint32_t output_rate=0,output_channels=0;
 if(!data||!size||!out||!out_samples||!rate||!channels)return -1;
 if(size>2u*1024u*1024u)return -2;
 mp3dec_init(&decoder);
 while(offset<size&&written<capacity){
  int frame_samples;int frame_bytes;memset(&info,0,sizeof(info));
  frame_samples=mp3dec_decode_frame(&decoder,data+offset,(int)(size-offset),frame,&info);
  frame_bytes=info.frame_bytes;
  if(frame_bytes<=0){offset++;continue;}
  if((size_t)frame_bytes>size-offset)return -3;
  offset+=(size_t)frame_bytes;
  if(frame_samples<=0)continue;
  if(info.channels<1||info.channels>2||info.hz<8000||info.hz>48000)return -3;
  if(!output_rate){output_rate=(uint32_t)info.hz;output_channels=(uint32_t)info.channels;}
  if(output_rate!=(uint32_t)info.hz||output_channels!=(uint32_t)info.channels)return -4;
  {
   size_t frame_count=(size_t)frame_samples*(size_t)info.channels;
   if(frame_count>capacity-written)frame_count=capacity-written;
   for(size_t i=0;i<frame_count;i++)out[written+i]=(int16_t)frame[i];
   written+=frame_count;
   if(frame_count<(size_t)frame_samples*(size_t)info.channels)break;
  }
 }
 if(!written)return -3;
 *out_samples=written;*rate=output_rate;*channels=output_channels;return 0;
}
