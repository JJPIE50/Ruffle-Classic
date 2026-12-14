/* SPDX-License-Identifier: GPL-3.0-only */
#include "abc.h"
#include <math.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VM_STACK 96u
#define VM_LOCALS 48u
#define VM_BUDGET 50000u
enum { V_UNDEFINED, V_NULL, V_BOOLEAN, V_NUMBER, V_STRING, V_OBJECT, V_FUNCTION, V_BUILTIN };
typedef struct ruffle_avm2_value avm2_value;
#define AVM2_PI 3.14159265358979323846
#define AVM2_TAU 6.28318530717958647692
#define AVM2_LN2 0.69314718055994530942
static double avm2_abs(double x){return x<0.0?-x:x;}
static double avm2_sqrt(double x){
 int scale=0;
 if(x<0.0)return NAN;if(x==0.0||x==INFINITY)return x;
 while(x>=4.0){x*=0.25;scale++;}
 while(x<1.0){x*=4.0;scale--;}
 {
  double g=(x+1.0)*0.5;
  for(unsigned i=0;i<20;i++)g=(g+x/g)*0.5;
  while(scale>0){g*=2.0;scale--;}
  while(scale<0){g*=0.5;scale++;}
  return g;
 }
}
static double avm2_exp(double x){
 double sum=1.0,term=1.0;int scale;
 if(x>709.0)return INFINITY;if(x< -745.0)return 0.0;
 scale=(int)(x/AVM2_LN2);
 x-=(double)scale*AVM2_LN2;
 for(unsigned i=1;i<=24;i++){term*=x/(double)i;sum+=term;}
 if(scale>0)while(scale--)sum*=2.0;
 else while(scale++)sum*=0.5;
 return sum;
}
static double avm2_log(double x){
 int scale=0;double y,yy,term,sum;
 if(x==0.0)return -INFINITY;if(x<0.0)return NAN;if(x==INFINITY)return INFINITY;
 while(x>=2.0){x*=0.5;scale++;}
 while(x<1.0){x*=2.0;scale--;}
 y=(x-1.0)/(x+1.0);yy=y*y;term=y;sum=0.0;
 for(unsigned n=1;n<=39;n+=2){sum+=term/(double)n;term*=yy;}
 return 2.0*sum+(double)scale*AVM2_LN2;
}
static double avm2_pow(double x,double y){
 if(y==0.0)return 1.0;
 if(x==0.0)return y<0.0?INFINITY:0.0;
 if(x<0.0){
  double yi=(double)(int64_t)y;
  if(yi!=y)return NAN;
  {
   double v=avm2_exp(y*avm2_log(-x));
   return (((int64_t)y)&1)?-v:v;
  }
 }
 return avm2_exp(y*avm2_log(x));
}
static double avm2_sin(double x){
 if(x!=x||x>1.0e15||x< -1.0e15)return NAN;
 {
  int64_t turns=(int64_t)(x/AVM2_TAU);
  x-=(double)turns*AVM2_TAU;
 }
 if(x>AVM2_PI)x-=AVM2_TAU;
 if(x< -AVM2_PI)x+=AVM2_TAU;
 if(x>AVM2_PI*0.5)x=AVM2_PI-x;
 else if(x< -AVM2_PI*0.5)x= -AVM2_PI-x;
 {
  double x2=x*x,term=x,sum=x;
  for(unsigned n=1;n<=9;n++){term*= -x2/((double)(2*n)*(double)(2*n+1));sum+=term;}
  return sum;
 }
}
static double avm2_cos(double x){return avm2_sin(x+AVM2_PI*0.5);}
static double avm2_tan(double x){double c=avm2_cos(x);return c==0.0?NAN:avm2_sin(x)/c;}
static double avm2_atan_small(double x){
 double x2=x*x,term=x,sum=x;
 for(unsigned n=1;n<=13;n++){term*= -x2;sum+=term/(double)(2*n+1);}
 return sum;
}
static double avm2_atan(double x){
 if(x<0.0)return -avm2_atan(-x);
 if(x>1.0)return AVM2_PI*0.5-avm2_atan(1.0/x);
 if(x>0.4142135623730950)return AVM2_PI*0.25+avm2_atan_small((x-1.0)/(x+1.0));
 return avm2_atan_small(x);
}
static double avm2_atan2(double y,double x){
 if(x>0.0)return avm2_atan(y/x);
 if(x<0.0)return y>=0.0?avm2_atan(y/x)+AVM2_PI:avm2_atan(y/x)-AVM2_PI;
 if(y>0.0)return AVM2_PI*0.5;
 if(y<0.0)return -AVM2_PI*0.5;
 return 0.0;
}

enum {
 BI_NUMBER=1, BI_STRING, BI_BOOLEAN, BI_PARSE_INT, BI_PARSE_FLOAT,
 BI_IS_NAN, BI_IS_FINITE, BI_TRACE,
 BI_MATH_ABS=32, BI_MATH_FLOOR, BI_MATH_CEIL, BI_MATH_ROUND,
 BI_MATH_MIN, BI_MATH_MAX, BI_MATH_SQRT, BI_MATH_POW,
 BI_MATH_RANDOM, BI_MATH_SIN, BI_MATH_COS, BI_MATH_TAN,
 BI_MATH_ATAN2, BI_MATH_LOG, BI_MATH_EXP
};

