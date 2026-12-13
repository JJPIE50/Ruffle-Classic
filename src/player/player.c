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
 uint32_t f,n,v;ruffle_matrix_identity(m);
 if(bits(r,1,&f))return -1;
 if(f){if(bits(r,5,&n)||n>31)return -1;if(bits(r,n,&v))return -1;m->a=sbits(v,n);if(bits(r,n,&v))return -1;m->d=sbits(v,n);}
 if(bits(r,1,&f))return -1;
 if(f){if(bits(r,5,&n)||n>31)return -1;if(bits(r,n,&v))return -1;m->b=sbits(v,n);if(bits(r,n,&v))return -1;m->c=sbits(v,n);}
 if(bits(r,5,&n)||n>31)return -1;
 for(int i=0;i<2;i++){if(bits(r,n,&v))return -1;if(i==0)m->tx=sbits(v,n);else m->ty=sbits(v,n);}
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
 struct ruffle_text_ref*t=&p->texts[p->text_count++];t->id=(uint16_t)(b[0]|((uint16_t)b[1]<<8));t->tag_code=code;t->data=b;t->size=n;return 0;
}
static int store_sound(struct ruffle_player*p,const uint8_t*b,size_t n){
 uint16_t id;uint8_t flags;size_t cap,bytes=0;uint32_t rate=0,channels=0,bits_count=0;uint8_t*pcm;struct eapp_sound*sound;
 if(n<7)return -1;id=(uint16_t)(b[0]|((uint16_t)b[1]<<8));flags=b[2];if((flags>>4)!=3)return 0;
 if(p->sound_count>=RUFFLE_PLAYER_MAX_SOUNDS)return -1;cap=(n-7u)*3u+16u;if(cap>1024u*1024u)return -1;
 pcm=(uint8_t*)eapp_alloc(cap);if(!pcm)return -1;
 if(ruffle_swf_decode_pcm(b,n,pcm,cap,&bytes,&rate,&channels,&bits_count)!=0){eapp_free(pcm);return -1;}
 sound=eapp_sound_create(pcm,bytes,rate,channels,bits_count);if(!sound){eapp_free(pcm);return -1;}
 p->sounds[p->sound_count].id=id;p->sounds[p->sound_count].pcm=pcm;p->sounds[p->sound_count].bytes=bytes;p->sounds[p->sound_count].handle=sound;p->sound_count++;return 0;
}
static void play_sound(struct ruffle_player*p,uint16_t id){for(unsigned i=0;i<p->sound_count;i++)if(p->sounds[i].id==id&&p->sounds[i].handle){eapp_sound_play(p->sounds[i].handle);return;}}
static int store_shape(struct ruffle_player*p,uint16_t code,const uint8_t*b,size_t n){
 uint16_t id;if(n<2)return -1;id=(uint16_t)(b[0]|((uint16_t)b[1]<<8));
 for(unsigned i=0;i<p->shape_count;i++)if(p->shapes[i].id==id){p->shapes[i].tag_code=code;p->shapes[i].data=b;p->shapes[i].size=n;return 0;}
 if(p->shape_count>=RUFFLE_PLAYER_MAX_SHAPES)return -1;
 p->shapes[p->shape_count].id=id;p->shapes[p->shape_count].tag_code=code;p->shapes[p->shape_count].data=b;p->shapes[p->shape_count].size=n;p->shape_count++;return 0;
}
static int store_bitmap(struct ruffle_player*p,uint16_t code,const uint8_t*b,size_t n){
 struct ruffle_bitmap bm;int rc;if(n<7)return -1;for(unsigned i=0;i<p->bitmap_count;i++)if(p->bitmaps[i].id==(uint16_t)(b[0]|((uint16_t)b[1]<<8)))return 0;
 if(p->bitmap_count>=RUFFLE_PLAYER_MAX_BITMAPS)return -1;
 rc=ruffle_bitmap_decode_tag(b,n,code,&bm,eapp_alloc,eapp_free);if(rc)return rc;
 p->bitmaps[p->bitmap_count++]=bm;return 0;
}
static int store_sprite(struct ruffle_player*p,const uint8_t*b,size_t n){
 uint16_t id,frames;if(n<4)return -1;id=(uint16_t)(b[0]|((uint16_t)b[1]<<8));frames=(uint16_t)(b[2]|((uint16_t)b[3]<<8));
 for(unsigned i=0;i<p->sprite_count;i++)if(p->sprites[i].id==id){p->sprites[i].frame_count=frames;p->sprites[i].data=b+4;p->sprites[i].size=n-4;return 0;}
 if(p->sprite_count>=RUFFLE_PLAYER_MAX_SPRITES)return -1;
 p->sprites[p->sprite_count].id=id;p->sprites[p->sprite_count].frame_count=frames;p->sprites[p->sprite_count].data=b+4;p->sprites[p->sprite_count].size=n-4;p->sprite_count++;return 1;
}
static int store_assets(struct ruffle_player*p,const uint8_t*d,size_t n,unsigned recursion){
 size_t pos=0;if(recursion>8)return -1;
 while(pos<n){uint16_t code;const uint8_t*b;size_t len;if(tag_record(d,n,&pos,&code,&b,&len,0))return -1;
  if(code==2||code==22||code==32||code==83){if(store_shape(p,code,b,len))p->unsupported_tags++;}
  else if(code==14){if(store_sound(p,b,len))p->unsupported_tags++;}
  else if(code==10||code==13||code==48||code==62||code==75){if(ruffle_font_parse_tag(&p->fonts,code,b,len))p->unsupported_tags++;}
  else if(code==11||code==33){if(store_text(p,code,b,len))p->unsupported_tags++;}
  else if(code==20||code==36){if(store_bitmap(p,code,b,len))p->unsupported_tags++;}
  else if(code==39){int added=store_sprite(p,b,len);if(added<0)p->unsupported_tags++;else if(added>0&&store_assets(p,b+4,len-4,recursion+1))p->unsupported_tags++;}
  else if(code==0)break;
 }
 return 0;
}
static struct ruffle_display_object *list_find(struct ruffle_display_object*o,unsigned count,uint16_t depth){for(unsigned i=0;i<count;i++)if(o[i].depth==depth)return &o[i];return 0;}
static struct ruffle_display_object *list_put(struct ruffle_display_object*o,unsigned*count,unsigned capacity,uint16_t depth){
 struct ruffle_display_object*v=list_find(o,*count,depth);if(v)return v;if(*count>=capacity)return 0;
 unsigned at=*count;while(at&&o[at-1].depth>depth){o[at]=o[at-1];at--;}v=&o[at];(*count)++;memset(v,0,sizeof(*v));v->depth=depth;ruffle_matrix_identity(&v->matrix);return v;
}
static void list_remove(struct ruffle_display_object*o,unsigned*count,uint16_t depth){for(unsigned i=0;i<*count;i++)if(o[i].depth==depth){for(unsigned j=i+1;j<*count;j++)o[j-1]=o[j];(*count)--;return;}}
static int place1_list(struct ruffle_display_object*objects,unsigned*count,unsigned cap,const uint8_t*b,size_t n){
 struct bit_reader r;uint16_t id,depth;struct ruffle_display_object*o;r.p=b;r.n=n;r.bit=0;
 if(rd16(&r,&id)||rd16(&r,&depth))return -1;o=list_put(objects,count,cap,depth);if(!o)return -1;o->id=id;
 if(parse_matrix(&r,&o->matrix))return -1;if(r.bit<r.n*8u&&skip_cxform(&r,0))return -1;return 0;
}
static int place2_list(struct ruffle_display_object*objects,unsigned*count,unsigned cap,const uint8_t*b,size_t n){
 struct bit_reader r;uint8_t flags;uint16_t depth,id=0;struct ruffle_display_object*o;r.p=b;r.n=n;r.bit=0;
 if(rd8(&r,&flags)||rd16(&r,&depth))return -1;
 if((flags&2u)&&rd16(&r,&id))return -1;
 o=list_put(objects,count,cap,depth);if(!o)return -1;if(flags&2u)o->id=id;
 if((flags&4u)&&parse_matrix(&r,&o->matrix))return -1;
 if((flags&8u)&&skip_cxform(&r,1))return -1;
 if(flags&16u){uint16_t ratio;if(rd16(&r,&ratio))return -1;}
 if(flags&32u&&rd_cstr(&r))return -1;
 if(flags&64u){uint16_t clip;if(rd16(&r,&clip))return -1;}
 return 0;
}
static void remove_object1_list(struct ruffle_display_object*o,unsigned*n,const uint8_t*b,size_t len){if(len>=4)list_remove(o,n,(uint16_t)(b[2]|((uint16_t)b[3]<<8)));}
static void remove_object2_list(struct ruffle_display_object*o,unsigned*n,const uint8_t*b,size_t len){if(len>=2)list_remove(o,n,(uint16_t)(b[0]|((uint16_t)b[1]<<8)));}
static void apply_frame_tags(struct ruffle_player*p,unsigned frame){
 size_t pos=p->frames[frame].start,end=p->frames[frame].end;
 while(pos<end){uint16_t code;const uint8_t*b;size_t len;if(tag_record(p->data,p->size,&pos,&code,&b,&len,0))break;
  switch(code){
  case 4:if(place1_list(p->objects,&p->object_count,RUFFLE_PLAYER_MAX_OBJECTS,b,len))p->unsupported_tags++;break;
  case 5:remove_object1_list(p->objects,&p->object_count,b,len);break;
  case 9:if(len>=3){uint8_t r=b[0],g=b[1],bl=b[2];p->background=(uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(bl>>3));}break;
  case 12:(void)ruffle_avm1_execute(&p->avm1,b,len);break;
  case 15:if(len>=2)play_sound(p,(uint16_t)(b[0]|((uint16_t)b[1]<<8)));break;
  case 26:if(place2_list(p->objects,&p->object_count,RUFFLE_PLAYER_MAX_OBJECTS,b,len))p->unsupported_tags++;break;
  case 28:remove_object2_list(p->objects,&p->object_count,b,len);break;
  default:break;
  }
 }
 p->applied_frame=(uint16_t)frame;
 if(p->avm1.stopped)ruffle_timeline_stop(&p->timeline);else if(p->avm1.playing)ruffle_timeline_play(&p->timeline);
}
static int make_frame_ranges(struct ruffle_player*p){
 struct bit_reader r;size_t pos,start,tags_start;uint32_t frame_rate,frame_count;uint16_t code;const uint8_t*b;size_t len;
 r.p=p->data+8;r.n=p->size-8;r.bit=0;if(skip_rect(&r))return -1;align_bits(&r);pos=8+r.bit/8;if(pos+4>p->size)return -1;
 frame_rate=(uint32_t)p->data[pos]|((uint32_t)p->data[pos+1]<<8);frame_count=(uint32_t)p->data[pos+2]|((uint32_t)p->data[pos+3]<<8);pos+=4;tags_start=pos;
 p->frame_count=(uint16_t)(frame_count>RUFFLE_PLAYER_MAX_FRAMES?RUFFLE_PLAYER_MAX_FRAMES:frame_count);p->movie.frame_count=p->frame_count;
 start=pos;unsigned frame=0;
 while(pos<p->size){size_t record_start;if(tag_record(p->data,p->size,&pos,&code,&b,&len,&record_start))return -1;
  if(code==82&&len>5){size_t name=4;while(name<len&&b[name])name++;if(name+1<len&&ruffle_abc_parse(b+name+1,len-name-1,&p->abc)==0)p->has_abc=1;}
  else if(code==1){if(frame<p->frame_count){p->frames[frame].start=start;p->frames[frame].end=record_start;frame++;}start=pos;if(frame>=p->frame_count)break;}
  else if(code==0)break;
 }
 if(frame<p->frame_count)p->frame_count=(uint16_t)frame;
 p->movie.frame_count=p->frame_count;
 if(store_assets(p,p->data+tags_start,p->size-tags_start,0))return -1;
 p->movie.sprite_count=p->sprite_count;p->movie.bitmap_count=p->bitmap_count;p->movie.text_count=p->text_count;p->movie.sound_count=p->sound_count;
 (void)frame_rate;return p->frame_count?0:-1;
}
void ruffle_player_destroy(struct ruffle_player*p){
 if(!p)return;
 for(unsigned i=0;i<p->sound_count;i++){if(p->sounds[i].handle)eapp_sound_free(p->sounds[i].handle);if(p->sounds[i].pcm)eapp_free(p->sounds[i].pcm);}
 for(unsigned i=0;i<p->bitmap_count;i++)ruffle_bitmap_destroy(&p->bitmaps[i],eapp_free);
 memset(p,0,sizeof(*p));
}
int ruffle_player_load(struct ruffle_player*p,const uint8_t*d,size_t n){
 if(!p||!d||n<8)return -1;memset(p,0,sizeof(*p));p->data=d;p->size=n;p->background=0;
 if(ruffle_swf_parse(d,n,&p->movie)||make_frame_ranges(p)){ruffle_player_destroy(p);return -1;}
 ruffle_timeline_init(&p->timeline,p->movie.frame_count,p->movie.frame_rate_8_8);ruffle_avm1_init(&p->avm1);p->avm1.playing=1;p->applied_frame=0xffff;p->loaded=1;ruffle_player_seek(p,0);return 0;
}
void ruffle_player_seek(struct ruffle_player*p,uint16_t frame){
 if(!p||!p->loaded||!p->frame_count)return;if(frame>=p->frame_count)frame=(uint16_t)(p->frame_count-1);
 if(p->applied_frame==0xffff||frame<=p->applied_frame){p->object_count=0;p->background=0;ruffle_avm1_init(&p->avm1);p->avm1.playing=1;p->applied_frame=0xffff;}
 for(unsigned f=(p->applied_frame==0xffff?0:(unsigned)p->applied_frame+1);f<=frame;f++)apply_frame_tags(p,f);p->timeline.current_frame=frame;
}
void ruffle_player_tick(struct ruffle_player*p,uint32_t ms){unsigned frames;if(!p||!p->loaded)return;if(p->avm1.stopped)ruffle_timeline_stop(&p->timeline);frames=ruffle_timeline_tick(&p->timeline,ms);if(frames)ruffle_player_seek(p,p->timeline.current_frame);}
static void compose(const struct ruffle_matrix*a,const struct ruffle_matrix*b,struct ruffle_matrix*out){
 out->a=(int32_t)(((int64_t)a->a*b->a+(int64_t)a->c*b->b)/65536);out->b=(int32_t)(((int64_t)a->b*b->a+(int64_t)a->d*b->b)/65536);
 out->c=(int32_t)(((int64_t)a->a*b->c+(int64_t)a->c*b->d)/65536);out->d=(int32_t)(((int64_t)a->b*b->c+(int64_t)a->d*b->d)/65536);
 out->tx=(int32_t)(((int64_t)a->a*b->tx+(int64_t)a->c*b->ty)/65536+a->tx);out->ty=(int32_t)(((int64_t)a->b*b->tx+(int64_t)a->d*b->ty)/65536+a->ty);
}
static void render_object(struct ruffle_player*p,const struct ruffle_display_object*o,const struct ruffle_matrix*parent,const struct eapp_framebuffer*fb,unsigned depth,unsigned frame);
static void render_sprite(struct ruffle_player*p,const struct ruffle_sprite_ref*s,const struct ruffle_matrix*m,const struct eapp_framebuffer*fb,unsigned depth,unsigned wanted){
 struct ruffle_display_object objs[RUFFLE_PLAYER_MAX_OBJECTS];unsigned count=0,frame=0;size_t pos=0;
 if(!s||depth>8||!s->frame_count)return;wanted%=s->frame_count;
 memset(objs,0,sizeof objs);
 while(pos<s->size){uint16_t code;const uint8_t*b;size_t len;if(tag_record(s->data,s->size,&pos,&code,&b,&len,0))break;
  if(code==1){if(frame==wanted)break;frame++;continue;}
  if(code==0)break;
  if(code==4){if(place1_list(objs,&count,RUFFLE_PLAYER_MAX_OBJECTS,b,len))continue;}
  else if(code==5)remove_object1_list(objs,&count,b,len);
  else if(code==26){if(place2_list(objs,&count,RUFFLE_PLAYER_MAX_OBJECTS,b,len))continue;}
  else if(code==28)remove_object2_list(objs,&count,b,len);
 }
 for(unsigned i=0;i<count;i++)render_object(p,&objs[i],m,fb,depth+1,wanted);
}
static void render_object(struct ruffle_player*p,const struct ruffle_display_object*o,const struct ruffle_matrix*parent,const struct eapp_framebuffer*fb,unsigned depth,unsigned frame){
 struct ruffle_matrix final;compose(parent,&o->matrix,&final);
 for(unsigned s=0;s<p->shape_count;s++)if(p->shapes[s].id==o->id){(void)ruffle_shape_render_tag(p->shapes[s].data,p->shapes[s].size,p->shapes[s].tag_code,fb,&final);return;}
 for(unsigned b=0;b<p->bitmap_count;b++)if(p->bitmaps[b].id==o->id){ruffle_bitmap_render(&p->bitmaps[b],fb,&final);return;}
 for(unsigned t=0;t<p->text_count;t++)if(p->texts[t].id==o->id){(void)ruffle_text_render_tag(p->texts[t].data,p->texts[t].size,p->texts[t].tag_code,&p->fonts,fb,&final);return;}
 for(unsigned s=0;s<p->sprite_count;s++)if(p->sprites[s].id==o->id){render_sprite(p,&p->sprites[s],&final,fb,depth+1,frame);return;}
}
void ruffle_player_render(struct ruffle_player*p,const struct eapp_framebuffer*fb){
 struct ruffle_matrix stage;int32_t sw,sh;int64_t sx,sy,scale,tx,ty;if(!p||!p->loaded||!fb)return;eapp_clear(fb,p->background);
 sw=p->movie.stage_x_max-p->movie.stage_x_min;sh=p->movie.stage_y_max-p->movie.stage_y_min;
 if(sw<=0||sh<=0)ruffle_matrix_identity(&stage);else{
  sx=((int64_t)fb->width*20*65536)/sw;sy=((int64_t)fb->height*20*65536)/sh;scale=sx<sy?sx:sy;
  tx=(((int64_t)fb->width*20-(int64_t)sw*scale/65536)/2)-((int64_t)p->movie.stage_x_min*scale/65536);
  ty=(((int64_t)fb->height*20-(int64_t)sh*scale/65536)/2)-((int64_t)p->movie.stage_y_min*scale/65536);
  stage.a=(int32_t)scale;stage.d=(int32_t)scale;stage.b=0;stage.c=0;stage.tx=(int32_t)tx;stage.ty=(int32_t)ty;
 }
 for(unsigned i=0;i<p->object_count;i++)render_object(p,&p->objects[i],&stage,fb,0,p->timeline.current_frame);
}
int ruffle_player_sprite_frame_objects(struct ruffle_player*p,uint16_t id,uint16_t frame,struct ruffle_display_object*out,size_t cap,size_t*count){
 if(!p||!out||!count)return -1;for(unsigned i=0;i<p->sprite_count;i++)if(p->sprites[i].id==id){
  const struct ruffle_sprite_ref*s=&p->sprites[i];struct ruffle_display_object objs[RUFFLE_PLAYER_MAX_OBJECTS];unsigned n=0,frame_index=0;size_t pos=0;
  if(!s->frame_count)return -1;frame%=s->frame_count;
  while(pos<s->size){uint16_t code;const uint8_t*b;size_t len;if(tag_record(s->data,s->size,&pos,&code,&b,&len,0))return -1;
   if(code==1){if(frame_index==frame)break;frame_index++;continue;}
   if(code==0)break;
   if(code==4){if(place1_list(objs,&n,RUFFLE_PLAYER_MAX_OBJECTS,b,len))return -1;}
   else if(code==5)remove_object1_list(objs,&n,b,len);
   else if(code==26){if(place2_list(objs,&n,RUFFLE_PLAYER_MAX_OBJECTS,b,len))return -1;}
   else if(code==28)remove_object2_list(objs,&n,b,len);
  }
  if(n>cap)return -2;memcpy(out,objs,n*sizeof(*out));*count=n;return 0;
 }
 return -3;
}
