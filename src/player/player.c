/* SPDX-License-Identifier: GPL-3.0-only */
#include "player.h"
#include "../render/shape.h"
#include "../audio/pcm.h"
#include "../audio/adpcm.h"
#include "../audio/mp3.h"
#include "../text/font.h"
#include <string.h>
#include <stdio.h>

struct bit_reader { const uint8_t *p; size_t n, bit; };
static int bits(struct bit_reader*r,unsigned c,uint32_t*v){uint32_t x=0;unsigned i;if(c>32||r->bit+c>r->n*8u)return -1;for(i=0;i<c;i++){size_t b=r->bit++;x=(x<<1)|((r->p[b>>3]>>(7u-(b&7u)))&1u);}*v=x;return 0;}
static int32_t sbits(uint32_t v,unsigned n){if(n&&n<32&&(v&(1u<<(n-1u))))v|=(~0u<<n);return (int32_t)v;}
static void align_bits(struct bit_reader*r){r->bit=(r->bit+7u)&~(size_t)7u;}
static int rd8(struct bit_reader*r,uint8_t*v){uint32_t x;align_bits(r);if(bits(r,8,&x))return -1;*v=(uint8_t)x;return 0;}
static int rd16(struct bit_reader*r,uint16_t*v){uint8_t a,b;if(rd8(r,&a)||rd8(r,&b))return -1;*v=(uint16_t)(a|((uint16_t)b<<8));return 0;}
static int rd32(struct bit_reader*r,uint32_t*v){uint8_t a,b,c,d;if(rd8(r,&a)||rd8(r,&b)||rd8(r,&c)||rd8(r,&d))return -1;*v=(uint32_t)a|((uint32_t)b<<8)|((uint32_t)c<<16)|((uint32_t)d<<24);return 0;}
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
static int resample_s16(uint8_t **pcm,size_t *samples,uint32_t channels,uint32_t *rate){
 uint32_t target=11025,source=*rate;size_t frames=(size_t)(((uint64_t)(*samples/channels)*target+source/2u)/source);
 size_t out_samples=frames*channels,bytes=out_samples*sizeof(int16_t);
 int16_t*output;if(bytes>2u*1024u*1024u)return -1;
 output=(int16_t*)eapp_alloc(bytes);if(!output)return -1;
 {
  int16_t*input=(int16_t*)(void*)*pcm;
  for(size_t f=0;f<frames;f++){
   uint64_t pos=(uint64_t)f*source;size_t index=(size_t)(pos/target);uint32_t frac=(uint32_t)(pos%target);
   size_t total=*samples/channels;size_t next=index+1<total?index+1:index;
   for(unsigned c=0;c<channels;c++){
    int32_t a=input[index*channels+c],b=input[next*channels+c];
    output[f*channels+c]=(int16_t)(((int64_t)a*(target-frac)+(int64_t)b*frac)/target);
   }
  }
 }
 eapp_free(*pcm);*pcm=(uint8_t*)output;*samples=out_samples;*rate=target;return 0;
}
static int store_sound(struct ruffle_player*p,const uint8_t*b,size_t n){
 uint16_t id;uint8_t flags,format;uint32_t sample_count=0,rate=0,channels=0,bits_count=16;
 size_t bytes=0,samples=0,capacity_samples;uint8_t*pcm=0;struct eapp_sound*sound;
 static const uint32_t rates[4]={5512,11025,22050,44100};
 if(n<7)return -1;id=(uint16_t)(b[0]|((uint16_t)b[1]<<8));flags=b[2];format=flags>>4;
 if(format!=1&&format!=2&&format!=3)return 0;
 if(p->sound_count>=RUFFLE_PLAYER_MAX_SOUNDS)return -1;
 sample_count=le32p(b+3);
 if(format==3){
  size_t cap=(n-7u)*3u+16u;if(cap>1024u*1024u)return -1;
  pcm=(uint8_t*)eapp_alloc(cap);if(!pcm)return -1;
  if(ruffle_swf_decode_pcm(b,n,pcm,cap,&bytes,&rate,&channels,&bits_count)!=0){eapp_free(pcm);return -1;}
  samples=bytes;
 }else if(format==1){
  channels=(flags&1u)?2u:1u;rate=rates[(flags>>2)&3u];bits_count=16;
  if(!sample_count||(uint64_t)sample_count*channels>1024u*1024u)return -1;
  capacity_samples=(size_t)sample_count*channels;bytes=capacity_samples*sizeof(int16_t);
  pcm=(uint8_t*)eapp_alloc(bytes);if(!pcm)return -1;
  if(ruffle_adpcm_decode(b+7,n-7,sample_count,channels,(int16_t*)(void*)pcm,capacity_samples,&samples)!=0){eapp_free(pcm);return -1;}
  bytes=samples*sizeof(int16_t);
  if(rate<8000&&resample_s16(&pcm,&samples,channels,&rate)){eapp_free(pcm);return -1;}
  bytes=samples*sizeof(int16_t);
 }else{
  if(n<10||!sample_count||(uint64_t)sample_count*2u>1024u*1024u)return -1;
  capacity_samples=(size_t)sample_count*2u;bytes=capacity_samples*sizeof(int16_t);
  pcm=(uint8_t*)eapp_alloc(bytes);if(!pcm)return -1;
  if(ruffle_mp3_decode(b+9,n-9,(int16_t*)(void*)pcm,capacity_samples,&samples,&rate,&channels)!=0){eapp_free(pcm);return -1;}
  bytes=samples*sizeof(int16_t);
 }
 sound=eapp_sound_create(pcm,bytes,rate,channels,bits_count);
 if(!sound){eapp_free(pcm);return -1;}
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
static int store_morph(struct ruffle_player*p,uint16_t code,const uint8_t*b,size_t n){
 uint16_t id;if(n<2)return -1;id=(uint16_t)(b[0]|((uint16_t)b[1]<<8));
 for(unsigned i=0;i<p->morph_count;i++)if(p->morphs[i].id==id){p->morphs[i].tag_code=code;p->morphs[i].data=b;p->morphs[i].size=n;return 0;}
 if(p->morph_count>=RUFFLE_PLAYER_MAX_MORPHS)return -1;
 p->morphs[p->morph_count].id=id;p->morphs[p->morph_count].tag_code=code;
 p->morphs[p->morph_count].data=b;p->morphs[p->morph_count].size=n;p->morph_count++;return 0;
}
static int store_bitmap(struct ruffle_player*p,uint16_t code,const uint8_t*b,size_t n){
 struct ruffle_bitmap bm;int rc;if(n<7)return -1;for(unsigned i=0;i<p->bitmap_count;i++)if(p->bitmaps[i].id==(uint16_t)(b[0]|((uint16_t)b[1]<<8)))return 0;
 if(p->bitmap_count>=RUFFLE_PLAYER_MAX_BITMAPS)return -1;
 rc=ruffle_bitmap_decode_tag(b,n,code,&bm,eapp_alloc,eapp_free);if(rc)return rc;
 p->bitmaps[p->bitmap_count++]=bm;return 0;
}
static int skip_filter_list(struct bit_reader*r);
static int store_button(struct ruffle_player*p,uint16_t code,const uint8_t*b,size_t n){
 struct bit_reader r;uint16_t id,offset=0;size_t pos;struct ruffle_button_ref*button=0;
 if(n<3||(code!=7&&code!=34))return -1;id=(uint16_t)(b[0]|((uint16_t)b[1]<<8));
 for(unsigned i=0;i<p->button_count;i++)if(p->buttons[i].id==id){button=&p->buttons[i];break;}
 if(!button){if(p->button_count>=RUFFLE_PLAYER_MAX_BUTTONS)return -1;button=&p->buttons[p->button_count++];}
 memset(button,0,sizeof(*button));button->id=id;pos=2;
 if(code==34){if(pos+3>n)return -1;pos++;offset=(uint16_t)(b[pos]|((uint16_t)b[pos+1]<<8));pos+=2;(void)offset;}
 while(pos<n){
  uint8_t flags=b[pos++];if(!flags)break;
  if(button->record_count>=RUFFLE_BUTTON_MAX_RECORDS)return -1;
  r.p=b+pos;r.n=n-pos;r.bit=0;
  struct ruffle_button_record*record=&button->records[button->record_count];
  record->state_flags=flags;
  if(rd16(&r,&record->character_id)||rd16(&r,&record->depth)||parse_matrix(&r,&record->matrix))return -1;
  if(code==34&&skip_cxform(&r,1))return -1;
  if((flags&0x10u)&&skip_filter_list(&r))return -1;
  if(flags&0x20u){uint8_t blend;if(rd8(&r,&blend))return -1;}
  pos+=r.bit/8u;button->record_count++;
 }
 if(code==34&&pos<n){
  while(pos+4<=n&&button->action_count<RUFFLE_BUTTON_MAX_ACTIONS){
   uint16_t size=(uint16_t)(b[pos]|((uint16_t)b[pos+1]<<8));uint16_t conditions;size_t action_start;
   pos+=2;if(pos+2>n)return -1;conditions=(uint16_t)(b[pos]|((uint16_t)b[pos+1]<<8));pos+=2;action_start=pos;
   size_t script_size=size?((size>=4)?(size_t)size-4u:0u):(n-pos);
   if(script_size>n-pos)return -1;
   button->actions[button->action_count].conditions=conditions;
   button->actions[button->action_count].code=b+pos;
   button->actions[button->action_count].size=script_size;button->action_count++;
   pos+=script_size;if(size==0)break;
   if(pos<action_start)return -1;
  }
 }
 return 0;
}
static struct ruffle_button_ref *find_button(struct ruffle_player*p,uint16_t id){
 for(unsigned i=0;i<p->button_count;i++)if(p->buttons[i].id==id)return &p->buttons[i];return 0;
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
  else if(code==46||code==84){if(store_morph(p,code,b,len))p->unsupported_tags++;}
  else if(code==14){if(store_sound(p,b,len))p->unsupported_tags++;}
  else if(code==10||code==13||code==48||code==62||code==75){if(ruffle_font_parse_tag(&p->fonts,code,b,len))p->unsupported_tags++;}
  else if(code==11||code==33){if(store_text(p,code,b,len))p->unsupported_tags++;}
  else if(code==20||code==36||code==21||code==35){if(store_bitmap(p,code,b,len))p->unsupported_tags++;}
  else if(code==7||code==34){if(store_button(p,code,b,len))p->unsupported_tags++;}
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
static void dispatch_clip_event(struct ruffle_player*p,struct ruffle_display_object*o,uint32_t event,uint8_t key_code){
 if(!p||!o)return;
 for(unsigned i=0;i<o->clip_action_count;i++){
  struct ruffle_clip_action*a=&o->clip_actions[i];
  int key_matches=(event==0x00020000u)?(a->key_code==key_code):
                  (!key_code||!a->key_code||a->key_code==key_code);
  if((a->events&event)&&key_matches&&a->size)
   (void)ruffle_avm1_execute(&p->avm1,a->code,a->size);
 }
}
static int read_event_flags(struct bit_reader*r,uint8_t version,uint32_t*out){
 uint16_t v16;if(version>=6)return rd32(r,out);
 if(rd16(r,&v16))return -1;*out=v16;return 0;
}
static int parse_clip_actions(struct bit_reader*r,uint8_t version,struct ruffle_display_object*o){
 uint16_t reserved;uint32_t all,events,size;unsigned count=0;
 if(rd16(r,&reserved)||read_event_flags(r,version,&all))return -1;(void)reserved;(void)all;
 for(;;){
  if(read_event_flags(r,version,&events))return -1;
  if(!events)break;
  if(rd32(r,&size))return -1;
  uint8_t key=0;
  if(events&0x00020000u){if(!size||rd8(r,&key))return -1;size--;}
  if((size_t)(r->bit/8u)>r->n||size>r->n-r->bit/8u)return -1;
  if(count<RUFFLE_CLIP_MAX_ACTIONS){
   struct ruffle_clip_action*a=&o->clip_actions[count++];
   a->events=events;a->key_code=key;a->code=r->p+r->bit/8u;a->size=size;
  }
  r->bit+=(size_t)size*8u;
 }
 o->clip_action_count=(uint8_t)count;return 0;
}
static void list_remove(struct ruffle_display_object*o,unsigned*count,uint16_t depth){for(unsigned i=0;i<*count;i++)if(o[i].depth==depth){for(unsigned j=i+1;j<*count;j++)o[j-1]=o[j];(*count)--;return;}}
static int place1_list(struct ruffle_display_object*objects,unsigned*count,unsigned cap,const uint8_t*b,size_t n){
 struct bit_reader r;uint16_t id,depth;struct ruffle_display_object*o;r.p=b;r.n=n;r.bit=0;
 if(rd16(&r,&id)||rd16(&r,&depth))return -1;o=list_put(objects,count,cap,depth);if(!o)return -1;if(o->id!=id)o->load_fired=0;o->id=id;
 if(parse_matrix(&r,&o->matrix))return -1;if(r.bit<r.n*8u&&skip_cxform(&r,0))return -1;return 0;
}
static int place2_list(struct ruffle_display_object*objects,unsigned*count,unsigned cap,const uint8_t*b,size_t n,uint8_t version){
 struct bit_reader r;uint8_t flags;uint16_t depth,id=0;struct ruffle_display_object*o;r.p=b;r.n=n;r.bit=0;
 if(rd8(&r,&flags)||rd16(&r,&depth))return -1;
 if((flags&2u)&&rd16(&r,&id))return -1;
 o=list_put(objects,count,cap,depth);if(!o)return -1;if(flags&2u){if(o->id!=id)o->load_fired=0;o->id=id;}
 if((flags&4u)&&parse_matrix(&r,&o->matrix))return -1;
 if((flags&8u)&&skip_cxform(&r,1))return -1;
 if(flags&16u){uint16_t ratio;if(rd16(&r,&ratio))return -1;o->ratio=ratio;}
 if(flags&32u&&rd_cstr(&r))return -1;
 if(flags&64u){uint16_t clip;if(rd16(&r,&clip))return -1;o->clip_depth=clip;}
 if(flags&128u){if(parse_clip_actions(&r,version,o))return -1;}
 return 0;
}
static int skip_filter_bytes(struct bit_reader*r,size_t count){
 uint8_t v;for(size_t i=0;i<count;i++)if(rd8(r,&v))return -1;return 0;
}
static float read_float32(struct bit_reader*r,int*error){
 uint32_t bits_value;union{uint32_t u;float f;}v;
 if(rd32(r,&bits_value)){*error=1;return 0.0f;}
 v.u=bits_value;return v.f;
}
static int16_t fixed_8_8(float x){
 if(x>127.996f)x=127.996f;if(x< -128.0f)x= -128.0f;
 return (int16_t)(x*256.0f+(x>=0.0f?0.5f:-0.5f));
}
static unsigned blur_radius(float amount){
 unsigned radius;
 if(!(amount>0.0f))return 0;
 radius=(unsigned)(amount/4.0f+0.999f);
 return radius>12u?12u:radius;
}
static int read_filter_list(struct bit_reader*r,struct ruffle_display_object*o){
 uint8_t count,id;if(rd8(r,&count))return -1;
 for(unsigned i=0;i<count;i++){
  size_t bytes=0;uint8_t colors,columns,rows;
  if(rd8(r,&id))return -1;
  if(id==1u){
   int error=0;float bx=read_float32(r,&error),by=read_float32(r,&error);uint8_t flags;
   if(error||rd8(r,&flags))return -1;
   if(o&&o->filter_count<RUFFLE_OBJECT_MAX_FILTERS){
    struct ruffle_object_filter*f=&o->filters[o->filter_count++];
    memset(f,0,sizeof(*f));f->kind=1;f->radius_x=(uint8_t)blur_radius(bx);f->radius_y=(uint8_t)blur_radius(by);
   }
   (void)flags;continue;
  }
  if(id==6u){
   float values[20];
   for(unsigned j=0;j<20;j++){
    int error=0;values[j]=read_float32(r,&error);if(error)return -1;
   }
   if(o&&o->filter_count<RUFFLE_OBJECT_MAX_FILTERS){
    struct ruffle_object_filter*f=&o->filters[o->filter_count++];
    memset(f,0,sizeof(*f));f->kind=6;
    for(unsigned row=0;row<3;row++){
     f->matrix[row*4u]=fixed_8_8(values[row*5u]);
     f->matrix[row*4u+1u]=fixed_8_8(values[row*5u+1u]);
     f->matrix[row*4u+2u]=fixed_8_8(values[row*5u+2u]);
     f->matrix[row*4u+3u]=fixed_8_8(values[row*5u+3u]+values[row*5u+4u]/255.0f);
    }
   }
   continue;
  }
  switch(id){
   case 0u: { /* DropShadowFilter */
    fprintf(stderr,"DS start offset=%zu bytes=%02x %02x %02x %02x %02x %02x %02x %02x\\n",
      r->bit/8u,r->p[r->bit/8u],r->p[r->bit/8u+1u],r->p[r->bit/8u+2u],r->p[r->bit/8u+3u],
      r->p[r->bit/8u+4u],r->p[r->bit/8u+5u],r->p[r->bit/8u+6u],r->p[r->bit/8u+7u]);
    uint8_t red,green,blue,opacity,flags;int error=0;
    float bx,by,angle,distance;
    uint16_t strength;
    if(rd8(r,&red)||rd8(r,&green)||rd8(r,&blue)||rd8(r,&opacity))return -1;
    bx=read_float32(r,&error);by=read_float32(r,&error);
    angle=read_float32(r,&error);distance=read_float32(r,&error);
    if(error||rd16(r,&strength)||rd8(r,&flags))return -1;
    fprintf(stderr,"DS values color=%u,%u,%u alpha=%u blur=%f,%f angle=%f dist=%f str=%u flags=%u\\n",red,green,blue,opacity,bx,by,angle,distance,strength,flags);
    if(o&&o->filter_count<RUFFLE_OBJECT_MAX_FILTERS){
     static const int16_t dx[8]={256,181,0,-181,-256,-181,0,181};
     static const int16_t dy[8]={0,181,256,181,0,-181,-256,-181};
     struct ruffle_object_filter*f=&o->filters[o->filter_count++];
     int sector=(int)(angle*1.27323954f+(angle>=0.0f?0.5f:-0.5f));
     sector%=8;if(sector<0)sector+=8;
     memset(f,0,sizeof(*f));f->kind=0;
     f->radius_x=(uint8_t)blur_radius(bx);f->radius_y=(uint8_t)blur_radius(by);
     f->color=(uint16_t)(((red>>3)<<11)|((green>>2)<<5)|(blue>>3));
     {unsigned amount=((unsigned)opacity*(unsigned)strength+128u)/256u;f->opacity=(uint8_t)(amount>255u?255u:amount);}
     f->inner=(uint8_t)(flags&1u);f->knockout=(uint8_t)((flags>>1)&1u);
     f->composite_source=(uint8_t)((flags>>2)&1u);
     if(distance>1000000.0f)distance=1000000.0f;if(distance< -1000000.0f)distance= -1000000.0f;
     f->offset_x_twips=(int32_t)(distance*dx[sector]/256.0f);
     f->offset_y_twips=(int32_t)(distance*dy[sector]/256.0f);
    }
    continue;
   }
   case 2u: { /* GlowFilter */
    uint8_t red,green,blue,opacity,flags;int error=0;
    float bx,by;uint16_t strength;
    if(rd8(r,&red)||rd8(r,&green)||rd8(r,&blue)||rd8(r,&opacity))return -1;
    bx=read_float32(r,&error);by=read_float32(r,&error);
    if(error||rd16(r,&strength)||rd8(r,&flags))return -1;
    if(o&&o->filter_count<RUFFLE_OBJECT_MAX_FILTERS){
     struct ruffle_object_filter*f=&o->filters[o->filter_count++];
     memset(f,0,sizeof(*f));f->kind=2;
     f->radius_x=(uint8_t)blur_radius(bx);f->radius_y=(uint8_t)blur_radius(by);
     f->color=(uint16_t)(((red>>3)<<11)|((green>>2)<<5)|(blue>>3));
     {unsigned amount=((unsigned)opacity*(unsigned)strength+128u)/256u;f->opacity=(uint8_t)(amount>255u?255u:amount);}
     f->inner=(uint8_t)(flags&1u);f->knockout=(uint8_t)((flags>>1)&1u);
     f->composite_source=(uint8_t)((flags>>2)&1u);
    }
    continue;
   }
   case 3u:bytes=27;break; /* BevelFilter */
   case 4u:case 7u:
    if(rd8(r,&colors)||skip_filter_bytes(r,(size_t)colors*5u+19u))return -1;
    continue;
   case 5u:
    if(rd8(r,&columns)||rd8(r,&rows))return -1;
    if((size_t)columns*rows>256u)return -1;
    bytes=8u+(size_t)columns*rows*4u+5u;
    break;
   default:return -1;
  }
  if(skip_filter_bytes(r,bytes))return -1;
 }
 return 0;
}
static int skip_filter_list(struct bit_reader*r){return read_filter_list(r,0);}
static int place3_list(struct ruffle_display_object*objects,unsigned*count,unsigned cap,const uint8_t*b,size_t n,uint8_t version){
 struct bit_reader r;uint8_t flags,flags2;uint16_t depth,id=0;struct ruffle_display_object*o;
 r.p=b;r.n=n;r.bit=0;if(rd8(&r,&flags)||rd8(&r,&flags2)||rd16(&r,&depth))return -1;
 if((flags2&8u)||((flags2&16u)&&(flags&2u)))if(rd_cstr(&r))return -1;
 if((flags&2u)&&rd16(&r,&id))return -1;
 o=list_put(objects,count,cap,depth);if(!o)return -1;if(flags&2u)o->id=id;
 if((flags&4u)&&parse_matrix(&r,&o->matrix))return -1;
 if((flags&8u)&&skip_cxform(&r,1))return -1;
 if(flags&16u){uint16_t ratio;if(rd16(&r,&ratio))return -1;o->ratio=ratio;}
 if(flags&32u&&rd_cstr(&r))return -1;
 if(flags&64u){uint16_t clip_depth;if(rd16(&r,&clip_depth))return -1;o->clip_depth=clip_depth;}
 if((flags2&1u)&&read_filter_list(&r,o))return -1;
 if(flags2&2u){uint8_t blend;if(rd8(&r,&blend))return -1;}
 if(flags2&4u){uint8_t cache;if(rd8(&r,&cache))return -1;}
 if(flags&128u){if(parse_clip_actions(&r,version,o))return -1;}
 return 0;
}
static void remove_object1_list(struct ruffle_player*p,struct ruffle_display_object*o,unsigned*n,const uint8_t*b,size_t len){
 if(len>=4){uint16_t depth=(uint16_t)(b[2]|((uint16_t)b[3]<<8));struct ruffle_display_object*v=list_find(o,*n,depth);if(v)dispatch_clip_event(p,v,0x0020u,0);list_remove(o,n,depth);}
}
static void remove_object2_list(struct ruffle_player*p,struct ruffle_display_object*o,unsigned*n,const uint8_t*b,size_t len){
 if(len>=2){uint16_t depth=(uint16_t)(b[0]|((uint16_t)b[1]<<8));struct ruffle_display_object*v=list_find(o,*n,depth);if(v)dispatch_clip_event(p,v,0x0020u,0);list_remove(o,n,depth);}
}
static void apply_frame_tags(struct ruffle_player*p,unsigned frame){
 size_t pos=p->frames[frame].start,end=p->frames[frame].end;
 while(pos<end){uint16_t code;const uint8_t*b;size_t len;if(tag_record(p->data,p->size,&pos,&code,&b,&len,0))break;
  switch(code){
  case 4:if(place1_list(p->objects,&p->object_count,RUFFLE_PLAYER_MAX_OBJECTS,b,len))p->unsupported_tags++;break;
  case 5:remove_object1_list(p,p->objects,&p->object_count,b,len);break;
  case 9:if(len>=3){uint8_t r=b[0],g=b[1],bl=b[2];p->background=(uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(bl>>3));}break;
  case 12:(void)ruffle_avm1_execute(&p->avm1,b,len);break;
  case 15:if(len>=2)play_sound(p,(uint16_t)(b[0]|((uint16_t)b[1]<<8)));break;
  case 26:if(place2_list(p->objects,&p->object_count,RUFFLE_PLAYER_MAX_OBJECTS,b,len,p->movie.header.version))p->unsupported_tags++;break;
  case 28:remove_object2_list(p,p->objects,&p->object_count,b,len);break;
  case 70:if(place3_list(p->objects,&p->object_count,RUFFLE_PLAYER_MAX_OBJECTS,b,len,p->movie.header.version))p->unsupported_tags++;break;
  default:break;
  }
 }
 for(unsigned i=0;i<p->object_count;i++)if(!p->objects[i].load_fired){dispatch_clip_event(p,&p->objects[i],0x4000u,0);
  dispatch_clip_event(p,&p->objects[i],0x10000u,0);
  dispatch_clip_event(p,&p->objects[i],0x0080u,0);p->objects[i].load_fired=1;}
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
#define RUFFLE_STREAM_PCM_MAX_BYTES (2u*1024u*1024u)
#define RUFFLE_STREAM_BLOCK_SAMPLES 65536u
static int build_stream_audio(struct ruffle_player*p){
 struct ruffle_swf_stream decoder;
 struct ruffle_audio_stream queue;
 int16_t *scratch=0,*ring=0,*output=0;
 size_t output_samples=0,output_capacity=RUFFLE_STREAM_PCM_MAX_BYTES/sizeof(int16_t);
 int active=0,found=0,errors=0;
 if(!p||!p->frame_count)return -1;
 memset(&decoder,0,sizeof decoder);
 for(unsigned f=0;f<p->frame_count;f++){
  size_t pos=p->frames[f].start,end=p->frames[f].end;
  while(pos<end){
   uint16_t code;const uint8_t*b;size_t len;
   if(tag_record(p->data,p->size,&pos,&code,&b,&len,0))return -1;
   if(code==18||code==45){
    if(active){errors++;continue;}
    if(ruffle_swf_stream_init(&decoder,code,b,len)!=0){errors++;continue;}
    active=1;found=1;
   }
  }
 }
 if(!found)return 0;
 if(decoder.sample_rate<8000u||decoder.sample_rate>48000u)return -2;
 output=(int16_t*)eapp_alloc(RUFFLE_STREAM_PCM_MAX_BYTES);
 scratch=(int16_t*)eapp_alloc(RUFFLE_STREAM_BLOCK_SAMPLES*sizeof(int16_t));
 ring=(int16_t*)eapp_alloc(RUFFLE_STREAM_BLOCK_SAMPLES*sizeof(int16_t));
 if(!output||!scratch||!ring)goto fail;
 if(ruffle_audio_stream_init(&queue,ring,RUFFLE_STREAM_BLOCK_SAMPLES/decoder.channels,
                             decoder.sample_rate,decoder.channels))goto fail;
 memset(&decoder,0,sizeof decoder);active=0;
 for(unsigned f=0;f<p->frame_count;f++){
  size_t pos=p->frames[f].start,end=p->frames[f].end;
  while(pos<end){
   uint16_t code;const uint8_t*b;size_t len;
   if(tag_record(p->data,p->size,&pos,&code,&b,&len,0))goto fail;
   if(code==18||code==45){
    if(active){errors++;continue;}
    if(ruffle_swf_stream_init(&decoder,code,b,len)!=0){errors++;continue;}
    active=1;
   }else if(code==19&&active){
    int frames=ruffle_swf_stream_decode_block(&decoder,b,len,&queue,scratch,
                                                RUFFLE_STREAM_BLOCK_SAMPLES);
    if(frames<=0){errors++;continue;}
    size_t got=ruffle_audio_stream_read(&queue,scratch,(size_t)frames);
    size_t samples=got*decoder.channels;
    if(got!=(size_t)frames||samples>output_capacity-output_samples){errors++;goto done;}
    memcpy(output+output_samples,scratch,samples*sizeof(int16_t));
    output_samples+=samples;
   }
  }
 }
done:
 if(!output_samples)goto fail;
 {
  uint32_t rate=decoder.sample_rate;
  uint32_t channels=decoder.channels;
  if(rate<8000u&&resample_s16((uint8_t**)&output,&output_samples,channels,&rate))goto fail;
  p->stream_sound=eapp_sound_create(output,output_samples*sizeof(int16_t),rate,channels,16);
  if(!p->stream_sound)goto fail;
  p->stream_pcm=output;p->stream_pcm_bytes=output_samples*sizeof(int16_t);
  p->stream_sample_rate=rate;p->stream_channels=(uint8_t)channels;
  output=0;
  eapp_sound_play(p->stream_sound);
 }
 if(errors)p->unsupported_tags=(uint8_t)(p->unsupported_tags+1u);
 eapp_free(scratch);eapp_free(ring);
 return 0;
fail:
 if(output)eapp_free(output);
 if(scratch)eapp_free(scratch);
 if(ring)eapp_free(ring);
 return -1;
}
void ruffle_player_destroy(struct ruffle_player*p){
 if(!p)return;
 if(p->stream_sound)eapp_sound_free(p->stream_sound);
 if(p->stream_pcm)eapp_free(p->stream_pcm);
 for(unsigned i=0;i<p->sound_count;i++){if(p->sounds[i].handle)eapp_sound_free(p->sounds[i].handle);if(p->sounds[i].pcm)eapp_free(p->sounds[i].pcm);}
 for(unsigned i=0;i<p->bitmap_count;i++)ruffle_bitmap_destroy(&p->bitmaps[i],eapp_free);
 memset(p,0,sizeof(*p));
}
int ruffle_player_load(struct ruffle_player*p,const uint8_t*d,size_t n){
 if(!p||!d||n<8)return -1;memset(p,0,sizeof(*p));p->data=d;p->size=n;p->background=0;
 if(ruffle_swf_parse(d,n,&p->movie)||make_frame_ranges(p)){ruffle_player_destroy(p);return -1;}
 if(p->has_abc && p->abc.script_count) {
  if(ruffle_avm2_execute_scripts(&p->abc,&p->avm2)==0)p->avm2_initialized=1;
  else p->unsupported_tags++;
 }
 ruffle_timeline_init(&p->timeline,p->movie.frame_count,p->movie.frame_rate_8_8);ruffle_avm1_init(&p->avm1);p->avm1.playing=1;p->applied_frame=0xffff;p->loaded=1;ruffle_player_seek(p,0);(void)build_stream_audio(p);return 0;
}
void ruffle_player_seek(struct ruffle_player*p,uint16_t frame){
 if(!p||!p->loaded||!p->frame_count)return;if(frame>=p->frame_count)frame=(uint16_t)(p->frame_count-1);
 if(p->applied_frame==0xffff||frame<=p->applied_frame){p->object_count=0;p->background=0;ruffle_avm1_init(&p->avm1);p->avm1.playing=1;p->applied_frame=0xffff;}
 for(unsigned f=(p->applied_frame==0xffff?0:(unsigned)p->applied_frame+1);f<=frame;f++)apply_frame_tags(p,f);p->timeline.current_frame=frame;
}
void ruffle_player_tick(struct ruffle_player*p,uint32_t ms){
 unsigned frames;if(!p||!p->loaded)return;
 if(p->avm1.stopped)ruffle_timeline_stop(&p->timeline);
 frames=ruffle_timeline_tick(&p->timeline,ms);
 if(frames){
  for(unsigned f=0;f<frames;f++)
   for(unsigned i=0;i<p->object_count;i++)dispatch_clip_event(p,&p->objects[i],0x0040u,0);
  ruffle_player_seek(p,p->timeline.current_frame);
 }
}
static void compose(const struct ruffle_matrix*a,const struct ruffle_matrix*b,struct ruffle_matrix*out){
 out->a=(int32_t)(((int64_t)a->a*b->a+(int64_t)a->c*b->b)/65536);out->b=(int32_t)(((int64_t)a->b*b->a+(int64_t)a->d*b->b)/65536);
 out->c=(int32_t)(((int64_t)a->a*b->c+(int64_t)a->c*b->d)/65536);out->d=(int32_t)(((int64_t)a->b*b->c+(int64_t)a->d*b->d)/65536);
 out->tx=(int32_t)(((int64_t)a->a*b->tx+(int64_t)a->c*b->ty)/65536+a->tx);out->ty=(int32_t)(((int64_t)a->b*b->tx+(int64_t)a->d*b->ty)/65536+a->ty);
}
static void render_object(struct ruffle_player*p,const struct ruffle_display_object*o,const struct ruffle_matrix*parent,const struct eapp_framebuffer*fb,unsigned depth,unsigned frame);
static int character_bounds(struct ruffle_player*p,uint16_t id,int32_t*xmin,int32_t*ymin,int32_t*xmax,int32_t*ymax){
 for(unsigned i=0;i<p->shape_count;i++)if(p->shapes[i].id==id){
  struct bit_reader r;r.p=p->shapes[i].data+2;r.n=p->shapes[i].size-2;r.bit=0;
  uint32_t n,v;if(bits(&r,5,&n)||n>31||bits(&r,n,&v))return -1;*xmin=sbits(v,n);
  if(bits(&r,n,&v))return -1;*xmax=sbits(v,n);
  if(bits(&r,n,&v))return -1;*ymin=sbits(v,n);
  if(bits(&r,n,&v))return -1;*ymax=sbits(v,n);return 0;
 }
 for(unsigned i=0;i<p->bitmap_count;i++)if(p->bitmaps[i].id==id){*xmin=0;*ymin=0;*xmax=(int32_t)p->bitmaps[i].width*20;*ymax=(int32_t)p->bitmaps[i].height*20;return 0;}
 for(unsigned i=0;i<p->text_count;i++)if(p->texts[i].id==id){
  struct bit_reader r;r.p=p->texts[i].data+2;r.n=p->texts[i].size-2;r.bit=0;
  uint32_t n,v;if(bits(&r,5,&n)||n>31||bits(&r,n,&v))return -1;*xmin=sbits(v,n);
  if(bits(&r,n,&v))return -1;*xmax=sbits(v,n);if(bits(&r,n,&v))return -1;*ymin=sbits(v,n);
  if(bits(&r,n,&v))return -1;*ymax=sbits(v,n);return 0;
 }
 return -1;
}
static int button_contains(struct ruffle_player*p,const struct ruffle_button_ref*b,const struct ruffle_matrix*parent){
 if(!p||!b)return 0;
 for(unsigned i=0;i<b->record_count;i++)if(b->records[i].state_flags&8u){
  int32_t x0,y0,x1,y1;struct ruffle_matrix m;struct ruffle_point q[4];
  if(character_bounds(p,b->records[i].character_id,&x0,&y0,&x1,&y1))continue;
  compose(parent,&b->records[i].matrix,&m);
  q[0]=ruffle_matrix_apply(&m,x0,y0);q[1]=ruffle_matrix_apply(&m,x1,y0);
  q[2]=ruffle_matrix_apply(&m,x1,y1);q[3]=ruffle_matrix_apply(&m,x0,y1);
  int minx=q[0].x,maxx=q[0].x,miny=q[0].y,maxy=q[0].y;
  for(unsigned k=1;k<4;k++){if(q[k].x<minx)minx=q[k].x;if(q[k].x>maxx)maxx=q[k].x;if(q[k].y<miny)miny=q[k].y;if(q[k].y>maxy)maxy=q[k].y;}
  if(p->pointer_x>=minx&&p->pointer_x<=maxx&&p->pointer_y>=miny&&p->pointer_y<=maxy)return 1;
 }
 return 0;
}

static void render_sprite(struct ruffle_player*p,const struct ruffle_sprite_ref*s,const struct ruffle_matrix*m,const struct eapp_framebuffer*fb,unsigned depth,unsigned wanted){
 struct ruffle_display_object objs[RUFFLE_PLAYER_MAX_OBJECTS];unsigned count=0,frame=0;size_t pos=0;
 if(!s||depth>8||!s->frame_count)return;wanted%=s->frame_count;
 memset(objs,0,sizeof objs);
 while(pos<s->size){uint16_t code;const uint8_t*b;size_t len;if(tag_record(s->data,s->size,&pos,&code,&b,&len,0))break;
  if(code==1){if(frame==wanted)break;frame++;continue;}
  if(code==0)break;
  if(code==4){if(place1_list(objs,&count,RUFFLE_PLAYER_MAX_OBJECTS,b,len))continue;}
  else if(code==5)remove_object1_list(p,objs,&count,b,len);
  else if(code==26){if(place2_list(objs,&count,RUFFLE_PLAYER_MAX_OBJECTS,b,len,p->movie.header.version))continue;}
  else if(code==28)remove_object2_list(p,objs,&count,b,len);
  else if(code==70){if(place3_list(objs,&count,RUFFLE_PLAYER_MAX_OBJECTS,b,len,p->movie.header.version))p->unsupported_tags++;}
 }
 for(unsigned i=0;i<count;i++)render_object(p,&objs[i],m,fb,depth+1,wanted);
}
static void render_object_raw(struct ruffle_player*p,const struct ruffle_display_object*o,const struct ruffle_matrix*parent,const struct eapp_framebuffer*fb,unsigned depth,unsigned frame){
 struct ruffle_matrix final;compose(parent,&o->matrix,&final);
 for(unsigned m=0;m<p->morph_count;m++)if(p->morphs[m].id==o->id){
  (void)ruffle_morph_render_tag(p->morphs[m].data,p->morphs[m].size,
                                p->morphs[m].tag_code,o->ratio,fb,&final);
  return;
 }
 for(unsigned s=0;s<p->shape_count;s++)if(p->shapes[s].id==o->id){(void)ruffle_shape_render_tag_assets(p->shapes[s].data,p->shapes[s].size,p->shapes[s].tag_code,p->bitmaps,p->bitmap_count,fb,&final);return;}
 for(unsigned b=0;b<p->bitmap_count;b++)if(p->bitmaps[b].id==o->id){ruffle_bitmap_render(&p->bitmaps[b],fb,&final);return;}
 for(unsigned t=0;t<p->text_count;t++)if(p->texts[t].id==o->id){(void)ruffle_text_render_tag(p->texts[t].data,p->texts[t].size,p->texts[t].tag_code,&p->fonts,fb,&final);return;}
 for(unsigned s=0;s<p->sprite_count;s++)if(p->sprites[s].id==o->id){render_sprite(p,&p->sprites[s],&final,fb,depth+1,frame);return;}
 struct ruffle_button_ref*button=find_button(p,o->id);
 if(button&&depth<8){
  int over=button_contains(p,button,&final);uint8_t state=o->pointer_down?4u:(over?2u:1u);
  for(unsigned i=0;i<button->record_count;i++)if(button->records[i].state_flags&state){
   struct ruffle_display_object child;memset(&child,0,sizeof child);child.id=button->records[i].character_id;child.depth=button->records[i].depth;child.matrix=button->records[i].matrix;
   render_object(p,&child,&final,fb,depth+1,frame);
  }
 }
}
static void render_object(struct ruffle_player*p,const struct ruffle_display_object*o,
                            const struct ruffle_matrix*parent,const struct eapp_framebuffer*fb,
                            unsigned depth,unsigned frame){
 uint16_t *pixels=0,*scratch_pixels=0;
 uint8_t *alpha=0,*scratch_alpha=0,*blur_alpha=0,*blur_scratch=0;
 struct eapp_framebuffer offscreen;
 size_t count;int composite_source=1;
 #define TRANSPARENT_PIXEL(i) ((uint16_t)((((uint32_t)(i)*40503u+0x9e37u)^(uint32_t)((i)>>3))&0xffffu))
 if(!o->filter_count){render_object_raw(p,o,parent,fb,depth,frame);return;}
 if(!fb||!fb->pixels||!fb->width||!fb->height||
    (size_t)fb->width>SIZE_MAX/(size_t)fb->height){
  render_object_raw(p,o,parent,fb,depth,frame);return;
 }
 count=(size_t)fb->width*fb->height;
 if(count>SIZE_MAX/sizeof(uint16_t)){
  render_object_raw(p,o,parent,fb,depth,frame);return;
 }
 pixels=(uint16_t*)eapp_alloc(count*sizeof(uint16_t));
 scratch_pixels=(uint16_t*)eapp_alloc(count*sizeof(uint16_t));
 alpha=(uint8_t*)eapp_alloc(count);
 scratch_alpha=(uint8_t*)eapp_alloc(count);
 blur_alpha=(uint8_t*)eapp_alloc(count);
 blur_scratch=(uint8_t*)eapp_alloc(count);
 if(!pixels||!scratch_pixels||!alpha||!scratch_alpha||!blur_alpha||!blur_scratch)goto fallback;
 for(size_t i=0;i<count;i++){pixels[i]=TRANSPARENT_PIXEL(i);alpha[i]=0;}
 offscreen=*fb;offscreen.pixels=pixels;offscreen.stride_pixels=fb->width;
 render_object_raw(p,o,parent,&offscreen,depth,frame);
 for(size_t i=0;i<count;i++){
  if(pixels[i]==TRANSPARENT_PIXEL(i)){alpha[i]=0;pixels[i]=0;}
  else alpha[i]=255;
 }
 for(unsigned i=0;i<o->filter_count;i++){
  const struct ruffle_object_filter*f=&o->filters[i];
  if(f->kind==1u&&(f->radius_x||f->radius_y)){
   (void)ruffle_effects_blur_masked(pixels,alpha,fb->width,fb->height,fb->width,
     scratch_pixels,scratch_alpha,count,f->radius_x,f->radius_y);
  }else if(f->kind==6u){
   (void)ruffle_effects_color_matrix(pixels,fb->width,fb->height,fb->width,f->matrix);
  }else if(f->kind==0u||f->kind==2u){
   struct ruffle_matrix final;int dx=0,dy=0;
   if(!f->composite_source||f->knockout)composite_source=0;
   if(f->radius_x||f->radius_y)
    (void)ruffle_effects_blur_alpha(alpha,blur_scratch,blur_alpha,
                                    fb->width,fb->height,fb->width,
                                    f->radius_x,f->radius_y);
   else for(size_t j=0;j<count;j++)blur_alpha[j]=alpha[j];
   if(f->kind==0u&&f->offset_x_twips){
    compose(parent,&o->matrix,&final);
    dx=(int)(((int64_t)final.a*f->offset_x_twips+
              (int64_t)final.c*f->offset_y_twips)/65536/20);
    dy=(int)(((int64_t)final.b*f->offset_x_twips+
              (int64_t)final.d*f->offset_y_twips)/65536/20);
   }else if(f->kind==0u&&f->offset_y_twips){
    compose(parent,&o->matrix,&final);
    dx=(int)(((int64_t)final.a*f->offset_x_twips+
              (int64_t)final.c*f->offset_y_twips)/65536/20);
    dy=(int)(((int64_t)final.b*f->offset_x_twips+
              (int64_t)final.d*f->offset_y_twips)/65536/20);
   }
   for(size_t j=0;j<count;j++){
    unsigned a=blur_alpha[j];
    if(f->inner)a=(a*(unsigned)alpha[j]+127u)/255u;
    else if(f->kind==0u||f->kind==2u)
     a=a>alpha[j]?a-alpha[j]:0u;
    blur_alpha[j]=(uint8_t)a;
   }
   (void)ruffle_effects_tint_mask_blit(fb,blur_alpha,fb->width,fb->height,
                                       fb->width,dx,dy,f->color,f->opacity);
  }
 }
 if(composite_source)
  (void)ruffle_effects_mask_blit(fb,pixels,alpha,fb->width,fb->height,
                                 fb->width,fb->width,0,0);
 eapp_free(blur_scratch);eapp_free(blur_alpha);
 eapp_free(scratch_alpha);eapp_free(alpha);eapp_free(scratch_pixels);eapp_free(pixels);
 return;
fallback:
 if(blur_scratch)eapp_free(blur_scratch);
 if(blur_alpha)eapp_free(blur_alpha);
 if(scratch_alpha)eapp_free(scratch_alpha);
 if(alpha)eapp_free(alpha);
 if(scratch_pixels)eapp_free(scratch_pixels);
 if(pixels)eapp_free(pixels);
 render_object_raw(p,o,parent,fb,depth,frame);
 #undef TRANSPARENT_PIXEL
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
 for(unsigned i=0;i<p->object_count;i++){
  struct ruffle_display_object*o=&p->objects[i];
  int clip_x0=0,clip_y0=0,clip_x1=(int)fb->width,clip_y1=(int)fb->height,has_clip=0;
  uint16_t*before=0;size_t pixels=(size_t)fb->stride_pixels*fb->height;
  /* A clipDepth object defines a depth interval; use its transformed bounds as a
     conservative rectangular mask until path-level alpha clipping is available. */
  if(o->clip_depth>o->depth)continue;
  for(unsigned j=0;j<i;j++){
   const struct ruffle_display_object*mask=&p->objects[j];
   if(mask->clip_depth>mask->depth&&o->depth>mask->depth&&o->depth<=mask->clip_depth){
    int32_t x0,y0,x1,y1;struct ruffle_matrix mm;struct ruffle_point q[4];
    if(character_bounds(p,mask->id,&x0,&y0,&x1,&y1)==0){
     compose(&stage,&mask->matrix,&mm);
     q[0]=ruffle_matrix_apply(&mm,x0,y0);q[1]=ruffle_matrix_apply(&mm,x1,y0);
     q[2]=ruffle_matrix_apply(&mm,x1,y1);q[3]=ruffle_matrix_apply(&mm,x0,y1);
     int minx=q[0].x,maxx=q[0].x,miny=q[0].y,maxy=q[0].y;
     for(unsigned k=1;k<4;k++){if(q[k].x<minx)minx=q[k].x;if(q[k].x>maxx)maxx=q[k].x;if(q[k].y<miny)miny=q[k].y;if(q[k].y>maxy)maxy=q[k].y;}
     if(minx>clip_x0)clip_x0=minx;if(miny>clip_y0)clip_y0=miny;
     if(maxx+1<clip_x1)clip_x1=maxx+1;if(maxy+1<clip_y1)clip_y1=maxy+1;
     has_clip=1;
    }
   }
  }
  if(has_clip){
   if(clip_x0<0)clip_x0=0;if(clip_y0<0)clip_y0=0;
   if(clip_x1>(int)fb->width)clip_x1=(int)fb->width;
   if(clip_y1>(int)fb->height)clip_y1=(int)fb->height;
   if(clip_x0>=clip_x1||clip_y0>=clip_y1)continue;
   if(pixels>SIZE_MAX/sizeof(uint16_t))continue;
   before=(uint16_t*)eapp_alloc(pixels*sizeof(uint16_t));
   if(!before)continue;
   memcpy(before,fb->pixels,pixels*sizeof(uint16_t));
  }
  render_object(p,o,&stage,fb,0,p->timeline.current_frame);
  if(before){
   for(unsigned y=0;y<fb->height;y++)for(unsigned x=0;x<fb->width;x++)
    if((int)x<clip_x0||(int)x>=clip_x1||(int)y<clip_y0||(int)y>=clip_y1)
     fb->pixels[(size_t)y*fb->stride_pixels+x]=before[(size_t)y*fb->stride_pixels+x];
   eapp_free(before);
  }
 }
 if(p->screen_width&&p->screen_height){int x=p->pointer_x,y=p->pointer_y;eapp_draw_line(fb,x-3,y,x+3,y,0xffff);eapp_draw_line(fb,x,y-3,x,y+3,0xffff);}
}
int ruffle_player_sprite_frame_objects(struct ruffle_player*p,uint16_t id,uint16_t frame,struct ruffle_display_object*out,size_t cap,size_t*count){
 if(!p||!out||!count)return -1;for(unsigned i=0;i<p->sprite_count;i++)if(p->sprites[i].id==id){
  const struct ruffle_sprite_ref*s=&p->sprites[i];struct ruffle_display_object objs[RUFFLE_PLAYER_MAX_OBJECTS];unsigned n=0,frame_index=0;size_t pos=0;
  if(!s->frame_count)return -1;frame%=s->frame_count;
  while(pos<s->size){uint16_t code;const uint8_t*b;size_t len;if(tag_record(s->data,s->size,&pos,&code,&b,&len,0))return -1;
   if(code==1){if(frame_index==frame)break;frame_index++;continue;}
   if(code==0)break;
   if(code==4){if(place1_list(objs,&n,RUFFLE_PLAYER_MAX_OBJECTS,b,len))return -1;}
   else if(code==5)remove_object1_list(p,objs,&n,b,len);
   else if(code==26){if(place2_list(objs,&n,RUFFLE_PLAYER_MAX_OBJECTS,b,len,p->movie.header.version))return -1;}
   else if(code==28)remove_object2_list(p,objs,&n,b,len);
   else if(code==70){if(place3_list(objs,&n,RUFFLE_PLAYER_MAX_OBJECTS,b,len,p->movie.header.version))return -1;}
  }
  if(n>cap)return -2;memcpy(out,objs,n*sizeof(*out));*count=n;return 0;
 }
 return -3;
}

static void player_stage_matrix(const struct ruffle_player*p,unsigned width,unsigned height,struct ruffle_matrix*stage){
 int32_t sw=p->movie.stage_x_max-p->movie.stage_x_min,sh=p->movie.stage_y_max-p->movie.stage_y_min;
 if(sw<=0||sh<=0){ruffle_matrix_identity(stage);return;}
 {
  int64_t sx=((int64_t)width*20*65536)/sw,sy=((int64_t)height*20*65536)/sh,scale=sx<sy?sx:sy;
  stage->a=(int32_t)scale;stage->d=(int32_t)scale;stage->b=0;stage->c=0;
  stage->tx=(int32_t)(((int64_t)width*20-(int64_t)sw*scale/65536)/2-((int64_t)p->movie.stage_x_min*scale/65536));
  stage->ty=(int32_t)(((int64_t)height*20-(int64_t)sh*scale/65536)/2-((int64_t)p->movie.stage_y_min*scale/65536));
 }
}
static void dispatch_button_condition(struct ruffle_player*p,struct ruffle_button_ref*b,uint16_t condition,uint8_t key_code){
 if(!p||!b)return;
 for(unsigned j=0;j<b->action_count;j++){
  uint16_t flags=b->actions[j].conditions;
  int match=key_code?(((flags>>9)&0x7fu)==key_code):
           ((flags&condition)!=0u ||
            (flags==0u&&(condition==0x0010u||condition==0x0002u)));
  if(match&&b->actions[j].size)(void)ruffle_avm1_execute(&p->avm1,b->actions[j].code,b->actions[j].size);
 }
}
static int object_contains(struct ruffle_player*p,const struct ruffle_display_object*o,
                            const struct ruffle_matrix*stage){
 int32_t x0,y0,x1,y1;struct ruffle_matrix m;
 struct ruffle_button_ref *button=find_button(p,o->id);
 if(button){compose(stage,&o->matrix,&m);return button_contains(p,button,&m);}
 struct ruffle_point q[4];
 if(character_bounds(p,o->id,&x0,&y0,&x1,&y1))return 0;
 compose(stage,&o->matrix,&m);
 q[0]=ruffle_matrix_apply(&m,x0,y0);q[1]=ruffle_matrix_apply(&m,x1,y0);
 q[2]=ruffle_matrix_apply(&m,x1,y1);q[3]=ruffle_matrix_apply(&m,x0,y1);
 {
  int minx=q[0].x,maxx=q[0].x,miny=q[0].y,maxy=q[0].y;
  for(unsigned k=1;k<4;k++){
   if(q[k].x<minx)minx=q[k].x;if(q[k].x>maxx)maxx=q[k].x;
   if(q[k].y<miny)miny=q[k].y;if(q[k].y>maxy)maxy=q[k].y;
  }
  return p->pointer_x>=minx&&p->pointer_x<=maxx&&
         p->pointer_y>=miny&&p->pointer_y<=maxy;
 }
}
static int object_button_hit(struct ruffle_player*p,struct ruffle_display_object*o,const struct ruffle_matrix*stage){
 struct ruffle_button_ref*b=find_button(p,o->id);struct ruffle_matrix m;
 if(!b)return 0;compose(stage,&o->matrix,&m);return button_contains(p,b,&m);
}
void ruffle_player_pointer_move(struct ruffle_player*p,int dx,int dy,unsigned width,unsigned height){
 struct ruffle_matrix stage;
 if(!p)return;
 p->screen_width=(uint16_t)(width>65535u?65535u:width);p->screen_height=(uint16_t)(height>65535u?65535u:height);
 if(!width||!height)return;
 {
  int x=(int)p->pointer_x+dx,y=(int)p->pointer_y+dy;
  if(x<0)x=0;if(y<0)y=0;if(x>=(int)width)x=(int)width-1;if(y>=(int)height)y=(int)height-1;
  p->pointer_x=(uint16_t)x;p->pointer_y=(uint16_t)y;
 }
 player_stage_matrix(p,width,height,&stage);
 for(unsigned i=0;i<p->object_count;i++){
  struct ruffle_display_object*o=&p->objects[i];
  struct ruffle_button_ref*b=find_button(p,o->id);
  int over=object_contains(p,o,&stage);
  if(over&&!o->pointer_over){
   if(p->pointer_pressed)dispatch_clip_event(p,o,0x00000100u,0);
   else dispatch_clip_event(p,o,0x00000400u,0);
   if(b)dispatch_button_condition(p,b,o->pointer_down?0x0004u:0x0080u,0);
  }else if(!over&&o->pointer_over){
   if(p->pointer_pressed)dispatch_clip_event(p,o,0x00040000u,0);
   else dispatch_clip_event(p,o,0x00000200u,0);
   if(b)dispatch_button_condition(p,b,o->pointer_down?0x0008u:0x0040u,0);
  }
  o->pointer_over=(uint8_t)(over!=0);
  dispatch_clip_event(p,o,0x00000010u,0);
 }
}
void ruffle_player_pointer_down(struct ruffle_player*p){
 struct ruffle_matrix stage;unsigned width,height;
 if(!p||!p->loaded)return;
 width=p->screen_width?p->screen_width:320u;height=p->screen_height?p->screen_height:240u;
 player_stage_matrix(p,width,height,&stage);p->pointer_pressed=1;
 for(unsigned i=0;i<p->object_count;i++){
  struct ruffle_display_object*o=&p->objects[i];
  struct ruffle_button_ref*b=find_button(p,o->id);
  dispatch_clip_event(p,o,0x0008u,0);
  if(object_contains(p,o,&stage)){
   o->pointer_over=1;o->pointer_down=1;
   dispatch_clip_event(p,o,0x2000u,0);
   if(b)dispatch_button_condition(p,b,0x0020u,0);
  }
 }
}
void ruffle_player_pointer_up(struct ruffle_player*p){
 if(!p||!p->loaded)return;
 for(unsigned i=0;i<p->object_count;i++){
  struct ruffle_display_object*o=&p->objects[i];
  struct ruffle_button_ref*b=find_button(p,o->id);
  dispatch_clip_event(p,o,0x0004u,0);
  if(o->pointer_down){
   if(o->pointer_over){
    dispatch_clip_event(p,o,0x1000u,0);
    if(b)dispatch_button_condition(p,b,0x0010u,0);
   }else{
    dispatch_clip_event(p,o,0x0800u,0);
    if(b)dispatch_button_condition(p,b,0x0002u,0);
   }
   o->pointer_down=0;
  }
 }
 p->pointer_pressed=0;
}
void ruffle_player_key(struct ruffle_player*p,uint8_t key_code,int key_down){
 if(!p||!p->loaded)return;
 for(unsigned i=0;i<p->object_count;i++){
  struct ruffle_display_object*o=&p->objects[i];
  dispatch_clip_event(p,o,key_down?0x0002u:0x0001u,0);
  if(key_down){
   dispatch_clip_event(p,o,0x20000u,key_code);
   dispatch_button_condition(p,find_button(p,o->id),0,key_code);
  }
 }
}
int ruffle_player_click(struct ruffle_player*p){
 int activated=0;
 struct ruffle_matrix stage;unsigned width,height;
 if(!p||!p->loaded)return -1;
 width=p->screen_width?p->screen_width:320u;height=p->screen_height?p->screen_height:240u;
 player_stage_matrix(p,width,height,&stage);
 for(unsigned i=0;i<p->object_count;i++)if(object_button_hit(p,&p->objects[i],&stage))activated++;
 ruffle_player_pointer_move(p,0,0,width,height);
 ruffle_player_pointer_down(p);
 ruffle_player_pointer_up(p);
 return activated;
}
