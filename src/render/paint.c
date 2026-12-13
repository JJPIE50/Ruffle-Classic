/* SPDX-License-Identifier: GPL-3.0-only */
#include "paint.h"
#include <string.h>
static int64_t isqrt64(int64_t n)
{
 uint64_t x=0,bit=(uint64_t)1<<62,v=(uint64_t)(n<0?0:n);
 while(bit>v)bit>>=2;
 while(bit){if(v>=x+bit){v-=x+bit;x=(x>>1)+bit;}else x>>=1;bit>>=2;}
 return (int64_t)x;
}
static uint16_t mix565(uint16_t a,uint16_t b,uint32_t t)
{
 uint32_t ar=(a>>11)&31u,ag=(a>>5)&63u,ab=a&31u;
 uint32_t br=(b>>11)&31u,bg=(b>>5)&63u,bb=b&31u;
 uint32_t r=(ar*(65535u-t)+br*t+32767u)/65535u;
 uint32_t g=(ag*(65535u-t)+bg*t+32767u)/65535u;
 uint32_t bl=(ab*(65535u-t)+bb*t+32767u)/65535u;
 return (uint16_t)((r<<11)|(g<<5)|bl);
}
static uint32_t spread_value(uint32_t t,uint8_t mode)
{
 if(mode==1u){uint32_t v=t%131070u;return v>65535u?131070u-v:v;}
 if(mode==2u)return t%65535u;
 return t>65535u?65535u:t;
}
uint16_t ruffle_gradient_sample(const struct ruffle_gradient*g,int32_t x,int32_t y)
{
 uint32_t t=0;
 if(!g||!g->count||g->count>RUFFLE_GRADIENT_MAX_STOPS)return 0;
 if(x>1000000)x=1000000;if(x< -1000000)x= -1000000;
 if(y>1000000)y=1000000;if(y< -1000000)y= -1000000;
 if(g->radial){
  int64_t fx=(int64_t)x-(int64_t)g->focal*64;
  int64_t d=isqrt64(fx*fx+(int64_t)y*y);
  t=(uint32_t)((d*65535+8192)/16384);
 }else{
  int64_t q=(int64_t)x+16384;
  if(q<0)q=0;
  t=(uint32_t)((q*65535+16384)/32768);
 }
 t=spread_value(t,g->spread);
 if(g->count==1)return g->stops[0].color;
 {
  uint32_t ratio=(t*255u+32767u)/65535u;
  unsigned i;
  if(ratio<=g->stops[0].ratio)return g->stops[0].color;
  for(i=1;i<g->count;i++)if(ratio<=g->stops[i].ratio){
   uint32_t lo=g->stops[i-1].ratio,hi=g->stops[i].ratio;
   uint32_t f=hi==lo?65535u:((ratio-lo)*65535u)/(hi-lo);
   return mix565(g->stops[i-1].color,g->stops[i].color,f);
  }
  return g->stops[g->count-1].color;
 }
}
static int inverse_apply(const struct ruffle_matrix*m,int32_t ox,int32_t oy,int32_t*x,int32_t*y)
{
 int64_t a,b,c,d,det,dx,dy,xx,yy;
 if(!m||!x||!y)return -1;
 a=m->a;b=m->b;c=m->c;d=m->d;det=a*d-b*c;
 if(!det)return -1;
 dx=(int64_t)ox-m->tx;dy=(int64_t)oy-m->ty;
 xx=((d*dx-c*dy)*65536)/det;
 yy=((a*dy-b*dx)*65536)/det;
 if(xx>2147483647LL||xx<-2147483648LL||yy>2147483647LL||yy<-2147483648LL)return -1;
 *x=(int32_t)xx;*y=(int32_t)yy;return 0;
}
static int wrapped(int v,int limit,int repeat)
{
 int r;if(limit<=0)return 0;
 if(repeat){r=v%limit;if(r<0)r+=limit;return r;}
 if(v<0)return 0;if(v>=limit)return limit-1;return v;
}
static int texture_sample(const struct ruffle_texture*t,int32_t x,int32_t y,uint16_t*out)
{
 int ix,iy,px=x/20,py=y/20;
 if(!t||!out||!t->pixels||!t->width||!t->height)return 0;
 if(t->clip&&(px<0||py<0||px>=t->width||py>=t->height))return 0;
 ix=wrapped(px,t->width,t->repeat_x);iy=wrapped(py,t->height,t->repeat_y);
 *out=t->pixels[(size_t)iy*t->stride_pixels+(unsigned)ix];return 1;
}
static int render_painted_polygon(const struct eapp_framebuffer*fb,const struct ruffle_matrix*shape,
 const struct ruffle_matrix*paint,const struct ruffle_point*p,unsigned n,
 const struct ruffle_gradient*g,const struct ruffle_texture*t)
{
 struct ruffle_point q[512];int miny=32767,maxy=-32768;unsigned i,j;
 if(!fb||!shape||!paint||!p||n<3||n>512||(!g&&!t))return -1;
 if(g&&(!g->count||g->count>RUFFLE_GRADIENT_MAX_STOPS))return -1;
 if(t&&(!t->pixels||!t->width||!t->height||t->stride_pixels<t->width))return -1;
 for(i=0;i<n;i++){
  q[i]=ruffle_matrix_apply(shape,p[i].x,p[i].y);
  if(q[i].y<miny)miny=q[i].y;if(q[i].y>maxy)maxy=q[i].y;
 }
 if(miny<0)miny=0;if(maxy>=(int)fb->height)maxy=(int)fb->height-1;
 for(int sy=miny;sy<=maxy;sy++){
  int xs[512];unsigned hits=0;
  for(i=0,j=n-1;i<n;j=i++){
   int y1=q[j].y,y2=q[i].y,x1=q[j].x,x2=q[i].x;
   if((y1<=sy&&y2>sy)||(y2<=sy&&y1>sy)){
    int64_t xx=(int64_t)x1+(int64_t)(sy-y1)*(x2-x1)/(y2-y1);
    if(hits<512)xs[hits++]=(int)xx;
   }
  }
  for(i=1;i<hits;i++){int v=xs[i];j=i;while(j&&xs[j-1]>v){xs[j]=xs[j-1];j--;}xs[j]=v;}
  for(i=0;i+1<hits;i+=2){
   int x0=xs[i],x1=xs[i+1];if(x0<0)x0=0;if(x1>(int)fb->width)x1=(int)fb->width;
   for(int sx=x0;sx<x1;sx++){
    int32_t wx,wy,px,py;uint16_t color;
    if(inverse_apply(shape,sx*20+10,sy*20+10,&wx,&wy))continue;
    if(inverse_apply(paint,wx,wy,&px,&py))continue;
    if(g)color=ruffle_gradient_sample(g,px,py);
    else if(!texture_sample(t,px,py,&color))continue;
    eapp_draw_pixel(fb,sx,sy,color);
   }
  }
 }
 return 0;
}
int ruffle_render_gradient_polygon(const struct eapp_framebuffer*fb,const struct ruffle_matrix*sm,
 const struct ruffle_matrix*gm,const struct ruffle_point*p,unsigned n,const struct ruffle_gradient*g)
{return render_painted_polygon(fb,sm,gm,p,n,g,0);}
int ruffle_render_bitmap_polygon(const struct eapp_framebuffer*fb,const struct ruffle_matrix*sm,
 const struct ruffle_matrix*bm,const struct ruffle_point*p,unsigned n,const struct ruffle_texture*t)
{return render_painted_polygon(fb,sm,bm,p,n,0,t);}
