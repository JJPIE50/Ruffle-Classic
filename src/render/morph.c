/* SPDX-License-Identifier: GPL-3.0-only */
#include "morph.h"
#include <string.h>

#define MORPH_MAX_STYLES 64u
#define MORPH_MAX_COMMANDS 512u
#define MORPH_MAX_POINTS 512u
struct bit_reader { const uint8_t *p; size_t n,bit; };
struct morph_color { uint16_t start,end; };
struct morph_cmd {
 uint8_t type,flags;
 uint16_t fill0,fill1;
 int32_t x,y,cx,cy;
};
enum { CMD_STYLE=0,CMD_LINE=1,CMD_QUAD=2,CMD_END=3 };
static int bits(struct bit_reader*r,unsigned n,uint32_t*out){
 uint32_t v=0;if(n>32||r->bit+(size_t)n>r->n*8u)return -1;
 for(unsigned i=0;i<n;i++){size_t at=r->bit++;v=(v<<1)|((r->p[at>>3]>>(7u-(at&7u)))&1u);}
 *out=v;return 0;
}
static int32_t signed_bits(uint32_t v,unsigned n){
 if(n&&n<32&&(v&(1u<<(n-1u))))v|=(~0u<<n);
 return (int32_t)v;
}
static void align_bits(struct bit_reader*r){r->bit=(r->bit+7u)&~(size_t)7u;}
static int byte8(struct bit_reader*r,uint8_t*out){uint32_t v;align_bits(r);if(bits(r,8,&v))return -1;*out=(uint8_t)v;return 0;}
static int byte16(struct bit_reader*r,uint16_t*out){uint8_t a,b;if(byte8(r,&a)||byte8(r,&b))return -1;*out=(uint16_t)(a|((uint16_t)b<<8));return 0;}
static int byte32(struct bit_reader*r,uint32_t*out){uint8_t a,b,c,d;if(byte8(r,&a)||byte8(r,&b)||byte8(r,&c)||byte8(r,&d))return -1;*out=(uint32_t)a|((uint32_t)b<<8)|((uint32_t)c<<16)|((uint32_t)d<<24);return 0;}
static int skip_rect(struct bit_reader*r){
 uint32_t n,v;if(bits(r,5,&n)||n>31)return -1;
 for(unsigned i=0;i<4;i++)if(bits(r,n,&v))return -1;
 align_bits(r);return 0;
}
static int skip_matrix(struct bit_reader*r){
 uint32_t flag,n,v;
 if(bits(r,1,&flag))return -1;
 if(flag){if(bits(r,5,&n)||n>31||bits(r,n,&v)||bits(r,n,&v))return -1;}
 if(bits(r,1,&flag))return -1;
 if(flag){if(bits(r,5,&n)||n>31||bits(r,n,&v)||bits(r,n,&v))return -1;}
 if(bits(r,5,&n)||n>31||bits(r,n,&v)||bits(r,n,&v))return -1;
 align_bits(r);return 0;
}
static uint16_t rgb565(uint8_t r,uint8_t g,uint8_t b){
 return (uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));
}
static int read_morph_color(struct bit_reader*r,uint16_t*out){
 uint8_t red,g,blue,alpha;
 if(byte8(r,&red)||byte8(r,&g)||byte8(r,&blue)||byte8(r,&alpha))return -1;
 (void)alpha;*out=rgb565(red,g,blue);return 0;
}
static int fill_count(struct bit_reader*r,unsigned*out){
 uint8_t count;uint16_t wide;if(byte8(r,&count))return -1;
 if(count==255){if(byte16(r,&wide))return -1;*out=wide;}else *out=count;
 return *out<=MORPH_MAX_STYLES?0:-1;
}
static int skip_morph_fill(struct bit_reader*r,uint16_t*start,uint16_t*end){
 uint8_t type,packed,n;
 if(byte8(r,&type))return -1;
 if(type==0x00)return read_morph_color(r,start)||read_morph_color(r,end)?-1:0;
 if(type==0x10||type==0x12||type==0x13){
  if(skip_matrix(r)||skip_matrix(r)||byte8(r,&packed))return -1;
  n=(uint8_t)(packed&15u);if(!n||n>15)return -1;
  for(unsigned i=0;i<n;i++){
   uint8_t rs,re;uint16_t cs,ce;
   if(byte8(r,&rs)||read_morph_color(r,&cs)||byte8(r,&re)||read_morph_color(r,&ce))return -1;
   if(i==0){*start=cs;*end=ce;}
  }
  if(type==0x13){uint16_t a,b;if(byte16(r,&a)||byte16(r,&b))return -1;}
  return 0;
 }
 if(type>=0x40&&type<=0x43){
  uint16_t bitmap;if(byte16(r,&bitmap)||skip_matrix(r)||skip_matrix(r))return -1;
  *start=*end=0;return 0;
 }
 return -1;
}
static int read_morph_styles(struct bit_reader*r,uint16_t code,
                             struct morph_color*colors,unsigned*color_count){
 unsigned fills,lines;
 if(fill_count(r,&fills))return -101;*color_count=fills;
 for(unsigned i=0;i<fills;i++)if(skip_morph_fill(r,&colors[i].start,&colors[i].end))return -102;
 if(fill_count(r,&lines))return -103;
 for(unsigned i=0;i<lines;i++){
  uint16_t sw,ew;
  if(byte16(r,&sw)||byte16(r,&ew))return -104;
  if(code==46){
   uint16_t cs,ce;if(read_morph_color(r,&cs)||read_morph_color(r,&ce))return -105;
  }else{
   uint16_t flags,cs,ce;
   if(byte16(r,&flags))return -106;
   if(flags&0x0800u){
    if(skip_morph_fill(r,&cs,&ce))return -107;
   }else if(read_morph_color(r,&cs)||read_morph_color(r,&ce))return -108;
  }
 }
 return 0;
}
static int append_command(struct morph_cmd*c,unsigned*n,const struct morph_cmd*v){
 if(*n>=MORPH_MAX_COMMANDS)return -1;c[(*n)++]=*v;return 0;
}
static int parse_edges(const uint8_t*data,size_t size,struct morph_cmd*out,unsigned*count){
 struct bit_reader r;uint32_t fill_bits,line_bits,edge,flags,v;
 int32_t x=0,y=0;unsigned n=0;
 r.p=data;r.n=size;r.bit=0;
 if(bits(&r,4,&fill_bits)||bits(&r,4,&line_bits))return -201;
 while(r.bit<r.n*8u){
  if(bits(&r,1,&edge))return -202;
  if(!edge){
   struct morph_cmd cmd;memset(&cmd,0,sizeof cmd);
   if(bits(&r,5,&flags))return -203;
   if(!flags){cmd.type=CMD_END;if(append_command(out,&n,&cmd))return -1;*count=n;return 0;}
   if(flags&16u)return -204; /* New morph styles are not supported. */
   cmd.type=CMD_STYLE;
   if(flags&1u){
    uint32_t width,dx,dy;
    if(bits(&r,5,&width)||width>31||bits(&r,width,&dx)||bits(&r,width,&dy))return -205;
    x=signed_bits(dx,width);y=signed_bits(dy,width);
    cmd.flags|=1u;cmd.x=x;cmd.y=y;
   }
   if(flags&2u){if(bits(&r,fill_bits,&v))return -206;cmd.flags|=2u;cmd.fill0=(uint16_t)v;}
   if(flags&4u){if(bits(&r,fill_bits,&v))return -207;cmd.flags|=4u;cmd.fill1=(uint16_t)v;}
   if(flags&8u){if(bits(&r,line_bits,&v))return -208;cmd.flags|=8u;}
   if(append_command(out,&n,&cmd))return -1;
  }else{
   struct morph_cmd cmd;uint32_t straight,width;
   memset(&cmd,0,sizeof cmd);
   if(bits(&r,1,&straight)||bits(&r,4,&width))return -209;width+=2u;
   if(straight){
    uint32_t general,vertical;
    if(bits(&r,1,&general))return -210;
    if(general){
     uint32_t dx,dy;if(bits(&r,width,&dx)||bits(&r,width,&dy))return -211;
     x+=signed_bits(dx,width);y+=signed_bits(dy,width);
    }else{
     uint32_t delta;if(bits(&r,1,&vertical)||bits(&r,width,&delta))return -212;
     if(vertical)y+=signed_bits(delta,width);else x+=signed_bits(delta,width);
    }
    cmd.type=CMD_LINE;cmd.x=x;cmd.y=y;
   }else{
    uint32_t cdx,cdy,adx,ady;int32_t cx,cy;
    if(bits(&r,width,&cdx)||bits(&r,width,&cdy)||bits(&r,width,&adx)||bits(&r,width,&ady))return -213;
    cx=x+signed_bits(cdx,width);cy=y+signed_bits(cdy,width);
    x=cx+signed_bits(adx,width);y=cy+signed_bits(ady,width);
    cmd.type=CMD_QUAD;cmd.cx=cx;cmd.cy=cy;cmd.x=x;cmd.y=y;
   }
   if(append_command(out,&n,&cmd))return -1;
  }
 }
 return -1;
}
static int32_t lerp32(int32_t a,int32_t b,uint16_t t){
 return (int32_t)(((int64_t)a*(65535u-t)+(int64_t)b*t+(a*(int64_t)(65535u-t)+b*(int64_t)t>=0?32767:-32767))/65535);
}
static uint16_t lerp565(uint16_t a,uint16_t b,uint16_t t){
 int32_t r=lerp32((a>>11)&31,(b>>11)&31,t);
 int32_t g=lerp32((a>>5)&63,(b>>5)&63,t);
 int32_t bl=lerp32(a&31,b&31,t);
 return (uint16_t)(((r&31)<<11)|((g&63)<<5)|(bl&31));
}
static int point_add(struct ruffle_point*p,unsigned*n,int32_t x,int32_t y){
 if(*n>=MORPH_MAX_POINTS)return -1;p[*n].x=x;p[*n].y=y;(*n)++;return 0;
}
static void flush(const struct eapp_framebuffer*fb,const struct ruffle_matrix*m,
                  struct ruffle_point*p,unsigned*n,unsigned fill,
                  const struct morph_color*colors,unsigned color_count,uint16_t ratio){
 if(*n>=3&&fill&&fill<=color_count){
  uint16_t color=lerp565(colors[fill-1].start,colors[fill-1].end,ratio);
  ruffle_render_polygon(fb,m,p,*n,color);
 }
 *n=0;
}
int ruffle_morph_render_tag(const uint8_t*tag,size_t size,uint16_t code,uint16_t ratio,
                            const struct eapp_framebuffer*fb,const struct ruffle_matrix*m){
 struct bit_reader r;struct morph_color colors[MORPH_MAX_STYLES];
 struct morph_cmd start[MORPH_MAX_COMMANDS],end[MORPH_MAX_COMMANDS];
 struct ruffle_point path[MORPH_MAX_POINTS];
 unsigned color_count=0,start_count=0,end_count=0,path_count=0;
 size_t offset_end,start_edges,end_edges;uint32_t offset;uint16_t id;
 unsigned fill0=0,fill1=0;int32_t x=0,y=0;
 if(!tag||!fb||!m||size<8||(code!=46&&code!=84))return -1;
 memset(colors,0,sizeof colors);r.p=tag;r.n=size;r.bit=0;
 if(byte16(&r,&id)||skip_rect(&r)||skip_rect(&r))return -10;
 if(code==84&&(skip_rect(&r)||skip_rect(&r)||byte8(&r,(uint8_t*)&offset)))return -11;
 align_bits(&r);offset_end=r.bit/8u;
 if(byte32(&r,&offset))return -12;
 offset_end=r.bit/8u;
 if(offset>size-offset_end)return -13;
 end_edges=offset_end+(size_t)offset;
 int style_rc=read_morph_styles(&r,code,colors,&color_count);if(style_rc)return style_rc;
 start_edges=r.bit/8u;
 if(start_edges>end_edges||end_edges>=size)return -15;
 int start_rc=parse_edges(tag+start_edges,end_edges-start_edges,start,&start_count);if(start_rc)return start_rc;
 int end_rc=parse_edges(tag+end_edges,size-end_edges,end,&end_count);if(end_rc)return end_rc;
 if(start_count!=end_count)return -22;
 for(unsigned i=0;i<start_count;i++){
  const struct morph_cmd*a=&start[i],*b=&end[i];
  if(a->type!=b->type)return -1;
  if(a->type==CMD_STYLE){
   if(a->flags&1u){
    flush(fb,m,path,&path_count,fill1?fill1:fill0,colors,color_count,ratio);
    x=lerp32(a->x,b->x,ratio);y=lerp32(a->y,b->y,ratio);
    if(point_add(path,&path_count,x,y))return -1;
   }else if(a->flags&6u){
    flush(fb,m,path,&path_count,fill1?fill1:fill0,colors,color_count,ratio);
   }
   if(a->flags&2u)fill0=a->fill0;
   if(a->flags&4u)fill1=a->fill1;
  }else if(a->type==CMD_LINE){
   x=lerp32(a->x,b->x,ratio);y=lerp32(a->y,b->y,ratio);
   if(!path_count&&point_add(path,&path_count,0,0))return -1;
   if(point_add(path,&path_count,x,y))return -1;
  }else if(a->type==CMD_QUAD){
   int32_t cx=lerp32(a->cx,b->cx,ratio),cy=lerp32(a->cy,b->cy,ratio);
   int32_t ex=lerp32(a->x,b->x,ratio),ey=lerp32(a->y,b->y,ratio);
   int32_t ox=x,oy=y;
   if(!path_count&&point_add(path,&path_count,0,0))return -1;
   for(unsigned step=1;step<=4;step++){
    int32_t t=(int32_t)step,inv=4-(int32_t)step;
    int32_t px=(int32_t)(((int64_t)inv*inv*ox+2*(int64_t)inv*t*cx+(int64_t)t*t*ex+8)/16);
    int32_t py=(int32_t)(((int64_t)inv*inv*oy+2*(int64_t)inv*t*cy+(int64_t)t*t*ey+8)/16);
    if(point_add(path,&path_count,px,py))return -1;
   }
   x=ex;y=ey;
  }else if(a->type==CMD_END){
   flush(fb,m,path,&path_count,fill1?fill1:fill0,colors,color_count,ratio);
   return 0;
  }
 }
 return -1;
}
