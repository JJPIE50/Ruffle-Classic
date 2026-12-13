/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_CLASSIC_SWF_H
#define RUFFLE_CLASSIC_SWF_H

#include <stddef.h>
#include <stdint.h>

struct ruffle_swf_info {
    int valid;
    int compressed;
    uint8_t version;
    uint32_t declared_length;
    char version_text[8];
    char length_text[16];
};

/* Parse the 8-byte SWF file header.
 * Returns 0 for a valid FWS/CWS header, -1 for invalid/truncated data.
 * This validates the container header only; it does not decompress CWS. */
int ruffle_swf_parse_header(const uint8_t *bytes, size_t available,
                            uint32_t actual_file_size,
                            struct ruffle_swf_info *out);

#endif
