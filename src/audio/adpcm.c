/* SPDX-License-Identifier: GPL-3.0-only */
#include "adpcm.h"
#include <string.h>
struct bit_reader {const uint8_t *data;size_t size,bit;};
struct channel_state {int32_t sample;int32_t step_index;};
static const int8_t index_table[4][16]={
 {-1,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
 {-1,-1,2,4,0,0,0,0,0,0,0,0,0,0,0,0},
 {-1,-1,-1,-1,2,4,6,8,0,0,0,0,0,0,0,0},
 {-1,-1,-1,-1,-1,-1,-1,-1,1,2,4,6,8,10,13,16}
};
static const uint16_t step_table[89]={
 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,
 73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,
 449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,
 2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,
 7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,
 24623,27086,29794,32767
};
static int read_bits(struct bit_reader*r,unsigned n,uint32_t*v){
 uint32_t x=0;if(n>32||r->bit+(size_t)n>r->size*8u)return -1;
 for(unsigned i=0;i<n;i++){size_t at=r->bit++;x=(x<<1)|((r->data[at>>3]>>(7u-(unsigned)(at&7u)))&1u);}
 *v=x;return 0;
}
static int16_t signed16(uint32_t v){return (int16_t)v;}
static uint32_t delta_for(unsigned bits,uint16_t step,uint32_t magnitude){
 uint32_t delta=step>>(bits-1u);
 for(unsigned bit=0;bit<bits-1u;bit++)if(magnitude&(1u<<bit))delta+=step>>(bits-2u-bit);
 return delta;
}
int ruffle_adpcm_decode(const uint8_t*data,size_t size,uint32_t samples,uint32_t channels,
                        int16_t*out,size_t capacity,size_t*out_samples){
 struct bit_reader r;struct channel_state state[2];uint32_t bit_code;unsigned bits_per_sample,block_sample=0;
 if(!data||!out||!out_samples||!samples||(channels!=1&&channels!=2))return -1;
 if((uint64_t)samples*channels>capacity)return -2;
 r.data=data;r.size=size;r.bit=0;memset(state,0,sizeof state);
 if(read_bits(&r,2,&bit_code))return -3;bits_per_sample=bit_code+2u;
 if(bits_per_sample<2||bits_per_sample>5)return -3;
 for(uint32_t frame=0;frame<samples;frame++){
  if(block_sample==0){
   for(unsigned ch=0;ch<channels;ch++){
    uint32_t sample,index;
    if(read_bits(&r,16,&sample)||read_bits(&r,6,&index))return -3;
    state[ch].sample=signed16(sample);state[ch].step_index=(int32_t)index;
   }
  }
  for(unsigned ch=0;ch<channels;ch++){
   uint32_t code,magnitude,sign;uint16_t step;int32_t delta,next;
   if(read_bits(&r,bits_per_sample,&code))return -3;
   sign=code>>(bits_per_sample-1u);magnitude=code&((1u<<(bits_per_sample-1u))-1u);
   step=step_table[state[ch].step_index];delta=(int32_t)delta_for(bits_per_sample,step,magnitude);
   next=state[ch].sample+(sign?-delta:delta);
   if(next>32767)next=32767;if(next< -32768)next=-32768;
   state[ch].sample=next;
   state[ch].step_index+=index_table[bits_per_sample-2u][magnitude];
   if(state[ch].step_index<0)state[ch].step_index=0;
   if(state[ch].step_index>88)state[ch].step_index=88;
   out[(size_t)frame*channels+ch]=(int16_t)next;
  }
  block_sample=(block_sample+1u)%4095u;
 }
 *out_samples=(size_t)samples*channels;return 0;
}
