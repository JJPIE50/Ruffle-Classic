/* SPDX-License-Identifier: GPL-3.0-only */
#include "render.h"
void ruffle_matrix_identity(struct ruffle_matrix*m){if(!m)return;m->a=65536;m->b=0;m->c=0;m->d=65536;m->tx=0;m->ty=0;}
struct ruffle_point ruffle_matrix_apply(const struct ruffle_matrix*m,int32_t x,int32_t y){
 struct ruffle_point p;if(!m){p.x=x/20;p.y=y/20;return p;}
 p.x=(int32_t)(((int64_t)m->a*x+(int64_t)m->c*y)/65536+m->tx)/20;
 p.y=(int32_t)(((int64_t)m->b*x+(int64_t)m->d*y)/65536+m->ty)/20;return p;
}
void ruffle_render_polyline(const struct eapp_framebuffer*fb,const struct ruffle_matrix*m,const struct ruffle_point*p,unsigned n,uint16_t color){
 unsigned i;if(!fb||!p||n<2)return;for(i=1;i<n;i++){struct ruffle_point a=ruffle_matrix_apply(m,p[i-1].x,p[i-1].y),b=ruffle_matrix_apply(m,p[i].x,p[i].y);eapp_draw_line(fb,a.x,a.y,b.x,b.y,color);}
}
void ruffle_render_convex(const struct eapp_framebuffer*fb,const struct ruffle_matrix*m,const struct ruffle_point*p,unsigned n,uint16_t color){
 unsigned i;struct ruffle_point a,b,c;if(!fb||!p||n<3)return;a=ruffle_matrix_apply(m,p[0].x,p[0].y);
 for(i=1;i+1<n;i++){b=ruffle_matrix_apply(m,p[i].x,p[i].y);c=ruffle_matrix_apply(m,p[i+1].x,p[i+1].y);eapp_fill_triangle(fb,a.x,a.y,b.x,b.y,c.x,c.y,color);}
}
void ruffle_render_polygon(const struct eapp_framebuffer*fb,const struct ruffle_matrix*m,const struct ruffle_point*p,unsigned n,uint16_t color){
 struct ruffle_point q[512];int miny=32767,maxy=-32768;unsigned i,j;
 if(!fb||!p||n<3||n>512)return;
 for(i=0;i<n;i++){q[i]=ruffle_matrix_apply(m,p[i].x,p[i].y);if(q[i].y<miny)miny=q[i].y;if(q[i].y>maxy)maxy=q[i].y;}
 if(miny<0)miny=0;if(maxy>=(int)fb->height)maxy=(int)fb->height-1;
 for(int y=miny;y<=maxy;y++){
  int xs[512];unsigned count=0;
  for(i=0,j=n-1;i<n;j=i++){
   int y1=q[j].y,y2=q[i].y,x1=q[j].x,x2=q[i].x;
   if((y1<=y&&y2>y)||(y2<=y&&y1>y)){
    int64_t x=(int64_t)x1+(int64_t)(y-y1)*(x2-x1)/(y2-y1);
    if(count<512)xs[count++]=(int)x;
   }
  }
  for(i=1;i<count;i++){int v=xs[i];j=i;while(j&&xs[j-1]>v){xs[j]=xs[j-1];j--;}xs[j]=v;}
  for(i=0;i+1<count;i+=2){int x0=xs[i],x1=xs[i+1];if(x0<0)x0=0;if(x1>(int)fb->width)x1=(int)fb->width;if(x1>x0)eapp_fill_rect(fb,x0,y,x1-x0,1,color);}
 }
}
