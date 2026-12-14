/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/avm2/abc.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
 const uint8_t empty_abc[]={16,0,46,0,1,1,1,1,1,1,1,0,0,0,0,0};
 const uint8_t numeric_abc[]={
  16,0,46,0, 1,1,1,1,1,1,1,
  1, 0,0,0,0, 0,0,0, 1,
  0,2,1,0,0,6, 0x24,7,0x24,5,0xa0,0x48, 0,0
 };
 struct ruffle_abc_info info;double result=0;
 assert(ruffle_abc_parse(empty_abc,sizeof empty_abc,&info)==0);
 assert(info.major_version==46&&info.minor_version==16&&info.method_count==0);
 assert(ruffle_abc_parse(numeric_abc,sizeof numeric_abc,&info)==0);
 assert(info.method_count==1&&info.body_count==1);
 assert(ruffle_avm2_execute_numeric(&info,0,&result)==0&&result==12);
 {
  const uint8_t unary[]={0x24,5,0x91,0x93,0x48};
  info.methods[1].code=unary;info.methods[1].code_length=sizeof unary;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute_numeric(&info,1,&result)==0&&result==5);
 }
 {
  const uint8_t local[]={0x24,10,0x63,0x00,0x92,0x00,0x62,0x00,0x48};
  info.methods[1].code=local;info.methods[1].code_length=sizeof local;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute_numeric(&info,1,&result)==0&&result==11);
 }
 {
  const uint8_t dbl[]={0x2f,0x01,0x48};
  info.double_count=2;info.doubles[1]=3.25;info.methods[1].code=dbl;info.methods[1].code_length=sizeof dbl;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute_numeric(&info,1,&result)==0&&result==3.25);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t concat[]={0x2c,0x01,0x2c,0x01,0xa0,0x48};
  info.string_count=2;strcpy(info.strings[1],"flash");
  info.methods[1].code=concat;info.methods[1].code_length=sizeof concat;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(value.value.type==4&&strcmp(value.value.string,"flashflash")==0);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t truth_branch[]={0x26,0x11,0x03,0x00,0x00,0x24,9,0x48,0x24,4,0x48};
  info.methods[1].code=truth_branch;info.methods[1].code_length=sizeof truth_branch;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0&&value.value.number==4);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t object_code[]={0x2c,0x01,0x24,7,0x55,0x01,0x66,0x01,0x48};
  info.string_count=2;strcpy(info.strings[1],"score");
  info.multiname_count=2;info.multiname_string[1]=1;
  info.methods[1].code=object_code;info.methods[1].code_length=sizeof object_code;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(value.value.type==3&&value.value.number==7);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t array_length[]={0x24,4,0x24,9,0x56,0x02,0x66,0x02,0x48};
  info.string_count=3;strcpy(info.strings[2],"length");
  info.multiname_count=3;info.multiname_string[2]=2;
  info.methods[1].code=array_length;info.methods[1].code_length=sizeof array_length;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(value.value.type==3&&value.value.number==2);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t array_push[]={0x24,4,0x24,9,0x56,0x02,0x24,7,0x46,0x03,0x01,0x48};
  info.string_count=4;strcpy(info.strings[3],"push");
  info.multiname_count=4;info.multiname_string[3]=3;
  info.methods[1].code=array_push;info.methods[1].code_length=sizeof array_push;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(value.value.type==3&&value.value.number==3);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t callee[]={0xd1,0x24,1,0xa0,0x48};
  static const uint8_t caller[]={0x20,0x24,3,0x44,1,1,0x48};
  info.methods[1].code=callee;info.methods[1].code_length=sizeof callee;info.methods[1].local_count=2;
  info.method_count=2;info.method_param_count[1]=1;
  info.methods[0].code=caller;info.methods[0].code_length=sizeof caller;info.methods[0].local_count=1;
  assert(ruffle_avm2_execute(&info,0,&value)==0);
  assert(value.value.type==3&&value.value.number==4);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t callee[]={0xd1,0x24,2,0xa2,0x48};
  static const uint8_t caller[]={0x20,0x40,1,0x24,6,0x41,1,0x48};
  info.methods[1].code=callee;info.methods[1].code_length=sizeof callee;info.methods[1].local_count=2;
  info.method_count=2;info.method_param_count[1]=1;
  info.methods[0].code=caller;info.methods[0].code_length=sizeof caller;info.methods[0].local_count=1;
  assert(ruffle_avm2_execute(&info,0,&value)==0);
  assert(value.value.type==3&&value.value.number==12);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t init_script[]={0x64,0x24,7,0x68,0x01,0x47};
  info.string_count=2;strcpy(info.strings[1],"booted");
  info.multiname_count=2;info.multiname_string[1]=1;
  info.method_count=2;info.methods[1].code=init_script;
  info.methods[1].code_length=sizeof init_script;info.methods[1].local_count=1;
  info.script_count=1;info.script_init[0]=1;
  assert(ruffle_avm2_execute_scripts(&info,&value)==0);
  {
   int found=0;
   for(unsigned i=0;i<value.objects[0].property_count;i++)
    if(strcmp(value.objects[0].properties[i].name,"booted")==0){
     assert(value.objects[0].properties[i].value.number==7);found=1;
    }
   assert(value.object_count>=2&&found);
  }
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t number_call[]={0x64,0x2c,0x02,0x46,0x01,0x01,0x48};
  info.string_count=3;strcpy(info.strings[1],"Number");strcpy(info.strings[2],"42.5");
  info.multiname_count=2;info.multiname_string[1]=1;
  info.methods[1].code=number_call;info.methods[1].code_length=sizeof number_call;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(value.value.type==3&&value.value.number==42.5);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t math_floor[]={0x64,0x66,0x01,0x2f,0x01,0x46,0x02,0x01,0x48};
  info.string_count=3;strcpy(info.strings[1],"Math");strcpy(info.strings[2],"floor");
  info.multiname_count=3;info.multiname_string[1]=1;info.multiname_string[2]=2;
  info.double_count=2;info.doubles[1]=2.75;
  info.methods[1].code=math_floor;info.methods[1].code_length=sizeof math_floor;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(value.value.type==3&&value.value.number==2);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t trace_call[]={0x64,0x2c,0x02,0x46,0x01,0x01,0x47};
  info.string_count=3;strcpy(info.strings[1],"trace");strcpy(info.strings[2],"boot trace");
  info.multiname_count=2;info.multiname_string[1]=1;
  info.methods[1].code=trace_call;info.methods[1].code_length=sizeof trace_call;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(strcmp(value.last_trace,"boot trace")==0);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t coerce_integer[]={0x2c,0x01,0x83,0x48};
  info.string_count=2;strcpy(info.strings[1],"45.75");
  info.methods[1].code=coerce_integer;info.methods[1].code_length=sizeof coerce_integer;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(value.value.type==3&&value.value.number==45);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t xml_escape[]={0x2c,0x01,0x71,0x48};
  info.string_count=2;strcpy(info.strings[1],"<node>&");
  info.methods[1].code=xml_escape;info.methods[1].code_length=sizeof xml_escape;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(value.value.type==4&&strcmp(value.value.string,"&lt;node&gt;&amp;")==0);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t add_int[]={0x24,3,0x24,4,0xc5,0x48};
  info.methods[1].code=add_int;info.methods[1].code_length=sizeof add_int;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(value.value.type==3&&value.value.number==7);
 }
 {
  struct ruffle_avm2_result value;
  static const uint8_t is_number[]={0x24,4,0xb2,0x01,0x48};
  info.string_count=2;strcpy(info.strings[1],"Number");
  info.multiname_count=2;info.multiname_string[1]=1;
  info.methods[1].code=is_number;info.methods[1].code_length=sizeof is_number;info.methods[1].local_count=1;
  assert(ruffle_avm2_execute(&info,1,&value)==0);
  assert(value.value.type==2&&value.value.number==1);
 }
 puts("AVM2 values, objects, calls, script startup, globals, coercion, XML, types and integer opcodes passed");return 0;
}
