/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/avm1/avm1.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void put16(uint8_t*out,size_t*at,uint16_t v){out[(*at)++]=(uint8_t)v;out[(*at)++]=(uint8_t)(v>>8);}
static void push_int(uint8_t*out,size_t*at,int32_t v){
 out[(*at)++]=0x96;put16(out,at,5);out[(*at)++]=7;
 out[(*at)++]=(uint8_t)v;out[(*at)++]=(uint8_t)(v>>8);
 out[(*at)++]=(uint8_t)(v>>16);out[(*at)++]=(uint8_t)(v>>24);
}
static void push_string(uint8_t*out,size_t*at,const char*s){
 size_t n=strlen(s);out[(*at)++]=0x96;put16(out,at,(uint16_t)(n+2));out[(*at)++]=0;
 memcpy(out+*at,s,n+1);*at+=n+1;
}
static void push_float(uint8_t*out,size_t*at,float f){
 union {float f;uint32_t u;}v;v.f=f;out[(*at)++]=0x96;put16(out,at,5);out[(*at)++]=1;
 out[(*at)++]=(uint8_t)v.u;out[(*at)++]=(uint8_t)(v.u>>8);out[(*at)++]=(uint8_t)(v.u>>16);out[(*at)++]=(uint8_t)(v.u>>24);
}
int main(void){
 struct ruffle_avm1 vm;
 const uint8_t code[]={0x96,5,0,7,7,0,0,0,0x96,5,0,7,5,0,0,0,0x0a,0};
 const uint8_t branch[]={0x96,2,0,5,0,0x9d,2,0,8,0,0x96,5,0,7,7,0,0,0,0};
 const uint8_t object_code[]={0x96,3,0,0,'x',0,0x96,5,0,7,9,0,0,0,0x96,5,0,7,1,0,0,0,0x43,
  0x96,3,0,0,'x',0,0x4e,0};
 ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,code,sizeof code)==0);assert(vm.sp==1&&vm.stack[0].number==12);
 ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,branch,sizeof branch)==0);assert(vm.sp==1&&vm.stack[0].number==7);
 ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,object_code,sizeof object_code)==0);assert(vm.sp==1&&vm.stack[0].number==9);
 {
  uint8_t program[160],body[40];size_t n=0,b=0;
  body[b++]=0x96;put16(body,&b,6);body[b++]=0;memcpy(body+b,"left",5);b+=5;body[b++]=0x1c;
  body[b++]=0x96;put16(body,&b,7);body[b++]=0;memcpy(body+b,"right",6);b+=6;body[b++]=0x1c;
  body[b++]=0x0a;body[b++]=0x3e;
  program[n++]=0x9b;put16(program,&n,(uint16_t)(5+2+5+6+2+b));
  memcpy(program+n,"add2",5);n+=5;put16(program,&n,2);
  memcpy(program+n,"left",5);n+=5;memcpy(program+n,"right",6);n+=6;
  put16(program,&n,(uint16_t)b);memcpy(program+n,body,b);n+=b;
  push_int(program,&n,2);push_int(program,&n,3);push_int(program,&n,2);push_string(program,&n,"add2");
  program[n++]=0x3d;program[n++]=0;
  ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,program,n)==0);
  assert(vm.sp==1&&vm.stack[0].number==5&&vm.function_count==1);
 }
 {
  uint8_t program[80];size_t n=0;
  push_string(program,&n,"42");push_int(program,&n,1);push_string(program,&n,"Number");program[n++]=0x3d;program[n++]=0;
  ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,program,n)==0);
  assert(vm.sp==1&&vm.stack[0].number==42);
 }
 {
  uint8_t program[80];size_t n=0;
  push_float(program,&n,2.75f);push_int(program,&n,1);push_string(program,&n,"Math");program[n++]=0x1c;
  push_string(program,&n,"floor");program[n++]=0x52;program[n++]=0;
  ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,program,n)==0);
  assert(vm.sp==1&&vm.stack[0].number==2);
 }
 {
  uint8_t program[80];size_t n=0;
  push_string(program,&n,"hello");push_int(program,&n,1);push_string(program,&n,"trace");program[n++]=0x3d;program[n++]=0;
  ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,program,n)==0);
  assert(strcmp(vm.last_trace,"hello")==0&&vm.sp==1&&vm.stack[0].type==AVM1_UNDEFINED);
 }
 {
  uint8_t program[96];size_t n=0;
  push_int(program,&n,1);push_int(program,&n,1);push_string(program,&n,"flash");
  push_string(program,&n,"charAt");program[n++]=0x52;
  ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,program,n)==0);
  assert(vm.sp==1&&vm.stack[0].type==AVM1_STRING&&strcmp(vm.stack[0].string,"l")==0);
 }
 {
  uint8_t program[160];size_t n=0;
  ruffle_avm1_init(&vm);
  push_int(program,&n,4);push_int(program,&n,9);push_int(program,&n,2);program[n++]=0x42;
  push_string(program,&n,"arr");program[n++]=0x1d;
  push_int(program,&n,7);push_int(program,&n,1);push_string(program,&n,"arr");program[n++]=0x1c;
  push_string(program,&n,"push");program[n++]=0x52;
  push_string(program,&n,"arr");program[n++]=0x1c;push_string(program,&n,"length");program[n++]=0x22;
  assert(ruffle_avm1_execute(&vm,program,n)==0);
  assert(vm.sp==2&&vm.stack[0].number==3&&vm.stack[1].number==3);
 }
 {
  uint8_t program[96];size_t n=0;
  push_string(program,&n,"  -12.75pixels");push_int(program,&n,1);
  push_string(program,&n,"parseFloat");program[n++]=0x3d;program[n++]=0;
  ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,program,n)==0);
  assert(vm.sp==1&&vm.stack[0].number==-12.75);
 }
 {
  uint8_t program[96];size_t n=0;
  push_float(program,&n,2.75f);push_int(program,&n,1);
  push_string(program,&n,"isFinite");program[n++]=0x3d;program[n++]=0;
  ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,program,n)==0);
  assert(vm.sp==1&&vm.stack[0].type==AVM1_BOOLEAN&&vm.stack[0].number==1);
 }
 {
  struct ruffle_avm1 timer_vm;static const uint8_t callback[]={0x04};
  uint8_t program[96];size_t n=0;
  ruffle_avm1_init(&timer_vm);
  strcpy(timer_vm.functions[0].name,"onPulse");
  timer_vm.functions[0].code=callback;timer_vm.functions[0].code_size=sizeof callback;
  timer_vm.function_count=1;
  push_string(program,&n,"onPulse");push_int(program,&n,10);push_int(program,&n,2);
  push_string(program,&n,"setInterval");program[n++]=0x3d;
  assert(ruffle_avm1_execute(&timer_vm,program,n)==0);
  assert(timer_vm.sp==1&&timer_vm.stack[0].number>0);
  ruffle_avm1_advance_time(&timer_vm,25);
  assert(timer_vm.frame_delta==2&&timer_vm.elapsed_ms==25);
  ruffle_avm1_advance_time(&timer_vm,5);
  assert(timer_vm.frame_delta==3&&timer_vm.elapsed_ms==30);
  {
   uint32_t timer_id=(uint32_t)timer_vm.stack[0].number;n=0;timer_vm.sp=0;
   push_int(program,&n,(int32_t)timer_id);push_int(program,&n,1);
   push_string(program,&n,"clearInterval");program[n++]=0x3d;
   assert(ruffle_avm1_execute(&timer_vm,program,n)==0);
  }
  ruffle_avm1_advance_time(&timer_vm,50);
  assert(timer_vm.frame_delta==3);
 }
 {
  struct ruffle_avm1 timeout_vm;static const uint8_t callback[]={0x04};
  uint8_t program[96];size_t n=0;
  ruffle_avm1_init(&timeout_vm);
  strcpy(timeout_vm.functions[0].name,"once");
  timeout_vm.functions[0].code=callback;timeout_vm.functions[0].code_size=sizeof callback;
  timeout_vm.function_count=1;
  push_string(program,&n,"once");push_int(program,&n,5);push_int(program,&n,2);
  push_string(program,&n,"setTimeout");program[n++]=0x3d;
  assert(ruffle_avm1_execute(&timeout_vm,program,n)==0&&timeout_vm.sp==1);
  ruffle_avm1_advance_time(&timeout_vm,4);assert(timeout_vm.frame_delta==0);
  ruffle_avm1_advance_time(&timeout_vm,1);assert(timeout_vm.frame_delta==1);
  ruffle_avm1_advance_time(&timeout_vm,100);assert(timeout_vm.frame_delta==1);
 }
 {
  struct ruffle_avm1 timeout_vm;static const uint8_t callback[]={0x04};
  uint8_t program[96];size_t n=0;
  ruffle_avm1_init(&timeout_vm);
  strcpy(timeout_vm.functions[0].name,"cancelled");
  timeout_vm.functions[0].code=callback;timeout_vm.functions[0].code_size=sizeof callback;
  timeout_vm.function_count=1;
  push_string(program,&n,"cancelled");push_int(program,&n,5);push_int(program,&n,2);
  push_string(program,&n,"setTimeout");program[n++]=0x3d;
  assert(ruffle_avm1_execute(&timeout_vm,program,n)==0);
  {
   uint32_t timer_id=(uint32_t)timeout_vm.stack[0].number;n=0;timeout_vm.sp=0;
   push_int(program,&n,(int32_t)timer_id);push_int(program,&n,1);
   push_string(program,&n,"clearTimeout");program[n++]=0x3d;
   assert(ruffle_avm1_execute(&timeout_vm,program,n)==0);
  }
  ruffle_avm1_advance_time(&timeout_vm,50);assert(timeout_vm.frame_delta==0);
 }
 {
  uint8_t program[64];size_t n=0;
  ruffle_avm1_init(&vm);ruffle_avm1_advance_time(&vm,1234);
  push_int(program,&n,0);push_string(program,&n,"getTimer");program[n++]=0x3d;
  assert(ruffle_avm1_execute(&vm,program,n)==0);
  assert(vm.sp==1&&vm.stack[0].number==1234);
 }
 puts("AVM1 functions, arrays, host APIs, interval and timeout callbacks tests passed");return 0;
}
