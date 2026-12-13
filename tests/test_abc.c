/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/avm2/abc.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
 const uint8_t abc[]={16,0,46,0, 1,1,1,1,1,1,1, 0,0,0,0,0};
 struct ruffle_abc_info info;
 assert(ruffle_abc_parse(abc,sizeof abc,&info)==0);
 assert(info.major_version==46&&info.minor_version==16&&info.method_count==0);
 puts("ABC structure parser smoke test passed");return 0;
}
