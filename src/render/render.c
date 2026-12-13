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
