/* SPDX-License-Identifier: GPL-3.0-only */
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_MALLOC
#include "bitmap.h"
#include "jpeg.h"
#include "../../vendor/miniz/miniz_tinfl.h"
#include <string.h>

static uint16_t le16(const uint8_t*p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint16_t rgb565(uint8_t r,uint8_t g,uint8_t b){return (uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));}
static size_t align4(size_t n){return (n+3u)&~(size_t)3u;}
static void decode_color(const uint8_t *p,int has_alpha,uint16_t *rgb,uint8_t *alpha){
 uint8_t a=255,r,g,b;
 if(has_alpha){a=p[0];r=p[1];g=p[2];b=p[3];}
 else{r=p[0];g=p[1];b=p[2];}
 *rgb=rgb565(r,g,b);*alpha=a;
}
int ruffle_bitmap_decode_tag(const uint8_t*t,size_t n,uint16_t code,
 struct ruffle_bitmap*out,ruffle_alloc_fn alloc_fn,ruffle_free_fn free_fn){
 uint16_t id,w,h;uint8_t format;size_t data_at,raw_size,count,compressed;
 uint8_t *raw;int alpha_tag=(code==36);size_t row_bytes=0;
 if(code==21||code==35)return ruffle_jpeg_decode_tag(t,n,code,out,alloc_fn,free_fn);
 if(!t||!out||!alloc_fn||!free_fn||n<8||(code!=20&&code!=36))return -1;
 memset(out,0,sizeof(*out));id=le16(t);format=t[2];w=le16(t+3);h=le16(t+5);
 if(!w||!h||w>RUFFLE_BITMAP_MAX_DIMENSION||h>RUFFLE_BITMAP_MAX_DIMENSION)return -1;
 if((size_t)w>SIZE_MAX/(size_t)h)return -1;count=(size_t)w*h;
 if(count>512u*1024u||count>SIZE_MAX/sizeof(uint16_t))return -1;
 data_at=7;raw_size=0;
 if(format==3){
  uint32_t palette_count=(uint32_t)t[data_at++]+1u;
  size_t entries=alpha_tag?4u:3u;
  row_bytes=align4(w);
  if((size_t)palette_count>SIZE_MAX/entries||row_bytes>SIZE_MAX/h)return -1;
  raw_size=(size_t)palette_count*entries+row_bytes*h;
 }else if(format==4){
  row_bytes=align4((size_t)w*2u);
  if(row_bytes>SIZE_MAX/h)return -1;raw_size=row_bytes*h;
 }else if(format==5){
  if(count>SIZE_MAX/4u)return -1;raw_size=count*4u;
 }else return -2;
 if(data_at>n)return -1;compressed=n-data_at;if(!compressed||raw_size>2u*1024u*1024u)return -1;
 raw=(uint8_t*)alloc_fn(raw_size);if(!raw)return -3;
 {
  size_t out_len=tinfl_decompress_mem_to_mem(raw,raw_size,t+data_at,compressed,
    TINFL_FLAG_PARSE_ZLIB_HEADER|TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  if(out_len!=raw_size){free_fn(raw);return -4;}
 }
 out->pixels=(uint16_t*)alloc_fn(count*sizeof(uint16_t));
 out->alpha=(uint8_t*)alloc_fn(count);
 if(!out->pixels||!out->alpha){
  if(out->pixels)free_fn(out->pixels);if(out->alpha)free_fn(out->alpha);
  free_fn(raw);memset(out,0,sizeof(*out));return -3;
 }
 out->id=id;out->width=w;out->height=h;
 if(format==3){
  size_t palette_count=(size_t)t[7]+1u,entries=alpha_tag?4u:3u;
  size_t palette_bytes=palette_count*entries;const uint8_t*palette=raw;
  const uint8_t*indices=raw+palette_bytes;
  for(size_t y=0;y<h;y++)for(size_t x=0;x<w;x++){
   size_t i=y*w+x;uint8_t index=indices[y*row_bytes+x];
   if(index>=palette_count){free_fn(raw);ruffle_bitmap_destroy(out,free_fn);return -5;}
   decode_color(palette+(size_t)index*entries,alpha_tag,&out->pixels[i],&out->alpha[i]);
  }
 }else if(format==4){
  for(size_t y=0;y<h;y++)for(size_t x=0;x<w;x++){
   uint16_t v=le16(raw+y*row_bytes+x*2u);
   uint8_t r=(uint8_t)(((v>>10)&31u)*255u/31u);
   uint8_t g=(uint8_t)(((v>>5)&31u)*255u/31u);
   uint8_t b=(uint8_t)((v&31u)*255u/31u);
   size_t i=y*w+x;out->pixels[i]=rgb565(r,g,b);out->alpha[i]=255;
  }
 }else{
  for(size_t i=0;i<count;i++){
   const uint8_t*p=raw+i*4u;uint8_t a=alpha_tag?p[0]:255;
   out->pixels[i]=rgb565(p[1],p[2],p[3]);out->alpha[i]=a;
  }
 }
 free_fn(raw);return 0;
}
void ruffle_bitmap_destroy(struct ruffle_bitmap*b,ruffle_free_fn free_fn){
 if(!b||!free_fn)return;if(b->pixels)free_fn(b->pixels);if(b->alpha)free_fn(b->alpha);memset(b,0,sizeof(*b));
}
static struct ruffle_point mapped(const struct ruffle_matrix*m,int32_t x,int32_t y){
 return ruffle_matrix_apply(m,x*20,y*20);
}
void ruffle_bitmap_render(const struct ruffle_bitmap*b,const struct eapp_framebuffer*fb,const struct ruffle_matrix*m){
 struct ruffle_point p[4];int minx,miny,maxx,maxy;int64_t det;
 if(!b||!b->pixels||!b->alpha||!fb||!fb->pixels||!m||!b->width||!b->height)return;
 p[0]=mapped(m,0,0);p[1]=mapped(m,b->width,0);p[2]=mapped(m,b->width,b->height);p[3]=mapped(m,0,b->height);
 minx=maxx=p[0].x;miny=maxy=p[0].y;
 for(unsigned i=1;i<4;i++){if(p[i].x<minx)minx=p[i].x;if(p[i].x>maxx)maxx=p[i].x;if(p[i].y<miny)miny=p[i].y;if(p[i].y>maxy)maxy=p[i].y;}
 if(minx<0)minx=0;if(miny<0)miny=0;if(maxx>=(int)fb->width)maxx=(int)fb->width-1;if(maxy>=(int)fb->height)maxy=(int)fb->height-1;
 det=(int64_t)m->a*m->d-(int64_t)m->b*m->c;if(!det)return;
 for(int y=miny;y<=maxy;y++)for(int x=minx;x<=maxx;x++){
  int64_t dx=(int64_t)x*20+10-m->tx,dy=(int64_t)y*20+10-m->ty;
  int64_t lx=(dx*m->d-dy*m->c)*65536/det;
  int64_t ly=(dy*m->a-dx*m->b)*65536/det;
  int64_t sx=lx/20,sy=ly/20;size_t i;uint8_t a;uint16_t src,dst;
  if(sx<0||sy<0||sx>=b->width||sy>=b->height)continue;
  i=(size_t)sy*b->width+(size_t)sx;a=b->alpha[i];if(!a)continue;src=b->pixels[i];
  if(a==255){eapp_draw_pixel(fb,x,y,src);continue;}
  dst=fb->pixels[(size_t)y*fb->stride_pixels+(size_t)x];
  {
   unsigned sr=(src>>11)&31u,sg=(src>>5)&63u,sb=src&31u;
   unsigned dr=(dst>>11)&31u,dg=(dst>>5)&63u,db=dst&31u,ia=255u-a;
   unsigned r=(sr*a+dr*ia)/255u,g=(sg*a+dg*ia)/255u,bl=(sb*a+db*ia)/255u;
   fb->pixels[(size_t)y*fb->stride_pixels+(size_t)x]=(uint16_t)((r<<11)|(g<<5)|bl);
  }
 }
}
