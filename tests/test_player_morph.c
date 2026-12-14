/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/player/player.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

struct writer { uint8_t data[1024]; size_t bit; };
static void bits(struct writer*w,uint32_t value,unsigned count){
 for(unsigned i=0;i<count;i++){
  unsigned v=(value>>(count-1u-i))&1u;
  if(v)w->data[w->bit>>3]|=(uint8_t)(1u<<(7u-(w->bit&7u)));
  w->bit++;
 }
}
static void align8(struct writer*w){w->bit=(w->bit+7u)&~(size_t)7u;}
static void byte(struct writer*w,uint8_t v){align8(w);w->data[w->bit>>3]=v;w->bit+=8;}
static void word(struct writer*w,uint16_t v){byte(w,(uint8_t)v);byte(w,(uint8_t)(v>>8));}
static void dword(struct writer*w,uint32_t v){word(w,(uint16_t)v);word(w,(uint16_t)(v>>16));}
static void patch32(struct writer*w,size_t at,uint32_t v){
 w->data[at]=(uint8_t)v;w->data[at+1]=(uint8_t)(v>>8);
 w->data[at+2]=(uint8_t)(v>>16);w->data[at+3]=(uint8_t)(v>>24);
}
static void rect(struct writer*w,unsigned max){
 unsigned n=max>127?9:8;
 bits(w,n,5);bits(w,0,n);bits(w,0,n);bits(w,max,n);bits(w,max,n);align8(w);
}
static void morph_edges(struct writer*w,unsigned delta,unsigned width){
 bits(w,1,4);bits(w,0,4);
 bits(w,0,1);bits(w,5,5);bits(w,7,5);bits(w,0,7);bits(w,0,7);bits(w,1,1);
 for(unsigned i=0;i<4;i++){
  bits(w,1,1);bits(w,1,1);bits(w,width-2u,4);bits(w,1,1);
  if(i==0){bits(w,delta,width);bits(w,0,width);}
  else if(i==1){bits(w,0,width);bits(w,delta,width);}
  else if(i==2){bits(w,(~delta+1u)&((1u<<width)-1u),width);bits(w,0,width);}
  else{bits(w,0,width);bits(w,(~delta+1u)&((1u<<width)-1u),width);}
 }
 bits(w,0,1);bits(w,0,5);align8(w);
}
static size_t make_morph(uint8_t*out){
 struct writer w;size_t offset_at,offset_base;memset(&w,0,sizeof w);
 word(&w,1);rect(&w,100);rect(&w,200);
 offset_at=w.bit>>3;dword(&w,0);offset_base=w.bit>>3;
 byte(&w,1);byte(&w,0);
 byte(&w,255);byte(&w,0);byte(&w,0);byte(&w,255);
 byte(&w,0);byte(&w,0);byte(&w,255);byte(&w,255);
 byte(&w,0);
 morph_edges(&w,100,8);patch32(&w,offset_at,(uint32_t)((w.bit>>3)-offset_base));
 morph_edges(&w,200,9);
 memcpy(out,w.data,w.bit>>3);return w.bit>>3;
}
static void append_tag(struct writer*w,uint16_t code,const uint8_t*data,size_t size){
 uint16_t header=(uint16_t)((code<<6)|(size<63u?(uint16_t)size:63u));
 word(w,header);if(size>=63u)dword(w,(uint32_t)size);
 for(size_t i=0;i<size;i++)byte(w,data[i]);
}
static size_t make_place(uint8_t*out){
 struct writer w;const uint32_t identity[20]={
  0x3f800000u,0,0,0,0,
  0,0x3f800000u,0,0,0,
  0,0,0x3f800000u,0,0,
  0,0,0,0x3f800000u,0
 };
 memset(&w,0,sizeof w);
 byte(&w,0x16);byte(&w,0x01);word(&w,1);word(&w,1);
 byte(&w,0);word(&w,32768);
 byte(&w,4);byte(&w,1);
 dword(&w,0x40800000u);dword(&w,0x40800000u);byte(&w,8);
 byte(&w,0);byte(&w,0);byte(&w,0);byte(&w,0);byte(&w,128);
 dword(&w,0x40800000u);dword(&w,0x40800000u);
 dword(&w,0);dword(&w,0x40800000u);
 word(&w,0x0100);byte(&w,12);
 byte(&w,2);byte(&w,0);byte(&w,255);byte(&w,0);byte(&w,128);
 dword(&w,0x40800000u);dword(&w,0x40800000u);
 word(&w,0x0100);byte(&w,12);
 byte(&w,6);
 for(unsigned i=0;i<20;i++)dword(&w,identity[i]);
 memcpy(out,w.data,w.bit>>3);return w.bit>>3;
}
static size_t make_movie(uint8_t*out){
 struct writer w;uint8_t morph[256],place[256];
 const size_t morph_len=make_morph(morph),place_len=make_place(place);
 memset(&w,0,sizeof w);
 rect(&w,200);word(&w,0x0c00);word(&w,1);
 append_tag(&w,46,morph,morph_len);
 append_tag(&w,70,place,place_len);
 append_tag(&w,1,0,0);append_tag(&w,0,0,0);
 size_t body=w.bit>>3;uint32_t total=(uint32_t)(body+8u);
 out[0]='F';out[1]='W';out[2]='S';out[3]=6;
 out[4]=(uint8_t)total;out[5]=(uint8_t)(total>>8);
 out[6]=(uint8_t)(total>>16);out[7]=(uint8_t)(total>>24);
 memcpy(out+8,w.data,body);return body+8u;
}
static size_t make_mask_place(uint8_t*out,int is_mask){
 struct writer w;memset(&w,0,sizeof w);
 byte(&w,(uint8_t)(is_mask?0x46:0x06));
 word(&w,(uint16_t)(is_mask?1:2));word(&w,1);
 bits(&w,1,1);
 if(is_mask){
  bits(&w,17,5);bits(&w,65536,17);bits(&w,65536,17);
 }else{
  bits(&w,18,5);bits(&w,131072,18);bits(&w,131072,18);
 }
 bits(&w,0,1);bits(&w,1,5);bits(&w,0,1);bits(&w,0,1);align8(&w);
 if(is_mask)word(&w,2);
 memcpy(out,w.data,w.bit>>3);return w.bit>>3;
}
static size_t make_mask_movie(uint8_t*out){
 struct writer w;uint8_t morph[256],mask[64],target[64];
 size_t morph_len=make_morph(morph),mask_len=make_mask_place(mask,1),target_len=make_mask_place(target,0);
 memset(&w,0,sizeof w);
 rect(&w,200);word(&w,0x0c00);word(&w,1);
 append_tag(&w,46,morph,morph_len);
 append_tag(&w,26,mask,mask_len);
 append_tag(&w,26,target,target_len);
 append_tag(&w,1,0,0);append_tag(&w,0,0,0);
 {
  size_t body=w.bit>>3;uint32_t total=(uint32_t)(body+8u);
  out[0]='F';out[1]='W';out[2]='S';out[3]=6;
  out[4]=(uint8_t)total;out[5]=(uint8_t)(total>>8);
  out[6]=(uint8_t)(total>>16);out[7]=(uint8_t)(total>>24);
  memcpy(out+8,w.data,body);return body+8u;
 }
}
int main(void){
 uint8_t swf[1024];size_t size=make_movie(swf);
 uint16_t pixels[16*16];struct eapp_framebuffer fb={pixels,16,16,16};
 struct ruffle_player player;
 assert(ruffle_player_load(&player,swf,size)==0);
 assert(player.morph_count==1&&player.morphs[0].id==1);
 assert(player.object_count==1&&player.objects[0].id==1);
 assert(player.objects[0].ratio==32768);
 assert(player.objects[0].filter_count==4);
 assert(player.objects[0].filters[0].kind==1&&
        player.objects[0].filters[0].radius_x==1&&
        player.objects[0].filters[0].radius_y==1);
 assert(player.objects[0].filters[1].kind==0&&
        player.objects[0].filters[1].opacity==128&&
        player.objects[0].filters[1].offset_x_twips!=0);
 assert(player.objects[0].filters[2].kind==2&&
        player.objects[0].filters[2].opacity==128);
 assert(player.objects[0].filters[3].kind==6&&
        player.objects[0].filters[3].matrix[0]==256&&
        player.objects[0].filters[3].matrix[5]==256&&
        player.objects[0].filters[3].matrix[10]==256);
 memset(pixels,0,sizeof pixels);ruffle_player_render(&player,&fb);
 {
  unsigned drawn=0,interpolated=0;
  for(unsigned i=0;i<16u*16u;i++){
   if(pixels[i])drawn++;
   if(pixels[i]&&pixels[i]!=0xf800u&&pixels[i]!=0x001fu)interpolated++;
  }
  assert(drawn>20u&&interpolated>20u);
 }
 ruffle_player_destroy(&player);
 {
  uint8_t mask_swf[1024];size_t mask_size=make_mask_movie(mask_swf);
  memset(&player,0,sizeof player);
  memset(pixels,0,sizeof pixels);
  assert(ruffle_player_load(&player,mask_swf,mask_size)==0);
  assert(player.object_count==2&&player.objects[0].clip_depth==2&&player.objects[1].depth==2);
  fprintf(stderr,"mask depth=%u a=%ld d=%ld; target depth=%u a=%ld d=%ld\\n",
   player.objects[0].depth,(long)player.objects[0].matrix.a,(long)player.objects[0].matrix.d,
   player.objects[1].depth,(long)player.objects[1].matrix.a,(long)player.objects[1].matrix.d);
  player.objects[0].clip_depth=0;
  ruffle_player_render(&player,&fb);
  {
   unsigned target_pixels=0;
   for(unsigned i=0;i<16u*16u;i++)if(pixels[i])target_pixels++;
   fprintf(stderr,"unmasked target pixels=%u at4=%04x at14=%04x\\n",target_pixels,pixels[4*16+4],pixels[14*16+14]);
   assert(target_pixels>20);
  }
  player.objects[0].clip_depth=2;
  memset(pixels,0,sizeof pixels);
  ruffle_player_render(&player,&fb);
  {
   unsigned clipped_pixels=0;
   for(unsigned i=0;i<16u*16u;i++)if(pixels[i])clipped_pixels++;
   fprintf(stderr,"clipped pixels=%u at4=%04x at14=%04x\\n",clipped_pixels,pixels[4*16+4],pixels[14*16+14]);
   assert(clipped_pixels>0&&clipped_pixels<100);
   assert(pixels[14*16+14]==0);
  }
  ruffle_player_destroy(&player);
 }
 puts("SWF MorphShape, PlaceObject3 filters and rasterized clipDepth mask tests passed");
 return 0;
}
