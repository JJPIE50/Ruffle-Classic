/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/render/bitmap.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static void *a(size_t n){return malloc(n);}
static void f(void*p){free(p);}
int main(void){
 const uint8_t tag[]={3,0,5,2,0,1,0,120,156,251,255,159,129,225,63,16,2,0,20,243,3,253};
 struct ruffle_bitmap bitmap;uint16_t pixels[4]={0,0,0,0};struct eapp_framebuffer fb={pixels,4,1,4};struct ruffle_matrix m;
 assert(ruffle_bitmap_decode_tag(tag,sizeof tag,36,&bitmap,a,f)==0);
 assert(bitmap.id==3&&bitmap.width==2&&bitmap.height==1);
 assert(bitmap.pixels[0]==0xf800&&bitmap.pixels[1]==0x07e0);
 assert(bitmap.alpha[0]==255&&bitmap.alpha[1]==255);
 ruffle_matrix_identity(&m);ruffle_bitmap_render(&bitmap,&fb,&m);
 assert(pixels[0]==0xf800&&pixels[1]==0x07e0);
 ruffle_bitmap_destroy(&bitmap,f);
 puts("Lossless SWF bitmap decode and render tests passed");return 0;
}
