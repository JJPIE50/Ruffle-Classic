/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_SWF_STREAM_H
#define RUFFLE_SWF_STREAM_H
#include <stddef.h>
#include <stdint.h>
#include "stream.h"
struct ruffle_swf_stream {
 uint32_t sample_rate;
 uint16_t samples_per_block;
 uint8_t format,rate_index,sample_16,channels;
 int16_t latency_seek;
 uint8_t valid;
 uint32_t blocks_decoded,decode_errors;
};
/* Parse SoundStreamHead (18) or SoundStreamHead2 (45) tag data. */
int ruffle_swf_stream_init(struct ruffle_swf_stream *decoder,uint16_t tag_code,
 const uint8_t *tag,size_t size);
/* Decode one SoundStreamBlock (19) into caller scratch and enqueue interleaved PCM frames.
   scratch_capacity is measured in int16_t samples; returns decoded sample frames. */
int ruffle_swf_stream_decode_block(struct ruffle_swf_stream *decoder,
 const uint8_t *tag,size_t size,struct ruffle_audio_stream *queue,
 int16_t *scratch,size_t scratch_capacity);
#endif
