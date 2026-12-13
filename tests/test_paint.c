/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/render/paint.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 struct ruffle_gradient g={0};g.count=2;g.stops[0].ratio=0;g.stops[0].color=0;g.stops[1].ratio=255;g.stops[1].color=0xffff;
 assert(ruffle_gradient_sample(&g,-16384,0)==0);
 assert(ruffle_gradient_sample(&g,16384,0)==0xffff);
 g.spread=2;assert(ruffle_gradient_sample(&g,49152,0)==0);
 g.spread=1;assert(ruffle_gradient_sample(&g,16384,0)==0xffff);
 {
  uint16_t screen[64]={0},pixels[4]={0xf800,0x07e0,0x001f,0xffff};
  struct eapp_framebuffer fb={screen,8,8,8};struct ruffle_matrix identity;
  struct ruffle_point quad[4]={{0,0},{80,0},{80,80},{0,80}};
  struct ruffle_texture texture={pixels,2,2,2,0,0,1};
  ruffle_matrix_identity(&identity);
  assert(ruffle_render_bitmap_polygon(&fb,&identity,&identity,quad,4,&texture)==0);
  assert(screen[0]==0xf800);
  assert(screen[1]==0x07e0);
 }
 puts("Gradient sampling and bitmap fill raster tests passed");return 0;
}
