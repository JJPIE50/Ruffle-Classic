/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_ADPCM_H
#define RUFFLE_ADPCM_H
#include <stddef.h>
#include <stdint.h>
/* Decodes Flash/SWF ADPCM frames (2..5 bit codes, MSB first) to interleaved
   signed 16-bit PCM. samples_per_channel comes from the DefineSound tag. */
int ruffle_adpcm_decode(const uint8_t *data,size_t size,uint32_t samples_per_channel,
                        uint32_t channels,int16_t *output,size_t output_capacity_samples,
                        size_t *output_samples);
#endif
