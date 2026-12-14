/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/render/morph.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
struct writer { unsigned char data[256]; size_t bit; };
static void put(struct writer*w,unsigned value,unsigned count){
 for(unsigned i=0;i<count;i++){unsigned b=(value>>(count-1u-i))&1u;if(b)w->data[w->bit>>3]|=(unsigned char)(1u<<(7u-(w->bit&7u)));w->bit++;}
}
static void align8(struct writer*w){w->bit=(w->bit+7u)&~(size_t)7u;}
static void byte(struct writer*w,unsigned v){align8(w);w->data[w->bit>>3]=(unsigned char)v;w->bit+=8;}
static void word(struct writer*w,unsigned v){byte(w,v&255u);byte(w,(v>>8)&255u);}
static void patch32(struct writer*w,size_t at,unsigned v){w->data[at]=(unsigned char)v;w->data[at+1]=(unsigned char)(v>>8);w->data[at+2]=(unsigned char)(v>>16);w->data[at+3]=(unsigned char)(v>>24);}
static void rect(struct writer*w,unsigned max){unsigned n=max>63?9:8;put(w,n,5);put(w,0,n);put(w,0,n);put(w,max,n);put(w,max,n);align8(w);}
static size_t edges(struct writer*w,unsigned delta,unsigned coord_bits){
 size_t start;start=w->bit>>3;put(w,1,4);put(w,0,4);
 put(w,0,1);put(w,5,5);put(w,7,5);put(w,0,7);put(w,0,7);put(w,1,1);
 for(unsigned i=0;i<4;i++){
  put(w,1,1);put(w,1,1);put(w,coord_bits-2u,4);put(w,1,1);
  if(i==0){put(w,delta,coord_bits);put(w,0,coord_bits);}
  else if(i==1){put(w,0,coord_bits);put(w,delta,coord_bits);}
  else if(i==2){put(w,(~delta+1u)&((1u<<coord_bits)-1u),coord_bits);put(w,0,coord_bits);}
  else{put(w,0,coord_bits);put(w,(~delta+1u)&((1u<<coord_bits)-1u),coord_bits);}
 }
 put(w,0,1);put(w,0,5);align8(w);return (w->bit>>3)-start;
}
static size_t make_morph(unsigned char*out){
 struct writer w;size_t offset_at,offset_end;memset(&w,0,sizeof w);
 word(&w,1);rect(&w,100);rect(&w,200);
 offset_at=w.bit>>3;byte(&w,0);byte(&w,0);byte(&w,0);byte(&w,0);
 byte(&w,1);byte(&w,0);byte(&w,0);
 byte(&w,255);byte(&w,0);byte(&w,0);byte(&w,255);
 byte(&w,0);byte(&w,0);byte(&w,255);byte(&w,255);
 byte(&w,0);offset_end=w.bit>>3;
 edges(&w,100,8);patch32(&w,offset_at,(unsigned)((w.bit>>3)-offset_end));
 edges(&w,200,9);memcpy(out,w.data,w.bit>>3);return w.bit>>3;
}
int main(void){
 unsigned char tag[256];size_t n=make_morph(tag);uint16_t pixels[16*16];
 struct eapp_framebuffer fb={pixels,16,16,16};struct ruffle_matrix m;
 memset(pixels,0,sizeof pixels);ruffle_matrix_identity(&m);
 {int rc=ruffle_morph_render_tag(tag,n,46,0,&fb,&m);if(rc)fprintf(stderr,"start morph parse rc=%d size=%zu\\n",rc,n);assert(rc==0);}
 assert(pixels[1*16+1]==0xf800);
 memset(pixels,0,sizeof pixels);
 assert(ruffle_morph_render_tag(tag,n,46,65535,&fb,&m)==0);
 assert(pixels[7*16+7]==0x001f);
 puts("MorphShape paired-edge and solid-fill interpolation tests passed");return 0;
}
