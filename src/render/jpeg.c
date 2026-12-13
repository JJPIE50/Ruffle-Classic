/* SPDX-License-Identifier: GPL-3.0-only */
#include "jpeg.h"
#include "../../vendor/miniz/miniz_tinfl.h"
#include <string.h>

static ruffle_alloc_fn current_alloc;
static ruffle_free_fn current_free;
static void *stbi_eapp_malloc(size_t n){return current_alloc?current_alloc(n):0;}
static void stbi_eapp_free(void*p){if(current_free)current_free(p);}
static void *stbi_eapp_realloc(void*p,size_t old_size,size_t new_size){
 void*n;if(!p)return stbi_eapp_malloc(new_size);n=stbi_eapp_malloc(new_size);if(!n)return 0;
 memcpy(n,p,old_size<new_size?old_size:new_size);stbi_eapp_free(p);return n;
}
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_MALLOC(sz) stbi_eapp_malloc(sz)
#define STBI_FREE(p) stbi_eapp_free(p)
#define STBI_REALLOC(p,newsz) stbi_eapp_realloc((p),0,(newsz))
#define STBI_REALLOC_SIZED(p,oldsz,newsz) stbi_eapp_realloc((p),(oldsz),(newsz))
#define STB_IMAGE_IMPLEMENTATION
#include "../../vendor/stb/stb_image.h"

static uint16_t rgb565(uint8_t r,uint8_t g,uint8_t b){return (uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));}
static uint32_t le32(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
int ruffle_jpeg_decode_tag(const uint8_t*t,size_t n,uint16_t code,struct ruffle_bitmap*out,
                           ruffle_alloc_fn alloc_fn,ruffle_free_fn free_fn){
 int width=0,height=0,components=0;const uint8_t*jpeg;size_t jpeg_size,alpha_start=0;
 uint8_t*rgba;size_t count;int alpha_present=(code==35);
 if(!t||!out||!alloc_fn||!free_fn||(code!=21&&code!=35)||n<4)return -1;
 (void)stbi_eapp_realloc;
 memset(out,0,sizeof(*out));out->id=(uint16_t)(t[0]|((uint16_t)t[1]<<8));
 if(code==21){jpeg=t+2;jpeg_size=n-2;}
 else{
  uint32_t offset;if(n<6)return -1;offset=le32(t+2);if(offset>n-6u)return -1;
  jpeg=t+6;jpeg_size=offset;alpha_start=6u+offset;
  if(alpha_start>=n)return -1;
 }
 if(!jpeg_size||jpeg_size>2u*1024u*1024u)return -1;
 current_alloc=alloc_fn;current_free=free_fn;
 if(!stbi_info_from_memory(jpeg,(int)jpeg_size,&width,&height,&components)){
  current_alloc=0;current_free=0;return -2;
 }
 if(width<=0||height<=0||width>RUFFLE_BITMAP_MAX_DIMENSION||height>RUFFLE_BITMAP_MAX_DIMENSION||
    (uint64_t)width*(uint64_t)height>512u*1024u){current_alloc=0;current_free=0;return -3;}
 rgba=stbi_load_from_memory(jpeg,(int)jpeg_size,&width,&height,&components,4);
 if(!rgba){current_alloc=0;current_free=0;return -2;}
 count=(size_t)width*(size_t)height;
 out->pixels=(uint16_t*)alloc_fn(count*sizeof(uint16_t));
 out->alpha=(uint8_t*)alloc_fn(count);
 if(!out->pixels||!out->alpha){
  if(out->pixels)free_fn(out->pixels);if(out->alpha)free_fn(out->alpha);
  stbi_image_free(rgba);current_alloc=0;current_free=0;memset(out,0,sizeof(*out));return -4;
 }
 out->width=(uint16_t)width;out->height=(uint16_t)height;
 for(size_t i=0;i<count;i++){out->pixels[i]=rgb565(rgba[i*4],rgba[i*4+1],rgba[i*4+2]);out->alpha[i]=alpha_present?rgba[i*4+3]:255;}
 stbi_image_free(rgba);current_alloc=0;current_free=0;
 if(alpha_present){
  uint8_t*alpha=(uint8_t*)alloc_fn(count);if(!alpha){ruffle_bitmap_destroy(out,free_fn);return -4;}
  {
   size_t decoded=tinfl_decompress_mem_to_mem(alpha,count,t+alpha_start,n-alpha_start,
      TINFL_FLAG_PARSE_ZLIB_HEADER|TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
   if(decoded!=count){free_fn(alpha);ruffle_bitmap_destroy(out,free_fn);return -5;}
  }
  for(size_t i=0;i<count;i++)out->alpha[i]=alpha[i];
  free_fn(alpha);
 }
 return 0;
}
