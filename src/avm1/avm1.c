/* SPDX-License-Identifier: GPL-3.0-only */
#include "avm1.h"
#include <string.h>
#include <stdint.h>

static uint16_t u16(const uint8_t*p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static int16_t s16(const uint8_t*p){return (int16_t)u16(p);}
static size_t slen(const char*s){size_t n=0;if(s)while(s[n])n++;return n;}
static int eqstr(const char*a,const char*b){if(!a||!b)return a==b;while(*a&&*a==*b){a++;b++;}return *a==*b;}
static struct ruffle_avm1_value value(uint8_t type,double number,const char*string){struct ruffle_avm1_value v;v.type=type;v.number=number;v.string=string;return v;}
static struct ruffle_avm1_value num(double n){return value(AVM1_NUMBER,n,0);}
static struct ruffle_avm1_value boolean(int b){return value(AVM1_BOOLEAN,b!=0,0);}
static int truth(struct ruffle_avm1_value v){if(v.type==AVM1_STRING)return v.string&&v.string[0];if(v.type==AVM1_NULL||v.type==AVM1_UNDEFINED)return 0;return v.number!=0;}
static double number(struct ruffle_avm1_value v){
 if(v.type==AVM1_STRING){double n=0;int sign=1;const char*p=v.string;if(!p)return 0;if(*p=='-'){sign=-1;p++;}
  while(*p>='0'&&*p<='9'){n=n*10+(*p-'0');p++;}return n*sign;}
 return v.number;
}
static const char *arena_copy(struct ruffle_avm1*vm,const char*s,size_t n){
 if(n+1u>(size_t)(RUFFLE_AVM1_ARENA-vm->arena_used))return "";
 char*p=vm->arena+vm->arena_used;if(n)memcpy(p,s,n);p[n]=0;vm->arena_used=(uint16_t)(vm->arena_used+n+1);return p;
}
static const char *arena_join(struct ruffle_avm1*vm,const char*a,const char*b){
 size_t na=slen(a),nb=slen(b);if(na+nb+1u>(size_t)(RUFFLE_AVM1_ARENA-vm->arena_used))return "";
 char*p=vm->arena+vm->arena_used;if(na)memcpy(p,a,na);if(nb)memcpy(p+na,b,nb);p[na+nb]=0;vm->arena_used=(uint16_t)(vm->arena_used+na+nb+1);return p;
}
static const char *to_string(struct ruffle_avm1*vm,struct ruffle_avm1_value v){
 char tmp[32];int n=0;int64_t x;
 if(v.type==AVM1_STRING)return v.string?v.string:"";
 if(v.type==AVM1_UNDEFINED)return "undefined";
 if(v.type==AVM1_NULL)return "null";
 if(v.type==AVM1_BOOLEAN)return truth(v)?"true":"false";
 x=(int64_t)number(v);if(number(v)!=(double)x)return "";
 if(x<0){tmp[n++]='-';x=-x;}if(x==0)tmp[n++]='0';
 else{char rev[24];int k=0;while(x&&k<(int)sizeof rev){rev[k++]=(char)('0'+x%10);x/=10;}while(k)tmp[n++]=rev[--k];}
 return arena_copy(vm,tmp,(size_t)n);
}
static int push(struct ruffle_avm1*vm,struct ruffle_avm1_value v){if(vm->sp>=RUFFLE_AVM1_STACK){vm->error=1;return -1;}vm->stack[vm->sp++]=v;return 0;}
static struct ruffle_avm1_value pop(struct ruffle_avm1*vm){struct ruffle_avm1_value v=value(AVM1_UNDEFINED,0,0);if(!vm->sp){vm->error=1;return v;}return vm->stack[--vm->sp];}
static struct ruffle_avm1_value peek(struct ruffle_avm1*vm){return vm->sp?vm->stack[vm->sp-1]:value(AVM1_UNDEFINED,0,0);}
static int setvar(struct ruffle_avm1*vm,const char*name,struct ruffle_avm1_value v){
 unsigned i;for(i=0;i<vm->var_count;i++)if(eqstr(vm->vars[i].name,name)){vm->vars[i].value=v;return 0;}
 if(vm->var_count>=RUFFLE_AVM1_VARS)return -1;i=vm->var_count++;
 {size_t n=slen(name);if(n>=sizeof vm->vars[i].name)n=sizeof vm->vars[i].name-1;memcpy(vm->vars[i].name,name,n);vm->vars[i].name[n]=0;}
 vm->vars[i].value=v;return 0;
}
static struct ruffle_avm1_value getvar(struct ruffle_avm1*vm,const char*name){
 for(unsigned i=0;i<vm->var_count;i++)if(eqstr(vm->vars[i].name,name))return vm->vars[i].value;return value(AVM1_UNDEFINED,0,0);
}
static int read_cstr(const uint8_t*c,size_t n,size_t*at,const char**s){
 size_t begin=*at;while(*at<n&&c[*at])(*at)++;if(*at>=n)return -1;*s=(const char*)c+begin;(*at)++;return 0;
}
static int skip_actions(const uint8_t*c,size_t n,size_t*at,unsigned count){
 while(count--&&*at<n){uint8_t op=c[(*at)++];if(!op)return 0;if(op>=0x80){if(*at+2>n)return -1;uint16_t len=u16(c+*at);*at+=2;if(len>n-*at)return -1;*at+=len;}}
 return 0;
}
void ruffle_avm1_init(struct ruffle_avm1*vm){if(vm)memset(vm,0,sizeof(*vm));}
int ruffle_avm1_execute(struct ruffle_avm1*vm,const uint8_t*c,size_t n){
 size_t at=0;if(!vm||(!c&&n))return -1;
 while(at<n&&vm->instructions<10000&&!vm->error){
  uint8_t op=c[at++];uint16_t len=0;size_t end=at,branch=(size_t)-1;vm->instructions++;
  if(op==0)break;
  if(op>=0x80){if(at+2>n)return -1;len=u16(c+at);at+=2;if(len>n-at)return -1;end=at+len;}
  switch(op){
  case 0x04:vm->frame_delta++;break;
  case 0x05:vm->frame_delta--;break;
  case 0x06:vm->playing=1;vm->stopped=0;break;
  case 0x07:vm->playing=0;vm->stopped=1;break;
  case 0x0a:case 0x0b:case 0x0c:case 0x0d:case 0x0e:case 0x0f:case 0x10:case 0x11:case 0x21:case 0x47:case 0x48:case 0x49:case 0x3f:{
   struct ruffle_avm1_value b=pop(vm),a=pop(vm),r=value(AVM1_UNDEFINED,0,0);
   if(op==0x21||((op==0x0a||op==0x47)&& (a.type==AVM1_STRING||b.type==AVM1_STRING))){r=value(AVM1_STRING,0,arena_join(vm,to_string(vm,a),to_string(vm,b)));}
   else if(op==0x0a||op==0x47)r=num(number(a)+number(b));
   else if(op==0x0b)r=num(number(a)-number(b));
   else if(op==0x0c)r=num(number(a)*number(b));
   else if(op==0x0d)r=num(number(b)==0?0:number(a)/number(b));
   else if(op==0x0e||op==0x49)r=boolean(a.type==AVM1_STRING&&b.type==AVM1_STRING?eqstr(a.string,b.string):number(a)==number(b));
   else if(op==0x0f||op==0x48)r=boolean(number(a)<number(b));
   else if(op==0x10)r=boolean(truth(a)&&truth(b));
   else if(op==0x11)r=boolean(truth(a)||truth(b));
   else if(op==0x3f)r=num(number(b)==0?0:(int64_t)number(a)%(int64_t)number(b));
   if(push(vm,r))return -1;break;}
  case 0x12:{struct ruffle_avm1_value a=pop(vm);if(push(vm,boolean(!truth(a))))return -1;break;}
  case 0x13:{struct ruffle_avm1_value b=pop(vm),a=pop(vm);if(push(vm,boolean(eqstr(to_string(vm,a),to_string(vm,b)))))return -1;break;}
  case 0x14:{struct ruffle_avm1_value a=pop(vm);if(push(vm,num((double)slen(to_string(vm,a)))))return -1;break;}
  case 0x15:{struct ruffle_avm1_value count=pop(vm),index=pop(vm),str=pop(vm);const char*s=to_string(vm,str);size_t start=(size_t)(number(index)>0?number(index)-1:0),amount=(size_t)(number(count)>0?number(count):0),length=slen(s);if(start>length)start=length;if(amount>length-start)amount=length-start;if(push(vm,value(AVM1_STRING,0,arena_copy(vm,s+start,amount))))return -1;break;}
  case 0x18:{struct ruffle_avm1_value a=pop(vm);if(push(vm,num((int32_t)number(a))))return -1;break;}
  case 0x1c:{struct ruffle_avm1_value a=pop(vm);if(push(vm,getvar(vm,to_string(vm,a))))return -1;break;}
  case 0x1d:case 0x3c:{struct ruffle_avm1_value name=pop(vm),v=pop(vm);if(setvar(vm,to_string(vm,name),v))return -1;break;}
  case 0x30:{uint32_t limit=(uint32_t)number(pop(vm));if(push(vm,num(limit?((vm->instructions*1103515245u+12345u)>>8)%limit:0)))return -1;break;}
  case 0x34:if(push(vm,num(vm->instructions*10u)))return -1;break;
  case 0x50:{struct ruffle_avm1_value a=pop(vm);if(push(vm,num(number(a)+1)))return -1;break;}
  case 0x51:{struct ruffle_avm1_value a=pop(vm);if(push(vm,num(number(a)-1)))return -1;break;}
  case 0x52:(void)pop(vm);break;
  case 0x88:{
   uint16_t count;size_t p=at;if(len<2)return -1;count=u16(c+p);p+=2;vm->constant_count=0;
   for(unsigned i=0;i<count&&i<RUFFLE_AVM1_CONSTS;i++){const char*s;if(read_cstr(c,end,&p,&s))return -1;vm->constants[vm->constant_count++]=s;}break;}
  case 0x8a:if(len>=3){unsigned skip=u16(c+at);if(skip>0&&skip_actions(c,n,&end,c[at+2]))return -1;}break;
  case 0x8d:if(len>=1){(void)pop(vm);if(c[at]&&skip_actions(c,n,&end,c[at]))return -1;}break;
  case 0x96:{
   size_t p=at;while(p<end){uint8_t type=c[p++];struct ruffle_avm1_value x=value(AVM1_UNDEFINED,0,0);
    if(type==0){const char*s;if(read_cstr(c,end,&p,&s))return -1;x=value(AVM1_STRING,0,s);}
    else if(type==1){union{uint32_t u;float f;}v;if(p+4>end)return -1;v.u=(uint32_t)c[p]|((uint32_t)c[p+1]<<8)|((uint32_t)c[p+2]<<16)|((uint32_t)c[p+3]<<24);p+=4;x=num(v.f);}
    else if(type==2)x=value(AVM1_NULL,0,0);
    else if(type==3)x=value(AVM1_UNDEFINED,0,0);
    else if(type==4){if(p>=end)return -1;p++;x=value(AVM1_UNDEFINED,0,0);}
    else if(type==5){if(p>=end)return -1;x=boolean(c[p++]!=0);}
    else if(type==6){if(p+8>end)return -1;p+=8;x=num(0);}
    else if(type==7){if(p+4>end)return -1;x=num((int32_t)((uint32_t)c[p]|((uint32_t)c[p+1]<<8)|((uint32_t)c[p+2]<<16)|((uint32_t)c[p+3]<<24)));p+=4;}
    else if(type==8){if(p>=end)return -1;unsigned index=c[p++];x=value(AVM1_STRING,0,index<vm->constant_count?vm->constants[index]:"");}
    else if(type==9){if(p+2>end)return -1;unsigned index=u16(c+p);p+=2;x=value(AVM1_STRING,0,index<vm->constant_count?vm->constants[index]:"");}
    else return -1;
    if(push(vm,x))return -1;
   }break;}
  case 0x99:case 0x9d:{
   if(len<2)return -1;int take=op==0x99?1:truth(pop(vm));int16_t offset=s16(c+at);
   if(take){long target=(long)end+offset;if(target<0||(size_t)target>n)return -1;branch=(size_t)target;}break;}
  case 0x81:if(len>=2)vm->frame_delta=(int)u16(c+at);break;
  case 0x17:(void)pop(vm);break;
  case 0x4a:{struct ruffle_avm1_value a=pop(vm);if(push(vm,num(number(a))))return -1;break;}
  case 0x4b:{struct ruffle_avm1_value a=pop(vm);if(push(vm,value(AVM1_STRING,0,to_string(vm,a))))return -1;break;}
  case 0x4c:if(push(vm,peek(vm)))return -1;break;
  case 0x4d:{if(vm->sp<2)return -1;struct ruffle_avm1_value a=vm->stack[vm->sp-1];vm->stack[vm->sp-1]=vm->stack[vm->sp-2];vm->stack[vm->sp-2]=a;break;}
  default:break;
  }
  if(op>=0x80)at=branch!=(size_t)-1?branch:end;
 }
 return vm->error?-1:0;
}
