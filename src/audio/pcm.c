/* SPDX-License-Identifier: GPL-3.0-only */
#include "pcm.h"
static uint16_t le16(const uint8_t*p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static int32_t source_sample(const uint8_t*p,uint32_t frame,uint32_t channel,uint32_t channels,uint32_t bits){
 size_t index=(size_t)frame*channels+channel;
 if(bits==8)return (int32_t)p[index]-128;
 return (int16_t)le16(p+index*2u);
}
int ruffle_swf_decode_pcm(const uint8_t*t,size_t n,uint8_t*d,size_t cap,size_t*out,uint32_t*rate,uint32_t*channels,uint32_t*bits){
 static const uint32_t rates[4]={5512,11025,22050,44100};
 uint8_t flags,format,rate_code,size_code,stereo;uint32_t samples,ch,bps,source_rate,target_rate,frames;size_t source_bytes,output_bytes;const uint8_t*input;
 if(!t||!d||!out||!rate||!channels||!bits||n<7)return -1;
 flags=t[2];format=flags>>4;rate_code=(flags>>2)&3;size_code=(flags>>1)&1;stereo=flags&1;
 if(format!=3)return -2;
 ch=stereo?2:1;bps=size_code?16:8;samples=(uint32_t)t[3]|((uint32_t)t[4]<<8)|((uint32_t)t[5]<<16)|((uint32_t)t[6]<<24);
 if(samples>0xffffffffu/ch)return -1;
 if((uint64_t)samples*ch*(bps/8u)>(uint64_t)(n-7u))return -1;source_bytes=(size_t)((uint64_t)samples*ch*(bps/8u));
 source_rate=rates[rate_code];target_rate=source_rate;
 if(source_rate<8000){if(source_rate!=5512)return -3;target_rate=11025;}
 uint64_t frame_count=target_rate==source_rate?samples:((uint64_t)samples*target_rate+source_rate/2u)/source_rate;
 if(frame_count>0xffffffffu)return -1;frames=(uint32_t)frame_count;
 if(frame_count*ch*(bps/8u)>cap)return -1;output_bytes=(size_t)(frame_count*ch*(bps/8u));
 input=t+7;
 if(target_rate==source_rate){
  size_t i;for(i=0;i<source_bytes;i++)d[i]=bps==8?(uint8_t)(input[i]^0x80u):input[i];
 }else{
  for(uint32_t f=0;f<frames;f++){
   uint64_t position=(uint64_t)f*source_rate;
   uint32_t index=(uint32_t)(position/target_rate);
   uint32_t fraction=(uint32_t)(position%target_rate);
   uint32_t next=index+1<samples?index+1:index;
   for(uint32_t c=0;c<ch;c++){
    int32_t a=source_sample(input,index,c,ch,bps),b=source_sample(input,next,c,ch,bps);
    int32_t value=(int32_t)(((int64_t)a*(target_rate-fraction)+(int64_t)b*fraction)/target_rate);
    size_t dest=(size_t)f*ch+c;
    if(bps==8)d[dest]=(uint8_t)(int8_t)value;
    else{uint16_t v=(uint16_t)(int16_t)value;d[dest*2]=(uint8_t)v;d[dest*2+1]=(uint8_t)(v>>8);}
   }
  }
 }
 *rate=target_rate;*channels=ch;*bits=bps;*out=output_bytes;return 0;
}
