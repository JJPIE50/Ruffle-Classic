/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_TEXT_H
#define RUFFLE_TEXT_H
#include "eapp_draw.h"
void ruffle_text_draw_ascii(const struct eapp_framebuffer*fb,int x,int y,const char*utf8,
                            uint16_t color,unsigned scale);
#endif
