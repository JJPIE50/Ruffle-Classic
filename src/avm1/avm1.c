/* SPDX-License-Identifier: GPL-3.0-only */
#include "avm1.h"
#include <string.h>

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static struct ruffle_avm1_value num(double n) { struct ruffle_avm1_value v; v.type=AVM1_NUMBER;v.number=n;v.string=0;return v; }
static struct ruffle_avm1_value boolean(int b) { struct ruffle_avm1_value v;v.type=AVM1_BOOLEAN;v.number=b!=0;v.string=0;return v; }
static int truth(struct ruffle_avm1_value v) { if(v.type==AVM1_STRING)return v.string&&v.string[0];if(v.type==AVM1_NULL||v.type==AVM1_UNDEFINED)return 0;return v.number!=0; }
static double number(struct ruffle_avm1_value v) { if(v.type==AVM1_STRING){double n=0;int sign=1;const char*p=v.string;if(!p)return 0;if(*p=='-'){sign=-1;p++;}while(*p>='0'&&*p<='9'){n=n*10+(*p-'0');p++;}return n*sign;}return v.number; }
static int eqstr(const char*a,const char*b){if(!a||!b)return a==b;while(*a&&*a==*b){a++;b++;}return *a==*b;}
static const char *arena_string(struct ruffle_avm1 *v,const char*a,const char*b)
{
 size_t na=a?strlen(a):0,nb=b?strlen(b):0;
 if(na+nb+1>(size_t)(RUFFLE_AVM1_ARENA-v->arena_used))return "";
 char *p=v->arena+v->arena_used; if(na)memcpy(p,a,na);if(nb)memcpy(p+na,b,nb);p[na+nb]=0;v->arena_used=(uint16_t)(v->arena_used+na+nb+1);return p;
}
static int push(struct ruffle_avm1*v,struct ruffle_avm1_value x){if(v->sp>=RUFFLE_AVM1_STACK){v->error=1;return -1;}v->stack[v->sp++]=x;return 0;}
static struct ruffle_avm1_value pop(struct ruffle_avm1*v){struct ruffle_avm1_value z;memset(&z,0,sizeof z);if(!v->sp){v->error=1;return z;}return v->stack[--v->sp];}
static int read_cstr(const uint8_t*c,size_t n,size_t*at,const char**s){size_t start=*at;while(*at<n&&c[*at])(*at)++;if(*at>=n)return -1;*s=(const char*)c+start;(*at)++;return 0;}
static int setvar(struct ruffle_avm1*v,const char*name,struct ruffle_avm1_value val){unsigned i;for(i=0;i<v->var_count;i++)if(eqstr(v->vars[i].name,name)){v->vars[i].value=val;return 0;}if(v->var_count>=RUFFLE_AVM1_VARS)return -1;i=v->var_count++;{size_t n=strlen(name);if(n>=sizeof v->vars[i].name)n=sizeof v->vars[i].name-1;memcpy(v->vars[i].name,name,n);v->vars[i].name[n]=0;}v->vars[i].value=val;return 0;}
static struct ruffle_avm1_value getvar(struct ruffle_avm1*v,const char*name){unsigned i;for(i=0;i<v->var_count;i++)if(eqstr(v->vars[i].name,name))return v->vars[i].value;{struct ruffle_avm1_value z;memset(&z,0,sizeof z);return z;}}
void ruffle_avm1_init(struct ruffle_avm1*v){if(v)memset(v,0,sizeof(*v));}
int ruffle_avm1_execute(struct ruffle_avm1*v,const uint8_t*c,size_t n)
{
 size_t at=0;if(!v||(!c&&n))return -1;
 while(at<n&&v->instructions<10000&&!v->error){
  uint8_t op=c[at++];uint16_t len=0;size_t end=at;
  v->instructions++;
  if(op==0)break;
  if(op>=0x80){if(at+2>n)return -1;len=u16(c+at);at+=2;if(len>n-at)return -1;end=at+len;}
  switch(op){
  case 0x17: (void)pop(v);break;
  case 0x0A: case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F:
  case 0x10: case 0x11: case 0x21:{
   struct ruffle_avm1_value b=pop(v),a=pop(v),r;
   if(op==0x21){r.type=AVM1_STRING;r.number=0;r.string=arena_string(v,a.type==AVM1_STRING?a.string:"",b.type==AVM1_STRING?b.string:"");}
   else if(op==0x0E)r=boolean(a.type==AVM1_STRING&&b.type==AVM1_STRING?eqstr(a.string,b.string):number(a)==number(b));
   else if(op==0x0F)r=boolean(number(a)<number(b));
   else if(op==0x10)r=boolean(truth(a)&&truth(b));
   else if(op==0x11)r=boolean(truth(a)||truth(b));
   else if(op==0x0A && (a.type==AVM1_STRING||b.type==AVM1_STRING)){r.type=AVM1_STRING;r.number=0;r.string=arena_string(v,a.type==AVM1_STRING?a.string:"",b.type==AVM1_STRING?b.string:"");}
   else if(op==0x0A)r=num(number(a)+number(b));
   else if(op==0x0B)r=num(number(a)-number(b));
   else if(op==0x0C)r=num(number(a)*number(b));
   else r=num(number(b)==0?0:number(a)/number(b));
   if(push(v,r))return -1;break;}
  case 0x12:{struct ruffle_avm1_value a=pop(v);if(push(v,boolean(!truth(a))))return -1;break;}
  case 0x1C:{struct ruffle_avm1_value a=pop(v);if(push(v,getvar(v,a.string?a.string:"")))return -1;break;}
  case 0x1D:{struct ruffle_avm1_value name=pop(v),val=pop(v);if(setvar(v,name.string?name.string:"",val))return -1;break;}
  case 0x88:{
   uint16_t count;unsigned i;size_t p=at;if(len<2)return -1;count=u16(c+p);p+=2;v->constant_count=0;
   for(i=0;i<count&&i<RUFFLE_AVM1_CONSTS;i++){const char*s;if(read_cstr(c,end,&p,&s))return -1;v->constants[v->constant_count++]=s;}
   break;}
  case 0x96:{
   size_t p=at;while(p<end){uint8_t type=c[p++];struct ruffle_avm1_value x;memset(&x,0,sizeof x);
    if(type==0){const char*s;if(read_cstr(c,end,&p,&s))return -1;x.type=AVM1_STRING;x.string=s;}
    else if(type==1){union{uint32_t u;float f;}n;if(p+4>end)return -1;n.u=(uint32_t)c[p]|((uint32_t)c[p+1]<<8)|((uint32_t)c[p+2]<<16)|((uint32_t)c[p+3]<<24);p+=4;x=num(n.f);}
    else if(type==2)x.type=AVM1_NULL;
    else if(type==3)x.type=AVM1_UNDEFINED;
    else if(type==4){if(p>=end)return -1;p++;x.type=AVM1_UNDEFINED;}
    else if(type==5){if(p>=end)return -1;x=boolean(c[p++]!=0);}
    else if(type==7){if(p+4>end)return -1;x=num((int32_t)((uint32_t)c[p]|((uint32_t)c[p+1]<<8)|((uint32_t)c[p+2]<<16)|((uint32_t)c[p+3]<<24)));p+=4;}
    else if(type==8){if(p>=end)return -1;{unsigned idx=c[p++];x.type=AVM1_STRING;x.string=idx<v->constant_count?v->constants[idx]:"";}}
    else if(type==9){if(p+2>end)return -1;{unsigned idx=u16(c+p);p+=2;x.type=AVM1_STRING;x.string=idx<v->constant_count?v->constants[idx]:"";}}
    else if(type==6){if(p+8>end)return -1;p+=8;x=num(0);}
    else return -1;
    if(push(v,x))return -1;
   }break;}
  case 0x06:v->playing=1;v->stopped=0;break;
  case 0x07:v->playing=0;v->stopped=1;break;
  case 0x04:v->frame_delta++;break;
  case 0x05:v->frame_delta--;break;
  case 0x81:if(len>=2)v->frame_delta=(int)u16(c+at);break;
  default:break;
  }
  if(op>=0x80)at=end;
 }
 return v->error?-1:0;
}
