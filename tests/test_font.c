/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/text/font.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 const uint8_t define_font2[]={1,0,4,0,0,1,0,4,0,6,0,0,0,65,0};
 const uint8_t define_text[]={10,0,8,0,0,1,8,0x8c,1,0,0,0,0,240,0,1,0x3c,0,0};
 struct ruffle_font_bank bank;struct eapp_framebuffer fb={0,320,240,320};struct ruffle_matrix m;
 ruffle_font_bank_init(&bank);
 assert(ruffle_font_parse_tag(&bank,48,define_font2,sizeof define_font2)==0);
 assert(bank.count==1&&bank.fonts[0].id==1&&bank.fonts[0].glyph_count==1&&bank.fonts[0].codes[0]==65);
 assert(bank.fonts[0].glyphs[0].data==define_font2+11&&bank.fonts[0].glyphs[0].size==2);
 ruffle_matrix_identity(&m);
 assert(ruffle_font_render_glyph(&bank,1,0,&fb,&m,0xffff)==0);
 assert(ruffle_text_render_tag(define_text,sizeof define_text,11,&bank,&fb,&m)==0);
 puts("DefineFont2 mapping and DefineText fallback test passed");return 0;
}