static avm2_value vtype(uint8_t t) { avm2_value v; v.type=t; v.number=0; v.string=0; return v; }
static avm2_value vnum(double n) { avm2_value v=vtype(V_NUMBER); v.number=n; return v; }
static avm2_value vbool(int b) { avm2_value v=vtype(V_BOOLEAN); v.number=b?1:0; return v; }
static avm2_value vbuiltin(unsigned id){avm2_value v=vtype(V_BUILTIN);v.number=(double)id;return v;}
static int truth(avm2_value v) {
    if (v.type==V_UNDEFINED || v.type==V_NULL) return 0;
    if (v.type==V_STRING) return v.string && v.string[0] != 0;
    if (v.type==V_OBJECT) return 1;
    if (v.type==V_NUMBER) return v.number != 0 && !isnan(v.number);
    return v.number != 0;
}
static double to_number(avm2_value v) {
    if (v.type==V_NUMBER || v.type==V_BOOLEAN) return v.number;
    if (v.type==V_NULL) return 0;
    if (v.type==V_UNDEFINED) return NAN;
    if (v.type==V_OBJECT) return NAN;
    if (v.type==V_STRING) {
        char *end=0;
        double n;
        if (!v.string) return 0;
        while (*v.string==' ' || *v.string=='\t' || *v.string=='\n' || *v.string=='\r') v.string++;
        if (!*v.string) return 0;
        n=strtod(v.string,&end);
        while (end && (*end==' ' || *end=='\t' || *end=='\n' || *end=='\r')) end++;
        return end && end!=v.string && !*end ? n : NAN;
    }
    return NAN;
}
static const char *save_string(struct ruffle_avm2_result *out,const char *s,size_t n) {
    char *p;
    if (n+1u>sizeof(out->arena)-out->arena_used) return "";
    p=out->arena+out->arena_used;
    if (n) memcpy(p,s,n);
    p[n]=0;
    out->arena_used=(uint16_t)(out->arena_used+n+1u);
    return p;
}
static const char *to_string(struct ruffle_avm2_result *out,avm2_value v) {
    char tmp[48];
    int n;
    if (v.type==V_STRING) return v.string?v.string:"";
    if (v.type==V_UNDEFINED) return "undefined";
    if (v.type==V_NULL) return "null";
    if (v.type==V_BOOLEAN) return truth(v)?"true":"false";
    if (v.type==V_OBJECT) return "[object Object]";
    if (v.number!=v.number) return "NaN";
    if (v.number>DBL_MAX || v.number< -DBL_MAX) return v.number<0?"-Infinity":"Infinity";
    n=snprintf(tmp,sizeof(tmp),"%.15g",v.number);
    if (n<0) return "";
    return save_string(out,tmp,(size_t)n);
}
static int equal(avm2_value a,avm2_value b,int strict) {
    if (strict && a.type!=b.type) return 0;
    if (a.type==V_STRING && b.type==V_STRING)
        return strcmp(a.string?a.string:"",b.string?b.string:"")==0;
    if ((a.type==V_NULL || a.type==V_UNDEFINED) &&
        (b.type==V_NULL || b.type==V_UNDEFINED)) return 1;
    if (a.type==V_BOOLEAN || b.type==V_BOOLEAN || a.type==V_NUMBER || b.type==V_NUMBER)
        return to_number(a)==to_number(b);
    return a.type==b.type;
}
static int read_u30(const struct ruffle_abc_method *m,size_t *pc,uint32_t *out) {
    uint32_t v=0; unsigned shift=0; uint8_t b;
    do {
        if (*pc>=m->code_length || shift>28) return -1;
        b=m->code[(*pc)++];
        v|=(uint32_t)(b&0x7fu)<<shift;
        shift+=7;
    } while (b&0x80u);
    *out=v;
    return 0;
}
static const char *escape_xml(struct ruffle_avm2_result*out,const char*src,int attribute){
 char tmp[1024];size_t used=0;
 if(!src)src="";
 for(const unsigned char*p=(const unsigned char*)src;*p;p++){
  const char*rep=0;size_t n=0;
  if(*p=='&'){rep="&amp;";n=5;}
  else if(*p=='<'){rep="&lt;";n=4;}
  else if(*p=='>'){rep="&gt;";n=4;}
  else if(attribute&&*p=='"'){rep="&quot;";n=6;}
  else if(attribute&&*p=='\''){rep="&apos;";n=6;}
  else {if(used+1>=sizeof(tmp))break;tmp[used++]=(char)*p;continue;}
  if(used+n>=sizeof(tmp))break;memcpy(tmp+used,rep,n);used+=n;
 }
 return save_string(out,tmp,used);
}
static int value_is_type(avm2_value v,const char*name){
 if(!name)return 0;
 if(strcmp(name,"*")==0)return 1;
 if(strcmp(name,"Number")==0||strcmp(name,"int")==0||strcmp(name,"uint")==0)
  return v.type==V_NUMBER;
 if(strcmp(name,"String")==0)return v.type==V_STRING;
 if(strcmp(name,"Boolean")==0)return v.type==V_BOOLEAN;
 if(strcmp(name,"Array")==0){return v.type==V_OBJECT;}
 if(strcmp(name,"Object")==0)return v.type==V_OBJECT||v.type==V_STRING||v.type==V_NUMBER||v.type==V_BOOLEAN;
 if(strcmp(name,"Function")==0)return v.type==V_FUNCTION||v.type==V_BUILTIN;
 return 0;
}
static int32_t read_s24(const uint8_t *p) {
    int32_t v=(int32_t)((uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16));
    if (v&0x800000) v|=(int32_t)0xff000000;
    return v;
}
static int push(avm2_value *s,unsigned *sp,avm2_value v) {
    if (*sp>=VM_STACK) return -1;
    s[(*sp)++]=v;
    return 0;
}

