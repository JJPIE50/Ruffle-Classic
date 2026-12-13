/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/render/bitmap.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void *a(size_t n){return malloc(n);}
static void f(void*p){free(p);}
static int b64v(char c){if(c>='A'&&c<='Z')return c-'A';if(c>='a'&&c<='z')return c-'a'+26;if(c>='0'&&c<='9')return c-'0'+52;if(c=='+')return 62;if(c=='/')return 63;return -1;}
static size_t decode64(const char*s,uint8_t*out){
 size_t n=0;unsigned v=0,bits=0;while(*s){int x;if(*s=='=')break;x=b64v(*s++);if(x<0)continue;v=(v<<6)|(unsigned)x;bits+=6;if(bits>=8){bits-=8;out[n++]=(uint8_t)(v>>bits);}}return n;
}
int main(void){
 const char *jpeg_b64="/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAIBAQEBAQIBAQECAgICAgQDAgICAgUEBAMEBgUGBgYFBgYGBwkIBgcJBwYGCAsICQoKCgoKBggLDAsKDAkKCgr/2wBDAQICAgICAgUDAwUKBwYHCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgr/wAARCAABAAIDAREAAhEBAxEB/8QAFAABAAAAAAAAAAAAAAAAAAAABv/EABsQAAAHAQAAAAAAAAAAAAAAAAACBAYHN3az/8QAFAEBAAAAAAAAAAAAAAAAAAAACf/EACERAAACCwEAAAAAAAAAAAAAAAAFAQIDBAYINThzdbK0/9oADAMBAAIRAxEAPwBrE9WtrPo+BAdpzWHjIv0kHpMZcJGG0MPW2H//2Q==";
 uint8_t jpeg[400],tag[402];size_t n=decode64(jpeg_b64,jpeg);struct ruffle_bitmap bm;
 tag[0]=7;tag[1]=0;memcpy(tag+2,jpeg,n);
 assert(ruffle_bitmap_decode_tag(tag,n+2,21,&bm,a,f)==0);
 assert(bm.id==7&&bm.width==2&&bm.height==1);
 assert(bm.alpha[0]==255&&bm.alpha[1]==255);
 assert(bm.pixels[0]!=bm.pixels[1]);
 ruffle_bitmap_destroy(&bm,f);
 puts("JPEG SWF tag decode test passed");return 0;
}
