/* SPDX-License-Identifier: GPL-3.0-only */
#include "swf.h"

static void decimal(char *out, size_t capacity, uint32_t value)
{
    char reverse[10];
    size_t n = 0;
    if (!capacity)
        return;
    do {
        reverse[n++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value && n < sizeof reverse);

    size_t at = 0;
    while (n && at + 1 < capacity)
        out[at++] = reverse[--n];
    out[at] = '\0';
}

int ruffle_swf_parse_header(const uint8_t *bytes, size_t available,
                            uint32_t actual_file_size,
                            struct ruffle_swf_info *out)
{
    if (!bytes || !out || available < 8)
        return -1;

    out->valid = 0;
    out->compressed = 0;
    out->version = 0;
    out->declared_length = 0;
    out->version_text[0] = '\0';
    out->length_text[0] = '\0';

    if (bytes[0] == 'F' && bytes[1] == 'W' && bytes[2] == 'S') {
        out->compressed = 0;
    } else if (bytes[0] == 'C' && bytes[1] == 'W' && bytes[2] == 'S') {
        out->compressed = 1;
    } else {
        /* ZWS uses an LZMA payload and is recognized in a later milestone. */
        return -1;
    }

    out->version = bytes[3];
    out->declared_length = (uint32_t)bytes[4]
                         | ((uint32_t)bytes[5] << 8)
                         | ((uint32_t)bytes[6] << 16)
                         | ((uint32_t)bytes[7] << 24);

    /* The declared length includes the 8-byte header and must be plausible. */
    if (out->declared_length < 8 || out->declared_length > actual_file_size)
        return -1;

    decimal(out->version_text, sizeof out->version_text, out->version);
    decimal(out->length_text, sizeof out->length_text, out->declared_length);
    out->valid = 1;
    return 0;
}
