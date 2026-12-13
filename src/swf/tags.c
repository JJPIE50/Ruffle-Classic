/* SPDX-License-Identifier: GPL-3.0-only */
#include "swf.h"
#include <string.h>

struct bit_reader { const uint8_t *p; size_t n, bit; };

static int getbits(struct bit_reader *r, unsigned count, uint32_t *out)
{
    uint32_t value = 0;
    unsigned i;
    if (count > 32 || r->bit + count > r->n * 8u) return -1;
    for (i = 0; i < count; ++i) {
        size_t bit = r->bit++;
        value = (value << 1) |
            ((r->p[bit >> 3] >> (7u - (bit & 7u))) & 1u);
    }
    *out = value;
    return 0;
}

static int32_t signed_value(uint32_t value, unsigned count)
{
    if (count && count < 32 && (value & (1u << (count - 1u))))
        value |= (~0u << count);
    return (int32_t)value;
}

static uint16_t read16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
        ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int ruffle_swf_parse(const uint8_t *bytes, size_t size,
                     struct ruffle_swf_movie *out)
{
    struct bit_reader reader;
    uint32_t nbits, value;
    size_t pos;
    int header_result;

    if (!bytes || !out || size < 8) return -1;
    memset(out, 0, sizeof(*out));
    header_result = ruffle_swf_parse_header(bytes, size, (uint32_t)size,
                                            &out->header);
    if (header_result) return header_result;
    if (out->header.compressed) return -2;

    reader.p = bytes + 8;
    reader.n = size - 8;
    reader.bit = 0;
    if (getbits(&reader, 5, &nbits) || nbits > 31) return -1;
    if (getbits(&reader, nbits, &value)) return -1;
    out->stage_x_min = signed_value(value, nbits);
    if (getbits(&reader, nbits, &value)) return -1;
    out->stage_x_max = signed_value(value, nbits);
    if (getbits(&reader, nbits, &value)) return -1;
    out->stage_y_min = signed_value(value, nbits);
    if (getbits(&reader, nbits, &value)) return -1;
    out->stage_y_max = signed_value(value, nbits);

    pos = 8 + (reader.bit + 7u) / 8u;
    if (pos + 4 > size) return -1;
    out->frame_rate_8_8 = read16(bytes + pos);
    out->frame_count = read16(bytes + pos + 2);
    pos += 4;

    while (pos < size) {
        uint16_t record;
        uint32_t code, length;
        if (pos + 2 > size) return -1;
        record = read16(bytes + pos);
        pos += 2;
        code = record >> 6;
        length = record & 63u;
        if (length == 63u) {
            if (pos + 4 > size) return -1;
            length = read32(bytes + pos);
            pos += 4;
        }
        if (length > size - pos) return -1;
        ++out->tag_count;
        switch (code) {
        case 0:
            out->has_end_tag = 1;
            return 0;
        case 2: case 22: case 32: case 83:
            ++out->shape_count;
            break;
        case 6: case 20: case 21: case 35: case 36: case 90:
            ++out->bitmap_count;
            break;
        case 11: case 33: case 37:
            ++out->text_count;
            break;
        case 12: case 59:
            ++out->action_count;
            break;
        case 14: case 15: case 18: case 19: case 45:
            ++out->sound_count;
            break;
        case 39:
            ++out->sprite_count;
            break;
        default:
            break;
        }
        pos += length;
    }
    return -1;
}
