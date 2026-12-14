/* SPDX-License-Identifier: GPL-3.0-only */
#include "effects.h"
#include <string.h>
static unsigned ch(uint16_t c,unsigned shift,unsigned mask)
{return (c>>shift)&mask;}
static uint16_t pack(unsigned r,unsigned g,unsigned b)
{return (uint16_t)(((r>31?31:r)<<11)|((g>63?63:g)<<5)|(b>31?31:b));}
static uint16_t average(const uint16_t *p,unsigned count)
{
 uint32_t r=0,g=0,b=0;
 for(unsigned i=0;i<count;i++){r+=ch(p[i],11,31);g+=ch(p[i],5,63);b+=ch(p[i],0,31);}
 return pack((r+count/2)/count,(g+count/2)/count,(b+count/2)/count);
}
int ruffle_effects_color_matrix(uint16_t*p,unsigned w,unsigned h,unsigned stride,const int16_t m[12])
{
 if(!p||!m||!w||!h||stride<w)return -1;
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  uint16_t c=p[(size_t)y*stride+x];int32_t r=(int32_t)ch(c,11,31)*255/31,g=(int32_t)ch(c,5,63)*255/63,b=(int32_t)ch(c,0,31)*255/31;
  int32_t in[4]={r,g,b,255},o[3];
  for(unsigned row=0;row<3;row++){
   int64_t v=(int64_t)m[row*4]*in[0]+(int64_t)m[row*4+1]*in[1]+(int64_t)m[row*4+2]*in[2]+(int64_t)m[row*4+3]*in[3];
   o[row]=(int32_t)(v/256);if(o[row]<0)o[row]=0;if(o[row]>255)o[row]=255;
  }
  p[(size_t)y*stride+x]=pack((unsigned)(o[0]*31+127)/255,(unsigned)(o[1]*63+127)/255,(unsigned)(o[2]*31+127)/255);
 }
 return 0;
}
int ruffle_effects_blur(uint16_t*p,unsigned w,unsigned h,unsigned stride,uint16_t*tmp,size_t cap,unsigned radius)
{
 if(!p||!tmp||!w||!h||stride<w||cap<(size_t)w*h||radius==0||radius>12)return -1;
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  uint16_t values[25];unsigned n=0;
  int lo=(int)x-(int)radius,hi=(int)x+(int)radius;
  if(lo<0)lo=0;if(hi>=(int)w)hi=(int)w-1;
  for(int k=lo;k<=hi;k++)values[n++]=p[(size_t)y*stride+(unsigned)k];
  tmp[(size_t)y*w+x]=average(values,n);
 }
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  uint16_t values[25];unsigned n=0;
  int lo=(int)y-(int)radius,hi=(int)y+(int)radius;
  if(lo<0)lo=0;if(hi>=(int)h)hi=(int)h-1;
  for(int k=lo;k<=hi;k++)values[n++]=tmp[(size_t)(unsigned)k*w+x];
  p[(size_t)y*stride+x]=average(values,n);
 }
 return 0;
}
static uint16_t blend565(uint16_t a,uint16_t b,unsigned alpha)
{
 unsigned inv=255-alpha;
 unsigned r=(ch(a,11,31)*alpha+ch(b,11,31)*inv+127)/255;
 unsigned g=(ch(a,5,63)*alpha+ch(b,5,63)*inv+127)/255;
 unsigned bl=(ch(a,0,31)*alpha+ch(b,0,31)*inv+127)/255;
 return pack(r,g,bl);
}
static void blur_masked_pass(const uint16_t*src,const uint8_t*src_alpha,
 uint16_t*dst,uint8_t*dst_alpha,unsigned w,unsigned h,unsigned stride,
 unsigned radius,int horizontal){
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  unsigned lo=horizontal?((x>radius)?x-radius:0):((y>radius)?y-radius:0);
  unsigned hi=horizontal?((x+radius<w)?x+radius:w-1):((y+radius<h)?y+radius:h-1);
  uint64_t ar=0,ag=0,ab=0,aa=0;unsigned count=hi-lo+1u;
  for(unsigned k=lo;k<=hi;k++){
   unsigned sx=horizontal?k:x,sy=horizontal?y:k;
   size_t at=(size_t)sy*stride+sx;
   unsigned a=src_alpha[at];uint16_t color=src[at];
   aa+=a;
   ar+=(uint64_t)ch(color,11,31)*a;
   ag+=(uint64_t)ch(color,5,63)*a;
   ab+=(uint64_t)ch(color,0,31)*a;
  }
  {
   size_t out=(size_t)y*w+x;
   unsigned alpha=(unsigned)((aa+count/2u)/count);
   dst_alpha[out]=(uint8_t)alpha;
   if(aa){
    unsigned r=(unsigned)((ar+aa/2u)/aa);
    unsigned g=(unsigned)((ag+aa/2u)/aa);
    unsigned b=(unsigned)((ab+aa/2u)/aa);
    dst[out]=pack(r,g,b);
   }else dst[out]=0;
  }
 }
}
int ruffle_effects_blur_masked(uint16_t*p,uint8_t*a,unsigned w,unsigned h,unsigned stride,
 uint16_t*tmp,uint8_t*atmp,size_t cap,unsigned rx,unsigned ry){
 if(!p||!a||!tmp||!atmp||!w||!h||stride<w||cap<(size_t)w*h||
    rx>12u||ry>12u||(rx==0u&&ry==0u))return -1;
 if(rx){blur_masked_pass(p,a,tmp,atmp,w,h,stride,rx,1);
  for(unsigned y=0;y<h;y++){memcpy(p+(size_t)y*stride,tmp+(size_t)y*w,w*sizeof(uint16_t));memcpy(a+(size_t)y*stride,atmp+(size_t)y*w,w);}}
 if(ry){blur_masked_pass(p,a,tmp,atmp,w,h,stride,ry,0);
  for(unsigned y=0;y<h;y++){memcpy(p+(size_t)y*stride,tmp+(size_t)y*w,w*sizeof(uint16_t));memcpy(a+(size_t)y*stride,atmp+(size_t)y*w,w);}}
 return 0;
}
static void blur_alpha_pass(const uint8_t*src,uint8_t*dst,unsigned w,unsigned h,
 unsigned stride,unsigned radius,int horizontal){
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  unsigned lo=horizontal?((x>radius)?x-radius:0):((y>radius)?y-radius:0);
  unsigned hi=horizontal?((x+radius<w)?x+radius:w-1):((y+radius<h)?y+radius:h-1);
  unsigned sum=0,count=hi-lo+1u;
  for(unsigned k=lo;k<=hi;k++){
   unsigned sx=horizontal?k:x,sy=horizontal?y:k;
   sum+=src[(size_t)sy*stride+sx];
  }
  dst[(size_t)y*w+x]=(uint8_t)((sum+count/2u)/count);
 }
}
int ruffle_effects_blur_alpha(const uint8_t*src,uint8_t*scratch,uint8_t*out,
 unsigned w,unsigned h,unsigned stride,unsigned rx,unsigned ry){
 if(!src||!scratch||!out||!w||!h||stride<w||rx>12u||ry>12u||
    (rx==0u&&ry==0u))return -1;
 if(rx){blur_alpha_pass(src,scratch,w,h,stride,rx,1);}
 else{
  for(unsigned y=0;y<h;y++)memcpy(scratch+(size_t)y*w,src+(size_t)y*stride,w);
 }
 if(ry)blur_alpha_pass(scratch,out,w,h,w,ry,0);
 else for(unsigned y=0;y<h;y++)memcpy(out+(size_t)y*w,scratch+(size_t)y*w,w);
 return 0;
}
int ruffle_effects_tint_mask_blit(const struct eapp_framebuffer*fb,const uint8_t*mask,
 unsigned w,unsigned h,unsigned stride,int dx,int dy,uint16_t color,uint8_t opacity){
 if(!fb||!fb->pixels||!mask||!w||!h||stride<w)return -1;
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  int tx=dx+(int)x,ty=dy+(int)y;
  if(tx<0||ty<0||tx>=(int)fb->width||ty>=(int)fb->height)continue;
  unsigned a=((unsigned)mask[(size_t)y*stride+x]*opacity+127u)/255u;
  if(a){size_t at=(size_t)ty*fb->stride_pixels+(unsigned)tx;
   fb->pixels[at]=blend565(color,fb->pixels[at],a);}
 }
 return 0;
}
int ruffle_effects_mask_blit(const struct eapp_framebuffer*fb,const uint16_t*s,const uint8_t*m,
 unsigned w,unsigned h,unsigned ss,unsigned ms,int dx,int dy)
{
 if(!fb||!fb->pixels||!s||!m||!w||!h||ss<w||ms<w||fb->stride_pixels<fb->width)return -1;
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  int tx=dx+(int)x,ty=dy+(int)y;if(tx<0||ty<0||tx>=(int)fb->width||ty>=(int)fb->height)continue;
  unsigned a=m[(size_t)y*ms+x];if(a)fb->pixels[(size_t)ty*fb->stride_pixels+(unsigned)tx]=blend565(s[(size_t)y*ss+x],fb->pixels[(size_t)ty*fb->stride_pixels+(unsigned)tx],a);
 }
 return 0;
}
int ruffle_morph_interpolate_points(const struct ruffle_point*a,const struct ruffle_point*b,
 struct ruffle_point*out,size_t n,uint16_t ratio)
{
 if((!a||!b||!out)&&n)return -1;
 for(size_t i=0;i<n;i++){
  int64_t x=(int64_t)a[i].x*(65535u-ratio)+(int64_t)b[i].x*ratio;
  int64_t y=(int64_t)a[i].y*(65535u-ratio)+(int64_t)b[i].y*ratio;
  out[i].x=(int32_t)((x+(x>=0?32767:-32767))/65535);
  out[i].y=(int32_t)((y+(y>=0?32767:-32767))/65535);
 }
 return 0;
}