static avm2_value vobject(unsigned index) { avm2_value v=vtype(V_OBJECT); v.number=(double)index; return v; }
static struct ruffle_avm2_object *object_at(struct ruffle_avm2_result *out,avm2_value v) {
    unsigned i;
    if (v.type!=V_OBJECT || v.number<0 || v.number>=out->object_count) return 0;
    i=(unsigned)v.number;
    if ((double)i!=v.number) return 0;
    return &out->objects[i];
}
static avm2_value object_new(struct ruffle_avm2_result *out,uint8_t kind) {
    unsigned i;
    if (out->object_count>=RUFFLE_AVM2_MAX_OBJECTS) return vtype(V_UNDEFINED);
    i=out->object_count++;
    memset(&out->objects[i],0,sizeof(out->objects[i]));
    out->objects[i].kind=kind;
    return vobject(i);
}
static const char *multiname_name(const struct ruffle_abc_info *abc,uint32_t index) {
    uint32_t string_index;
    if (index>=abc->multiname_count || index>=64) return 0;
    string_index=abc->multiname_string[index];
    if (!string_index || string_index>=abc->string_count || string_index>=RUFFLE_ABC_MAX_STRINGS) return 0;
    return abc->strings[string_index];
}
static int property_index(const char *name,unsigned *index) {
    unsigned v=0;
    if (!name || !*name) return 0;
    for (const char *p=name;*p;p++) {
        if (*p<'0' || *p>'9') return 0;
        if (v>100000u) return 0;
        v=v*10u+(unsigned)(*p-'0');
    }
    *index=v;
    return 1;
}
static avm2_value object_get(struct ruffle_avm2_result *out,avm2_value receiver,const char *name) {
    struct ruffle_avm2_object *o=object_at(out,receiver);
    unsigned index;
    if (receiver.type==V_STRING && name && strcmp(name,"length")==0)
        return vnum((double)strlen(receiver.string?receiver.string:""));
    if (!o || !name) return vtype(V_UNDEFINED);
    if (o->kind==1) {
        if (strcmp(name,"length")==0) return vnum(o->item_count);
        if (property_index(name,&index) && index<o->item_count) return o->items[index];
    }
    for (unsigned i=0;i<o->property_count;i++)
        if (strcmp(o->properties[i].name,name)==0) return o->properties[i].value;
    return vtype(V_UNDEFINED);
}
static int object_set(struct ruffle_avm2_result *out,avm2_value receiver,const char *name,avm2_value value) {
    struct ruffle_avm2_object *o=object_at(out,receiver);
    unsigned index;
    if (!o || !name) return -1;
    if (o->kind==1 && strcmp(name,"length")==0) {
        unsigned n=(unsigned)to_number(value);
        if (n>RUFFLE_AVM2_MAX_ITEMS) return -1;
        while (o->item_count<n) o->items[o->item_count++]=vtype(V_UNDEFINED);
        o->item_count=(uint16_t)n;
        return 0;
    }
    if (o->kind==1 && property_index(name,&index)) {
        if (index>=RUFFLE_AVM2_MAX_ITEMS) return -1;
        while (o->item_count<=index) o->items[o->item_count++]=vtype(V_UNDEFINED);
        o->items[index]=value;
        return 0;
    }
    for (unsigned i=0;i<o->property_count;i++) if (strcmp(o->properties[i].name,name)==0) {
        o->properties[i].value=value; return 0;
    }
    if (o->property_count>=RUFFLE_AVM2_MAX_PROPERTIES) return -1;
    o->properties[o->property_count].name=name;
    o->properties[o->property_count].value=value;
    o->property_count++;
    return 0;
}


static avm2_value call_member(struct ruffle_avm2_result *out,avm2_value receiver,
                              const char *name,avm2_value *args,unsigned argc) {
    struct ruffle_avm2_object *o=object_at(out,receiver);
    const char *str=receiver.type==V_STRING?(receiver.string?receiver.string:""):0;
    if (!name) return vtype(V_UNDEFINED);
    if (o && o->kind==1) {
        if (strcmp(name,"push")==0) {
            for(unsigned i=0;i<argc;i++) {
                if(o->item_count>=RUFFLE_AVM2_MAX_ITEMS) return vnum(o->item_count);
                o->items[o->item_count++]=args[i];
            }
            return vnum(o->item_count);
        }
        if (strcmp(name,"pop")==0)
            return o->item_count?o->items[--o->item_count]:vtype(V_UNDEFINED);
        if (strcmp(name,"shift")==0) {
            avm2_value v=vtype(V_UNDEFINED);
            if(o->item_count) {
                v=o->items[0];
                for(unsigned i=1;i<o->item_count;i++)o->items[i-1]=o->items[i];
                o->item_count--;
            }
            return v;
        }
        if (strcmp(name,"reverse")==0) {
            for(unsigned i=0;i<o->item_count/2;i++) {
                avm2_value t=o->items[i];
                o->items[i]=o->items[o->item_count-1-i];
                o->items[o->item_count-1-i]=t;
            }
            return receiver;
        }
        if (strcmp(name,"indexOf")==0) {
            avm2_value needle=argc?args[0]:vtype(V_UNDEFINED);
            for(unsigned i=0;i<o->item_count;i++)
                if(equal(o->items[i],needle,0))return vnum(i);
            return vnum(-1);
        }
        if (strcmp(name,"join")==0 || strcmp(name,"toString")==0) {
            const char *sep=strcmp(name,"join")==0?(argc?to_string(out,args[0]):","):",";
            size_t ns=strlen(sep),used=0;char tmp[1024];
            for(unsigned i=0;i<o->item_count;i++) {
                const char *part=to_string(out,o->items[i]);size_t np=strlen(part);
                if(i&&used<sizeof(tmp)) {
                    size_t n=ns<sizeof(tmp)-used?ns:sizeof(tmp)-used;
                    memcpy(tmp+used,sep,n);used+=n;
                }
                if(np>sizeof(tmp)-used)np=sizeof(tmp)-used;
                memcpy(tmp+used,part,np);used+=np;
                if(used>=sizeof(tmp))break;
            }
            avm2_value v=vtype(V_STRING);v.string=save_string(out,tmp,used);return v;
        }
    }
    if (str) {
        size_t n=strlen(str);
        if (strcmp(name,"charAt")==0) {
            long at=argc?(long)to_number(args[0]):0;
            avm2_value v=vtype(V_STRING);
            v.string=(at>=0&&(size_t)at<n)?save_string(out,str+at,1):save_string(out,"",0);
            return v;
        }
        if (strcmp(name,"charCodeAt")==0) {
            long at=argc?(long)to_number(args[0]):0;
            return (at>=0&&(size_t)at<n)?vnum((unsigned char)str[at]):vnum(NAN);
        }
        if (strcmp(name,"indexOf")==0) {
            const char *needle=argc?to_string(out,args[0]):"";
            long at=argc>1?(long)to_number(args[1]):0;
            if(at<0)at=0;if((size_t)at>n)return vnum(-1);
            const char *found=strstr(str+(size_t)at,needle);
            return vnum(found?(double)(found-str):-1);
        }
        if (strcmp(name,"substring")==0 || strcmp(name,"substr")==0) {
            long start=argc?(long)to_number(args[0]):0,end=(long)n;
            if(start<0)start=strcmp(name,"substr")==0?(long)n+start:0;
            if(start<0)start=0;if((size_t)start>n)start=(long)n;
            if(argc>1) {
                long amount=(long)to_number(args[1]);
                if(strcmp(name,"substr")==0)end=start+(amount>0?amount:0);
                else {
                    end=amount;if(end<0)end=0;if((size_t)end>n)end=(long)n;
                    if(end<start){long t=start;start=end;end=t;}
                }
            }
            if(end<start)end=start;if((size_t)end>n)end=(long)n;
            avm2_value v=vtype(V_STRING);v.string=save_string(out,str+(size_t)start,(size_t)(end-start));return v;
        }
        if (strcmp(name,"concat")==0) {
            const char *extra=argc?to_string(out,args[0]):"";size_t m=strlen(extra);
            char tmp[1024];if(n+m>=sizeof(tmp))return vtype(V_UNDEFINED);
            memcpy(tmp,str,n);memcpy(tmp+n,extra,m);
            avm2_value v=vtype(V_STRING);v.string=save_string(out,tmp,n+m);return v;
        }
        if (strcmp(name,"toLowerCase")==0 || strcmp(name,"toUpperCase")==0) {
            char tmp[1024];size_t m=n<sizeof(tmp)?n:sizeof(tmp);
            for(size_t i=0;i<m;i++) {
                unsigned char ch=(unsigned char)str[i];
                if(strcmp(name,"toLowerCase")==0&&ch>='A'&&ch<='Z')ch=(unsigned char)(ch+32);
                if(strcmp(name,"toUpperCase")==0&&ch>='a'&&ch<='z')ch=(unsigned char)(ch-32);
                tmp[i]=(char)ch;
            }
            avm2_value v=vtype(V_STRING);v.string=save_string(out,tmp,m);return v;
        }
    }
    if(strcmp(name,"toString")==0) {
        const char *text=to_string(out,receiver);
        avm2_value v=vtype(V_STRING);v.string=save_string(out,text,strlen(text));return v;
    }
    return vtype(V_UNDEFINED);
}

