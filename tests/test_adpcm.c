/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/audio/adpcm.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 const uint8_t data[]={0x80,0x00,0x00,0x19};
 int16_t output[2];size_t samples=0;
 assert(ruffle_adpcm_decode(data,sizeof data,2,1,output,2,&samples)==0);
 assert(samples==2&&output[0]==1&&output[1]==0);
 puts("Flash ADPCM 4-bit decode test passed");return 0;
}
