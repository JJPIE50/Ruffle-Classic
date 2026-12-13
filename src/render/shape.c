/* SPDX-License-Identifier: GPL-3.0-only */
#include "shape.h"
#include "paint.h"
#include "bitmap.h"
#include <string.h>

struct bits { const uint8_t *p; size_t n, bit; };
struct fill_style { uint8_t type, repeat, clip; uint16_t color, bitmap_id; struct ruffle_gradient gradient; struct ruffle_matrix matrix; };
struct styles { struct fill_style fill[64]; uint16_t line[64]; unsigned fills, lines; int alpha; const struct ruffle_bitmap *bitmaps; size_t bitmap_count; };
static int getbits(struct bits*r,unsigned n,uint32_t*out){uint32_t v=0;unsigned i;if(n>32||r->bit+n>r->n*8u)return -1;for(i=0;i<n;i++){size_t b=r->bit++;v=(v<<1)|((r->p[b>>3]>>(7u-(b&7u)))&1u);}*out=v;return 0;}
static int32_t svalue(uint32_t v,unsigned n){if(n&&n<32&&(v&(1u<<(n-1u))))v|=(~0u<<n);return (int32_t)v;}
static void alignbits(struct bits*r){r->bit=(r->bit+7u)&~(size_t)7u;}
static int byte8(struct bits*r,uint8_t*v){uint32_t x;alignbits(r);if(getbits(r,8,&x))return -1;*v=(uint8_t)x;return 0;}
static int byte16(struct bits*r,uint16_t*v){uint8_t a,b;if(byte8(r,&a)||byte8(r,&b))return -1;*v=(uint16_t)(a|((uint16_t)b<<8));return 0;}
static uint16_t rgb565(uint8_t r,uint8_t g,uint8_t b){return (uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));}
static int color(struct bits*r,int alpha,uint16_t*out){uint8_t red,g,blue,a=0;if(byte8(r,&red)||byte8(r,&g)||byte8(r,&blue))return -1;if(alpha&&byte8(r,&a))return -1;*out=rgb565(red,g,blue);(void)a;return 0;}
static int rect(struct bits*r){uint32_t n,v;int i;if(getbits(r,5,&n)||n>31)return -1;for(i=0;i<4;i++)if(getbits(r,n,&v))return -1;alignbits(r);return 0;}
static int matrix_read(struct bits*r,struct ruffle_matrix*m){
 uint32_t f,n,v;ruffle_matrix_identity(m);
 if(getbits(r,1,&f))return -1;
 if(f){if(getbits(r,5,&n)||n>31||getbits(r,n,&v))return -1;m->a=svalue(v,n);if(getbits(r,n,&v))return -1;m->d=svalue(v,n);}
 if(getbits(r,1,&f))return -1;
 if(f){if(getbits(r,5,&n)||n>31||getbits(r,n,&v))return -1;m->b=svalue(v,n);if(getbits(r,n,&v))return -1;m->c=svalue(v,n);}
 if(getbits(r,5,&n)||n>31||getbits(r,n,&v))return -1;m->tx=svalue(v,n);
 if(getbits(r,n,&v))return -1;m->ty=svalue(v,n);alignbits(r);return 0;
}
static int matrix(struct bits*r){struct ruffle_matrix m;return matrix_read(r,&m);}

