/* SPDX-License-Identifier: GPL-3.0-only */
#include "text.h"
void ruffle_text_draw_ascii(const struct eapp_framebuffer*fb,int x,int y,const char*s,uint16_t color,unsigned scale){
 char line[192];unsigned n=0;if(!fb||!s)return;
 while(*s&&n+1<sizeof line){unsigned char c=(unsigned char)*s++;if(c<0x80){line[n++]=(char)c;continue;}
  if((c&0xe0)==0xc0&&s[0])s+=1;else if((c&0xf0)==0xe0&&s[0]&&s[1])s+=2;else if((c&0xf8)==0xf0&&s[0]&&s[1]&&s[2])s+=3;line[n++]='?';}
 line[n]=0;eapp_draw_text(fb,x,y,line,color,scale);
}
