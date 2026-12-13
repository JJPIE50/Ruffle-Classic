/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_AUDIO_STREAM_H
#define RUFFLE_AUDIO_STREAM_H
#include <stddef.h>
#include <stdint.h>
struct ruffle_audio_stream {
 int16_t *storage;
 size_t capacity_frames,read_frame,write_frame,queued_frames;
 uint32_t sample_rate;
 uint8_t channels;
 uint32_t underruns,overruns;
};
/* Caller owns storage; capacity is expressed in sample frames, not samples. */
int ruffle_audio_stream_init(struct ruffle_audio_stream *stream,int16_t *storage,
 size_t capacity_frames,uint32_t sample_rate,uint8_t channels);
/* All writes/reads are frame-aligned. A full queue rejects the complete write. */
int ruffle_audio_stream_write(struct ruffle_audio_stream *stream,const int16_t *samples,size_t frames);
size_t ruffle_audio_stream_read(struct ruffle_audio_stream *stream,int16_t *out,size_t frames);
size_t ruffle_audio_stream_available(const struct ruffle_audio_stream *stream);
size_t ruffle_audio_stream_free(const struct ruffle_audio_stream *stream);
void ruffle_audio_stream_reset(struct ruffle_audio_stream *stream);
#endif