static int style_count(struct bits*r,unsigned *count,int extended){uint8_t c;uint16_t x;if(byte8(r,&c))return -1;if(extended&&c==255){if(byte16(r,&x))return -1;*count=x;}else *count=c;return *count<=256?0:-1;}
static int read_fills(struct bits*r,struct styles*s,int extended){
 unsigned count,i;uint8_t type,packed;uint32_t n;
 if(style_count(r,&count,extended)||count>64u-s->fills)return -1;
 for(i=0;i<count;i++){
  struct fill_style f;memset(&f,0,sizeof f);
  if(byte8(r,&type))return -1;f.type=type;
  if(type==0x00){if(color(r,s->alpha,&f.color))return -1;}
  else if(type==0x10||type==0x12||type==0x13){
   if(matrix_read(r,&f.matrix)||byte8(r,&packed))return -1;
   f.type=1;f.gradient.radial=(uint8_t)(type!=0x10);
   f.gradient.spread=(packed>>6)&3u;f.gradient.interpolation=(packed>>4)&3u;
   n=packed&15u;if(!n||n>RUFFLE_GRADIENT_MAX_STOPS)return -1;
   f.gradient.count=(uint8_t)n;
   for(unsigned j=0;j<n;j++){
    uint8_t ratio;uint16_t c;
    if(byte8(r,&ratio)||color(r,s->alpha,&c))return -1;
    f.gradient.stops[j].ratio=ratio;f.gradient.stops[j].color=c;
   }
   if(type==0x13){uint16_t focal;if(byte16(r,&focal))return -1;f.gradient.focal=(int16_t)focal;}
  }else if(type>=0x40&&type<=0x43){
   if(byte16(r,&f.bitmap_id)||matrix_read(r,&f.matrix))return -1;
   f.type=2;f.repeat=(uint8_t)(type==0x40||type==0x42);f.clip=(uint8_t)!f.repeat;
  }else return -1;
  s->fill[s->fills++]=f;
 }
 return 0;
}

static int read_lines(struct bits*r,struct styles*s,int extended,int shape4){
 unsigned count,i;uint16_t width,flags,c;uint8_t a;
 if(style_count(r,&count,extended)||count>64u-s->lines)return -1;
 for(i=0;i<count;i++){
  if(byte16(r,&width))return -1;c=0;(void)width;
  if(shape4){
   if(byte16(r,&flags))return -1;
   if(((flags>>12)&3u)==2u&&byte16(r,&width))return -1;
   if(flags&0x0800u){uint8_t type;if(byte8(r,&type))return -1;if(type==0){if(color(r,s->alpha,&c))return -1;}else if(type==0x10||type==0x12||type==0x13){if(matrix(r)||byte8(r,&a))return -1;for(unsigned k=0;k<(a&15u);k++){uint8_t ratio;if(byte8(r,&ratio)||color(r,s->alpha,&c))return -1;(void)ratio;}c=0;}else if(type>=0x40&&type<=0x43){uint16_t id;if(byte16(r,&id)||matrix(r))return -1;}else return -1;}
   else if(color(r,1,&c))return -1;
  }else if(color(r,s->alpha,&c))return -1;
  if(s->lines<256)s->line[s->lines++]=c;
 }
 return 0;
}
static int add_point(struct ruffle_point*p,unsigned *n,int32_t x,int32_t y){if(*n>=512)return -1;p[*n].x=x;p[*n].y=y;(*n)++;return 0;}
static void flush_path(const struct eapp_framebuffer*fb,const struct ruffle_matrix*m,struct ruffle_point*p,unsigned*n,const struct styles*s,unsigned fill,unsigned line){
 if(*n>=3&&fill&&fill<=s->fills){
  const struct fill_style*f=&s->fill[fill-1];
  if(f->type==0)ruffle_render_polygon(fb,m,p,*n,f->color);
  else if(f->type==1)(void)ruffle_render_gradient_polygon(fb,m,&f->matrix,p,*n,&f->gradient);
  else if(f->type==2){
   for(size_t i=0;i<s->bitmap_count;i++)if(s->bitmaps[i].id==f->bitmap_id&&s->bitmaps[i].pixels){
    struct ruffle_texture texture;
    texture.pixels=s->bitmaps[i].pixels;texture.width=s->bitmaps[i].width;texture.height=s->bitmaps[i].height;
    texture.stride_pixels=s->bitmaps[i].width;texture.repeat_x=f->repeat;texture.repeat_y=f->repeat;texture.clip=f->clip;
    (void)ruffle_render_bitmap_polygon(fb,m,&f->matrix,p,*n,&texture);break;
   }
  }
 }
 if(*n>=2&&line&&line<=s->lines){ruffle_render_polyline(fb,m,p,*n,s->line[line-1]);struct ruffle_point close[2]={p[*n-1],p[0]};ruffle_render_polyline(fb,m,close,2,s->line[line-1]);}
 *n=0;
}

