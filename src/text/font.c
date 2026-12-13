/* SPDX-License-Identifier: GPL-3.0-only */
#include "font.h"
#include <string.h>
struct reader { const uint8_t *p; size_t n, bit; };
static int bits(struct reader*r,unsigned c,uint32_t*v){uint32_t x=0;unsigned i;if(c>32||r->bit+c>r->n*8u)return -1;for(i=0;i<c;i++){size_t b=r->bit++;x=(x<<1)|((r->p[b>>3]>>(7u-(b&7u)))&1u);}*v=x;return 0;}
static int32_t svalue(uint32_t v,unsigned n){if(n&&n<32&&(v&(1u<<(n-1u))))v|=(~0u<<n);return (int32_t)v;}
static void alignbits(struct reader*r){r->bit=(r->bit+7u)&~(size_t)7u;}
static int rd8(struct reader*r,uint8_t*v){uint32_t x;alignbits(r);if(bits(r,8,&x))return -1;*v=(uint8_t)x;return 0;}
static int rd16(struct reader*r,uint16_t*v){uint8_t a,b;if(rd8(r,&a)||rd8(r,&b))return -1;*v=(uint16_t)(a|((uint16_t)b<<8));return 0;}
static uint32_t rd32p(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static struct ruffle_font *font_get(struct ruffle_font_bank*b,uint16_t id,int create){
 for(unsigned i=0;i<b->count;i++)if(b->fonts[i].id==id)return &b->fonts[i];
 if(!create||b->count>=RUFFLE_MAX_FONTS)return 0;
 struct ruffle_font*f=&b->fonts[b->count++];memset(f,0,sizeof(*f));f->id=id;return f;
}
void ruffle_font_bank_init(struct ruffle_font_bank*b){if(b)memset(b,0,sizeof(*b));}
int ruffle_font_parse_tag(struct ruffle_font_bank*b,uint16_t code,const uint8_t*t,size_t n){
 uint16_t id,glyphs;uint8_t flags,name_len;size_t pos,offset_start;uint64_t code_start;int wide_offsets,wide_codes;
 struct ruffle_font*f;
 if(!b||!t||n<2)return -1;id=(uint16_t)(t[0]|((uint16_t)t[1]<<8));pos=2;
 if(code==48||code==75){
  if(pos+3>n)return -1;flags=t[pos++];pos++;name_len=t[pos++];if(name_len>n-pos)return -1;pos+=name_len;
  if(pos+2>n)return -1;glyphs=(uint16_t)(t[pos]|((uint16_t)t[pos+1]<<8));pos+=2;
  offset_start=pos;wide_offsets=(flags&8u)!=0;wide_codes=(flags&4u)!=0;
  if((size_t)glyphs>(n-pos)/(wide_offsets?4u:2u))return -1;
  pos+=(size_t)glyphs*(wide_offsets?4u:2u);
  if(pos+(wide_offsets?4u:2u)>n)return -1;
  code_start=(uint64_t)offset_start+(wide_offsets?rd32p(t+pos):(uint32_t)(t[pos]|((uint16_t)t[pos+1]<<8)));
  f=font_get(b,id,1);if(!f)return -1;f->glyph_count=(uint16_t)(glyphs>RUFFLE_MAX_GLYPHS?RUFFLE_MAX_GLYPHS:glyphs);
  if(code_start>n||((size_t)f->glyph_count)>(n-(size_t)code_start)/(wide_codes?2u:1u))return -1;
  for(unsigned i=0;i<f->glyph_count;i++)f->codes[i]=wide_codes?(uint16_t)(t[code_start+i*2u]|((uint16_t)t[code_start+i*2u+1]<<8)):t[code_start+i];
  return 0;
 }
 if(code==10){
  if(pos+2>n)return -1;
  glyphs=(uint16_t)((t[pos]|((uint16_t)t[pos+1]<<8))/2u);
  f=font_get(b,id,1);if(!f)return -1;f->glyph_count=(uint16_t)(glyphs>RUFFLE_MAX_GLYPHS?RUFFLE_MAX_GLYPHS:glyphs);return 0;
 }
 if(code==13||code==62){
  if(pos>=n)return -1;name_len=t[pos++];if(name_len>n-pos)return -1;pos+=name_len;
  if(pos>=n)return -1;flags=t[pos++];if(code==62){if(pos>=n)return -1;pos++;}
  wide_codes=(flags&1u)!=0;f=font_get(b,id,0);if(!f)return 0;
  if((size_t)f->glyph_count>(n-pos)/(wide_codes?2u:1u))return -1;
  for(unsigned i=0;i<f->glyph_count;i++)f->codes[i]=wide_codes?(uint16_t)(t[pos+i*2u]|((uint16_t)t[pos+i*2u+1]<<8)):t[pos+i];
  return 0;
 }
 return -1;
}
static int skip_rect(struct reader*r){uint32_t n,v;if(bits(r,5,&n)||n>31)return -1;for(int j=0;j<4;j++)if(bits(r,n,&v))return -1;alignbits(r);return 0;}
static int parse_matrix(struct reader*r,struct ruffle_matrix*m){
 uint32_t f,n,v;ruffle_matrix_identity(m);
 if(bits(r,1,&f))return -1;
 if(f){if(bits(r,5,&n)||n>31||bits(r,n,&v))return -1;m->a=svalue(v,n);if(bits(r,n,&v))return -1;m->d=svalue(v,n);}
 if(bits(r,1,&f))return -1;
 if(f){if(bits(r,5,&n)||n>31||bits(r,n,&v))return -1;m->b=svalue(v,n);if(bits(r,n,&v))return -1;m->c=svalue(v,n);}
 if(bits(r,5,&n)||n>31||bits(r,n,&v))return -1;m->tx=svalue(v,n);if(bits(r,n,&v))return -1;m->ty=svalue(v,n);alignbits(r);return 0;
}
static void compose(const struct ruffle_matrix*a,const struct ruffle_matrix*b,struct ruffle_matrix*out){
 out->a=(int32_t)(((int64_t)a->a*b->a+(int64_t)a->c*b->b)/65536);
 out->b=(int32_t)(((int64_t)a->b*b->a+(int64_t)a->d*b->b)/65536);
 out->c=(int32_t)(((int64_t)a->a*b->c+(int64_t)a->c*b->d)/65536);
 out->d=(int32_t)(((int64_t)a->b*b->c+(int64_t)a->d*b->d)/65536);
 out->tx=(int32_t)(((int64_t)a->a*b->tx+(int64_t)a->c*b->ty)/65536+a->tx);
 out->ty=(int32_t)(((int64_t)a->b*b->tx+(int64_t)a->d*b->ty)/65536+a->ty);
}
static int read_color(struct reader*r,int alpha,uint16_t*out){
 uint8_t red=0,g=0,blue=0,a=0;if(rd8(r,&red)||rd8(r,&g)||rd8(r,&blue))return -1;
 if(alpha&&rd8(r,&a))return -1;(void)a;
 *out=(uint16_t)(((red>>3)<<11)|((g>>2)<<5)|(blue>>3));return 0;
}
static uint16_t font_code(const struct ruffle_font_bank*b,uint16_t id,uint32_t glyph){
 if(!b)return 0;for(unsigned i=0;i<b->count;i++)if(b->fonts[i].id==id&&glyph<b->fonts[i].glyph_count)return b->fonts[i].codes[glyph];return 0;
}
int ruffle_text_render_tag(const uint8_t*t,size_t n,uint16_t code,const struct ruffle_font_bank*b,const struct eapp_framebuffer*fb,const struct ruffle_matrix*object){
 struct reader r;struct ruffle_matrix text_m,final;uint8_t glyph_bits,advance_bits,flags,count;
 uint16_t id,font_id=0,text_height=240,color=0;int32_t x=0,y=0;
 if(!t||!fb||n<8||(code!=11&&code!=33))return -1;
 r.p=t;r.n=n;r.bit=0;
 if(rd16(&r,&id)||skip_rect(&r)||parse_matrix(&r,&text_m)||rd8(&r,&glyph_bits)||rd8(&r,&advance_bits))return -1;
 (void)id;compose(object,&text_m,&final);
 while(r.bit<r.n*8u){
  if(rd8(&r,&flags))return -1;if(!flags)return 0;if(!(flags&0x80u))return -1;
  if(flags&8u){if(rd16(&r,&font_id))return -1;}
  if(flags&4u){if(read_color(&r,code==33,&color))return -1;}
  if(flags&1u){uint16_t v;if(rd16(&r,&v))return -1;x=(int16_t)v;}
  if(flags&2u){uint16_t v;if(rd16(&r,&v))return -1;y=(int16_t)v;}
  if(flags&8u){if(rd16(&r,&text_height))return -1;}
  if(rd8(&r,&count))return -1;
  for(unsigned i=0;i<count;i++){
   uint32_t glyph,advance;uint16_t unicode;char ch[2];struct ruffle_point p;unsigned scale;
   if(bits(&r,glyph_bits,&glyph)||bits(&r,advance_bits,&advance))return -1;
   unicode=font_code(b,font_id,glyph);ch[0]=(unicode>=32&&unicode<127)?(char)unicode:'?';ch[1]=0;
   p=ruffle_matrix_apply(&final,x,y);
   scale=(text_height>=640)?4u:(text_height>=480)?3u:(text_height>=320)?2u:1u;
   eapp_draw_text(fb,p.x,p.y-(int)(8u*scale),ch,color,scale);
   x+=svalue(advance,advance_bits);
  }
  alignbits(&r);
 }
 return 0;
}
