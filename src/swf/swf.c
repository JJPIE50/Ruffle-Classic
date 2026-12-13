/* SPDX-License-Identifier: GPL-3.0-only */
#include "swf.h"
static void decimal(char *o,size_t cap,uint32_t v){char r[10];size_t n=0,a=0;if(!cap)return;do{r[n++]=(char)('0'+v%10u);v/=10u;}while(v&&n<sizeof r);while(n&&a+1<cap)o[a++]=r[--n];o[a]='\0';}
int ruffle_swf_parse_header(const uint8_t *b,size_t n,uint32_t actual,struct ruffle_swf_info *o){
 if(!b||!o||n<8)return -1;
 o->valid=0;o->compressed=0;o->version=0;o->declared_length=0;o->version_text[0]=0;o->length_text[0]=0;
 if(b[0]=='F'&&b[1]=='W'&&b[2]=='S')o->compressed=0;
 else if(b[0]=='C'&&b[1]=='W'&&b[2]=='S')o->compressed=1;
 else if(b[0]=='Z'&&b[1]=='W'&&b[2]=='S')return -2;else return -1;
 o->version=b[3];o->declared_length=(uint32_t)b[4]|((uint32_t)b[5]<<8)|((uint32_t)b[6]<<16)|((uint32_t)b[7]<<24);
 if(o->declared_length<8||o->declared_length>actual)return -1;
 decimal(o->version_text,sizeof o->version_text,o->version);decimal(o->length_text,sizeof o->length_text,o->declared_length);o->valid=1;return 0;
}
