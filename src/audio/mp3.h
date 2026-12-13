/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_MP3_H
#define RUFFLE_MP3_H
#include <stddef.h>
#include <stdint.h>
int ruffle_mp3_decode(const uint8_t *data,size_t size,int16_t *output,
                      size_t output_capacity_samples,size_t *output_samples,
                      uint32_t *sample_rate,uint32_t *channels);
#endif
