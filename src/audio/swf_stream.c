/* SPDX-License-Identifier: GPL-3.0-only */
#include "swf_stream.h"
#include "adpcm.h"
#include "mp3.h"
#include <string.h>

static uint16_t le16(const uint8_t*p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint32_t rate_from_index(uint8_t i){
 static const uint32_t rates[4]={5512,11025,22050,44100};return rates[i&3u];
}
int ruffle_swf_stream_init(struct ruffle_swf_stream*d,uint16_t code,const uint8_t*t,size_t n){
 uint8_t flags;
 if(!d||!t||(code!=18&&code!=45)||n<4)return -1;
 memset(d,0,sizeof(*d));flags=t[1];
 d->format=(uint8_t)(flags>>4);d->rate_index=(uint8_t)((flags>>2)&3u);
 d->sample_16=(uint8_t)((flags>>1)&1u);d->channels=(uint8_t)((flags&1u)?2u:1u);
 d->sample_rate=rate_from_index(d->rate_index);d->samples_per_block=le16(t+2);
 if(d->format==2u){if(n<6)return -1;d->latency_seek=(int16_t)le16(t+4);}
 if(d->format!=0u&&d->format!=1u&&d->format!=2u&&d->format!=3u)return -2;
 d->valid=1;return 0;
}
int ruffle_swf_stream_decode_block(struct ruffle_swf_stream*d,const uint8_t*t,size_t n,
 struct ruffle_audio_stream*q,int16_t*scratch,size_t cap){
 size_t samples=0,frames=0;uint32_t rate=0,channels=0;int rc;
 if(!d||!d->valid||!t||!n||!q||!scratch||!cap)return -1;
 if(q->sample_rate!=d->sample_rate||q->channels!=d->channels)return -2;
 if(d->format==2u){
  if(n<=2)return -1;
  rc=ruffle_mp3_decode(t+2,n-2,scratch,cap,&samples,&rate,&channels);
  if(rc||rate!=d->sample_rate||channels!=d->channels){d->decode_errors++;return -3;}
  if(samples%channels)return -1;frames=samples/channels;
 }else if(d->format==1u){
  if(!d->samples_per_block)return -1;
  rc=ruffle_adpcm_decode(t,n,d->samples_per_block,d->channels,scratch,cap,&samples);
  if(rc||samples%d->channels){d->decode_errors++;return -4;}
  frames=samples/d->channels;
 }else{
  size_t bps=d->sample_16?2u:1u;
  size_t input_samples=n/bps;
  if(n%bps||input_samples>cap)return -1;
  if(input_samples%d->channels)return -1;
  if(d->sample_16){
   for(size_t i=0;i<input_samples;i++)scratch[i]=(int16_t)le16(t+i*2u);
  }else{
   for(size_t i=0;i<input_samples;i++)scratch[i]=(int16_t)(((int)t[i]-128)<<8);
  }
  samples=input_samples;frames=samples/d->channels;
  if(d->samples_per_block&&frames!=d->samples_per_block)return -1;
 }
 if(!frames||frames>q->capacity_frames-q->queued_frames||ruffle_audio_stream_write(q,scratch,frames)){
  d->decode_errors++;return -5;
 }
 d->blocks_decoded++;return (int)frames;
}
