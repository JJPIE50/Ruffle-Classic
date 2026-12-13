/* SPDX-License-Identifier: GPL-3.0-only */
#include "pcm.h"
static uint16_t le16(const uint8_t*p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint32_t le32(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
int ruffle_swf_decode_pcm(const uint8_t*t,size_t n,uint8_t*d,size_t cap,size_t*out,uint32_t*rate,uint32_t*channels,uint32_t*bits){
 static const uint32_t rates[4]={5512,11025,22050,44100};uint8_t flags,format,rate_code,size_code,stereo;uint32_t samples,ch,bps;size_t len,i;
 if(!t||!d||!out||!rate||!channels||!bits||n<7)return -1;
 flags=t[2];format=flags>>4;rate_code=(flags>>2)&3;size_code=(flags>>1)&1;stereo=flags&1;
 if(format!=3)return -2;ch=stereo?2:1;bps=size_code?16:8;samples=le32(t+3);
 if(samples>0xffffffffu/ch)return -1;len=(size_t)samples*ch*(bps/8);if(len>n-7||len>cap)return -1;
 *rate=rates[rate_code];*channels=ch;*bits=bps;*out=len;
 if(bps==8){for(i=0;i<len;i++)d[i]=(uint8_t)(t[7+i]^0x80u);}else{for(i=0;i<len;i++)d[i]=t[7+i];}
 /* The eApp audio API starts at 8 kHz; 5.5 kHz SWF clips need resampling. */
 if(*rate<8000)return -3;
 (void)le16;return 0;
}