static avm2_value call_builtin(struct ruffle_avm2_result*out,unsigned id,
                                avm2_value*args,unsigned argc){
 avm2_value a=argc?args[0]:vtype(V_UNDEFINED);
 double x=argc?to_number(a):0.0,y=argc>1?to_number(args[1]):0.0;
 switch(id){
 case BI_NUMBER:return vnum(argc?to_number(a):0.0);
 case BI_STRING:{
  const char*str=argc?to_string(out,a):"";
  avm2_value v=vtype(V_STRING);v.string=save_string(out,str,strlen(str));return v;
 }
 case BI_BOOLEAN:return vbool(argc?truth(a):0);
 case BI_PARSE_INT:{
  const char*str=argc?to_string(out,a):"";
  int radix=argc>1?(int)to_number(args[1]):0;char*end=0;long n;
  if(radix!=0&&(radix<2||radix>36))return vnum(NAN);
  n=strtol(str,&end,radix);
  return end&&end!=str?vnum((double)n):vnum(NAN);
 }
 case BI_PARSE_FLOAT:{
  const char*str=argc?to_string(out,a):"";char*end=0;double n=strtod(str,&end);
  return end&&end!=str?vnum(n):vnum(NAN);
 }
 case BI_IS_NAN:return vbool(isnan(x));
 case BI_IS_FINITE:return vbool(isfinite(x));
 case BI_TRACE:{
  const char*str=argc?to_string(out,a):"undefined";
  size_t n=strlen(str);if(n>=sizeof(out->last_trace))n=sizeof(out->last_trace)-1u;
  memcpy(out->last_trace,str,n);out->last_trace[n]=0;return vtype(V_UNDEFINED);
 }
 case BI_MATH_ABS:return vnum(avm2_abs(x));
 case BI_MATH_FLOOR:return vnum(floor(x));
 case BI_MATH_CEIL:return vnum(ceil(x));
 case BI_MATH_ROUND:return vnum(floor(x+0.5));
 case BI_MATH_MIN:{
  double value=argc?x:INFINITY;
  for(unsigned i=1;i<argc;i++){double n=to_number(args[i]);if(n<value)value=n;}
  return vnum(value);
 }
 case BI_MATH_MAX:{
  double value=argc?x:-INFINITY;
  for(unsigned i=1;i<argc;i++){double n=to_number(args[i]);if(n>value)value=n;}
  return vnum(value);
 }
 case BI_MATH_SQRT:return vnum(avm2_sqrt(x));
 case BI_MATH_POW:return vnum(avm2_pow(x,y));
 case BI_MATH_RANDOM:
  out->random_state=out->random_state*1664525u+1013904223u;
  return vnum((double)(out->random_state&0x00ffffffu)/16777216.0);
 case BI_MATH_SIN:return vnum(avm2_sin(x));
 case BI_MATH_COS:return vnum(avm2_cos(x));
 case BI_MATH_TAN:return vnum(avm2_tan(x));
 case BI_MATH_ATAN2:return vnum(avm2_atan2(x,y));
 case BI_MATH_LOG:return vnum(avm2_log(x));
 case BI_MATH_EXP:return vnum(avm2_exp(x));
 default:return vtype(V_UNDEFINED);
 }
}
static int initialize_global(struct ruffle_avm2_result*out,avm2_value global){
 static const struct {const char*name;unsigned id;} funcs[]={
  {"Number",BI_NUMBER},{"String",BI_STRING},{"Boolean",BI_BOOLEAN},
  {"parseInt",BI_PARSE_INT},{"parseFloat",BI_PARSE_FLOAT},
  {"isNaN",BI_IS_NAN},{"isFinite",BI_IS_FINITE},{"trace",BI_TRACE}
 };
 avm2_value math;
 out->random_state=0x6d2b79f5u;
 for(unsigned i=0;i<sizeof(funcs)/sizeof(funcs[0]);i++)
  if(object_set(out,global,funcs[i].name,vbuiltin(funcs[i].id)))return -1;
 math=object_new(out,2);if(math.type!=V_OBJECT)return -1;
 if(object_set(out,math,"PI",vnum(3.14159265358979323846))||
    object_set(out,math,"E",vnum(2.71828182845904523536))||
    object_set(out,math,"LN2",vnum(0.69314718055994530942)))return -1;
 {
  static const struct {const char*name;unsigned id;} methods[]={
   {"abs",BI_MATH_ABS},{"floor",BI_MATH_FLOOR},{"ceil",BI_MATH_CEIL},
   {"round",BI_MATH_ROUND},{"min",BI_MATH_MIN},{"max",BI_MATH_MAX},
   {"sqrt",BI_MATH_SQRT},{"pow",BI_MATH_POW},{"random",BI_MATH_RANDOM},
   {"sin",BI_MATH_SIN},{"cos",BI_MATH_COS},{"tan",BI_MATH_TAN},
   {"atan2",BI_MATH_ATAN2},{"log",BI_MATH_LOG},{"exp",BI_MATH_EXP}
  };
  for(unsigned i=0;i<sizeof(methods)/sizeof(methods[0]);i++)
   if(object_set(out,math,methods[i].name,vbuiltin(methods[i].id)))return -1;
 }
 return object_set(out,global,"Math",math);
}

