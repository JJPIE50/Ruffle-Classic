/* SPDX-License-Identifier: GPL-3.0-only */
#include "avm1.h"
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <float.h>
#include <math.h>

static uint16_t u16(const uint8_t*p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static int16_t s16(const uint8_t*p){return (int16_t)u16(p);}
static size_t slen(const char*s){size_t n=0;if(s)while(s[n])n++;return n;}
static int eqstr(const char*a,const char*b){if(!a||!b)return a==b;while(*a&&*a==*b){a++;b++;}return *a==*b;}
static struct ruffle_avm1_value value(uint8_t type,double number,const char*string){struct ruffle_avm1_value v;v.type=type;v.number=number;v.string=string;return v;}
static struct ruffle_avm1_value num(double n){return value(AVM1_NUMBER,n,0);}
static struct ruffle_avm1_value boolean(int b){return value(AVM1_BOOLEAN,b!=0,0);}
static int truth(struct ruffle_avm1_value v){if(v.type==AVM1_STRING)return v.string&&v.string[0];if(v.type==AVM1_NULL||v.type==AVM1_UNDEFINED)return 0;return v.number!=0;}
static double number(struct ruffle_avm1_value v){
 if(v.type==AVM1_STRING){
  const char*p=v.string;double n=0.0,scale=0.1;int sign=1,have=0,decimal=0;
  if(!p)return 0.0;while(*p==' '||*p=='\t'||*p=='\n')p++;
  if(*p=='-'){sign=-1;p++;}else if(*p=='+')p++;
  while(*p){
   if(*p>='0'&&*p<='9'){have=1;if(decimal){n+=(*p-'0')*scale;scale*=0.1;}else n=n*10.0+(*p-'0');p++;continue;}
   if(*p=='.'&&!decimal){decimal=1;p++;continue;}break;
  }
  while(*p==' '||*p=='\t'||*p=='\n')p++;
  return (*p||!have)?0.0:n*sign;
 }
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
 if(v.type==AVM1_OBJECT)return "[object Object]";
 if(v.type==AVM1_ARRAY)return "";
 x=(int64_t)number(v);if(number(v)!=(double)x)return "";
 if(x<0){tmp[n++]='-';x=-x;}if(x==0)tmp[n++]='0';
 else{char rev[24];int k=0;while(x&&k<(int)sizeof rev){rev[k++]=(char)('0'+x%10);x/=10;}while(k)tmp[n++]=rev[--k];}
 return arena_copy(vm,tmp,(size_t)n);
}
static int push(struct ruffle_avm1*vm,struct ruffle_avm1_value v){if(vm->sp>=RUFFLE_AVM1_STACK){vm->error=1;return -1;}vm->stack[vm->sp++]=v;return 0;}
static struct ruffle_avm1_value pop(struct ruffle_avm1*vm){struct ruffle_avm1_value v=value(AVM1_UNDEFINED,0,0);if(!vm->sp){vm->error=1;return v;}return vm->stack[--vm->sp];}
static struct ruffle_avm1_value peek(struct ruffle_avm1*vm){return vm->sp?vm->stack[vm->sp-1]:value(AVM1_UNDEFINED,0,0);}
static int copy_name(char*dst,size_t cap,const char*src){
 size_t n=slen(src);if(!cap)return -1;if(n>=cap)n=cap-1;memcpy(dst,src,n);dst[n]=0;return 0;
}
static int setvar(struct ruffle_avm1*vm,const char*name,struct ruffle_avm1_value v){
 for(unsigned f=vm->frame_count;f>0;f--){
  struct ruffle_avm1_scope*scope=&vm->frames[f-1];
  for(unsigned i=0;i<scope->var_count;i++)if(eqstr(scope->vars[i].name,name)){scope->vars[i].value=v;return 0;}
 }
 for(unsigned i=0;i<vm->var_count;i++)if(eqstr(vm->vars[i].name,name)){vm->vars[i].value=v;return 0;}
 if(vm->var_count>=RUFFLE_AVM1_VARS)return -1;
 {struct ruffle_avm1_var*vptr=&vm->vars[vm->var_count++];copy_name(vptr->name,sizeof vptr->name,name);vptr->value=v;}
 return 0;
}
static int define_local(struct ruffle_avm1*vm,const char*name,struct ruffle_avm1_value v){
 if(!vm->frame_count)return setvar(vm,name,v);
 {
  struct ruffle_avm1_scope*scope=&vm->frames[vm->frame_count-1];
  for(unsigned i=0;i<scope->var_count;i++)if(eqstr(scope->vars[i].name,name)){scope->vars[i].value=v;return 0;}
  if(scope->var_count>=RUFFLE_AVM1_LOCALS)return -1;
  {struct ruffle_avm1_var*vptr=&scope->vars[scope->var_count++];copy_name(vptr->name,sizeof vptr->name,name);vptr->value=v;}
 }
 return 0;
}
static struct ruffle_avm1_value getvar(struct ruffle_avm1*vm,const char*name){
 for(unsigned f=vm->frame_count;f>0;f--){
  struct ruffle_avm1_scope*scope=&vm->frames[f-1];
  for(unsigned i=0;i<scope->var_count;i++)if(eqstr(scope->vars[i].name,name))return scope->vars[i].value;
 }
 for(unsigned i=0;i<vm->var_count;i++)if(eqstr(vm->vars[i].name,name))return vm->vars[i].value;
 return value(AVM1_UNDEFINED,0,0);
}
static int read_cstr(const uint8_t*c,size_t n,size_t*at,const char**s){
 size_t begin=*at;while(*at<n&&c[*at])(*at)++;if(*at>=n)return -1;*s=(const char*)c+begin;(*at)++;return 0;
}
static int skip_actions(const uint8_t*c,size_t n,size_t*at,unsigned count){
 while(count--&&*at<n){uint8_t op=c[(*at)++];if(!op)return 0;if(op>=0x80){if(*at+2>n)return -1;uint16_t len=u16(c+*at);*at+=2;if(len>n-*at)return -1;*at+=len;}}
 return 0;
}
static struct ruffle_avm1_object *object_at(struct ruffle_avm1*vm,struct ruffle_avm1_value v)
{
 unsigned i;if(v.type!=AVM1_OBJECT&&v.type!=AVM1_ARRAY)return 0;
 i=(unsigned)v.number;if(!i||i>RUFFLE_AVM1_OBJECTS)return 0;
 return vm->objects[i-1].used?&vm->objects[i-1]:0;
}
static struct ruffle_avm1_value object_value(struct ruffle_avm1*vm,int array,const char*class_name)
{
 for(unsigned i=0;i<RUFFLE_AVM1_OBJECTS;i++)if(!vm->objects[i].used){
  struct ruffle_avm1_object*o=&vm->objects[i];memset(o,0,sizeof(*o));o->used=1;o->is_array=(uint8_t)array;
  if(class_name){size_t n=slen(class_name);if(n>=sizeof o->class_name)n=sizeof o->class_name-1;memcpy(o->class_name,class_name,n);o->class_name[n]=0;}
  return value(array?AVM1_ARRAY:AVM1_OBJECT,(double)(i+1),0);
 }
 vm->error=1;return value(AVM1_UNDEFINED,0,0);
}
static int array_index(const char*s,unsigned*out)
{
 unsigned v=0;if(!s||!*s)return 0;
 for(;*s;s++){if(*s<'0'||*s>'9')return 0;v=v*10u+(unsigned)(*s-'0');if(v>=RUFFLE_AVM1_ARRAY_ITEMS)return 0;}
 *out=v;return 1;
}
static struct ruffle_avm1_value getmember(struct ruffle_avm1*vm,struct ruffle_avm1_value obj,const char*name)
{
 struct ruffle_avm1_object*o=object_at(vm,obj);unsigned idx;
 if(obj.type==AVM1_STRING&&eqstr(name,"length"))return num((double)slen(obj.string?obj.string:""));
 if(!o)return value(AVM1_UNDEFINED,0,0);
 if(o->is_array){
  if(eqstr(name,"length"))return num(o->item_count);
  if(array_index(name,&idx)&&idx<o->item_count)return o->items[idx];
 }
 for(unsigned i=0;i<o->property_count;i++)if(eqstr(o->properties[i].name,name))return o->properties[i].value;
 return value(AVM1_UNDEFINED,0,0);
}
static int setmember(struct ruffle_avm1*vm,struct ruffle_avm1_value obj,const char*name,struct ruffle_avm1_value v)
{
 struct ruffle_avm1_object*o=object_at(vm,obj);unsigned idx;
 if(!o||!name)return -1;
 if(o->is_array&&eqstr(name,"length")){
  unsigned length=(unsigned)number(v);if(length>RUFFLE_AVM1_ARRAY_ITEMS)return -1;
  while(o->item_count<length)o->items[o->item_count++]=value(AVM1_UNDEFINED,0,0);
  o->item_count=(uint16_t)length;return 0;
 }
 if(o->is_array&&array_index(name,&idx)){
  if(idx>=o->item_count){for(unsigned i=o->item_count;i<=idx;i++)o->items[i]=value(AVM1_UNDEFINED,0,0);o->item_count=(uint16_t)(idx+1);}
  o->items[idx]=v;return 0;
 }
 for(unsigned i=0;i<o->property_count;i++)if(eqstr(o->properties[i].name,name)){o->properties[i].value=v;return 0;}
 if(o->property_count>=RUFFLE_AVM1_PROPS)return -1;
 {struct ruffle_avm1_property*p=&o->properties[o->property_count++];size_t n=slen(name);if(n>=sizeof p->name)n=sizeof p->name-1;memcpy(p->name,name,n);p->name[n]=0;p->value=v;}
 return 0;
}
static int same_value(struct ruffle_avm1_value a,struct ruffle_avm1_value b)
{
 if(a.type!=b.type)return 0;
 if(a.type==AVM1_STRING)return eqstr(a.string,b.string);
 if(a.type==AVM1_OBJECT||a.type==AVM1_ARRAY)return a.number==b.number;
 return a.number==b.number;
}
static int execute_internal(struct ruffle_avm1*vm,const uint8_t*c,size_t n,unsigned depth);
static int call_function(struct ruffle_avm1*vm,unsigned index,const struct ruffle_avm1_value*args,unsigned argc,unsigned depth){
 struct ruffle_avm1_function*fn;struct ruffle_avm1_value saved_return,result;uint16_t saved_sp;int status;
 if(index>=vm->function_count||depth>=8||vm->frame_count>=RUFFLE_AVM1_FRAMES)return -1;
 fn=&vm->functions[index];saved_sp=vm->sp;saved_return=vm->return_value;
 memset(&vm->frames[vm->frame_count],0,sizeof(vm->frames[vm->frame_count]));
 vm->frame_count++;
 for(unsigned i=0;i<fn->parameter_count;i++){
  struct ruffle_avm1_value arg=i<argc?args[i]:value(AVM1_UNDEFINED,0,0);
  if(define_local(vm,fn->parameters[i],arg))return -1;
 }
 vm->sp=0;vm->return_value=value(AVM1_UNDEFINED,0,0);
 status=execute_internal(vm,fn->code,fn->code_size,depth+1);
 result=vm->return_value;vm->frame_count--;vm->sp=saved_sp;vm->return_value=saved_return;
 if(status<0)return status;
 return push(vm,result);
}
static int store_function(struct ruffle_avm1*vm,const char*name,const char**params,unsigned param_count,
 const uint8_t*code,size_t code_size){
 unsigned index;
 struct ruffle_avm1_function*fn;
 if(vm->function_count>=RUFFLE_AVM1_FUNCTIONS||code_size>65535u)return -1;
 index=vm->function_count++;fn=&vm->functions[index];memset(fn,0,sizeof(*fn));
 copy_name(fn->name,sizeof fn->name,name);
 fn->parameter_count=(uint8_t)(param_count>RUFFLE_AVM1_PARAMS?RUFFLE_AVM1_PARAMS:param_count);
 for(unsigned i=0;i<fn->parameter_count;i++)copy_name(fn->parameters[i],sizeof fn->parameters[i],params[i]);
 fn->code=code;fn->code_size=(uint16_t)code_size;
 if(name&&name[0])return setvar(vm,name,value(AVM1_FUNCTION,index+1u,0));
 return push(vm,value(AVM1_FUNCTION,index+1u,0));
}
static struct ruffle_avm1_value call_builtin(struct ruffle_avm1*vm,int id,const struct ruffle_avm1_value*args,unsigned argc){
 struct ruffle_avm1_value a=argc?args[0]:value(AVM1_UNDEFINED,0,0);
 if(id==-2){const char*s=to_string(vm,a);copy_name(vm->last_trace,sizeof vm->last_trace,s);return value(AVM1_UNDEFINED,0,0);}
 if(id==-3)return num((double)vm->elapsed_ms);
 if(id==-4){
  uint32_t r=(vm->instructions*1664525u+1013904223u);
  uint32_t limit=(uint32_t)number(a);
  return num(limit?(double)(r%limit):(double)(r&0x7fffffffu));
 }
 if(id==-5){
  const char*s=to_string(vm,a);unsigned radix=argc>1?(unsigned)number(args[1]):10u;int sign=1,have=0;double result=0;
  if(radix==0)radix=10;if(radix<2||radix>36)return num(0);
  while(*s==' '||*s=='\t'||*s=='\n')s++;
  if(*s=='-'){sign=-1;s++;}else if(*s=='+')s++;
  if(radix==16&&s[0]=='0'&&(s[1]=='x'||s[1]=='X'))s+=2;
  while(*s){
   unsigned d;
   if(*s>='0'&&*s<='9')d=(unsigned)(*s-'0');
   else if(*s>='a'&&*s<='z')d=(unsigned)(*s-'a')+10u;
   else if(*s>='A'&&*s<='Z')d=(unsigned)(*s-'A')+10u;
   else break;
   if(d>=radix)break;have=1;result=result*radix+d;s++;
  }
  return num(have?result*sign:0);
 }
 if(id==-6)return boolean(a.type==AVM1_UNDEFINED||(a.type==AVM1_STRING&&!a.string)||number(a)!=number(a));
 if(id==-7)return num(number(a));
 if(id==-8)return value(AVM1_STRING,0,to_string(vm,a));
 if(id==-9)return boolean(truth(a));
 if(id==-12||id==-14){
  unsigned function=RUFFLE_AVM1_FUNCTIONS;
  if(argc<2)return num(0);
  if(args[0].type==AVM1_FUNCTION){
   unsigned index=(unsigned)number(args[0]);
   if(index&&index<=vm->function_count)function=index-1u;
  }else{
   const char*name=to_string(vm,args[0]);
   for(unsigned i=0;i<vm->function_count;i++)
    if(eqstr(vm->functions[i].name,name)){function=i;break;}
  }
  if(function>=vm->function_count)return num(0);
  for(unsigned i=0;i<RUFFLE_AVM1_TIMERS;i++)if(!vm->timers[i].active){
   struct ruffle_avm1_timer*t=&vm->timers[i];
   memset(t,0,sizeof(*t));t->active=1;t->repeat=(uint8_t)(id==-12);
   t->function_index=(uint8_t)function;
   t->delay=(uint32_t)number(args[1]);if(!t->delay)t->delay=1;
   t->argument_count=(uint8_t)(argc>2?(argc-2u>RUFFLE_AVM1_PARAMS?RUFFLE_AVM1_PARAMS:argc-2u):0u);
   for(unsigned j=0;j<t->argument_count;j++)t->arguments[j]=args[j+2u];
   t->id=++vm->next_timer_id;if(!t->id)t->id=++vm->next_timer_id;
   return num(t->id);
  }
  return num(0);
 }
 if(id==-13||id==-15){
  uint32_t timer_id=(uint32_t)number(a);
  for(unsigned i=0;i<RUFFLE_AVM1_TIMERS;i++)
   if(vm->timers[i].active&&vm->timers[i].id==timer_id)vm->timers[i].active=0;
  return value(AVM1_UNDEFINED,0,0);
 }
 if(id==-10){
  const char *text=to_string(vm,a);char *end=0;double parsed=strtod(text,&end);
  return num(end&&end!=text?parsed:NAN);
 }
 if(id==-11){
  double n=number(a);
  return boolean(n==n&&n<=DBL_MAX&&n>=-DBL_MAX);
 }
 return value(AVM1_UNDEFINED,0,0);
}
static int function_index(struct ruffle_avm1*vm,struct ruffle_avm1_value name){
 if(name.type==AVM1_FUNCTION){unsigned n=(unsigned)name.number;return n&&n<=vm->function_count?(int)n-1:-1;}
 for(unsigned i=0;i<vm->function_count;i++)if(eqstr(vm->functions[i].name,to_string(vm,name)))return (int)i;
 {
  const char*s=to_string(vm,name);
  if(eqstr(s,"trace"))return -2;if(eqstr(s,"getTimer"))return -3;
  if(eqstr(s,"random"))return -4;if(eqstr(s,"parseInt"))return -5;
  if(eqstr(s,"isNaN"))return -6;if(eqstr(s,"Number"))return -7;
  if(eqstr(s,"String"))return -8;if(eqstr(s,"Boolean"))return -9;
  if(eqstr(s,"parseFloat"))return -10;if(eqstr(s,"isFinite"))return -11;
  if(eqstr(s,"setInterval"))return -12;if(eqstr(s,"clearInterval"))return -13;
  if(eqstr(s,"setTimeout"))return -14;if(eqstr(s,"clearTimeout"))return -15;
 }
 return -1;
}
static int execute_internal(struct ruffle_avm1*vm,const uint8_t*c,size_t n,unsigned depth)
{
 size_t at=0;if(!vm||(!c&&n)||depth>8)return -1;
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
   if(op==0x21||((op==0x0a||op==0x47)&&(a.type==AVM1_STRING||b.type==AVM1_STRING)))r=value(AVM1_STRING,0,arena_join(vm,to_string(vm,a),to_string(vm,b)));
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
  case 0x17:(void)pop(vm);break;
  case 0x18:{struct ruffle_avm1_value a=pop(vm);if(push(vm,num((int32_t)number(a))))return -1;break;}
  case 0x1c:{struct ruffle_avm1_value a=pop(vm);if(push(vm,getvar(vm,to_string(vm,a))))return -1;break;}
  case 0x1d:{struct ruffle_avm1_value name=pop(vm),v=pop(vm);if(setvar(vm,to_string(vm,name),v))return -1;break;}
  case 0x3c:{struct ruffle_avm1_value name=pop(vm),v=pop(vm);if(define_local(vm,to_string(vm,name),v))return -1;break;}
  case 0x22:{struct ruffle_avm1_value prop=pop(vm),target=pop(vm);if(push(vm,getmember(vm,target,to_string(vm,prop))))return -1;break;}
  case 0x23:{struct ruffle_avm1_value prop=pop(vm),target=pop(vm),v=pop(vm);if(setmember(vm,target,to_string(vm,prop),v))vm->error=1;break;}
  case 0x26:{struct ruffle_avm1_value a=pop(vm);const char*s=to_string(vm,a);size_t z=slen(s);if(z>=sizeof vm->last_trace)z=sizeof vm->last_trace-1;memcpy(vm->last_trace,s,z);vm->last_trace[z]=0;break;}
  case 0x30:{uint32_t limit=(uint32_t)number(pop(vm));if(push(vm,num(limit?((vm->instructions*1103515245u+12345u)>>8)%limit:0)))return -1;break;}
  case 0x34:if(push(vm,num(vm->instructions*10u)))return -1;break;
  case 0x3a:case 0x3b:{struct ruffle_avm1_value prop=pop(vm),target=value(AVM1_UNDEFINED,0,0);if(op==0x3b){const char*s=to_string(vm,prop);target=getvar(vm,s);if(setvar(vm,s,value(AVM1_UNDEFINED,0,0)))return -1;}else{target=pop(vm);(void)prop;}if(push(vm,boolean(target.type!=AVM1_UNDEFINED)))return -1;break;}
  case 0x40:{
   struct ruffle_avm1_value classv=pop(vm),argc_value=pop(vm);
   unsigned argc=(unsigned)number(argc_value);
   struct ruffle_avm1_value obj;
   struct ruffle_avm1_object *o;
   if(argc>RUFFLE_AVM1_ARRAY_ITEMS)return -1;
   obj=object_value(vm,eqstr(to_string(vm,classv),"Array"),to_string(vm,classv));
   o=object_at(vm,obj);if(!o)return -1;
   if(o->is_array){for(unsigned i=argc;i>0;i--)o->items[i-1]=pop(vm);o->item_count=(uint16_t)argc;}
   else for(unsigned i=0;i<argc;i++)(void)pop(vm);
   if(push(vm,obj))return -1;break;
  }
  case 0x41:{struct ruffle_avm1_value name=pop(vm);if(define_local(vm,to_string(vm,name),value(AVM1_UNDEFINED,0,0)))return -1;break;}
  case 0x3d:{
   struct ruffle_avm1_value name=pop(vm),count_value=pop(vm),args[RUFFLE_AVM1_STACK];
   unsigned argc=(unsigned)number(count_value);int index;
   if(argc>RUFFLE_AVM1_STACK||vm->sp<argc)return -1;
   for(unsigned i=argc;i>0;i--)args[i-1]=pop(vm);
   index=function_index(vm,name);
   if(index<=-2){if(push(vm,call_builtin(vm,index,args,argc)))return -1;}
   else if(index<0){if(push(vm,value(AVM1_UNDEFINED,0,0)))return -1;}
   else if(call_function(vm,(unsigned)index,args,argc,depth))return -1;
   break;
  }
  case 0x3e:{vm->return_value=vm->sp?pop(vm):value(AVM1_UNDEFINED,0,0);return 1;}
  case 0x42:{
   struct ruffle_avm1_value cv=pop(vm);unsigned count=(unsigned)number(cv);if(count>RUFFLE_AVM1_ARRAY_ITEMS)return -1;
   struct ruffle_avm1_value arr=object_value(vm,1,"Array");struct ruffle_avm1_object*o=object_at(vm,arr);if(!o)return -1;
   for(unsigned i=count;i>0;i--)o->items[i-1]=pop(vm);o->item_count=(uint16_t)count;if(push(vm,arr))return -1;break;}
  case 0x43:{
   struct ruffle_avm1_value cv=pop(vm);unsigned count=(unsigned)number(cv);if(count>RUFFLE_AVM1_PROPS)return -1;
   struct ruffle_avm1_value obj=object_value(vm,0,"Object");for(unsigned i=0;i<count;i++){struct ruffle_avm1_value val=pop(vm),key=pop(vm);if(setmember(vm,obj,to_string(vm,key),val))return -1;}if(push(vm,obj))return -1;break;}
  case 0x44:{
   struct ruffle_avm1_value a=pop(vm);const char*type=a.type==AVM1_NUMBER?"number":a.type==AVM1_BOOLEAN?"boolean":a.type==AVM1_STRING?"string":(a.type==AVM1_OBJECT||a.type==AVM1_ARRAY)?"object":a.type==AVM1_NULL?"object":"undefined";
   if(push(vm,value(AVM1_STRING,0,type)))return -1;break;}
  case 0x4a:{struct ruffle_avm1_value a=pop(vm);if(push(vm,num(number(a))))return -1;break;}
  case 0x4b:{struct ruffle_avm1_value a=pop(vm);if(push(vm,value(AVM1_STRING,0,to_string(vm,a))))return -1;break;}
  case 0x4c:if(push(vm,peek(vm)))return -1;break;
  case 0x4d:{if(vm->sp<2)return -1;struct ruffle_avm1_value a=vm->stack[vm->sp-1];vm->stack[vm->sp-1]=vm->stack[vm->sp-2];vm->stack[vm->sp-2]=a;break;}
  case 0x4e:{struct ruffle_avm1_value name=pop(vm),obj=pop(vm);if(push(vm,getmember(vm,obj,to_string(vm,name))))return -1;break;}
  case 0x4f:{struct ruffle_avm1_value val=pop(vm),name=pop(vm),obj=pop(vm);if(setmember(vm,obj,to_string(vm,name),val))return -1;break;}
  case 0x50:{struct ruffle_avm1_value a=pop(vm);if(push(vm,num(number(a)+1)))return -1;break;}
  case 0x51:{struct ruffle_avm1_value a=pop(vm);if(push(vm,num(number(a)-1)))return -1;break;}
  case 0x52:{
   struct ruffle_avm1_value name=pop(vm),obj=pop(vm),countv=pop(vm),args[RUFFLE_AVM1_STACK];
   unsigned argc=(unsigned)number(countv);const char*method=to_string(vm,name);struct ruffle_avm1_object*o=object_at(vm,obj);
   if(argc>RUFFLE_AVM1_STACK||vm->sp<argc)return -1;
   for(unsigned i=argc;i>0;i--)args[i-1]=pop(vm);
   if(o&&eqstr(o->class_name,"Math")){
    double a=argc?number(args[0]):0,b=argc>1?number(args[1]):0,result=0;
    if(eqstr(method,"abs"))result=a<0?-a:a;
    else if(eqstr(method,"floor"))result=a<0?(double)(int64_t)a-(a!=(double)(int64_t)a?1:0):(double)(int64_t)a;
    else if(eqstr(method,"ceil"))result=a>0?(double)(int64_t)a+(a!=(double)(int64_t)a?1:0):(double)(int64_t)a;
    else if(eqstr(method,"round")){double v=a+0.5;result=v<0?(double)(int64_t)v-(v!=(double)(int64_t)v?1:0):(double)(int64_t)v;}
    else if(eqstr(method,"min")){result=a;for(unsigned i=1;i<argc;i++)if(number(args[i])<result)result=number(args[i]);}
    else if(eqstr(method,"max")){result=a;for(unsigned i=1;i<argc;i++)if(number(args[i])>result)result=number(args[i]);}
    else if(eqstr(method,"sqrt")){if(a<0)result=0;else{double x=a>1?a:1;for(unsigned i=0;i<20;i++)x=(x+a/x)*0.5;result=x;}}
    else if(eqstr(method,"pow")){int exp=(int)b;double x=1,base=a;unsigned e=(unsigned)(exp<0?-exp:exp);if(e>64)return -1;while(e){if(e&1u)x*=base;base*=base;e>>=1;}result=exp<0?(x?1.0/x:0):x;}
    else if(eqstr(method,"random")){uint32_t r=vm->instructions*1664525u+1013904223u;result=(double)(r&0x00ffffffu)/16777216.0;}
    else if(eqstr(method,"PI"))result=3.141592653589793;
    else return push(vm,value(AVM1_UNDEFINED,0,0));
    if(push(vm,num(result)))return -1;
   }else if(o&&o->is_array){
    if(eqstr(method,"push")){
     for(unsigned i=0;i<argc;i++){if(o->item_count>=RUFFLE_AVM1_ARRAY_ITEMS)return -1;o->items[o->item_count++]=args[i];}
     if(push(vm,num(o->item_count)))return -1;
    }else if(eqstr(method,"pop")){
     struct ruffle_avm1_value result=value(AVM1_UNDEFINED,0,0);if(o->item_count)result=o->items[--o->item_count];if(push(vm,result))return -1;
    }else if(eqstr(method,"shift")){
     struct ruffle_avm1_value result=value(AVM1_UNDEFINED,0,0);
     if(o->item_count){result=o->items[0];for(unsigned i=1;i<o->item_count;i++)o->items[i-1]=o->items[i];o->item_count--;}
     if(push(vm,result))return -1;
    }else if(eqstr(method,"unshift")){
     if(argc+o->item_count>RUFFLE_AVM1_ARRAY_ITEMS)return -1;
     for(unsigned i=o->item_count;i>0;i--)o->items[i+argc-1]=o->items[i-1];
     for(unsigned i=0;i<argc;i++)o->items[i]=args[i];o->item_count=(uint16_t)(o->item_count+argc);
     if(push(vm,num(o->item_count)))return -1;
    }else if(eqstr(method,"reverse")){
     for(unsigned i=0;i<o->item_count/2;i++){struct ruffle_avm1_value t=o->items[i];o->items[i]=o->items[o->item_count-1-i];o->items[o->item_count-1-i]=t;}
     if(push(vm,obj))return -1;
    }else if(eqstr(method,"join")||eqstr(method,"toString")||eqstr(method,"toLocaleString")){
     const char*separator=eqstr(method,"join")?(argc?to_string(vm,args[0]):","):",";char tmp[RUFFLE_AVM1_ARENA];size_t used=0;
     for(unsigned i=0;i<o->item_count;i++){const char*part=to_string(vm,o->items[i]);size_t ns=slen(part),nd=i?slen(separator):0;if(nd+ns>=sizeof(tmp)-used)break;if(nd){memcpy(tmp+used,separator,nd);used+=nd;}if(ns){memcpy(tmp+used,part,ns);used+=ns;}}
     if(push(vm,value(AVM1_STRING,0,arena_copy(vm,tmp,used))))return -1;
    }else if(eqstr(method,"indexOf")){
     int found=-1;struct ruffle_avm1_value needle=argc?args[0]:value(AVM1_UNDEFINED,0,0);
     for(unsigned i=argc>1?(unsigned)number(args[1]):0;i<o->item_count;i++)if(same_value(o->items[i],needle)){found=(int)i;break;}
     if(push(vm,num(found)))return -1;
    }else if(push(vm,value(AVM1_UNDEFINED,0,0)))return -1;
   }else if(obj.type==AVM1_STRING){
    const char*str=obj.string?obj.string:"";size_t length=slen(str);
    if(eqstr(method,"charAt")||eqstr(method,"charCodeAt")){
     long at=argc?(long)number(args[0]):0;struct ruffle_avm1_value result=value(AVM1_STRING,0,"");
     if(at>=0&&(size_t)at<length){if(eqstr(method,"charAt"))result=value(AVM1_STRING,0,arena_copy(vm,str+(size_t)at,1));else result=num((unsigned char)str[at]);}
     else if(eqstr(method,"charCodeAt"))result=num(0.0/0.0);
     if(push(vm,result))return -1;
    }else if(eqstr(method,"indexOf")||eqstr(method,"lastIndexOf")){
     const char*needle=argc?to_string(vm,args[0]):"";long start=argc>1?(long)number(args[1]):(long)length,found=-1;
     if(start<0)start=0;if((size_t)start>length)start=(long)length;
     if(eqstr(method,"indexOf")){const char*p=strstr(str+(size_t)start,needle);if(p)found=(long)(p-str);}
     else{size_t nn=slen(needle),limit=(size_t)start;if(limit+nn>length)limit=length>=nn?length-nn:0;for(size_t i=0;i<=limit&&i+nn<=length;i++)if(!memcmp(str+i,needle,nn))found=(long)i;}
     if(push(vm,num(found)))return -1;
    }else if(eqstr(method,"substring")||eqstr(method,"substr")||eqstr(method,"slice")){
     long start=argc?(long)number(args[0]):0,end=(long)length;
     if(eqstr(method,"substr")){long amount=argc>1?(long)number(args[1]):(long)length;if(start<0)start=(long)length+start;if(start<0)start=0;if((size_t)start>length)start=(long)length;end=start+(amount>0?amount:0);}
     else{if(start<0)start=(long)length+start;if(start<0)start=0;if((size_t)start>length)start=(long)length;if(argc>1)end=(long)number(args[1]);if(end<0&&!eqstr(method,"substring"))end=(long)length+end;if(end<0)end=0;if((size_t)end>length)end=(long)length;if(eqstr(method,"substring")&&end<start){long tmp=start;start=end;end=tmp;}}
     if(end<start)end=start;if(push(vm,value(AVM1_STRING,0,arena_copy(vm,str+(size_t)start,(size_t)(end-start)))))return -1;
    }else if(eqstr(method,"toLowerCase")||eqstr(method,"toUpperCase")){
     char tmp[RUFFLE_AVM1_ARENA];size_t n=length<sizeof(tmp)-1?length:sizeof(tmp)-1;
     for(size_t i=0;i<n;i++){unsigned char ch=(unsigned char)str[i];if(eqstr(method,"toLowerCase")&&ch>='A'&&ch<='Z')ch=(unsigned char)(ch+32);if(eqstr(method,"toUpperCase")&&ch>='a'&&ch<='z')ch=(unsigned char)(ch-32);tmp[i]=(char)ch;}
     if(push(vm,value(AVM1_STRING,0,arena_copy(vm,tmp,n))))return -1;
    }else if(eqstr(method,"concat")){const char*other=argc?to_string(vm,args[0]):"";if(push(vm,value(AVM1_STRING,0,arena_join(vm,str,other))))return -1;}
    else if(eqstr(method,"toString")||eqstr(method,"valueOf")){if(push(vm,obj))return -1;}
    else if(push(vm,value(AVM1_UNDEFINED,0,0)))return -1;
   }else if(eqstr(method,"toString")){if(push(vm,value(AVM1_STRING,0,to_string(vm,obj))))return -1;}
   else if(eqstr(method,"valueOf")){if(push(vm,obj))return -1;}
   else if(push(vm,value(AVM1_UNDEFINED,0,0)))return -1;
   break;}  case 0x54:{struct ruffle_avm1_value classv=pop(vm),obj=pop(vm);if(push(vm,boolean((obj.type==AVM1_ARRAY&&eqstr(to_string(vm,classv),"Array"))||(obj.type==AVM1_OBJECT&&eqstr(to_string(vm,classv),"Object")))))return -1;break;}
  case 0x60:case 0x61:case 0x62:case 0x63:case 0x64:case 0x65:{
   struct ruffle_avm1_value b=pop(vm),a=pop(vm);int32_t x=(int32_t)number(a),y=(int32_t)number(b);unsigned sh=(unsigned)y&31u;double r=0;
   if(op==0x60)r=x&y;else if(op==0x61)r=x|y;else if(op==0x62)r=x^y;else if(op==0x63)r=(int32_t)((uint32_t)x<<sh);else if(op==0x64)r=x>>sh;else r=(uint32_t)x>>sh;
   if(push(vm,num(r)))return -1;break;}
  case 0x66:{struct ruffle_avm1_value b=pop(vm),a=pop(vm);if(push(vm,boolean(same_value(a,b))))return -1;break;}
  case 0x67:case 0x68:{struct ruffle_avm1_value b=pop(vm),a=pop(vm);int gt=op==0x68&&a.type==AVM1_STRING&&b.type==AVM1_STRING?strcmp(a.string,b.string)>0:number(a)>number(b);if(push(vm,boolean(gt)))return -1;break;}
  case 0x88:{
   uint16_t count;size_t p=at;if(len<2)return -1;count=u16(c+p);p+=2;vm->constant_count=0;
   for(unsigned i=0;i<count&&i<RUFFLE_AVM1_CONSTS;i++){const char*s;if(read_cstr(c,end,&p,&s))return -1;vm->constants[vm->constant_count++]=s;}break;}
  case 0x8a:if(len>=3){unsigned skip=u16(c+at);if(skip>0&&skip_actions(c,n,&end,c[at+2]))return -1;}break;
  case 0x8d:if(len>=1){(void)pop(vm);if(c[at]&&skip_actions(c,n,&end,c[at]))return -1;}break;
  case 0x8e:case 0x9b:{
   size_t p=at;const char*fname;const char*params[RUFFLE_AVM1_PARAMS];unsigned param_count;
   if(read_cstr(c,end,&p,&fname)||p+2>end)return -1;
   param_count=u16(c+p);p+=2;
   if(op==0x8e){if(p+3>end)return -1;p++;p+=2;}
   for(unsigned i=0;i<param_count;i++){
    if(op==0x8e){if(p>=end)return -1;p++;}
    const char*param;if(read_cstr(c,end,&p,&param))return -1;
    if(i<RUFFLE_AVM1_PARAMS)params[i]=param;
   }
   if(p+2>end)return -1;
   {uint16_t code_size=u16(c+p);p+=2;if(code_size>end-p)return -1;
    if(store_function(vm,fname,params,param_count,c+p,code_size))return -1;}
   break;}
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
  default:break;
  }
  if(op>=0x80)at=branch!=(size_t)-1?branch:end;
 }
 return vm->error?-1:0;
}
void ruffle_avm1_init(struct ruffle_avm1*vm){
 if(!vm)return;memset(vm,0,sizeof(*vm));
 {
  struct ruffle_avm1_value math=object_value(vm,0,"Math");
  (void)setmember(vm,math,"PI",num(3.141592653589793));
  (void)setmember(vm,math,"E",num(2.718281828459045));
  (void)setvar(vm,"Math",math);
 }
}
int ruffle_avm1_execute(struct ruffle_avm1*vm,const uint8_t*code,size_t size)
{return execute_internal(vm,code,size,0);}
void ruffle_avm1_advance_time(struct ruffle_avm1*vm,uint32_t elapsed_ms){
 if(!vm)return;
 if(UINT32_MAX-vm->elapsed_ms<elapsed_ms)vm->elapsed_ms=UINT32_MAX;
 else vm->elapsed_ms+=elapsed_ms;
 for(unsigned i=0;i<RUFFLE_AVM1_TIMERS;i++){
  struct ruffle_avm1_timer*t=&vm->timers[i];
  unsigned runs=0;
  if(!t->active)continue;
  if(UINT32_MAX-t->elapsed<elapsed_ms)t->elapsed=UINT32_MAX;
  else t->elapsed+=elapsed_ms;
  while(t->active&&t->elapsed>=t->delay&&runs<8u){
   uint16_t saved_sp=vm->sp;
   uint32_t delay=t->delay;
   int rc=call_function(vm,t->function_index,t->arguments,t->argument_count,0);
   vm->sp=saved_sp;
   if(rc<0){t->active=0;break;}
   runs++;
   if(!t->active)break;
   if(!t->repeat){t->active=0;break;}
   t->elapsed-=delay;
  }
 }
}