int ruffle_shape_render_tag_assets(const uint8_t*tag,size_t size,uint16_t code,const struct ruffle_bitmap*bitmaps,size_t bitmap_count,const struct eapp_framebuffer*fb,const struct ruffle_matrix*m){
 struct bits r;struct styles styles;struct ruffle_point path[512];unsigned path_n=0,fill0=0,fill1=0,line=0;int32_t x=0,y=0;uint32_t v,fillbits,linebits,nbits;uint16_t id;uint8_t shape_flags;int shape4=(code==83);
 if(!tag||!fb||size<4||(code!=2&&code!=22&&code!=32&&code!=83))return -1;
 memset(&styles,0,sizeof styles);styles.alpha=(code==32||code==83);styles.bitmaps=bitmaps;styles.bitmap_count=bitmap_count;
 r.p=tag;r.n=size;r.bit=0;
 if(byte16(&r,&id)||rect(&r))return -1;(void)id;
 if(shape4){if(rect(&r)||byte8(&r,&shape_flags))return -1;(void)shape_flags;}
 if(read_fills(&r,&styles,code>=22)||read_lines(&r,&styles,code>=22,shape4))return -1;
 if(getbits(&r,4,&fillbits)||getbits(&r,4,&linebits))return -1;
 {
  for(;;){
   uint32_t edge,straight,record_flags;
   if(getbits(&r,1,&edge))return -1;
   if(!edge){
    if(getbits(&r,5,&record_flags))return -1;
    if(!record_flags){flush_path(fb,m,path,&path_n,&styles,fill1?fill1:fill0,line);return 0;}
    if(record_flags&1u){uint32_t n;if(getbits(&r,5,&n)||getbits(&r,n,&v))return -1;x=svalue(v,n);if(getbits(&r,n,&v))return -1;y=svalue(v,n);flush_path(fb,m,path,&path_n,&styles,fill1?fill1:fill0,line);if(add_point(path,&path_n,x,y))return -1;}
    if(record_flags&2u){if(getbits(&r,fillbits,&v))return -1;fill0=v;}
    if(record_flags&4u){if(getbits(&r,fillbits,&v))return -1;fill1=v;}
    if(record_flags&8u){if(getbits(&r,linebits,&v))return -1;line=v;}
    if(record_flags&16u){alignbits(&r);if(read_fills(&r,&styles,1)||read_lines(&r,&styles,1,shape4))return -1;if(getbits(&r,4,&v))return -1;fillbits=v;if(getbits(&r,4,&v))return -1;linebits=v;}
   }else{
    int32_t nx,ny;
    if(getbits(&r,1,&straight)||getbits(&r,4,&nbits))return -1;nbits+=2;
    if(straight){uint32_t general,vert;if(getbits(&r,1,&general))return -1;if(general){if(getbits(&r,nbits,&v))return -1;nx=x+svalue(v,nbits);if(getbits(&r,nbits,&v))return -1;ny=y+svalue(v,nbits);}
     else{if(getbits(&r,1,&vert))return -1;if(vert){if(getbits(&r,nbits,&v))return -1;nx=x;ny=y+svalue(v,nbits);}else{if(getbits(&r,nbits,&v))return -1;nx=x+svalue(v,nbits);ny=y;}}}
    else{uint32_t a,b,c,d;int32_t cx,cy;if(getbits(&r,nbits,&a)||getbits(&r,nbits,&b)||getbits(&r,nbits,&c)||getbits(&r,nbits,&d))return -1;cx=x+svalue(a,nbits);cy=y+svalue(b,nbits);nx=cx+svalue(c,nbits);ny=cy+svalue(d,nbits);
      if(!path_n&&add_point(path,&path_n,x,y))return -1;
      for(int k=1;k<=4;k++){int32_t px=(int32_t)(((16-k)*(16-k)*x+2*(16-k)*k*cx+k*k*nx)/256);int32_t py=(int32_t)(((16-k)*(16-k)*y+2*(16-k)*k*cy+k*k*ny)/256);if(add_point(path,&path_n,px,py))return -1;}
      x=nx;y=ny;continue;
    }
    if(!path_n&&add_point(path,&path_n,x,y))return -1;
    if(add_point(path,&path_n,nx,ny))return -1;x=nx;y=ny;
   }
  }
 }
}

int ruffle_shape_render_tag(const uint8_t*tag,size_t size,uint16_t code,const struct eapp_framebuffer*fb,const struct ruffle_matrix*m)
{return ruffle_shape_render_tag_assets(tag,size,code,0,0,fb,m);}
