/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/avm1/avm1.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
 struct ruffle_avm1 vm;
 /* ActionPush integer 7, ActionPush integer 5, ActionAdd, ActionEnd. */
 const uint8_t code[]={0x96,5,0,7,7,0,0,0,0x96,5,0,7,5,0,0,0,0x0a,0};
 ruffle_avm1_init(&vm);
 assert(ruffle_avm1_execute(&vm,code,sizeof code)==0);
 assert(vm.sp==1&&vm.stack[0].number==12);
 puts("AVM1 numeric smoke test passed");return 0;
}
