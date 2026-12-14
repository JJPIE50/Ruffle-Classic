/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/render/effects.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 struct ruffle_point a[2]={{0,10},{10,20}},b[2]={{100,110},{110,120}},o[2];
 uint16_t pixels[9]={0,0,0,0xffff,0,0,0,0,0},scratch[9];
 assert(ruffle_morph_interpolate_points(a,b,o,2,32768)==0);
 assert(o[0].x>=49&&o[0].x<=51&&o[0].y>=59&&o[0].y<=61);
 assert(ruffle_effects_blur(pixels,3,3,3,scratch,9,1)==0);
 assert(pixels[4]!=0&&pixels[4]!=0xffff);
 {
  int16_t identity[12]={256,0,0,0,0,256,0,0,0,0,256,0};
  assert(ruffle_effects_color_matrix(pixels,3,3,3,identity)==0);
 }
 {
  uint16_t color[9]={0,0,0,0,0xf800,0,0,0,0};
  uint16_t tmp[9];uint8_t alpha[9]={0,0,0,0,255,0,0,0,0},atmp[9];
  assert(ruffle_effects_blur_masked(color,alpha,3,3,3,tmp,atmp,9,1,1)==0);
  assert(alpha[4]>0&&alpha[1]>0&&alpha[3]>0);
  assert(color[4]==0xf800);
 }
 {
  uint8_t source[9]={0,0,0,0,255,0,0,0,0},scratch[9],output[9];
  uint16_t fb_pixels[25]={0},tint[1]={0xf800};
  struct eapp_framebuffer fb={fb_pixels,5,5,5};
  assert(ruffle_effects_blur_alpha(source,scratch,output,3,3,3,1,1)==0);
  assert(output[4]>0&&output[1]>0);
  assert(ruffle_effects_tint_mask_blit(&fb,source,3,3,3,1,1,0xf800,255)==0);
  assert(fb_pixels[2*5+2]==0xf800);
  (void)tint;
 }
 puts("Filter primitives, alpha blur and tint compositing tests passed");return 0;
}
