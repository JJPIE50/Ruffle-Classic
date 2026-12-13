/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/swf/swf.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    const uint8_t movie[] = {
        'F','W','S',6,18,0,0,0,
        0x08,0x00, 0x00,0x0c, 1,0,
        0x40,0x00, 0x00,0x00
    };
    struct ruffle_swf_movie parsed;
    assert(ruffle_swf_parse(movie, sizeof movie, &parsed) == 0);
    assert(parsed.header.valid && parsed.header.version == 6);
    assert(parsed.frame_count == 1 && parsed.has_end_tag);
    assert(parsed.tag_count == 2);
    puts("SWF parser tests passed");
    return 0;
}
