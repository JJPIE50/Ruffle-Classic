/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/swf/decompress.h"
#include "../src/swf/swf.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static void *a(size_t n){return malloc(n);}
static void f(void*p){free(p);}
static const uint8_t cws[]={67,87,83,6,18,0,0,0,120,156,227,96,96,224,97,100,112,96,96,96,0,0,1,180,0,86};
static const uint8_t zws[]={90,87,83,6,18,0,0,0,19,0,0,0,93,0,0,1,0,0,4,0,48,177,18,216,222,21,194,141,83,55,255,255,238,6,128,0};
int main(void){
 uint8_t out[18];size_t n;struct ruffle_swf_movie m;
 assert(ruffle_swf_expand(cws,sizeof cws,out,sizeof out,&n,a,f)==0&&n==18&&out[0]=='F');
 assert(ruffle_swf_parse(out,n,&m)==0&&m.frame_count==1);
 assert(ruffle_swf_expand(zws,sizeof zws,out,sizeof out,&n,a,f)==0&&n==18&&out[0]=='F');
 assert(ruffle_swf_parse(out,n,&m)==0&&m.has_end_tag);
 puts("CWS and ZWS decompression tests passed");return 0;
}
