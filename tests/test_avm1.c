/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/avm1/avm1.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 struct ruffle_avm1 vm;
 const uint8_t code[]={0x96,5,0,7,7,0,0,0,0x96,5,0,7,5,0,0,0,0x0a,0};
 const uint8_t branch[]={0x96,2,0,5,0,0x9d,2,0,8,0,0x96,5,0,7,7,0,0,0,0};
 const uint8_t object_code[]={0x96,3,0,0,'x',0,0x96,5,0,7,9,0,0,0,0x96,5,0,7,1,0,0,0,0x43,
  0x96,3,0,0,'x',0,0x4e,0};
 ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,code,sizeof code)==0);assert(vm.sp==1&&vm.stack[0].number==12);
 ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,branch,sizeof branch)==0);assert(vm.sp==1&&vm.stack[0].number==7);
 ruffle_avm1_init(&vm);assert(ruffle_avm1_execute(&vm,object_code,sizeof object_code)==0);assert(vm.sp==1&&vm.stack[0].number==9);
 puts("AVM1 arithmetic, branches and object member tests passed");return 0;
}
