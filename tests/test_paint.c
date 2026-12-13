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
 puts("Gradient sampling tests passed");return 0;
}
