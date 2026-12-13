/* SPDX-License-Identifier: GPL-3.0-only */
#include "player.h"
#include "../render/shape.h"
#include "../audio/pcm.h"
#include "../text/font.h"
#include <string.h>

struct bit_reader { const uint8_t *p; size_t n, bit; };
static int bits(struct bit_reader*r,unsigned c,uint32_t*v){uint32_t x=0;unsigned i;if(c>32||r->bit+c>r->n*8u)return -1;for(i=0;i<c;i++){size_t b=r->bit++;x=(x<<1)|((r->p[b>>3]>>(7u-(b&7u)))&1u);}*v=x;return 0;}
static int32_t sbits(uint32_t v,unsigned n){if(n&&n<32&&(v&(1u<<(n-1u))))v|=(~0u<<n);return (int32_t)v;}
static void align_bits(struct bit_reader*r){r->bit=(r->bit+7u)&~(size_t)7u;}
static int rd8(struct bit_reader*r,uint8_t*v){uint32_t x;align_bits(r);if(bits(r,8,&x))return -1;*v=(uint8_t)x;return 0;}
static int rd16(struct bit_reader*r,uint16_t*v){uint8_t a,b;if(rd8(r,&a)||rd8(r,&b))return -1;*v=(uint16_t)(a|((uint16_t)b<<8));return 0;}
static uint32_t le32p(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int skip_rect(struct bit_reader*r){uint32_t n,v;int i;if(bits(r,5,&n)||n>31)return -1;for(i=0;i<4;i++)if(bits(r,n,&v))return -1;align_bits(r);return 0;}
static int parse_matrix(struct bit_reader*r,struct ruffle_matrix*m){
 uint32_t f,n,v;int i;ruffle_matrix_identity(m);
 if(bits(r,1,&f))return -1;
 if(f){if(bits(r,5,&n)||n>31)return -1;if(bits(r,n,&v))return -1;m->a=sbits(v,n);if(bits(r,n,&v))return -1;m->d=sbits(v,n);}
 if(bits(r,1,&f))return -1;
 if(f){if(bits(r,5,&n)||n>31)return -1;if(bits(r,n,&v))return -1;m->b=sbits(v,n);if(bits(r,n,&v))return -1;m->c=sbits(v,n);}
 if(bits(r,5,&n)||n>31)return -1;
 for(i=0;i<2;i++){if(bits(r,n,&v))return -1;if(i==0)m->tx=sbits(v,n);else m->ty=sbits(v,n);}
 align_bits(r);return 0;
}
static int skip_cxform(struct bit_reader*r,int alpha){
 uint32_t mult,add,n,v;int i,count=alpha?4:3;
 if(bits(r,1,&mult)||bits(r,1,&add)||bits(r,4,&n)||n>15)return -1;
 if(mult)for(i=0;i<count;i++)if(bits(r,n,&v))return -1;
 if(add)for(i=0;i<count;i++)if(bits(r,n,&v))return -1;
 align_bits(r);return 0;
}
static int rd_cstr(struct bit_reader*r){uint8_t c;do{if(rd8(r,&c))return -1;}while(c);return 0;}
static int tag_record(const uint8_t*d,size_t n,size_t*pos,uint16_t*code,const uint8_t**payload,size_t*len,size_t*record_start){
 uint16_t h;uint32_t l;if(*pos+2>n)return -1;if(record_start)*record_start=*pos;
 h=(uint16_t)(d[*pos]|((uint16_t)d[*pos+1]<<8));*pos+=2;*code=h>>6;l=h&63u;
 if(l==63u){if(*pos+4>n)return -1;l=le32p(d+*pos);*pos+=4;}
 if(l>n-*pos)return -1;*payload=d+*pos;*len=l;*pos+=l;return 0;
}
static int store_text(struct ruffle_player*p,uint16_t code,const uint8_t*b,size_t n){
 if(n<2||p->text_count>=RUFFLE_PLAYER_MAX_TEXTS)return -1;
 struct ruffle_text_ref*t=&p->texts[p->text_count++];
 t->id=(uint16_t)(b[0]|((uint16_t)b[1]<<8));t->tag_code=code;t->data=b;t->size=n;return 0;
}
static int store_sound(struct ruffle_player*p,const uint8_t*b,size_t n){
 uint16_t id;uint8_t flags;size_t cap,bytes=0;uint32_t rate=0,channels=0,bits=0;uint8_t*pcm;struct eapp_sound*sound;
 if(n<7)return -1;id=(uint16_t)(b[0]|((uint16_t)b[1]<<8));flags=b[2];
 if((flags>>4)!=3)return 0;
 if(p->sound_count>=RUFFLE_PLAYER_MAX_SOUNDS)return -1;
 cap=(n-7u)*3u+16u;if(cap>1024u*1024u)return -1;
 pcm=(uint8_t*)eapp_alloc(cap);if(!pcm)return -1;
 if(ruffle_swf_decode_pcm(b,n,pcm,cap,&bytes,&rate,&channels,&bits)!=0){eapp_free(pcm);return -1;}
 sound=eapp_sound_create(pcm,bytes,rate,channels,bits);if(!sound){eapp_free(pcm);return -1;}
 p->sounds[p->sound_count].id=id;p->sounds[p->sound_count].pcm=pcm;
 p->sounds[p->sound_count].bytes=bytes;p->sounds[p->sound_count].handle=sound;p->sound_count++;return 0;
}
static void play_sound(struct ruffle_player*p,uint16_t id){for(unsigned i=0;i<p->sound_count;i++)if(p->sounds[i].id==id&&p->sounds[i].handle){eapp_sound_play(p->sounds[i].handle);return;}}
static int store_shape(struct ruffle_player*p,uint16_t code,const uint8_t*b,size_t n){
 uint16_t id;if(n<2)return -1;id=(uint16_t)(b[0]|((uint16_t)b[1]<<8));
 for(unsigned i=0;i<p->shape_count;i++)if(p->shapes[i].id==id){p->shapes[i].tag_code=code;p->shapes[i].data=b;p->shapes[i].size=n;return 0;}
 if(p->shape_count>=RUFFLE_PLAYER_MAX_SHAPES)return -1;
 p->shapes[p->shape_count].id=id;p->shapes[p->shape_count].tag_code=code;p->shapes[p->shape_count].data=b;p->shapes[p->shape_count].size=n;p->shape_count++;return 0;
}
static struct ruffle_display_object *find_depth(struct ruffle_player*p,uint16_t depth){for(unsigned i=0;i<p->object_count;i++)if(p->objects[i].depth==depth)return &p->objects[i];return 0;}
static void remove_depth(struct ruffle_player*p,uint16_t depth){for(unsigned i=0;i<p->object_count;i++)if(p->objects[i].depth==depth){for(unsigned j=i+1;j<p->object_count;j++)p->objects[j-1]=p->objects[j];p->object_count--;return;}}
static struct ruffle_display_object *put_depth(struct ruffle_player*p,uint16_t depth){
 struct ruffle_display_object*o=find_depth(p,depth);if(o)return o;if(p->object_count>=RUFFLE_PLAYER_MAX_OBJECTS)return 0;
 unsigned at=p->object_count;while(at&&p->objects[at-1].depth>depth){p->objects[at]=p->objects[at-1];at--;}
 o=&p->objects[at];p->object_count++;memset(o,0,sizeof(*o));o->depth=depth;ruffle_matrix_identity(&o->matrix);return o;
}
static int apply_place2(struct ruffle_player*p,const uint8_t*b,size_t n){
 struct bit_reader r;uint8_t flags;uint16_t depth,id=0;struct ruffle_display_object*o;int has_char,has_matrix;
 r.p=b;r.n=n;r.bit=0;if(rd8(&r,&flags)||rd16(&r,&depth))return -1;
 has_char=(flags&2)!=0;has_matrix=(flags&4)!=0;
 if(has_char&&rd16(&r,&id))return -1;
 o=put_depth(p,depth);if(!o)return -1;
 if(has_char)o->id=id;
 if(has_matrix&&parse_matrix(&r,&o->matrix))return -1;
 if(flags&8u)if(skip_cxform(&r,1))return -1;
 if(flags&16u){uint16_t ratio;if(rd16(&r,&ratio))return -1;}
 if(flags&32u)if(rd_cstr(&r))return -1;
 if(flags&64u){uint16_t clip;if(rd16(&r,&clip))return -1;}
 if(flags&1u)p->unsupported_tags++;
 return 0;
}
static int apply_place1(struct ruffle_player*p,const uint8_t*b,size_t n){
 struct bit_reader r;uint16_t id,depth;struct ruffle_display_object*o;
 r.p=b;r.n=n;r.bit=0;if(rd16(&r,&id)||rd16(&r,&depth))return -1;
 o=put_depth(p,depth);if(!o)return -1;o->id=id;
 if(parse_matrix(&r,&o->matrix))return -1;
 if(r.bit<r.n*8u&&skip_cxform(&r,0))return -1;
 return 0;
}
static void apply_frame_tags(struct ruffle_player*p,unsigned frame){
 size_t pos=p->frames[frame].start,end=p->frames[frame].end;
 while(pos<end){uint16_t code;const uint8_t*b;size_t len;
  if(tag_record(p->data,p->size,&pos,&code,&b,&len,0))break;
  switch(code){
  case 4:if(apply_place1(p,b,len))p->unsupported_tags++;break;
  case 5:if(len>=4)remove_depth(p,(uint16_t)(b[2]|((uint16_t)b[3]<<8)));break;
  case 9:if(len>=3){uint8_t r=b[0],g=b[1],bl=b[2];p->background=(uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(bl>>3));}break;
  case 12:(void)ruffle_avm1_execute(&p->avm1,b,len);break;
  case 15:if(len>=2)play_sound(p,(uint16_t)(b[0]|((uint16_t)b[1]<<8)));break;
  case 26:if(apply_place2(p,b,len))p->unsupported_tags++;break;
  case 28:if(len>=2)remove_depth(p,(uint16_t)(b[0]|((uint16_t)b[1]<<8)));break;
  default:break;
  }
 }
 p->applied_frame=(uint16_t)frame;
 if(p->avm1.stopped)ruffle_timeline_stop(&p->timeline);
 else if(p->avm1.playing)ruffle_timeline_play(&p->timeline);
}
static int make_frame_ranges(struct ruffle_player*p){
 struct bit_reader r;size_t pos,start;uint32_t frame_rate,frame_count;uint16_t code;const uint8_t*b;size_t len;
 r.p=p->data+8;r.n=p->size-8;r.bit=0;
 if(skip_rect(&r))return -1;align_bits(&r);pos=8+r.bit/8;
 if(pos+4>p->size)return -1;
 frame_rate=(uint32_t)p->data[pos]|((uint32_t)p->data[pos+1]<<8);
 frame_count=(uint32_t)p->data[pos+2]|((uint32_t)p->data[pos+3]<<8);pos+=4;
 p->frame_count=(uint16_t)(frame_count>RUFFLE_PLAYER_MAX_FRAMES?RUFFLE_PLAYER_MAX_FRAMES:frame_count);p->movie.frame_count=p->frame_count;
 start=pos;unsigned frame=0;
 while(pos<p->size){size_t record_start;if(tag_record(p->data,p->size,&pos,&code,&b,&len,&record_start))return -1;
  if(code==2||code==22||code==32||code==83){if(store_shape(p,code,b,len))p->unsupported_tags++;}
  else if(code==14){if(store_sound(p,b,len))p->unsupported_tags++;}
  else if(code==10||code==13||code==48||code==62||code==75){if(ruffle_font_parse_tag(&p->fonts,code,b,len))p->unsupported_tags++;}
  else if(code==11||code==33){if(store_text(p,code,b,len))p->unsupported_tags++;}
  else if(code==82&&len>5){size_t name=4;while(name<len&&b[name])name++;if(name+1<len){if(ruffle_abc_parse(b+name+1,len-name-1,&p->abc)==0)p->has_abc=1;}}
  else if(code==1){if(frame<p->frame_count){p->frames[frame].start=start;p->frames[frame].end=record_start;frame++;}start=pos;if(frame>=p->frame_count)break;}
  else if(code==0)break;
 }
 (void)frame_rate;
 if(!p->frame_count)return -1;
 return 0;
}
void ruffle_player_destroy(struct ruffle_player*p){
 if(!p)return;
 for(unsigned i=0;i<p->sound_count;i++){
  if(p->sounds[i].handle)eapp_sound_free(p->sounds[i].handle);
  if(p->sounds[i].pcm)eapp_free(p->sounds[i].pcm);
 }
 memset(p,0,sizeof(*p));
}
int ruffle_player_load(struct ruffle_player*p,const uint8_t*d,size_t n){
 if(!p||!d||n<8)return -1;memset(p,0,sizeof(*p));p->data=d;p->size=n;p->background=0;
 if(ruffle_swf_parse(d,n,&p->movie)||make_frame_ranges(p)){ruffle_player_destroy(p);return -1;}
 ruffle_timeline_init(&p->timeline,p->movie.frame_count,p->movie.frame_rate_8_8);
 ruffle_avm1_init(&p->avm1);p->avm1.playing=1;p->applied_frame=0xffff;p->loaded=1;
 ruffle_player_seek(p,0);return 0;
}
void ruffle_player_seek(struct ruffle_player*p,uint16_t frame){
 if(!p||!p->loaded||!p->frame_count)return;if(frame>=p->frame_count)frame=(uint16_t)(p->frame_count-1);
 if(p->applied_frame==0xffff||frame<=p->applied_frame){
  p->object_count=0;p->background=0;ruffle_avm1_init(&p->avm1);p->avm1.playing=1;
  p->applied_frame=0xffff;
 }
 for(unsigned f=(p->applied_frame==0xffff?0:(unsigned)p->applied_frame+1);f<=frame;f++)apply_frame_tags(p,f);
 p->timeline.current_frame=frame;
}
void ruffle_player_tick(struct ruffle_player*p,uint32_t ms){
 unsigned frames;if(!p||!p->loaded)return;
 if(p->avm1.stopped)ruffle_timeline_stop(&p->timeline);
 frames=ruffle_timeline_tick(&p->timeline,ms);
 if(frames)ruffle_player_seek(p,p->timeline.current_frame);
}
static void compose(const struct ruffle_matrix*a,const struct ruffle_matrix*b,struct ruffle_matrix*out){
 out->a=(int32_t)(((int64_t)a->a*b->a+(int64_t)a->c*b->b)/65536);
 out->b=(int32_t)(((int64_t)a->b*b->a+(int64_t)a->d*b->b)/65536);
 out->c=(int32_t)(((int64_t)a->a*b->c+(int64_t)a->c*b->d)/65536);
 out->d=(int32_t)(((int64_t)a->b*b->c+(int64_t)a->d*b->d)/65536);
 out->tx=(int32_t)(((int64_t)a->a*b->tx+(int64_t)a->c*b->ty)/65536+a->tx);
 out->ty=(int32_t)(((int64_t)a->b*b->tx+(int64_t)a->d*b->ty)/65536+a->ty);
}
void ruffle_player_render(struct ruffle_player*p,const struct eapp_framebuffer*fb){
 struct ruffle_matrix stage;int32_t sw,sh;int64_t sx,sy,scale,tx,ty;
 if(!p||!p->loaded||!fb)return;eapp_clear(fb,p->background);
 sw=p->movie.stage_x_max-p->movie.stage_x_min;sh=p->movie.stage_y_max-p->movie.stage_y_min;
 if(sw<=0||sh<=0){ruffle_matrix_identity(&stage);}
 else{
  sx=((int64_t)fb->width*20*65536)/sw;sy=((int64_t)fb->height*20*65536)/sh;scale=sx<sy?sx:sy;
  tx=(((int64_t)fb->width*20-(int64_t)sw*scale/65536)/2)-((int64_t)p->movie.stage_x_min*scale/65536);
  ty=(((int64_t)fb->height*20-(int64_t)sh*scale/65536)/2)-((int64_t)p->movie.stage_y_min*scale/65536);
  stage.a=(int32_t)scale;stage.d=(int32_t)scale;stage.b=0;stage.c=0;stage.tx=(int32_t)tx;stage.ty=(int32_t)ty;
 }
 for(unsigned i=0;i<p->object_count;i++){
  struct ruffle_matrix final;compose(&stage,&p->objects[i].matrix,&final);
  int found=0;
  for(unsigned s=0;s<p->shape_count;s++)if(p->shapes[s].id==p->objects[i].id){
   (void)ruffle_shape_render_tag(p->shapes[s].data,p->shapes[s].size,p->shapes[s].tag_code,fb,&final);found=1;break;
  }
  if(!found)for(unsigned t=0;t<p->text_count;t++)if(p->texts[t].id==p->objects[i].id){
   (void)ruffle_text_render_tag(p->texts[t].data,p->texts[t].size,p->texts[t].tag_code,&p->fonts,fb,&final);break;
  }
 }
}
