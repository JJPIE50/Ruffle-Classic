/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/avm2/abc.h"
#include <assert.h>
#include <stdio.h>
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
 puts("ABC parser and AVM2 numeric smoke test passed");return 0;
}
