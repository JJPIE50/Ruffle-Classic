/* SPDX-License-Identifier: GPL-3.0-only */
#include "stream.h"
#include <string.h>
int ruffle_audio_stream_init(struct ruffle_audio_stream*s,int16_t*buf,size_t cap,uint32_t rate,uint8_t ch)
{
 if(!s||!buf||!cap||!rate||(ch!=1&&ch!=2))return -1;
 memset(s,0,sizeof(*s));s->storage=buf;s->capacity_frames=cap;s->sample_rate=rate;s->channels=ch;return 0;
}
int ruffle_audio_stream_write(struct ruffle_audio_stream*s,const int16_t*src,size_t frames)
{
 if(!s||!src||!s->storage||frames>s->capacity_frames-s->queued_frames){if(s)s->overruns++;return -1;}
 for(size_t f=0;f<frames;f++){
  size_t at=(s->write_frame+f)%s->capacity_frames;
  for(unsigned c=0;c<s->channels;c++)s->storage[at*s->channels+c]=src[f*s->channels+c];
 }
 s->write_frame=(s->write_frame+frames)%s->capacity_frames;s->queued_frames+=frames;return 0;
}
size_t ruffle_audio_stream_read(struct ruffle_audio_stream*s,int16_t*out,size_t frames)
{
 size_t take;if(!s||!out||!s->storage)return 0;
 take=frames<s->queued_frames?frames:s->queued_frames;
 for(size_t f=0;f<take;f++){
  size_t at=(s->read_frame+f)%s->capacity_frames;
  for(unsigned c=0;c<s->channels;c++)out[f*s->channels+c]=s->storage[at*s->channels+c];
 }
 for(size_t f=take;f<frames;f++)for(unsigned c=0;c<s->channels;c++)out[f*s->channels+c]=0;
 s->read_frame=(s->read_frame+take)%s->capacity_frames;s->queued_frames-=take;
 if(take<frames)s->underruns++;
 return take;
}
size_t ruffle_audio_stream_available(const struct ruffle_audio_stream*s){return s?s->queued_frames:0;}
size_t ruffle_audio_stream_free(const struct ruffle_audio_stream*s){return s?s->capacity_frames-s->queued_frames:0;}
void ruffle_audio_stream_reset(struct ruffle_audio_stream*s){if(s){s->read_frame=0;s->write_frame=0;s->queued_frames=0;}}
