/* SPDX-License-Identifier: GPL-3.0-only */
#include "eapp_draw.h"
#include "src/swf/decompress.h"
#include "src/player/player.h"
#include <string.h>
#define COLOR_BG 0x0000
#define COLOR_WHITE 0xffff
#define COLOR_MUTED 0x9cf3
#define COLOR_ACCENT 0x07ff
#define COLOR_PANEL 0x2104
#define RUFFLE_MAX_SWF_BYTES (4u*1024u*1024u)
static struct ruffle_player player;
static uint8_t *movie_bytes;
static size_t movie_size;
static uint32_t last_tick;
static int loaded,selection,load_error;
static void *app_alloc(size_t n){return eapp_alloc(n);}
static void app_free(void*p){eapp_free(p);}
static void unload_movie(void){ruffle_player_destroy(&player);if(movie_bytes)eapp_free(movie_bytes);movie_bytes=0;movie_size=0;loaded=0;load_error=0;memset(&player,0,sizeof player);}
static int load_default_movie(void){
 struct eapp_file*file;uint8_t*raw,*expanded;uint32_t raw_size,declared;size_t expanded_size=0;int got,rc;
 unload_movie();file=eapp_file_open("game.swf");if(!file){load_error=1;return -1;}
 raw_size=eapp_file_size(file);if(raw_size<8||raw_size>RUFFLE_MAX_SWF_BYTES){eapp_file_close(file);load_error=2;return -1;}
 raw=(uint8_t*)eapp_alloc(raw_size);if(!raw){eapp_file_close(file);load_error=3;return -1;}
 got=eapp_file_read(file,raw,raw_size);eapp_file_close(file);if(got!=(int)raw_size){eapp_free(raw);load_error=4;return -1;}
 declared=(uint32_t)raw[4]|((uint32_t)raw[5]<<8)|((uint32_t)raw[6]<<16)|((uint32_t)raw[7]<<24);
 if(declared<8||declared>RUFFLE_MAX_SWF_BYTES){eapp_free(raw);load_error=2;return -1;}
 expanded=(uint8_t*)eapp_alloc(declared);if(!expanded){eapp_free(raw);load_error=3;return -1;}
 rc=ruffle_swf_expand(raw,raw_size,expanded,declared,&expanded_size,app_alloc,app_free);eapp_free(raw);
 if(rc!=RUFFLE_EXPAND_OK||ruffle_player_load(&player,expanded,expanded_size)!=0){eapp_free(expanded);load_error=5;return -1;}
 movie_bytes=expanded;movie_size=expanded_size;loaded=1;ruffle_player_pointer_move(&player,160,120,320,240);last_tick=eapp_ticks_ms();
 eapp_log("ruffleclassic: SWF loaded into native player");return 0;
}
static void init(void){eapp_log("ruffleclassic: native Flash runtime starting");eapp_random_seed(eapp_ticks_ms()^0x52554646u);}
static void input(const struct eapp_input_event*event){
 if(event->type!=EAPP_INPUT_PRESS)return;
 switch(event->button){
 case EAPP_BUTTON_MENU:eapp_request_exit();break;
 case EAPP_BUTTON_PREVIOUS:if(loaded)ruffle_player_pointer_move(&player,-8,0,320,240);else selection=selection>0?selection-1:2;break;
 case EAPP_BUTTON_NEXT:if(loaded)ruffle_player_pointer_move(&player,8,0,320,240);else selection=selection<2?selection+1:0;break;
 case EAPP_BUTTON_CENTER:
  if(loaded){(void)ruffle_player_click(&player);break;}
  if(selection==0)(void)load_default_movie();
  else if(selection==1&&loaded){if(player.timeline.playing)ruffle_timeline_stop(&player.timeline);else ruffle_timeline_play(&player.timeline);}
  else if(selection==2&&loaded)ruffle_player_seek(&player,(uint16_t)(player.timeline.current_frame+1));
  break;
 case EAPP_BUTTON_PLAY:if(loaded){if(player.timeline.playing)ruffle_timeline_stop(&player.timeline);else ruffle_timeline_play(&player.timeline);}break;
 default:break;
 }
}
static void frame(const struct eapp_frame*frame){
 const struct eapp_framebuffer*fb=&frame->framebuffer;uint32_t now,elapsed;char text[16];
 if(!fb->pixels)return;now=eapp_ticks_ms();elapsed=now-last_tick;last_tick=now;
 if(loaded)ruffle_player_tick(&player,elapsed);
 if(loaded)ruffle_player_render(&player,fb);else eapp_clear(fb,COLOR_BG);
 eapp_draw_text(fb,10,7,"RUFFLE CLASSIC",COLOR_WHITE,2);
 eapp_draw_text(fb,10,25,"NATIVE FLASH PLAYER",COLOR_ACCENT,1);
 eapp_draw_line(fb,8,39,(int)fb->width-8,39,COLOR_MUTED);
 eapp_fill_round_rect(fb,8,47,(int)fb->width-16,25,5,selection==0?COLOR_PANEL:COLOR_BG);
 eapp_draw_text(fb,15,55,"LOAD GAME.SWF",selection==0?COLOR_ACCENT:COLOR_WHITE,1);
 eapp_fill_round_rect(fb,8,76,(int)fb->width-16,25,5,selection==1?COLOR_PANEL:COLOR_BG);
 eapp_draw_text(fb,15,84,loaded&&player.timeline.playing?"PAUSE TIMELINE":"PLAY TIMELINE",selection==1?COLOR_ACCENT:COLOR_WHITE,1);
 eapp_fill_round_rect(fb,8,105,(int)fb->width-16,25,5,selection==2?COLOR_PANEL:COLOR_BG);
 eapp_draw_text(fb,15,113,"NEXT FRAME",selection==2?COLOR_ACCENT:COLOR_WHITE,1);
 if(!loaded){
  const char*msg=load_error==1?"GAME.SWF NOT FOUND":load_error==2?"SWF EXCEEDS MEMORY LIMIT":load_error==3?"NOT ENOUGH APP HEAP":load_error==4?"FILE READ FAILED":load_error==5?"INVALID/UNSUPPORTED SWF":"READY - LOAD A MOVIE";
  eapp_draw_text(fb,10,143,msg,COLOR_MUTED,1);eapp_draw_text(fb,10,159,"ADD GAME.SWF TO PACKAGE",COLOR_MUTED,1);
 }else{
  eapp_draw_text(fb,10,140,"SWF VERSION:",COLOR_MUTED,1);eapp_draw_text(fb,100,140,player.movie.header.version_text,COLOR_WHITE,1);
  eapp_draw_text(fb,10,153,"FRAME:",COLOR_MUTED,1);
  text[0]=(char)('0'+((player.timeline.current_frame+1)/10)%10);text[1]=(char)('0'+(player.timeline.current_frame+1)%10);text[2]='/';
  text[3]=(char)('0'+(player.movie.frame_count/10)%10);text[4]=(char)('0'+player.movie.frame_count%10);text[5]=0;eapp_draw_text(fb,65,153,text,COLOR_WHITE,1);
  eapp_draw_text(fb,10,166,"SHAPES:",COLOR_MUTED,1);text[0]=(char)('0'+(player.movie.shape_count/100)%10);text[1]=(char)('0'+(player.movie.shape_count/10)%10);text[2]=(char)('0'+player.movie.shape_count%10);text[3]=0;eapp_draw_text(fb,65,166,text,COLOR_WHITE,1);
  eapp_draw_text(fb,10,179,"TAGS:",COLOR_MUTED,1);text[0]=(char)('0'+(player.movie.tag_count/100)%10);text[1]=(char)('0'+(player.movie.tag_count/10)%10);text[2]=(char)('0'+player.movie.tag_count%10);text[3]=0;eapp_draw_text(fb,65,179,text,COLOR_WHITE,1);
  if(player.has_abc)eapp_draw_text(fb,130,179,"ABC FOUND",COLOR_ACCENT,1);
 }
 eapp_draw_line(fb,8,(int)fb->height-22,(int)fb->width-8,(int)fb->height-22,COLOR_MUTED);
 eapp_draw_text(fb,10,(int)fb->height-15,"CLICK SELECT  MENU EXIT",COLOR_WHITE,1);
 (void)movie_size;
}
static void shutdown(void){unload_movie();eapp_log("ruffleclassic: shutdown");}
const struct eapp eapp_application={.package_id="ruffleclassic",.init=init,.input=input,.frame=frame,.shutdown=shutdown,.handles_music_buttons=1};