static int avm2_execute_internal(const struct ruffle_abc_info *abc,uint32_t method,
                                 struct ruffle_avm2_result *out,avm2_value global,
                                 avm2_value receiver,const avm2_value *args,
                                 unsigned argc,unsigned depth,avm2_value *returned);
static int compare(avm2_value a,avm2_value b,unsigned op) {
    double x,y;
    if (a.type==V_STRING && b.type==V_STRING) {
        int c=strcmp(a.string?a.string:"",b.string?b.string:"");
        if (op==0x15 || op==0xad) return c<0;
        if (op==0x16 || op==0xae) return c<=0;
        if (op==0x17 || op==0xaf) return c>0;
        if (op==0x18 || op==0xb0) return c>=0;
        if (op==0x19) return c==0;
        return c!=0;
    }
    x=to_number(a); y=to_number(b);
    if (x!=x||y!=y) return 0;
    if (op==0x15 || op==0x17) return x<y;
    if (op==0x16 || op==0x18) return x<=y;
    if (op==0x19) return x>y;
    return x>=y;
}

static int avm2_execute_internal(const struct ruffle_abc_info *abc,uint32_t method,
                                 struct ruffle_avm2_result *out,avm2_value global,
                                 avm2_value receiver,const avm2_value *args,
                                 unsigned argc,unsigned depth,avm2_value *returned) {
    const struct ruffle_abc_method *m;
    avm2_value stack[VM_STACK],locals[VM_LOCALS],scopes[16];
    unsigned sp=0,steps=0,scope_count=0;
    size_t pc=0;
    if (!abc || !out || !returned || method>=RUFFLE_ABC_MAX_METHODS ||
        depth>16u || argc>VM_LOCALS-1u) return -1;
    m=&abc->methods[method];
    if (!m->code || m->local_count>VM_LOCALS || m->local_count<argc+1u) return -1;
    for (unsigned i=0;i<VM_LOCALS;i++) locals[i]=vtype(V_UNDEFINED);
    locals[0]=receiver;
    for (unsigned i=0;i<argc;i++) locals[i+1u]=args[i];
    while (pc<m->code_length && steps++<VM_BUDGET) {
        size_t opcode_pc=pc;
        uint8_t op=m->code[pc++];
        uint32_t index;
        avm2_value a,b,v;
        switch (op) {
        case 0x20: if (push(stack,&sp,vtype(V_NULL))) return -1; break;
        case 0x21: if (push(stack,&sp,vtype(V_UNDEFINED))) return -1; break;
        case 0x24:
            if (pc>=m->code_length) return -1;
            if (push(stack,&sp,vnum((int8_t)m->code[pc++]))) return -1;
            break;
        case 0x25:
            if (read_u30(m,&pc,&index) || push(stack,&sp,vnum((int32_t)index))) return -1;
            break;
        case 0x26: if (push(stack,&sp,vbool(1))) return -1; break;
        case 0x27: if (push(stack,&sp,vbool(0))) return -1; break;
        case 0x28: if (push(stack,&sp,vnum(NAN))) return -1; break;
        case 0x29: if (!sp) return -1; --sp; break;
        case 0x2a: if (!sp || push(stack,&sp,stack[sp-1])) return -1; break;
        case 0x2b:
            if (sp<2) return -1;
            v=stack[sp-1]; stack[sp-1]=stack[sp-2]; stack[sp-2]=v;
            break;
        case 0x2c:
            if (read_u30(m,&pc,&index) || index>=abc->string_count || index>=RUFFLE_ABC_MAX_STRINGS) return -1;
            v=vtype(V_STRING); v.string=abc->strings[index];
            if (push(stack,&sp,v)) return -1;
            break;
        case 0x40: /* newfunction */
            if(read_u30(m,&pc,&index) || index>=abc->method_count || index>=RUFFLE_ABC_MAX_METHODS)return -1;
            v=vtype(V_FUNCTION);v.number=(double)index;
            if(push(stack,&sp,v))return -1;
            break;
        case 0x41: { /* call: receiver, function, arguments */
            uint32_t argc_call;avm2_value call_args[VM_LOCALS],fn,call_result,call_this;
            int rc;
            if(read_u30(m,&pc,&argc_call)||argc_call>VM_LOCALS-1u||sp<argc_call+2u)return -1;
            for(unsigned i=argc_call;i>0;i--)call_args[i-1u]=stack[--sp];
            fn=stack[--sp];call_this=stack[--sp];
            if(fn.type==V_BUILTIN){
                call_result=call_builtin(out,(unsigned)fn.number,call_args,argc_call);
            }else{
                if(fn.type!=V_FUNCTION||fn.number<0||(uint32_t)fn.number>=abc->method_count)return -1;
                rc=avm2_execute_internal(abc,(uint32_t)fn.number,out,global,call_this,
                                         call_args,argc_call,depth+1u,&call_result);
                if(rc)return rc;
            }
            if(push(stack,&sp,call_result))return -1;
            break;
        }
        case 0x44: { /* callstatic: receiver followed by arguments */
            uint32_t target,argc_call;avm2_value call_args[VM_LOCALS],call_result,call_this;
            int rc;
            if(read_u30(m,&pc,&target)||read_u30(m,&pc,&argc_call)||
               argc_call>VM_LOCALS-1u||sp<argc_call+1u||target>=abc->method_count||
               target>=RUFFLE_ABC_MAX_METHODS)return -1;
            for(unsigned i=argc_call;i>0;i--)call_args[i-1u]=stack[--sp];
            call_this=stack[--sp];
            rc=avm2_execute_internal(abc,target,out,global,call_this,
                                     call_args,argc_call,depth+1u,&call_result);
            if(rc)return rc;
            if(push(stack,&sp,call_result))return -1;
            break;
        }
        case 0x30: case 0x1c: /* pushscope / pushwith */
            if(!sp || scope_count>=16)return -1;
            scopes[scope_count++]=stack[--sp];
            break;
        case 0x1d: /* popscope */
            if(!scope_count)return -1;
            scope_count--;
            break;
        case 0x55: { /* newobject */
            if(read_u30(m,&pc,&index)||index>RUFFLE_AVM2_MAX_PROPERTIES||sp<index*2u)return -1;
            v=object_new(out,0);
            if(v.type!=V_OBJECT)return -1;
            for(unsigned i=0;i<index;i++){
                b=stack[--sp];a=stack[--sp];
                if(object_set(out,v,to_string(out,a),b))return -1;
            }
            if(push(stack,&sp,v))return -1;
            break;
        }
        case 0x56: { /* newarray */
            if(read_u30(m,&pc,&index)||index>RUFFLE_AVM2_MAX_ITEMS||sp<index)return -1;
            v=object_new(out,1);
            if(v.type!=V_OBJECT)return -1;
            struct ruffle_avm2_object *array=object_at(out,v);
            for(unsigned i=index;i>0;i--)array->items[i-1]=stack[--sp];
            array->item_count=(uint16_t)index;
            if(push(stack,&sp,v))return -1;
            break;
        }
        case 0x46: case 0x4f: { /* callproperty / callpropvoid */
            uint32_t argc;avm2_value args[VM_STACK];const char *name;
            if(read_u30(m,&pc,&index)||read_u30(m,&pc,&argc)||argc>VM_STACK||sp<argc+1u)return -1;
            name=multiname_name(abc,index);
            for(unsigned i=argc;i>0;i--)args[i-1]=stack[--sp];
            a=stack[--sp];
            {
                avm2_value member=object_get(out,a,name);
                if(member.type==V_FUNCTION && member.number>=0 &&
                   (uint32_t)member.number<abc->method_count) {
                    avm2_value call_result;
                    int rc=avm2_execute_internal(abc,(uint32_t)member.number,out,global,a,
                                                 args,argc,depth+1u,&call_result);
                    if(rc)return rc;
                    v=call_result;
                } else if(member.type==V_BUILTIN) {
                    v=call_builtin(out,(unsigned)member.number,args,argc);
                } else {
                    v=call_member(out,a,name,args,argc);
                }
            }
            if(op==0x46&&push(stack,&sp,v))return -1;
            break;
        }
        case 0x5d: case 0x5e: /* findpropstrict / findproperty */
            if(read_u30(m,&pc,&index))return -1;
            v=scope_count?scopes[scope_count-1]:global;
            if(push(stack,&sp,v))return -1;
            break;
        case 0x60: /* getlex */
            if(read_u30(m,&pc,&index))return -1;
            v=object_get(out,global,multiname_name(abc,index));
            if(push(stack,&sp,v))return -1;
            break;
        case 0x61: case 0x68: /* setproperty / initproperty */
            if(read_u30(m,&pc,&index)||sp<2)return -1;
            b=stack[--sp];a=stack[--sp];
            if(object_set(out,a,multiname_name(abc,index),b))return -1;
            break;
        case 0x64: /* getglobalscope */
            if(push(stack,&sp,global))return -1;
            break;
        case 0x65: /* getscopeobject */
            if(pc>=m->code_length)return -1;
            index=m->code[pc++];
            if(index>=scope_count||push(stack,&sp,scopes[index]))return -1;
            break;
        case 0x66: /* getproperty */
            if(read_u30(m,&pc,&index)||!sp)return -1;
            a=stack[--sp];
            v=object_get(out,a,multiname_name(abc,index));
            if(push(stack,&sp,v))return -1;
            break;
        case 0x6a: /* deleteproperty */
            if(read_u30(m,&pc,&index)||!sp)return -1;
            a=stack[--sp];v=vbool(0);
            {
                struct ruffle_avm2_object *obj=object_at(out,a);
                const char *prop=multiname_name(abc,index);
                if(obj&&prop)for(unsigned i=0;i<obj->property_count;i++)if(strcmp(obj->properties[i].name,prop)==0){
                    for(unsigned j=i+1;j<obj->property_count;j++)obj->properties[j-1]=obj->properties[j];
                    obj->property_count--;v=vbool(1);break;
                }
            }
            if(push(stack,&sp,v))return -1;
            break;
        case 0x6c: /* getslot */
            if(read_u30(m,&pc,&index)||!sp||index==0)return -1;
            a=stack[--sp];
            {
                struct ruffle_avm2_object *obj=object_at(out,a);
                v=(obj&&index<=obj->item_count)?obj->items[index-1]:vtype(V_UNDEFINED);
            }
            if(push(stack,&sp,v))return -1;
            break;
        case 0x6d: /* setslot */
            if(read_u30(m,&pc,&index)||sp<2||index==0)return -1;
            b=stack[--sp];a=stack[--sp];
            {
                struct ruffle_avm2_object *obj=object_at(out,a);
                if(!obj||index>RUFFLE_AVM2_MAX_ITEMS)return -1;
                while(obj->item_count<index)obj->items[obj->item_count++]=vtype(V_UNDEFINED);
                obj->items[index-1]=b;
            }
            break;
        case 0x2d: case 0x2e: case 0x2f:
            if (read_u30(m,&pc,&index) || index>=64) return -1;
            if (op==0x2d) { if(index>=abc->int_count)return -1; v=vnum(abc->integers[index]); }
            else if(op==0x2e) { if(index>=abc->uint32_count)return -1; v=vnum(abc->uints[index]); }
            else { if(index>=abc->double_count)return -1; v=vnum(abc->doubles[index]); }
            if (push(stack,&sp,v)) return -1;
            break;
        case 0x62:
            if (read_u30(m,&pc,&index) || index>=m->local_count || index>=VM_LOCALS ||
                push(stack,&sp,locals[index])) return -1;
            break;
        case 0x63:
            if (read_u30(m,&pc,&index) || index>=m->local_count || index>=VM_LOCALS || !sp) return -1;
            locals[index]=stack[--sp];
            break;
        case 0xd0: case 0xd1: case 0xd2: case 0xd3:
            index=(uint32_t)(op-0xd0);
            if (index>=m->local_count || push(stack,&sp,locals[index])) return -1;
            break;
        case 0xd4: case 0xd5: case 0xd6: case 0xd7:
            index=(uint32_t)(op-0xd4);
            if (index>=m->local_count || !sp) return -1;
            locals[index]=stack[--sp];
            break;
        case 0x70: case 0x71: case 0x72:
            if(!sp)return -1;
            v=stack[sp-1];stack[sp-1]=vtype(V_STRING);
            if(op==0x70)stack[sp-1].string=to_string(out,v);
            else stack[sp-1].string=escape_xml(out,to_string(out,v),op==0x72);
            break;
        case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
            if(!sp)return -1;
            if(op==0x73)stack[sp-1]=vnum((int32_t)to_number(stack[sp-1]));
            else if(op==0x74)stack[sp-1]=vnum((uint32_t)to_number(stack[sp-1]));
            else if(op==0x75)stack[sp-1]=vnum(to_number(stack[sp-1]));
            else if(op==0x76)stack[sp-1]=vbool(truth(stack[sp-1]));
            else if(stack[sp-1].type==V_UNDEFINED)stack[sp-1]=vtype(V_NULL);
            break;
        case 0x08: /* kill local */
            if(read_u30(m,&pc,&index)||index>=m->local_count||index>=VM_LOCALS)return -1;
            locals[index]=vtype(V_UNDEFINED);
            break;
        case 0x80: /* coerce */
            if(read_u30(m,&pc,&index)||!sp)return -1;
            break;
        case 0x81: /* coerce_b */
            if(!sp)return -1;stack[sp-1]=vbool(truth(stack[sp-1]));break;
        case 0x82: /* coerce_a */
            if(!sp)return -1;break;
        case 0x83: /* coerce_i */
            if(!sp)return -1;stack[sp-1]=vnum((int32_t)to_number(stack[sp-1]));break;
        case 0x84: /* coerce_d */
            if(!sp)return -1;stack[sp-1]=vnum(to_number(stack[sp-1]));break;
        case 0x85: /* coerce_s */
            if(!sp)return -1;v=stack[sp-1];stack[sp-1]=vtype(V_STRING);
            stack[sp-1].string=(v.type==V_NULL||v.type==V_UNDEFINED)?0:to_string(out,v);
            if(!stack[sp-1].string)stack[sp-1]=vtype(V_NULL);
            break;
        case 0x86: /* astype */
            if(read_u30(m,&pc,&index)||!sp)return -1;
            if(stack[sp-1].type!=V_NULL&&stack[sp-1].type!=V_UNDEFINED&&
               !value_is_type(stack[sp-1],multiname_name(abc,index)))stack[sp-1]=vtype(V_NULL);
            break;
        case 0x87: /* astypelate */
            if(sp<2)return -1;
            b=stack[--sp];a=stack[--sp];
            if(a.type!=V_NULL&&a.type!=V_UNDEFINED&&
               !value_is_type(a,to_string(out,b)))a=vtype(V_NULL);
            if(push(stack,&sp,a))return -1;
            break;
        case 0x88: /* coerce_u */
            if(!sp)return -1;stack[sp-1]=vnum((uint32_t)to_number(stack[sp-1]));break;
        case 0x89: /* coerce_o */
            if(!sp)return -1;if(stack[sp-1].type==V_UNDEFINED)stack[sp-1]=vtype(V_NULL);break;
        case 0x90: if(!sp)return -1; stack[sp-1]=vnum(-to_number(stack[sp-1])); break;
        case 0x91: if(!sp)return -1; stack[sp-1]=vnum(to_number(stack[sp-1])+1.0); break;
        case 0x92:
            if(read_u30(m,&pc,&index)||index>=m->local_count||index>=VM_LOCALS)return -1;
            locals[index]=vnum(to_number(locals[index])+1.0); break;
        case 0x93: if(!sp)return -1; stack[sp-1]=vnum(to_number(stack[sp-1])-1.0); break;
        case 0x94:
            if(read_u30(m,&pc,&index)||index>=m->local_count||index>=VM_LOCALS)return -1;
            locals[index]=vnum(to_number(locals[index])-1.0); break;
        case 0x95:
            if(!sp)return -1;
            if(stack[sp-1].type==V_STRING) v=vtype(V_STRING);
            else if(stack[sp-1].type==V_NUMBER) { v=vtype(V_STRING); v.string="number"; }
            else if(stack[sp-1].type==V_BOOLEAN) { v=vtype(V_STRING); v.string="boolean"; }
            else if(stack[sp-1].type==V_NULL) { v=vtype(V_STRING); v.string="object"; }
            else if(stack[sp-1].type==V_UNDEFINED) { v=vtype(V_STRING); v.string="undefined"; }
            else { v=vtype(V_STRING); v.string="object"; }
            if(stack[sp-1].type==V_STRING) v.string="string";
            stack[sp-1]=v; break;
        case 0x96: if(!sp)return -1; stack[sp-1]=vbool(!truth(stack[sp-1])); break;
        case 0x97: if(!sp)return -1; stack[sp-1]=vnum(~(int32_t)to_number(stack[sp-1])); break;
        case 0xa0: case 0xa1: case 0xa2: case 0xa3: case 0xa4:
        case 0xa5: case 0xa6: case 0xa7: case 0xa8: case 0xa9: case 0xaa:
        case 0xab: case 0xac: case 0xad: case 0xae: case 0xaf: case 0xb0:
            if(sp<2)return -1;
            b=stack[--sp]; a=stack[--sp];
            if(op==0xa0 && (a.type==V_STRING || b.type==V_STRING)) {
                const char *sa=to_string(out,a),*sb=to_string(out,b);
                size_t na=strlen(sa),nb=strlen(sb);
                char tmp[512];
                if(na+nb>=sizeof(tmp))return -1;
                memcpy(tmp,sa,na);memcpy(tmp+na,sb,nb);
                v=vtype(V_STRING);v.string=save_string(out,tmp,na+nb);
            } else if(op==0xa0)v=vnum(to_number(a)+to_number(b));
            else if(op==0xa1)v=vnum(to_number(a)-to_number(b));
            else if(op==0xa2)v=vnum(to_number(a)*to_number(b));
            else if(op==0xa3)v=vnum(to_number(b)==0?NAN:to_number(a)/to_number(b));
            else if(op==0xa4){
                double av=to_number(a),bv=to_number(b),q;
                if(bv==0.0 || av!=av || bv!=bv) v=vnum(NAN);
                else { q=av/bv; if(q>9.0e15 || q< -9.0e15) v=vnum(NAN);
                       else v=vnum(av-(double)(int64_t)q*bv); }
            }
            else if(op==0xa5)v=vnum((int32_t)to_number(a)<<((uint32_t)to_number(b)&31u));
            else if(op==0xa6)v=vnum((int32_t)to_number(a)>>((uint32_t)to_number(b)&31u));
            else if(op==0xa7)v=vnum((uint32_t)to_number(a)>>((uint32_t)to_number(b)&31u));
            else if(op==0xa8)v=vnum((int32_t)to_number(a)&(int32_t)to_number(b));
            else if(op==0xa9)v=vnum((int32_t)to_number(a)|(int32_t)to_number(b));
            else if(op==0xaa)v=vnum((int32_t)to_number(a)^(int32_t)to_number(b));
            else if(op==0xab)v=vbool(equal(a,b,0));
            else if(op==0xac)v=vbool(equal(a,b,1));
            else v=vbool(compare(a,b,op));
            if(push(stack,&sp,v))return -1;
            break;
        case 0xb1: { /* instanceof */
            if(sp<2)return -1;
            b=stack[--sp];a=stack[--sp];
            v=vbool((a.type==V_OBJECT&&b.type==V_OBJECT)||
                    (a.type==V_FUNCTION&&b.type==V_FUNCTION));
            if(push(stack,&sp,v))return -1;
            break;
        }
        case 0xb2: /* istype */
            if(read_u30(m,&pc,&index)||!sp)return -1;
            stack[sp-1]=vbool(value_is_type(stack[sp-1],multiname_name(abc,index)));
            break;
        case 0xb3: /* istypelate */
            if(sp<2)return -1;
            b=stack[--sp];a=stack[--sp];
            if(push(stack,&sp,vbool(value_is_type(a,to_string(out,b)))))return -1;
            break;
        case 0xb4: { /* in */
            const char*name;
            if(sp<2)return -1;
            a=stack[--sp];b=stack[--sp];name=to_string(out,a);
            {
                struct ruffle_avm2_object*obj=object_at(out,b);int found=0;
                if(obj&&obj->kind==1&&strcmp(name,"length")==0)found=1;
                if(obj)for(unsigned j=0;j<obj->property_count;j++)
                    if(strcmp(obj->properties[j].name,name)==0)found=1;
                if(push(stack,&sp,vbool(found)))return -1;
            }
            break;
        }
        case 0xc5: case 0xc6: case 0xc7:
            if(sp<2)return -1;
            b=stack[--sp];a=stack[--sp];
            if(op==0xc5)v=vnum((int32_t)to_number(a)+(int32_t)to_number(b));
            else if(op==0xc6)v=vnum((int32_t)to_number(a)-(int32_t)to_number(b));
            else v=vnum((int32_t)to_number(a)*(int32_t)to_number(b));
            if(push(stack,&sp,v))return -1;
            break;
        case 0x10: case 0x11: case 0x12: case 0x13: case 0x14:
        case 0x15: case 0x16: case 0x17: case 0x18: case 0x19: case 0x1a: {
            int take=1; int32_t off; long target;
            if(pc+3>m->code_length)return -1;
            off=read_s24(m->code+pc);pc+=3;
            if(op!=0x10) {
                if(!sp)return -1; a=stack[--sp];
                if(op==0x11)take=truth(a);
                else if(op==0x12)take=!truth(a);
                else {
                    if(!sp)return -1;b=stack[--sp];
                    if(op==0x13)take=equal(a,b,0);
                    else if(op==0x14)take=!equal(a,b,0);
                    else if(op==0x19)take=equal(a,b,1);
                    else if(op==0x1a)take=!equal(a,b,1);
                    else take=compare(a,b,op);
                }
            }
            target=(long)pc+off;
            if(take){if(target<0||(size_t)target>m->code_length)return -1;pc=(size_t)target;}
            break;
        }
        case 0x1b: {
            int32_t def; uint32_t count; long target;
            if(pc+3>m->code_length || !sp)return -1;
            def=read_s24(m->code+pc);pc+=3;
            if(read_u30(m,&pc,&count)||count>4095u||pc+(size_t)(count+1u)*3u>m->code_length)return -1;
            index=(uint32_t)to_number(stack[--sp]);target=(long)opcode_pc+def;
            for(uint32_t i=0;i<=count;i++)if(i==index)target=(long)opcode_pc+read_s24(m->code+pc+i*3u);
            if(target<0||(size_t)target>m->code_length)return -1;
            pc=(size_t)target;break;
        }
        case 0x47: *returned=vtype(V_UNDEFINED); return 0;
        case 0x48: if(!sp)return -1;*returned=stack[--sp];return 0;
        default: return -2; /* Object model, multinames, calls and host APIs are not yet implemented. */
        }
    }
    if(steps>=VM_BUDGET)return -3;
    *returned=vtype(V_UNDEFINED);
    return 0;
}
int ruffle_avm2_execute(const struct ruffle_abc_info *abc,uint32_t method,
                        struct ruffle_avm2_result *out) {
    avm2_value global,result,receiver=vtype(V_UNDEFINED);
    if(!abc||!out)return -1;
    memset(out,0,sizeof(*out));
    global=object_new(out,0);
    if(global.type!=V_OBJECT||initialize_global(out,global))return -1;
    if(avm2_execute_internal(abc,method,out,global,receiver,0,0,0,&result))return -1;
    out->value=result;
    return 0;
}
int ruffle_avm2_execute_scripts(const struct ruffle_abc_info *abc,
                                struct ruffle_avm2_result *out) {
    avm2_value global,result=vtype(V_UNDEFINED),receiver=vtype(V_UNDEFINED);
    uint32_t count;
    if(!abc||!out)return -1;
    memset(out,0,sizeof(*out));
    global=object_new(out,0);
    if(global.type!=V_OBJECT||initialize_global(out,global))return -1;
    count=abc->script_count<RUFFLE_ABC_MAX_SCRIPTS?abc->script_count:RUFFLE_ABC_MAX_SCRIPTS;
    for(uint32_t i=0;i<count;i++) {
        uint32_t method=abc->script_init[i];
        if(method>=abc->method_count||method>=RUFFLE_ABC_MAX_METHODS)return -1;
        if(!abc->methods[method].code)continue;
        if(avm2_execute_internal(abc,method,out,global,receiver,0,0,0,&result))return -1;
    }
    out->value=result;
    return 0;
}
